#!/usr/bin/env node
import fs from "node:fs";
import path from "node:path";
import { createHash, randomUUID } from "node:crypto";

const [unityRoot, unrealRoot, sourceCommit] = process.argv.slice(2);
if (!unityRoot || !unrealRoot || !/^[0-9a-f]{40}$/.test(sourceCommit ?? "")) {
  throw new Error("Pass the Unity root, Unreal project directory and full Unity source revision.");
}

const resources = path.resolve(unityRoot, "Assets/Resources");
const output = path.resolve(unrealRoot, "Content/FrontRooms/RuntimeData/StairExitPlate");
const languages = ["en", "de", "es", "fr", "ja", "ko", "pt-BR", "ru", "zh-Hans", "zh-Hant"];
const layoutName = "exit_door_to_glyphs.json";
const filenames = [
  "rt_exit_door_albedo.png",
  "rt_exit_door_height.png",
  "rt_exit_door_mask.png",
  "exit_door_to_glyphs.png",
  layoutName,
];
const files = new Map();
const localeInputs = {};
const sha256 = (contents) => createHash("sha256").update(contents).digest("hex");

for (const language of languages) {
  const source = language === "en"
    ? path.join(resources, "Print/Stair")
    : path.join(resources, "WorldText", language, "Print/Stair");
  const inputs = {};
  let template;
  for (const name of filenames) {
    const contents = fs.readFileSync(path.join(source, name));
    if (name === layoutName) {
      ({ template } = JSON.parse(contents));
    }
    inputs[name] = sha256(contents);
    files.set(path.join(output, language, name), contents);
  }
  if (typeof template !== "string" || !template.includes("{to}")) {
    throw new Error(`Missing the original floor slot in the ${language} EXIT layout.`);
  }
  localeInputs[language] = { template, inputs };
}

const manifest = {
  schema: "frontrooms.unity.stair-exit-plate-source/1",
  sourceCommit,
  fallbackLanguage: "en",
  plate: { widthM: 0.2794, heightM: 0.127, sheetWidthPx: 1120, sheetHeightPx: 508 },
  formats: {
    desktopFilter: 2,
    reducedFilter: 4,
    inputs: "Original PNG y-down (straight RGBA albedo, gray8 height/mask/coverage)",
    slotCoordinates: "Unity bottom-up 4x pixels",
  },
  localeInputs,
};
files.set(path.join(output, "manifest.json"), Buffer.from(`${JSON.stringify(manifest, null, 2)}\n`));

// Validate every source file before publishing anything. Publish the manifest last.
for (const [filename, contents] of files) {
  if (fs.existsSync(filename) && fs.readFileSync(filename).equals(contents)) continue;
  fs.mkdirSync(path.dirname(filename), { recursive: true });
  const temporary = `${filename}.${randomUUID()}.tmp`;
  try {
    fs.writeFileSync(temporary, contents, { flag: "wx" });
    fs.renameSync(temporary, filename);
  } finally {
    fs.rmSync(temporary, { force: true });
  }
}
console.log(`Staged ${languages.length} localized EXIT inputs for ${sourceCommit}.`);
