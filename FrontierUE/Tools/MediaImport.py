"""Run in UnrealEditor-Cmd with -run=pythonscript -script=<path to MediaImport.py>.

Reads the sibling Unity project in place. Run MediaInventory.cjs --check first.
Unrelated packages are never overwritten and removed sources are never deleted.
"""
import hashlib
import json
from pathlib import Path
import re

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
SOURCES = (PROJECT.parent / "Project Frontier" / "Assets").resolve()
INDEX = PROJECT / "Content" / "FrontierData" / "Media.json"
REPORT = PROJECT / "Saved" / "MediaImport.json"
OWNER_TAG = "FrontierSourceGuid"
VERSION_TAG = "FrontierImportRevision"


def validated_entries():
    manifest = json.loads(INDEX.read_text(encoding="utf-8"))
    if manifest["version"] != 1 or not manifest["assets"]:
        raise ValueError("Missing or unsupported media manifest")
    packages, guids, digests = set(), set(), set()
    for entry in manifest["assets"]:
        source = (SOURCES / entry["source"]).resolve(strict=True)
        relative = source.relative_to(SOURCES)
        if relative.parts[0] in ("TextMesh Pro", "TutorialInfo", "_Recovery"):
            raise ValueError(f"Excluded source {relative}")
        if not re.fullmatch(r"[a-zA-Z0-9_]+", source.stem):
            raise ValueError(f"Invalid source name {relative}")
        ext = source.suffix.lower()
        if ext == ".wav":
            kind, folder = "SoundWave", "Audio"
        elif ext in (".tga", ".png", ".jpg", ".jpeg"):
            kind, folder = "Texture2D", "Textures"
        else:
            raise ValueError(f"Unsupported source {relative}")
        package = f"/Game/Frontier/{folder}/{source.stem}"
        if entry["package"] != package or entry["type"] != kind:
            raise ValueError(f"Unexpected destination for {relative}")
        with source.open("rb") as stream:
            digest = hashlib.file_digest(stream, "sha256").hexdigest()
        meta = source.with_suffix(source.suffix + ".meta").read_text(encoding="utf-8-sig")
        guid = re.search(r"^guid: ([0-9a-f]{32})\s*$", meta, re.MULTILINE)
        if digest != entry["sha256"] or not guid or guid[1] != entry["guid"]:
            raise ValueError(f"Media.json is stale for {relative}. Run MediaInventory.cjs")
        if package.lower() in packages or guid[1] in guids or digest in digests:
            raise ValueError(f"Duplicate media entry {relative}")
        packages.add(package.lower())
        guids.add(guid[1])
        digests.add(digest)
        yield entry, source


def texture_settings(entry):
    address = unreal.TextureAddress
    filters = unreal.TextureFilter
    mip = unreal.TextureMipGenSettings
    return {
        "srgb": entry["srgb"],
        "address_x": address.TA_CLAMP if entry["clampU"] else address.TA_WRAP,
        "address_y": address.TA_CLAMP if entry["clampV"] else address.TA_WRAP,
        "filter": {"nearest": filters.TF_NEAREST, "bilinear": filters.TF_BILINEAR,
                   "trilinear": filters.TF_TRILINEAR}[entry["filter"]],
        "mip_gen_settings": mip.TMGS_FROM_TEXTURE_GROUP if entry["mipmaps"] else mip.TMGS_NO_MIPMAPS,
        # Source textureType is Default, even for packed masks. Avoid auto-detected normals.
        "compression_settings": unreal.TextureCompressionSettings.TC_DEFAULT,
    }


def import_entry(editor, tools, entry, source):
    package = entry["package"]
    obj_path = package + "." + source.stem
    disk_path = PROJECT / "Content" / (package.removeprefix("/Game/") + ".uasset")
    expected = getattr(unreal, entry["type"])
    settings = texture_settings(entry) if entry["type"] == "Texture2D" else {}
    revision = hashlib.sha256(json.dumps(entry, sort_keys=True).encode()).hexdigest()
    existing = editor.does_asset_exist(package) or disk_path.exists()
    if existing:
        current = editor.load_asset(package)
        if (not isinstance(current, expected) or current.get_path_name() != obj_path
                or editor.get_metadata_tag(current, OWNER_TAG) != entry["guid"]):
            raise RuntimeError(f"Refusing to overwrite an unmanaged asset at {package}")
        if editor.get_metadata_tag(current, VERSION_TAG) == revision and disk_path.is_file():
            return "unchanged"

    # Interchange may ignore destination_name. Preserve source stems for both import paths.
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source.as_posix())
    task.set_editor_property("destination_path", package.rsplit("/", 1)[0])
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", existing)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    objects = task.get_objects()
    if len(objects) != 1 or not isinstance(objects[0], expected) or objects[0].get_path_name() != obj_path:
        raise RuntimeError(f"Expected {obj_path}, received {[obj.get_path_name() for obj in objects]}")
    asset = objects[0]
    if settings:
        asset.set_editor_properties(settings)
    editor.set_metadata_tag(asset, OWNER_TAG, entry["guid"])
    editor.set_metadata_tag(asset, VERSION_TAG, revision)
    if not editor.save_loaded_asset(asset, False) or not disk_path.is_file():
        raise RuntimeError(f"Could not save {package}")
    return "updated" if existing else "imported"


def main():
    report = {"imported": [], "updated": [], "unchanged": [], "failed": []}
    try:
        # Validate all sources and hashes before changing anything in Content.
        items = list(validated_entries())
        editor = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        for entry, source in items:
            try:
                status = import_entry(editor, tools, entry, source)
                report[status].append(entry["package"])
            except Exception as error:
                report["failed"].append({"source": entry["source"], "error": str(error)})
                unreal.log_error(f"Media import {entry['source']}: {error}")
    except Exception as error:
        report["failed"].append({"error": str(error)})
        raise
    finally:
        counts = {key: len(rows) for key, rows in report.items()}
        REPORT.parent.mkdir(parents=True, exist_ok=True)
        REPORT.write_text(json.dumps({"counts": counts, **report}, indent=2) + "\n", encoding="utf-8")
        unreal.log(f"Frontier media {counts}, report {REPORT}")
    if report["failed"]:
        raise RuntimeError(f"Media import incomplete, see {REPORT}")


if __name__ == "__main__":
    main()
