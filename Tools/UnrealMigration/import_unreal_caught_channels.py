"""Import the caught television's channels (Unity's Resources/Input/CaughtTv/Channels) in Unreal Editor Python."""
import os
from pathlib import Path

import unreal


DESTINATION = "/Game/FrontRooms/UnityImported/Textures/UI/CaughtTv"
LANGUAGES = ("en", "de", "es", "fr", "ja", "ko", "pt-BR", "ru", "zh-Hans", "zh-Hant")
SETTINGS = {
    "srgb": True,
    # Grey pictures: the plain block format would tint them.
    "compression_settings": unreal.TextureCompressionSettings.TC_BC7,
    "power_of_two_mode": unreal.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO,
    "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE,
    "filter": unreal.TextureFilter.TF_TRILINEAR,
    "address_x": unreal.TextureAddress.TA_CLAMP,
    "address_y": unreal.TextureAddress.TA_CLAMP,
    "lod_group": unreal.TextureGroup.TEXTUREGROUP_UI,
    "never_stream": True,
}


def import_channel(source):
    name = source.stem.replace("-", "_")
    task = unreal.AssetImportTask()
    for property_name, value in {
        "filename": str(source),
        "destination_path": DESTINATION,
        "destination_name": name,
        "automated": True,
        "replace_existing": True,
        "replace_existing_settings": True,
        "save": False,
    }.items():
        task.set_editor_property(property_name, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    imported = [item for item in task.get_objects() if isinstance(item, unreal.Texture2D)]
    if len(imported) != 1:
        raise RuntimeError(f"Expected one texture from {source.name}, imported {task.imported_object_paths}")
    texture = imported[0]
    for property_name, value in SETTINGS.items():
        texture.set_editor_property(property_name, value)
    if not unreal.EditorAssetLibrary.save_loaded_asset(texture, False):
        raise RuntimeError(f"Could not save {texture.get_path_name()}")
    unreal.log(f"Caught channel: {texture.get_path_name()} {texture.blueprint_get_size_x()} x {texture.blueprint_get_size_y()}")


def main():
    folder = Path(os.environ["FRONTROOMS_CAUGHT_CHANNELS_DIR"])
    sources = [folder / "office.png", folder / "ident.png", *(folder / f"sale_{language}.png" for language in LANGUAGES)]
    missing = [source.name for source in sources if not source.is_file()]
    if missing:
        raise FileNotFoundError(f"Missing channel pictures: {missing}")
    for source in sources:
        import_channel(source)


if __name__ == "__main__":
    main()
