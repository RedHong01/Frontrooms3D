#!/usr/bin/env node
/** Export Unity URP .mat values as a deterministic UE material profile. */
import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";

const root = path.resolve(process.argv[2] ?? path.join(import.meta.dirname, "../.."));
const surfaceRoot = path.join(root, "Assets/Resources/Surfaces");
const lightRoots = ["Assets/Resources/Props/Lamps", "Assets/Resources/Props/Troffer"];
const surfaceShader = path.join(root, "Assets/Resources/Rendering/FrontRoomsSurface.shader.meta");
const surfaceShaderGuid = fs.readFileSync(surfaceShader, "utf8").match(/^guid:[ \t]*([0-9a-f]+)[ \t]*$/m)?.[1];
if (!surfaceShaderGuid) throw new Error("Could not resolve the reusable FrontRooms surface shader GUID");
const outputDirectory = path.resolve(process.argv[3] ?? path.join(root, "Migration/exports"));
const output = path.join(outputDirectory, "unreal_material_profiles.json");
const walk = (dir) => fs.readdirSync(dir, { withFileTypes: true }).flatMap((entry) => {
  const full = path.join(dir, entry.name);
  return entry.isDirectory() ? walk(full) : [full];
});
const scalarRe = /^\s*-\s+([^:]+):\s*([-+0-9.eE]+)\s*$/gm;
const colorRe = /^\s*-\s+([^:]+):\s*\{r:\s*([-+0-9.eE]+),\s*g:\s*([-+0-9.eE]+),\s*b:\s*([-+0-9.eE]+),\s*a:\s*([-+0-9.eE]+)\}\s*$/gm;
const textureRe = /^\s*-\s+([^:]+):\s*\n\s+m_Texture:\s*\{fileID:\s*(-?\d+),\s*guid:\s*([0-9a-f]+),\s*type:\s*(\d+)\}(?:\s*\n\s+m_Scale:\s*\{x:\s*([-+0-9.eE]+),\s*y:\s*([-+0-9.eE]+)\}\s*\n\s+m_Offset:\s*\{x:\s*([-+0-9.eE]+),\s*y:\s*([-+0-9.eE]+)\})?/gm;
const parse = (file) => {
  const contents = fs.readFileSync(file, "utf8");
  const text = contents.split(/^---[ \t]+/m).find((block) => /^!u!21(?:[ \t]|$)/.test(block));
  const name = text?.match(/^[ \t]*m_Name:[ \t]*([^\r\n]+)$/m)?.[1]?.trim();
  if (!name) return null;
  const shader = text.match(/^\s*m_Shader:\s*\{fileID:\s*(-?\d+),\s*guid:\s*([0-9a-f]+),\s*type:\s*(\d+)\}\s*$/m);
  const floats = {};
  for (const match of text.matchAll(scalarRe)) floats[match[1].trim()] = Number(match[2]);
  const colors = {};
  for (const match of text.matchAll(colorRe)) colors[match[1].trim()] = match.slice(2).map(Number);
  const textures = {};
  for (const match of text.matchAll(textureRe)) {
    if (Number(match[2]) === 0) continue;
    textures[match[1].trim()] = {
      fileId: Number(match[2]),
      guid: match[3],
      type: Number(match[4]),
      ...(match[5] !== undefined ? { scale: [Number(match[5]), Number(match[6])], offset: [Number(match[7]), Number(match[8])] } : {}),
    };
  }
  return {
    name,
    source: path.relative(root, file).replaceAll("\\", "/"),
    sourceSha256: crypto.createHash("sha256").update(fs.readFileSync(file)).digest("hex"),
    shaderGuid: shader?.[2] ?? null,
    floats,
    colors,
    textures,
  };
};
const loadProfiles = (directory) => {
  if (!fs.existsSync(directory)) return [];
  return walk(directory).filter((file) => file.endsWith(".mat")).sort().map(parse).filter(Boolean);
};
const profiles = loadProfiles(surfaceRoot);
const deferredProfiles = [];
for (const relative of lightRoots) {
  for (const profile of loadProfiles(path.join(root, relative))) {
    if (profile.shaderGuid === surfaceShaderGuid) {
      profiles.push(profile);
    } else {
      deferredProfiles.push({ source: profile.source, name: profile.name, reason: "light fixture uses a separate Unity shader" });
    }
  }
}
const nameToSource = new Map();
for (const profile of profiles) {
  const key = profile.name.toLowerCase();
  if (nameToSource.has(key)) {
    throw new Error("Duplicate Unity material name: " + nameToSource.get(key) + " and " + profile.source);
  }
  nameToSource.set(key, profile.source);
}
const payload = {
  schema: "frontrooms.unreal.material-profiles",
  schemaVersion: 1,
  sourceRoot: "Assets/Resources/Surfaces",
  additionalSourceRoots: lightRoots,
  profiles,
  deferredProfiles,
  notes: {
    baseColor: "Use sRGB texture/color for Base Color",
    normal: "Use linear normal texture with UE's normal-map compression",
    smoothness: "Unity Smoothness maps to UE Roughness as 1 - Smoothness",
    metallic: "Unity Metallic maps to UE Metallic",
    emission: "Unity emission color/texture maps to UE Emissive Color",
  },
};
fs.mkdirSync(path.dirname(output), { recursive: true });
fs.writeFileSync(output, JSON.stringify(payload, null, 2) + "\n");
console.log(`wrote ${output} (${profiles.length} Unity material profiles)`);
if (!profiles.length) process.exitCode = 1;
