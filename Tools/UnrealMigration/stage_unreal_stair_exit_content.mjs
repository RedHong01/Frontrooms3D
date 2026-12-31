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
// Each plate's art, and its texts with the field of the template that holds a floor.
const plates = [
  { art: "rt_exit_door", widthM: 0.2794, heightM: 0.127, sheetWidthPx: 1120, sheetHeightPx: 508, texts: { exit_door_to: "{to}" } },
  { art: "rt_id", widthM: 0.3048, heightM: 0.3556, sheetWidthPx: 1220, sheetHeightPx: 1424, texts: { id_floor: "{floor}", id_terminus: "{to}" } },
  { art: "stair_letter_A", widthM: 0.1524, heightM: 0.1524, sheetWidthPx: 612, sheetHeightPx: 612, texts: {} },
];
const files = new Map();
const localeInputs = {};
const sha256 = (contents) => createHash("sha256").update(contents).digest("hex");

for (const language of languages) {
  const source = language === "en"
    ? path.join(resources, "Print/Stair")
    : path.join(resources, "WorldText", language, "Print/Stair");
  const inputs = {};
  const templates = {};
  const take = (name) => {
    const contents = fs.readFileSync(path.join(source, name));
    inputs[name] = sha256(contents);
    files.set(path.join(output, language, name), contents);
    return contents;
  };
  for (const { art, texts } of plates) {
    for (const map of ["albedo", "height", "mask"]) take(`${art}_${map}.png`);
    for (const [text, field] of Object.entries(texts)) {
      take(`${text}_glyphs.png`);
      const { template } = JSON.parse(take(`${text}_glyphs.json`));
      if (typeof template !== "string" || !template.includes(field)) {
        throw new Error(`Missing the original floor slot in the ${language} layout of ${text}.`);
      }
      templates[text] = template;
    }
  }
  localeInputs[language] = { templates, inputs };
}

const manifest = {
  schema: "frontrooms.unity.stair-exit-plate-source/1",
  sourceCommit,
  fallbackLanguage: "en",
  plates: plates.map(({ texts, ...plate }) => ({ ...plate, texts: Object.keys(texts) })),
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
console.log(`Staged ${plates.length} stair plates in ${languages.length} languages for ${sourceCommit}.`);
