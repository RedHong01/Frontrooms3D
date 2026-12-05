#!/usr/bin/env node
import fs from "node:fs";
import path from "node:path";

const [catalogFile, bridgeFile, project] = process.argv.slice(2);
if (!catalogFile || !bridgeFile || !project)
  throw new Error("Pass the Unity pile catalog, imported asset bridge, and Unreal project directory.");

const catalog = JSON.parse(fs.readFileSync(catalogFile, "utf8"));
if (catalog.schema !== "frontrooms.unreal.furniture-pile" || catalog.version !== 1 || !catalog.pieces?.length)
  throw new Error("The Unity furniture pile catalog has an unsupported schema or no pieces.");

const files = JSON.parse(fs.readFileSync(bridgeFile, "utf8")).files;
const content = path.join(path.resolve(project), "Content");
const folders = new Map(files.filter(entry => entry.kind === "mesh" && entry.unrealFolder)
  .map(entry => [entry.source, entry.unrealFolder]));

for (const kit of catalog.pieces) {
  const folder = folders.get(kit.modelSource);
  if (!folder?.startsWith("/Game/FrontRooms/UnityImported/Props/"))
    throw new Error(`No imported Unreal folder for ${kit.modelSource}`);
  const dir = path.join(content, folder.slice("/Game/".length));
  const all = fs.readdirSync(dir).filter(file => file.endsWith(".uasset")).map(file => path.basename(file, ".uasset"));
  const lod0 = all.filter(name => /_LOD0$/i.test(name));
  const candidates = lod0.length ? lod0 : all;
  if (candidates.length !== 1)
    throw new Error(`Expected one source-facing LOD0 package for ${kit.kit} in ${folder}, got ${candidates.join(", ")}`);
  const [name] = candidates;
  kit.mesh = `${folder}/${name}.${name}`;
}

const output = path.join(content, "FrontRooms/RuntimeData/furniture-pile-catalog.json");
fs.mkdirSync(path.dirname(output), { recursive: true });
fs.writeFileSync(output, JSON.stringify(catalog) + "\n", "utf8");
console.log(`Bound ${catalog.pieces.length} original pile kits in ${output}`);
