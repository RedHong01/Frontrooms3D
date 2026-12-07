#!/usr/bin/env node
import fs from "node:fs";
import path from "node:path";
import { execFileSync } from "node:child_process";
import { createHash, randomUUID } from "node:crypto";

const [unityRoot, unrealRoot, revision] = process.argv.slice(2);
if (!unityRoot || !unrealRoot || !/^[0-9a-f]{40}$/.test(revision ?? "")) {
  throw new Error("Pass the Unity root, Unreal project directory and full Unity source revision.");
}

const sheetsPath = "Assets/Scripts/Rendering/FrontRoomsLandingPlacardSheets.cs";
const localizationRoot = "Assets/Resources/WorldText";
const languages = ["de", "es", "fr", "ja", "ko", "pt-BR", "ru", "zh-Hans", "zh-Hant"];
const printSize = [4096, 2048];
const pinFiles = new Map();

function readPinnedBytes(repoPath) {
  const gitBlob = execFileSync("git", ["-C", unityRoot, "show", revision + ":" + repoPath],
    { maxBuffer: 64 * 1024 * 1024 });
  const lfs = gitBlob.subarray(0, 160).toString("ascii").match(/^version https:\/\/git-lfs.github.com\/spec\/v1\r?\noid sha256:([0-9a-f]{64})/);
  const file = lfs ? fs.readFileSync(path.join(unityRoot, repoPath)) : gitBlob;
  const digest = createHash("sha256").update(file).digest("hex");
  if (lfs && digest !== lfs[1]) throw new Error("The local LFS payload does not match " + repoPath + ".");
  pinFiles.set(repoPath, digest);
  return file;
}

function readPinned(repoPath) {
  return readPinnedBytes(repoPath).toString("utf8");
}

function readString(body, name) {
  const value = body.match(new RegExp("\\b" + name + " = (\"(?:[^\"\\\\]|\\\\.)*\")"))?.[1];
  if (!value) throw new Error("Missing landing sheet " + name + ".");
  return JSON.parse(value);
}

function readArray(body, name) {
  if (new RegExp("\\b" + name + " = new \\w+\\[0\\]").test(body)) return "";
  const value = body.match(new RegExp("\\b" + name + " = new\\[\\]\\s*\\{([^}]+)\\}"))?.[1];
  if (!value) throw new Error("Missing landing sheet array " + name + ".");
  return value;
}

function strings(body) {
  return [...body.matchAll(/"(?:[^"\\]|\\.)*"/g)].map(([value]) => JSON.parse(value));
}

function rect(values, label) {
  if (values.length !== 4 ||
      !values.every((value) => Number.isInteger(value) && value % 128 === 0) ||
      values[0] < 0 || values[1] < 0 || values[2] <= 0 || values[3] <= 0 ||
      values[0] + values[2] > printSize[0] || values[1] + values[3] > printSize[1]) {
    throw new Error("Invalid original landing print rectangle " + label + ".");
  }
  return values;
}

const sheetSource = readPinned(sheetsPath);
const sheets = [...sheetSource.matchAll(/new Sheet\s*\{([\s\S]*?)\n        \},/g)].map(([, body]) => {
  const level = readString(body, "level");
  const locked = /\bfull = true\b/.test(body);
  const print = readString(body, "print");
  const glow = readString(body, "glow");
  const transcript = readString(body, "transcript");
  const lines = strings(readArray(body, "lines"));
  const names = strings(readArray(body, "patches"));
  const numbers = (readArray(body, "rects").replace(/\/\/[^\n]*/g, "").match(/\d+/g) ?? []).map(Number);
  const regions = (readArray(body, "regions").replace(/\/\/[^\n]*/g, "").match(/\d+(?:\.\d+)?f/g) ?? [])
    .map((value) => Number.parseFloat(value));
  if (numbers.length !== names.length * 4 || regions.length !== 20 || !lines[0] ||
      lines.filter((line) => /^4 /.test(line)).length !== 1) {
    throw new Error("Incomplete original landing sheet " + transcript + ".");
  }
  const pieces = names.map((texture, index) => ({
    texture,
    rect: rect(numbers.slice(index * 4, index * 4 + 4), texture),
  }));
  return { level, locked, print, glow, transcript, lines, regions, pieces };
});

for (const locked of [true, false]) {
  const branch = sheets.filter((sheet) => sheet.locked === locked);
  const expected = ["B1", "B2", "B3", "B4", "B5", "B6", "B7", "B8", "B9", "B10+"];
  if (branch.map((sheet) => sheet.level).join() !== expected.join() || branch[0].pieces.length ||
      branch.slice(1).some((sheet) => !sheet.pieces.length)) {
    throw new Error("Missing one or more landing sheet variants.");
  }
}

const textureSubdir = "Surfaces/Textures";
const sourceAssets = new Set(sheets.flatMap((sheet) => sheet.pieces.map((piece) => path.posix.basename(piece.texture))));
const overrides = {};
for (const language of languages) {
  const layoutPath = localizationRoot + "/" + language + "/" + textureSubdir + "/Prop_EvacPlan_A_Landing_rects.json";
  const available = execFileSync("git", ["-C", unityRoot, "ls-tree", "--name-only", revision, "--", layoutPath],
    { encoding: "utf8" }).trim();
  if (!available) continue;
  const layout = JSON.parse(readPinned(layoutPath));
  const patches = (layout.patches ?? []).map((patch) => {
    if (!sourceAssets.has(patch.name)) throw new Error("Unknown landing print patch " + patch.name + ".");
    return { name: patch.name, rect: rect(patch.rect, patch.name) };
  });
  const extra = (layout.extra ?? []).map((piece) => {
    if (!sheets.some((sheet) => sheet.level === piece.level)) throw new Error("Unknown landing print level.");
    return { level: piece.level, name: piece.name, rect: rect(piece.rect, piece.name) };
  });
  overrides[language] = { patches, extra };
}

