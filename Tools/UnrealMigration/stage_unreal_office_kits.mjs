#!/usr/bin/env node
import fs from "node:fs";
import path from "node:path";

const root = path.resolve(process.argv[2] ?? ".");
const project = path.resolve(process.argv[3] ?? path.join(root, "Migration/Unreal"));
const core = path.join(root, "Migration/UnrealCore");
const sources = fs.readdirSync(core).filter(name => /^FrontRoomsOffice.*\.hpp$/.test(name)).map(name => path.join(core, name));
sources.push(path.join(root, "Migration/Unreal/Source/FrontRooms/FrontRoomsOfficeDressingRuntime.cpp"));

const kits = [...new Set(sources.flatMap(file =>
  [...fs.readFileSync(file, "utf8").matchAll(/"(Kit_[A-Za-z0-9_]+)"/g)].map(match => match[1])))].sort();
if (!kits.length) throw new Error("Office furniture source contains no kit identities.");

const models = path.join(root, "Assets/Resources/Props/Models");
const payloads = kits.map(name => {
  const filename = name + ".json";
  const bytes = fs.readFileSync(path.join(models, filename));
  const data = JSON.parse(bytes.toString("utf8").replace(/^\uFEFF/, ""));
  if (data.name !== name) throw new Error("Office sidecar identity does not match its kit: " + filename);
  return { filename, bytes };
});
const target = path.join(project, "Content/FrontRooms/RuntimeData/Office");
fs.mkdirSync(target, { recursive: true });
for (const { filename, bytes } of payloads) {
  const output = path.join(target, filename);
  if (!fs.existsSync(output) || !fs.readFileSync(output).equals(bytes)) fs.writeFileSync(output, bytes);
}
console.log("Staged " + payloads.length + " byte-identical Office sidecars.");
