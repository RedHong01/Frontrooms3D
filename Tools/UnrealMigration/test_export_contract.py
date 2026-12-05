import json
import re
import sys
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
THIS_DIR = Path(__file__).resolve().parent
if str(THIS_DIR) not in sys.path:
    sys.path.insert(0, str(THIS_DIR))

from export_contract import build_contract, struct_list  # noqa: E402


class ExportContractTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.contract = build_contract(REPO)

    def test_contract_has_expected_unity_baseline(self):
        self.assertEqual(self.contract["schema"], "frontrooms.unreal.migration.contract")
        self.assertEqual(self.contract["schemaVersion"], 1)
        version_file = REPO / "ProjectSettings/ProjectVersion.txt"
        version = dict(line.split(": ", 1) for line in version_file.read_text(encoding="utf-8").splitlines())
        self.assertEqual(self.contract["source"]["unityVersion"], version["m_EditorVersion"])
        self.assertEqual(self.contract["source"]["unityVersionWithRevision"], version["m_EditorVersionWithRevision"])
        self.assertEqual(self.contract["validationSeeds"], [2554, 20388, 20261001])

        settings = (REPO / "ProjectSettings/EditorBuildSettings.asset").read_text(encoding="utf-8")
        enabled_scenes = re.findall(r"(?m)^ +\- enabled: 1\n +path: (Assets/[^\n]+\.unity)$", settings)
        self.assertIn("Assets/Scenes/FrontRooms3D.unity", enabled_scenes)
        self.assertEqual(self.contract["buildScenes"], enabled_scenes)
        for scene in self.contract["buildScenes"]:
            self.assertTrue((REPO / scene).is_file(), scene)

    def test_profile_and_module_data_are_exported(self):
        profile = self.contract["levelProfile"]
        self.assertEqual(profile["generation"]["seed"], 20261001)
        self.assertEqual(profile["run"]["buildRadius"], 2)
        modules = {module["source"]: module for module in self.contract["modules"]}
        self.assertEqual(len(modules), len(self.contract["modules"]))
        module_sources = [path.relative_to(REPO).as_posix() for path in REPO.glob("Assets/Levels/Modules/*.asset")]
        self.assertCountEqual(modules.keys(), module_sources)

        storage = modules["Assets/Levels/Modules/Low_Storage_2x3.asset"]
        self.assertEqual(storage["name"], "Low_Storage_2x3")
        self.assertEqual(storage["data"]["southValues"], [0, 2, 0, 0])
        self.assertIn("Kit_Bookcase", {prop["kit"] for prop in storage["props"]})
        self.assertIn("KeySpot", {marker["kindName"] for marker in storage["markers"]})

    def test_module_record_lists_stop_at_a_sibling_field(self):
        lines = [
            "    props:",
            "    - kit: Kit_Crate",
            "      x: 1.4",
            "    markers:",
            "    - kind: 0",
            "      x: 1.4",
        ]
        self.assertEqual(struct_list(lines, "props"), [{"kit": "Kit_Crate", "x": 1.4}])
        self.assertEqual(struct_list(lines, "markers"), [{"kind": 0, "x": 1.4}])

    def test_audio_contract_and_asset_counts(self):
        audio = self.contract["audio"]
        audio_source = "Assets/Scripts/Audio/FrontRoomsSoundIds.cs"
        self.assertEqual(audio["source"], audio_source)
        text = (REPO / audio_source).read_text(encoding="utf-8")
        literals = r'(?m)^\s*public const string (\w+)\s*=\s*"([^"]+)"\s*;'
        declarations = re.findall(literals, text)
        self.assertTrue(declarations)

        events = [value for _, value in declarations if value.startswith("event:/")]
        buses = [value for _, value in declarations if value.startswith("bus:/")]
        params_block = text.split("public static class Param", 1)[1].split("}", 1)[0]
        parameters = re.findall(literals, params_block)
        self.assertIn("event:/Mechanism/Door/Swing", events)
        self.assertIn("bus:/", buses)
        self.assertIn(("Zone", "Zone"), parameters)

        self.assertEqual(audio["eventCount"], len(events))
        self.assertCountEqual(audio["eventPaths"], events)
        self.assertEqual(audio["busCount"], len(buses))
        self.assertCountEqual(audio["busPaths"], buses)
        self.assertEqual(audio["parameterCount"], len(parameters))
        self.assertCountEqual(
            [(param["identifier"], param["value"]) for param in audio["parameters"]],
            parameters,
        )

        paths = (
            path
            for root in ("Assets", "FMOD", "AudioSource", "Tools")
            for path in (REPO / root).rglob("*")
            if path.is_file()
        )
        asset_counts = {".fbx": 0, ".mat": 0}
        for path in paths:
            extension = path.suffix.lower()
            if extension in asset_counts:
                asset_counts[extension] += 1
        for extension, expected in asset_counts.items():
            self.assertGreater(expected, 0)
            self.assertEqual(self.contract["assetInventory"][extension], expected)

    def test_contract_is_portable_json(self):
        encoded = json.dumps(self.contract)
        self.assertNotIn(json.dumps(str(REPO))[1:-1], encoded)
        self.assertNotIn(REPO.as_posix(), encoded)
        self.assertIn("Assets/Scripts/Audio/FrontRoomsSoundIds.cs", encoded)


if __name__ == "__main__":
    unittest.main()
