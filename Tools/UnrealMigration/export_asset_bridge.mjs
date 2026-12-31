#!/usr/bin/env node
/** Inventory the Unity assets used by the Unreal batch importer. */
import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";

const root = path.resolve(process.argv[2] ?? path.join(import.meta.dirname, "../.."));
const outputDirectory = path.resolve(process.argv[3] ?? path.join(root, "Migration/exports"));
const ueRoot = "/Game/FrontRooms/UnityImported";
// Larger maps for the Unreal build only, under the path of the Unity file they stand in for (gen_unreal_maps.py).
const sourceArt = "Migration/Unreal/SourceArt";
const textureTypes = [".png", ".jpg", ".jpeg", ".tga", ".exr"];
const roots = ["Assets/Resources", "Assets/Structures", "Assets/StreamingAssets"];
const kindByExtension = {
  ".fbx": "mesh",
  ".mat": "unity-material-source",
  ".shader": "unity-material-source",
  ".asset": "unity-data-source",
  ".ttf": "font",
  ".otf": "font",
  ".svg": "vector",
  ".wav": "audio",
  ".ogg": "audio",
  ".mp3": "audio",
  ".bank": "fmod-bank",
  ".mp4": "video",
  ...Object.fromEntries(textureTypes.map((extension) => [extension, "texture"])),
};

// Preserve paths already referenced by the runtime map. Place other source
// families in their own folders so localized FBX and textures cannot overwrite
// an existing asset from a different source file.
function mountFor(relativeDirectory) {
  const parts = relativeDirectory.split("/").map((segment) => segment.replace(/[^a-zA-Z0-9_]/g, "_"));
  return parts.join("/");
}

function importTarget(source, kind, extension) {
  const stem = path.posix.basename(source, extension);
  if (kind === "mesh") {
    if (source.startsWith("Assets/Resources/Creatures/")) return null;
    if (source.startsWith("Assets/Resources/Props/Models/")) return { folder: `${ueRoot}/Props/${mountFor(stem)}` };
    if (source.startsWith("Assets/Resources/Models/Office/")) return { folder: `${ueRoot}/Office/${mountFor(stem)}` };
    const relative = source.replace(/^Assets\/(?:Resources\/)?/, "");
    return { folder: `${ueRoot}/${mountFor(path.posix.dirname(relative))}/${mountFor(stem)}` };
  }
  if (kind === "texture") {
    const flat = /^Assets\/Resources\/(Surfaces|Brand)\//.test(source);
    const relative = source.replace(/^Assets\/(?:Resources\/)?/, "");
    const prefix = flat ? "" : `/${mountFor(path.posix.dirname(relative))}`;
    const folder = `${ueRoot}/Textures${prefix}`;
    const name = stem.replace(/[^a-zA-Z0-9_-]/g, "_");
    return { folder, package: `${folder}/${name}.${name}` };
  }
  return null;
}

function* walk(directory) {
  if (!fs.existsSync(directory)) return;
  for (const entry of fs.readdirSync(directory, { withFileTypes: true })) {
    const absolute = path.join(directory, entry.name);
    if (entry.isDirectory()) yield* walk(absolute);
    if (entry.isFile()) yield absolute;
  }
}

const files = [];
const destinations = new Map();
for (const relativeRoot of roots) {
  for (const absolute of walk(path.join(root, relativeRoot))) {
    const source = path.relative(root, absolute).split(path.sep).join("/");
    const extension = path.extname(source);
    const lowercaseExtension = extension.toLowerCase();
    const isKitSidecar = lowercaseExtension === ".json" && /^Assets\/Resources\/Props\/Models\/Kit_/.test(source);
    const kind = isKitSidecar ? "sidecar" : kindByExtension[lowercaseExtension];
    if (!kind) continue;

    const target = importTarget(source, kind, extension);
    if (target) {
      const key = (target.package ?? target.folder).toLowerCase();
      if (destinations.has(key)) {
        throw new Error(`Unreal destination collision: ${destinations.get(key)} and ${source} -> ${key}`);
      }
      destinations.set(key, source);
    }
    const replacement = `${sourceArt}/${source}`;
    files.push({
      source,
      ...(fs.existsSync(path.join(root, replacement)) ? { replacement } : {}),
      destination: `Content/FrontRooms/UnitySource/${source.slice("Assets/".length)}`,
      kind,
      bytes: fs.statSync(absolute).size,
      sha256: crypto.createHash("sha256").update(fs.readFileSync(absolute)).digest("hex"),
      ...(target ? { unrealFolder: target.folder } : {}),
      ...(target?.package ? { unrealAsset: target.package } : {}),
      ...(kind === "mesh" && !target ? { deferred: "skeletal mesh import and animation validation" } : {}),
    });
  }
}
// Maps that Unity does not have. They import next to the others, under the same rule.
for (const absolute of walk(path.join(root, sourceArt))) {
  const stands = path.relative(path.join(root, sourceArt), absolute).split(path.sep).join("/");
  const extension = path.extname(stands);
  if (kindByExtension[extension.toLowerCase()] !== "texture" || files.some((file) => file.source === stands)) continue;
  const target = importTarget(stands, "texture", extension);
  const key = target.package.toLowerCase();
  if (destinations.has(key)) throw new Error(`Unreal destination collision: ${destinations.get(key)} and ${stands} -> ${key}`);
  destinations.set(key, stands);
  files.push({
    source: `${sourceArt}/${stands}`,
    unrealOnly: true,
    kind: "texture",
    bytes: fs.statSync(absolute).size,
    sha256: crypto.createHash("sha256").update(fs.readFileSync(absolute)).digest("hex"),
    unrealFolder: target.folder,
    unrealAsset: target.package,
  });
}
files.sort((a, b) => a.source.localeCompare(b.source, "en"));
const counts = {};
for (const file of files) counts[file.kind] = (counts[file.kind] ?? 0) + 1;
const manifest = {
  schema: "frontrooms.unreal.asset-bridge",
  schemaVersion: 1,
  sourceRoot: "Assets",
  destinationRoot: "Migration/Unreal/Content/FrontRooms/UnitySource",
  files,
  counts,
  totalBytes: files.reduce((sum, file) => sum + file.bytes, 0),
};
if (!counts.mesh || !counts.texture) throw new Error("Expected Unity FBX and texture sources in the checkout");
fs.mkdirSync(outputDirectory, { recursive: true });
const output = path.join(outputDirectory, "asset_bridge.json");
fs.writeFileSync(output, JSON.stringify(manifest, null, 2) + "\n");
console.log(`wrote ${output} (${files.length} source assets)`);
