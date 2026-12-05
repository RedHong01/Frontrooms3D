import hashlib
import json
import sys
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

THIS_DIR = Path(__file__).resolve().parent
if str(THIS_DIR) not in sys.path:
    sys.path.insert(0, str(THIS_DIR))

from export_kit_manifest import build_manifest  # noqa: E402


REPO = Path(__file__).resolve().parents[2]
MODEL_ROOT = "Assets/Resources/Props/Models"


class KitManifestTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.manifest = build_manifest(REPO)
        cls.models = {
            path.relative_to(REPO).as_posix(): json.loads(path.read_text(encoding="utf-8"))
            for path in (REPO / MODEL_ROOT).glob("*.json")
            if path.with_suffix(".fbx").is_file()
        }

    def test_all_static_sidecars_have_a_mesh(self):
        self.assertEqual(self.manifest["schema"], "frontrooms.unreal.kit-manifest")
        self.assertEqual(self.manifest["schemaVersion"], 1)
        self.assertEqual(self.manifest["sourceRoot"], MODEL_ROOT)
        self.assertEqual(self.manifest["missingFbx"], [])
        self.assertGreater(len(self.models), 0)
        self.assertEqual(self.manifest["count"], len(self.models))
        self.assertCountEqual([model["source"] for model in self.manifest["models"]], self.models.keys())
        for model in self.manifest["models"]:
            with self.subTest(model=model["name"]):
                source = REPO / model["source"]
                self.assertEqual(model["mesh"], source.with_suffix(".fbx").relative_to(REPO).as_posix())
                self.assertTrue(model["meshExists"])
                self.assertEqual(model["sourceSha256"], hashlib.sha256(source.read_bytes()).hexdigest())

    def test_animation_clips_do_not_hide_missing_static_meshes(self):
        with TemporaryDirectory() as temporary_dir:
            repo = Path(temporary_dir)
            models = repo / MODEL_ROOT
            models.mkdir(parents=True)
            (models / "Clip.json").write_text(
                json.dumps({"method": "ballistic", "frames": 2, "pieces": [{"keys": [0, 1]}]}), encoding="utf-8"
            )
            (models / "Mesh.json").write_text(
                json.dumps({"triangles": 12, "method": "ballistic", "frames": 2, "pieces": [{"keys": [0, 1]}]}),
                encoding="utf-8",
            )
            (models / "Unknown.json").write_text("{}", encoding="utf-8")
            manifest = build_manifest(repo)

        self.assertCountEqual(manifest["missingFbx"], ["Mesh", "Unknown"])
        self.assertCountEqual([model["name"] for model in manifest["models"]], ["Mesh", "Unknown"])

    def test_sidecar_contract_preserves_collision_and_placement_data(self):
        source = MODEL_ROOT + "/Kit_Copier.json"
        copier = next(model for model in self.manifest["models"] if model["source"] == source)
        data = self.models[source]
        for field in ("triangles", "colliders", "anchors", "footprintSize", "frontAxis"):
            with self.subTest(field=field):
                self.assertEqual(copier[field], data[field])
        self.assertEqual(copier["frontAxis"], "+Z")
        self.assertIn("console", {anchor["name"] for anchor in copier["anchors"]})

    def test_totals_are_explicit(self):
        models = self.models.values()
        totals = {
            "triangles": sum(int(model.get("triangles", 0)) for model in models),
            "trianglesLod1": sum(int(model.get("trianglesLod1", 0)) for model in models),
            "piles": sum(model.get("pile") is not None for model in models),
        }
        for field in ("anchors", "supports", "colliders"):
            totals[field] = sum(len(model.get(field, [])) for model in models)
        self.assertEqual(self.manifest["totals"], totals)

    def test_json_is_portable(self):
        encoded = json.dumps(self.manifest)
        self.assertNotIn(json.dumps(str(REPO))[1:-1], encoded)
        self.assertNotIn(REPO.as_posix(), encoded)


if __name__ == "__main__":
    unittest.main()
