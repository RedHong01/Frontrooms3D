"""Regression tests for the revision-bound PhoneCradle export."""

import copy
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from export_phone_cradle_pilot import FILES, MANIFEST_NAME, MODEL, contract, read_pilot, write_pilot


def sidecar():
    return {
        "name": MODEL,
        "noCollider": True,
        "colliders": [],
        "frontAxis": "+Z",
        "boundsMin": [-0.048, 0, -0.069],
        "boundsMax": [0.048, 0.081, 0.055],
        "footprintSize": [0.096, 0.124],
        "lodDistances": [1.5, 4, 16],
        "anchors": [
            {"name": name, "pos": pos}
            for name, pos in {
                "seat": [0, 0.064, -0.011],
                "seat_up": [0, 0.16, -0.037],
                "seat_front": [0, 0.09, 0.085],
                "cord_in": [0, 0.009, -0.069],
                "led_red": [0.014, 0.021, 0.04],
                "led_green": [-0.014, 0.021, 0.04],
                "base": [0, 0, 0],
            }.items()
        ],
    }


class ContractTests(unittest.TestCase):
    def test_preserves_distances_only_and_positions(self):
        exported = contract(sidecar())
        self.assertEqual(len(exported["anchors"]), 7)
        self.assertEqual(exported["anchors"]["seat"], [0, 0.064, -0.011])
        self.assertEqual(exported["footprintSize"], [0.096, 0.124])
        self.assertEqual(exported["lodDistances"], [1.5, 4, 16])
        self.assertNotIn("lodRatios", exported)
        self.assertTrue(exported["noCollider"])

    def test_rejects_missing_duplicate_or_invalid_anchor(self):
        for bad_anchor in (None, {"name": "SEAT", "pos": [0, 1, 0]}, {"name": "base", "pos": [0, float("inf"), 0]}):
            with self.subTest(bad_anchor=bad_anchor):
                source = sidecar()
                source["anchors"].pop()
                if bad_anchor is not None:
                    source["anchors"].append(bad_anchor)
                with self.assertRaisesRegex(ValueError, "anchor"):
                    contract(source)

    def test_rejects_collinear_seat_orientation(self):
        source = sidecar()
        source["anchors"][2]["pos"] = copy.copy(source["anchors"][1]["pos"])
        with self.assertRaisesRegex(ValueError, "orientation"):
            contract(source)

    def test_rejects_wrong_footprint_colliders_and_lod(self):
        for changes, error in (
            ({"footprintSize": [9.6, 12.4]}, "footprint"),
            ({"colliders": [{}]}, "collider"),
            ({"lodDistances": [1.5, -1, 16]}, "LOD distances"),
            ({"lodDistances": [4, 1.5, 16]}, "LOD distances"),
            ({"lodDistances": [1.5, True, 16]}, "finite number"),
        ):
            with self.subTest(changes=changes):
                with self.assertRaisesRegex(ValueError, error):
                    contract({**sidecar(), **changes})


class GitSnapshotTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.repo = self.root / "source"
        self.repo.mkdir()
        self.git("init", "--quiet")
        self.git("config", "user.name", "Fixture")
        self.git("config", "user.email", "fixture@example.invalid")
        self.source = {
            FILES[0]: b"Kaydara FBX Binary  \x00\x1a\x00baseline",
            FILES[1]: b"guid: 11111111111111111111111111111111\n",
            FILES[2]: json.dumps(sidecar()).encode("utf-8"),
            FILES[3]: b"guid: 22222222222222222222222222222222\n",
        }
        for path, data in self.source.items():
            self.write(path, data)
        self.write("ProjectSettings/ProjectVersion.txt", b"m_EditorVersion: 6000.6.3f1\n")
        self.git("add", ".")
        self.git("commit", "--quiet", "-m", "fixture")
        self.revision = self.git("rev-parse", "HEAD").strip().decode()

    def git(self, *args):
        return subprocess.check_output(["git", "-C", str(self.repo), *args])

    def write(self, name, data):
        path = self.repo / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def test_reads_only_pinned_git_blobs_and_rejects_overwriting(self):
        self.write(FILES[0], b"Kaydara FBX Binary  \x00\x1a\x00next commit")
        self.git("add", FILES[0])
        self.git("commit", "--quiet", "-m", "new mesh")
        self.write(FILES[2], b"uncommitted invalid JSON")
        manifest, blobs = read_pilot(self.repo, self.revision)
        self.assertEqual(manifest["sourceCommit"], self.revision)
        self.assertEqual(manifest["unityVersion"], "6000.6.3f1")
        self.assertEqual(blobs, self.source)
        self.assertEqual(manifest["files"][FILES[0]]["sha256"], hashlib.sha256(self.source[FILES[0]]).hexdigest())
        latest, _ = read_pilot(self.repo, "HEAD")
        self.assertNotEqual(manifest["files"][FILES[0]], latest["files"][FILES[0]])
        self.assertEqual(manifest["files"][FILES[2]], latest["files"][FILES[2]])

        output = self.root / "export"
        write_pilot(output, manifest, blobs)
        self.assertEqual(json.loads((output / MANIFEST_NAME).read_bytes()), manifest)
        self.assertEqual({path: (output / path).read_bytes() for path in FILES}, self.source)
        with self.assertRaises(FileExistsError):
            write_pilot(output, latest, blobs)
        self.assertEqual(json.loads((output / MANIFEST_NAME).read_bytes()), manifest)

    def test_rejects_git_lfs_pointer_instead_of_mesh(self):
        self.write(FILES[0], b"version https://git-lfs.github.com/spec/v1\n")
        self.git("add", FILES[0])
        self.git("commit", "--quiet", "-m", "replace fixture with pointer")
        with self.assertRaisesRegex(ValueError, "not an FBX blob"):
            read_pilot(self.repo, "HEAD")


if __name__ == "__main__":
    unittest.main()
