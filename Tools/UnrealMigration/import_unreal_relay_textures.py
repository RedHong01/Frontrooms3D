"""Import the pursuer's textures for the finer body in Unreal Editor Python, with the settings today's textures have.

FRONTROOMS_RELAY_TEXTURE_DIR names the folder build_relay_fine_body.py wrote its Creature_*.png into.
"""
import json
import os
from pathlib import Path

import unreal


DESTINATION = "/Game/FrontRooms/UnityImported/Textures"
KEPT = ("srgb", "compression_settings", "lod_group", "filter", "mip_gen_settings", "address_x", "address_y",
        "flip_green_channel", "max_texture_size", "never_stream", "virtual_texture_streaming")


def read(texture):
    return {name: texture.get_editor_property(name) for name in KEPT}


def import_texture(source):
    path = f"{DESTINATION}/{source.stem}"
    before = unreal.load_asset(path)
    if before is None:
        raise RuntimeError(f"{path} is not in the project: only textures the body already has are replaced")
    settings, size = read(before), (before.blueprint_get_size_x(), before.blueprint_get_size_y())
    task = unreal.AssetImportTask()
    for name, value in {
        "filename": str(source),
        "destination_path": DESTINATION,
        "destination_name": source.stem,
        "automated": True,
        "replace_existing": True,
        "replace_existing_settings": False,
        "save": False,
    }.items():
        task.set_editor_property(name, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(path)
    if not isinstance(texture, unreal.Texture2D) or not task.imported_object_paths:
        raise RuntimeError(f"Could not import {source}")
    for name, value in settings.items():
        texture.set_editor_property(name, value)
    if read(texture) != settings:
        raise RuntimeError(f"{path} lost its settings")
    if not unreal.EditorAssetLibrary.save_loaded_asset(texture, False):
        raise RuntimeError(f"Could not save {path}")
    now = (texture.blueprint_get_size_x(), texture.blueprint_get_size_y())
    print(f"Relay texture: {path} {size[0]} x {size[1]} -> {now[0]} x {now[1]}")
    return {"texture": path, "before": size, "now": now}


def main():
    folder = Path(os.environ["FRONTROOMS_RELAY_TEXTURE_DIR"])
    sources = sorted(folder.glob("Creature_*.png"))
    if not sources:
        raise FileNotFoundError(f"No Creature_*.png in {folder}")
    report = {"status": "passed", "textures": [import_texture(source) for source in sources]}
    (folder / "import-report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
