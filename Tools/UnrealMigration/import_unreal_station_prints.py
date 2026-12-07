"""Import exact station print composites prepared by run_unreal_station_prints.ps1."""
import hashlib
import json
import os
from pathlib import Path
import re

import unreal


ROOT = "/Game/FrontRooms/RuntimeMaterials/Print/StationPlan/"
STOCK = "/Game/FrontRooms/UnityImported/Textures/"
SAVED = "Saved/UnrealMigration/StationPlan"
SUFFIXES = {
    "de": "de", "es": "es", "fr": "fr", "ja": "ja", "ko": "ko",
    "pt-BR": "pt_BR", "ru": "ru", "zh-Hans": "zh_Hans", "zh-Hant": "zh_Hant",
}
SHEETS = (
    "Prop_EvacPlan_A_Room", "Prop_EvacPlan_E_Room",
    "Prop_EvacPlan_A_RoomPhase0", "Prop_EvacPlan_E_RoomPhase0",
)
SETTINGS = (
    "srgb", "compression_settings", "compression_no_alpha",
    "compression_quality", "mip_gen_settings", "lod_group",
    "filter", "address_x", "address_y", "power_of_two_mode", "virtual_texture_streaming",
)
IMPORT_RECORD = re.compile(rb'\[\{\s*"RelativeFilename"\s*:\s*"[^"]+\.png"[^}]*\}\]')


def read_import_hash(package, source_suffix):
    matched = set(IMPORT_RECORD.findall(package.read_bytes()))
    if len(matched) != 1:
        raise RuntimeError(f"Could not identify generated texture's source metadata: {package}.")
    entries = json.loads(matched.pop())
    if len(entries) != 1:
        raise RuntimeError(f"Expected one source file for the generated texture: {package}.")
    rel = entries[0]["RelativeFilename"].replace("\\", "/")
    digest = entries[0]["FileMD5"].lower()
    if (rel != source_suffix and not rel.endswith("/" + source_suffix)) or not re.fullmatch(r"[0-9a-f]{32}", digest):
        raise RuntimeError(f"Refusing a texture outside the station print pipeline's ownership: {package}.")
    return digest


def load_receipt(project, pin):
    prints = project / SAVED / "Prints"
    receipt = json.loads((prints / "receipt.json").read_text(encoding="utf-8"))
    if (receipt.get("schema") != "frontrooms.unreal.station-prints" or receipt.get("version") != 1
            or receipt.get("unitySourceCommit") != pin or len(receipt.get("textures", ())) != 36):
        raise RuntimeError("Unexpected station print source receipt.")
    remaining = {(locale, sheet) for locale in SUFFIXES for sheet in SHEETS}
    jobs = []
    for row in receipt["textures"]:
        locale, sheet = row["locale"], row["sheet"]
        remaining.remove((locale, sheet))
        relative = f"{locale}/{sheet}.png"
        tail_relative = f"{locale}/{sheet}~mip6.png"
        if (row["print"] != relative or row["originalMip6"] != tail_relative
                or (row["width"], row["height"]) != (4096, 2048)):
            raise RuntimeError(f"Invalid source record for {locale}/{sheet}.")
        png = prints / relative
        data = png.read_bytes()
        if (hashlib.sha256(data).hexdigest() != row["pngSha256"]
                or hashlib.sha256((prints / tail_relative).read_bytes()).hexdigest() != row["mip6Sha256"]):
            raise RuntimeError(f"Source PNG differs from the audited composition: {png}.")
        folder = ROOT + SUFFIXES[locale]
        object_path = f"{folder}/{sheet}.{sheet}"
        package = project / "Content" / (folder[len("/Game/"):] + f"/{sheet}.uasset")
        exists = unreal.EditorAssetLibrary.does_asset_exist(object_path)
        if exists != package.is_file():
            raise RuntimeError(f"Inconsistent package and asset registry state: {object_path}.")

        digest = hashlib.md5(data).hexdigest()
        source_suffix = f"{SAVED}/Prints/{relative}"
        old_digest = read_import_hash(package, source_suffix) if exists else None
        jobs.append((sheet, png, folder, object_path, package, source_suffix, digest, old_digest))
    if remaining:
        raise RuntimeError(f"Missing authored variants: {remaining}.")
    return jobs


def assign_stock_settings(texture, settings, existing):
    for key, value in settings.items():
        if not existing:
            texture.set_editor_property(key, value)
        if texture.get_editor_property(key) != value:
            raise RuntimeError(f"Stock texture property mismatch {key}: {texture.get_path_name()}.")


def main():
    pin = os.environ["FR_UNREAL_STATION_SOURCE"]
    attempt = os.environ["FR_UNREAL_STATION_ATTEMPT"]
    run_id = os.environ["FR_UNREAL_STATION_RUN"]
    if (not re.fullmatch(r"[0-9a-f]{40}", pin) or attempt not in ("1", "2")
            or not re.fullmatch(r"[0-9a-f]{32}", run_id)):
        raise RuntimeError("Run the station print pipeline to establish the source and import attempt.")
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
    jobs = load_receipt(project, pin)
    stock = {}
    for sheet in SHEETS:
        asset = unreal.load_asset(f"{STOCK}{sheet}.{sheet}")
        if not isinstance(asset, unreal.Texture2D) or not asset.get_editor_property("srgb"):
            raise RuntimeError(f"Missing stock sRGB texture: {sheet}.")
        stock[sheet] = {key: asset.get_editor_property(key) for key in SETTINGS}

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    packages = []
    written = 0
    for sheet, png, folder, path, package, source_suffix, digest, old_digest in jobs:
        reuse = old_digest == digest
        if reuse:
            asset = unreal.load_asset(path)
        else:
            task = unreal.AssetImportTask()
            task.set_editor_property("filename", str(png))
            task.set_editor_property("destination_path", folder)
            task.set_editor_property("destination_name", sheet)
            task.set_editor_property("automated", True)
            task.set_editor_property("replace_existing", old_digest is not None)
            task.set_editor_property("replace_existing_settings", False)
            task.set_editor_property("save", False)
            tools.import_asset_tasks([task])
            objects = task.get_objects()
            asset = objects[0] if len(objects) == 1 else None
        if not isinstance(asset, unreal.Texture2D) or asset.get_path_name() != path:
            raise RuntimeError(f"Import produced an unexpected asset: {path}.")
        if (asset.blueprint_get_size_x(), asset.blueprint_get_size_y()) != (4096, 2048):
            raise RuntimeError(f"Imported dimensions differ from source: {path}.")
        assign_stock_settings(asset, stock[sheet], reuse)
        if not reuse:
            if not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
                raise RuntimeError(f"Could not save {path}.")
            written += 1
        if read_import_hash(package, source_suffix) != digest:
            raise RuntimeError(f"Saved texture metadata differs from the admitted PNG: {path}.")
        packages.append({"asset": path, "sha256": hashlib.sha256(package.read_bytes()).hexdigest()})
        unreal.log(f"Station plan verified: {path}")

    receipt = {
        "status": "passed", "unitySourceCommit": pin, "runId": run_id,
        "written": written, "packages": packages,
    }
    output = project / SAVED / f"import-{attempt}.json"
    temporary = output.with_suffix(".tmp")
    temporary.write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8", newline="\n")
    temporary.replace(output)
    unreal.log(f"Station plan verified {len(packages)} textures, wrote {written}.")


if __name__ == "__main__":
    main()