const resources = "Assets/Resources/";
const nativePrefix = "/Game/FrontRooms/UnityImported/Textures/";
const assets = [...new Set(sheets.flatMap((sheet) => [sheet.print, sheet.glow]))];
const dimensions = new Map();

function pngSize(repoPath) {
  if (dimensions.has(repoPath)) return dimensions.get(repoPath);
  const bytes = readPinnedBytes(repoPath);
  if (bytes.subarray(0, 8).toString("hex") !== "89504e470d0a1a0a") {
    throw new Error("Not an original PNG: " + repoPath);
  }
  const size = [bytes.readUInt32BE(16), bytes.readUInt32BE(20)];
  dimensions.set(repoPath, size);
  return size;
}

function objectName(code, entry) {
  const segments = ["WorldText", code, ...entry.split("/")].map((part) => part.replace(/[^A-Za-z0-9_]+/g, "_"));
  return nativePrefix + segments.join("/") + "." + segments.at(-1);
}

function readAtlas(code, entry) {
  const directory = localizationRoot + "/" + code + "/";
  const base = resources + entry;
  const localized = directory + entry + "~patch";
  const bytes = readPinnedBytes(localized + ".json");
  const atlas = JSON.parse(bytes.toString("utf8"));
  const size = pngSize(base + ".png");
  if (atlas.width !== size[0] || atlas.height !== size[1] || !Number.isInteger(atlas.atlases) || atlas.atlases <= 0 ||
      !Number.isInteger(atlas.tail) || atlas.tail <= 0 || atlas.rects.length % 7 !== 0 || atlas.rects.length === 0 ||
      !atlas.rects.every(Number.isInteger)) {
    throw new Error("Incomplete landing atlas " + code + " " + entry + ".");
  }
  const atlasObjects = [];
  const atlasSizes = [];
  for (let index = 0; index < atlas.atlases; ++index) {
    atlasObjects.push(objectName(code, entry + "~patch" + index));
    atlasSizes.push(pngSize(localized + index + ".png"));
  }
  const copiesTopLeft = [];
  for (let index = 0; index < atlas.rects.length; index += 7) {
    const [sheet, x, y, w, h, dx, dy] = atlas.rects.slice(index, index + 7);
    const source = atlasSizes[sheet];
    if (!source || x < 0 || y < 0 || dx < 0 || dy < 0 || w <= 0 || h <= 0 ||
        x + w > source[0] || y + h > source[1] || dx + w > size[0] || dy + h > size[1]) {
      throw new Error("Invalid original landing atlas crop " + code + " " + entry + ".");
    }
    copiesTopLeft.push([sheet, x, source[1] - y - h, w, h, dx, size[1] - dy - h]);
  }
  const tailSize = pngSize(localized + "tail.png");
  if (tailSize[0] !== (size[0] >> atlas.tail) || tailSize[1] !== (size[1] >> atlas.tail)) {
    throw new Error("Incompatible original landing atlas mip tail " + code + " " + entry + ".");
  }
  const srgb = readPinned(base + ".png.meta").match(/^\s*sRGBTexture:\s*([01])/m)?.[1];
  if (srgb === undefined) throw new Error("Missing original color-space setting for " + entry + ".");
  return { size, sRGB: srgb === "1", atlasObjects, copiesTopLeft, tailMip: atlas.tail,
    tailObject: objectName(code, entry + "~patchtail"), sourcePatchPlanSha256: pinFiles.get(localized + ".json") };
}

const locales = {};
const worldText = JSON.parse(readPinned(localizationRoot + "/manifest.json"));
for (const code of languages) {
  const original = worldText.languages.find((language) => language.code === code);
  if (!original || !assets.every((entry) => original.patch.includes(entry))) {
    throw new Error("The original localization registry is missing landing atlases for " + code + ".");
  }
  locales[code] = Object.fromEntries(assets.map((entry) => [entry, readAtlas(code, entry)]));
}

const atlasPlans = {
  schema: "frontrooms.unity.landing-atlas-plans/1",
  sourceCommit: revision,
  locales,
};
const manifest = {
  schema: "frontrooms.unity.landing-placards/1",
  sourceCommit: revision,
  printSize,
  sourceHashes: Object.fromEntries(pinFiles),
  sheets,
  overrides,
};

const output = path.resolve(unrealRoot, "Content/FrontRooms/RuntimeData/LandingPlacards");
for (const [name, data] of [["atlas-plans.json", atlasPlans], ["manifest.json", manifest]]) {
  const content = JSON.stringify(data) + "\n";
  const filename = path.join(output, name);
  if (fs.existsSync(filename) && fs.readFileSync(filename, "utf8") === content) continue;
  fs.mkdirSync(output, { recursive: true });
  const temporary = filename + "." + randomUUID() + ".tmp";
  try {
    fs.writeFileSync(temporary, content, { flag: "wx" });
    fs.renameSync(temporary, filename);
  } finally {
    fs.rmSync(temporary, { force: true });
  }
}

console.log("Staged " + sheets.length + " landing sheets and " + (languages.length * assets.length) +
  " localized atlases from " + revision + ".");
