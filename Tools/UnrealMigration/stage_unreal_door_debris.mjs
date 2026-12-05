#!/usr/bin/env node
import fs from "node:fs";
import path from "node:path";

const [unityProject, unrealProject] = process.argv.slice(2);
if (!unityProject || !unrealProject)
  throw new Error("Pass the Unity checkout and Unreal project directories.");

const input = path.join(path.resolve(unityProject), "Assets/Resources/Props/Models");
const content = path.join(path.resolve(unrealProject), "Content/FrontRooms");
const output = path.join(content, "RuntimeData/DoorDebris");
const sources = new Map();

function read(name) {
  const bytes = fs.readFileSync(path.join(input, name + ".json"));
  sources.set(name, bytes);
  return JSON.parse(bytes);
}

function check(condition, description) {
  if (!condition) throw new Error(description);
}

const vector = (values, count) => Array.isArray(values)
  && values.length === count && values.every(Number.isFinite);
const numbered = (prefix, count) => Array.from({ length: count },
  (_, i) => prefix + String(i).padStart(2, "0"));
const families = [
  {
    name: "Kit_DoorLeafBreak_Veneer_DA",
    pieces: new Set(["deb_strip", ...numbered("deb_spl_", 14), ...numbered("deb_crm_", 16)]),
    throwCount: 4,
  },
  {
    name: "Kit_DoorLeafBreak_Steel_DA",
    pieces: new Set([...numbered("deb_chip_", 10), ...numbered("deb_gyp_", 6)]),
    throwCount: 4,
  },
];

function checkPieces(pieces, expected, source) {
  const names = new Set(pieces?.map(piece => piece.name));
  check(pieces?.length === expected.size && names.size === expected.size
    && [...names].every(name => expected.has(name)), source + " has unexpected debris pieces.");
}

for (const family of families) {
  const catalog = read(family.name);
  check(catalog.name === family.name && catalog.motifs?.length === 3
    && catalog.throws?.length === family.throwCount, "Unexpected debris family " + family.name);
  for (const [index, motif] of catalog.motifs.entries()) {
    const meshKit = family.name + "_Deb" + index;
    check(motif.index === index && motif.debris === meshKit, "Unexpected mesh kit " + motif.debris);
    checkPieces(motif.debrisRest, family.pieces, meshKit);
    for (const piece of motif.debrisRest) {
      check(vector(piece.pos, 3), "Invalid authored rest for " + meshKit + "/" + piece.name);
      const asset = path.join(content, "UnityImported/Props", meshKit, meshKit + "_" + piece.name + ".uasset");
      check(fs.statSync(asset, { throwIfNoEntry: false })?.isFile(), "Missing imported debris mesh " + asset);
    }
  }

  for (const [index, name] of catalog.throws.entries()) {
    check(name === family.name + "_throw" + index, "Unexpected throw name " + name);
    const motion = read(name);
    check(motion.variant === index && motion.relative === true
      && motion.hz === 30 && motion.frames === 61, "Unexpected authored motion format for " + name);
    checkPieces(motion.pieces, family.pieces, name);
    for (const piece of motion.pieces)
      check(vector(piece.rest, 3) && vector(piece.keys, motion.frames * 7),
        "Invalid authored keys for " + name + "/" + piece.name);
  }

  console.log(family.name + " validated " + catalog.motifs.length + " motifs, "
    + (catalog.motifs.length * family.pieces.size) + " imported meshes and " + catalog.throws.length + " throws");
}

fs.mkdirSync(output, { recursive: true });
for (const [name, bytes] of sources) fs.writeFileSync(path.join(output, name + ".json"), bytes);
console.log("Staged " + sources.size + " byte-identical Unity sidecars in " + output);
