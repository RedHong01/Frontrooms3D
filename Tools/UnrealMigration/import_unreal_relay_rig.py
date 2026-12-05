"""Import the three authored Relay skeletal LODs in Unreal Editor Python."""
import json
import os
from pathlib import Path

import unreal


NAME = "Relay_NightShift"
DESTINATION = "/Game/FrontRooms/UnityImported/Characters/Relay"
MATERIAL_ROOT = "/Game/FrontRooms/UnityImported/Materials"
SLOTS = {"Creature_TwillSpruce", "Creature_LensOpal", "Creature_TapeSilver"}


def bind_materials(mesh):
    materials = mesh.get_editor_property("materials")
    bound = set()
    for entry in materials:
        imported_slot = str(entry.get_editor_property("imported_material_slot_name"))
        slot = imported_slot if imported_slot != "None" else str(entry.get_editor_property("material_slot_name"))
        if slot not in SLOTS:
            raise RuntimeError(f"Unexpected Relay slot {slot}")
        material = unreal.load_asset(f"{MATERIAL_ROOT}/M_{slot}")
        if material is None:
            raise RuntimeError(f"Missing Unreal material for {slot}")
        entry.set_editor_property("material_interface", material)
        bound.add(slot)
    if bound != SLOTS:
        raise RuntimeError(f"Missing authored material slots: {sorted(SLOTS - bound)}")
    mesh.set_editor_property("materials", materials)


def import_relay(lod_folder):
    sources = [lod_folder / f"{NAME}_LOD{index}.fbx" for index in range(3)]
    if not all(source.is_file() for source in sources):
        raise FileNotFoundError(f"Run prepare_relay_lods.py first. Expected three FBX files in {lod_folder}")
    options = unreal.FbxImportUI()
    for property_name, value in {
        "automated_import_should_detect_type": False,
        "mesh_type_to_import": unreal.FBXImportType.FBXIT_SKELETAL_MESH,
        "original_import_type": unreal.FBXImportType.FBXIT_SKELETAL_MESH,
        "import_mesh": True,
        "import_as_skeletal": True,
        "create_physics_asset": False,
        "import_animations": False,
        "import_materials": False,
        "import_textures": False,
    }.items():
        options.set_editor_property(property_name, value)
    options.skeletal_mesh_import_data.set_editor_property("convert_scene_unit", True)
    task = unreal.AssetImportTask()
    for property_name, value in {
        "filename": str(sources[0]),
        "destination_path": DESTINATION,
        "destination_name": NAME,
        "automated": True,
        "replace_existing": True,
        "replace_existing_settings": True,
        "save": False,
        "factory": unreal.FbxFactory(),
        "options": options,
    }.items():
        task.set_editor_property(property_name, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    imported = [item for item in task.get_objects() if isinstance(item, unreal.SkeletalMesh)]
    if len(imported) != 1:
        raise RuntimeError(f"Expected one Relay skeletal mesh, imported {task.imported_object_paths}")
    mesh = imported[0]
    editor = unreal.SkeletalMeshEditorSubsystem
    for index, source in enumerate(sources[1:], start=1):
        if editor.import_lod(mesh, index, str(source)) != index:
            raise RuntimeError(f"UE could not import authored skeletal LOD {index}")
    count = editor.get_lod_count(mesh)
    skeleton = mesh.get_editor_property("skeleton")
    if count != 3 or not skeleton:
        raise RuntimeError(f"Relay requires a skeleton and three LODs, got {skeleton} and {count}")
    bind_materials(mesh)
    if not all(unreal.EditorAssetLibrary.save_loaded_asset(asset, False) for asset in (mesh, skeleton)):
        raise RuntimeError("Could not save Relay mesh and skeleton")
    return {
        "status": "passed",
        "mesh": mesh.get_path_name(),
        "skeleton": skeleton.get_path_name(),
        "lods": count,
        "slots": sorted(SLOTS),
    }


def main():
    folder = Path(os.environ["FRONTROOMS_RELAY_LOD_DIR"])
    report = import_relay(folder)
    output = folder / "report.json"
    output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"FrontRooms Relay rig report: {output}")


if __name__ == "__main__":
    main()
