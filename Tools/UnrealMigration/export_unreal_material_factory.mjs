#!/usr/bin/env node
/**
 * Build a deterministic UE material/texture channel contract from Unity
 * material profiles.  This is intentionally data-only: UE Editor import and
 * material authoring can consume the manifest without losing Unity's A/N/S/E/M/P
 * texture semantics or scalar/color values.
 */
import fs from "node:fs";
import path from "node:path";

const root = path.resolve(process.argv[2] ?? path.join(import.meta.dirname, "../.."));
const outputDirectory = path.resolve(process.argv[3] ?? path.join(root, "Migration/exports"));
const profilePath = path.join(outputDirectory, "unreal_material_profiles.json");
const output = path.join(outputDirectory, "unreal_material_factory.json");
const profiles = JSON.parse(fs.readFileSync(profilePath, "utf8"));
const bridge = JSON.parse(fs.readFileSync(path.join(outputDirectory, "asset_bridge.json"), "utf8"));
const importedTextures = bridge.files.filter((file) => file.kind === "texture" && file.unrealAsset);
const assetBySource = new Map(importedTextures.map((file) => [file.source, file.unrealAsset]));

// These settings are intentionally explicit because the Windows editor
// commandlet applies them to the imported UTexture2D assets.  Keep the
// semantic contract in this portable manifest so a Mac-side Unity export and
// a Windows UE rebuild produce the same texture settings.
const channelSpec = {
  A: { name: "base_color", ueProperty: "BaseColor", colorSpace: "sRGB", compression: "Default", ueCompressionSettings: "TC_Default", ueSrgb: true, ueNormalMap: false, description: "Unity albedo/base color" },
  N: { name: "normal", ueProperty: "Normal", colorSpace: "Linear", compression: "Normalmap", ueCompressionSettings: "TC_Normalmap", ueSrgb: false, ueNormalMap: true, description: "Unity tangent-space normal" },
  S: { name: "smoothness", ueProperty: "Roughness", colorSpace: "Linear", compression: "Masks", ueCompressionSettings: "TC_Masks", ueSrgb: false, ueNormalMap: false, invert: true, description: "Unity smoothness; UE roughness is 1 - S" },
  E: { name: "emissive", ueProperty: "EmissiveColor", colorSpace: "Linear", compression: "Default", ueCompressionSettings: "TC_Default", ueSrgb: false, ueNormalMap: false, description: "Unity emission" },
  M: { name: "mask", ueProperty: "MaterialMask", colorSpace: "Linear", compression: "Masks", ueCompressionSettings: "TC_Masks", ueSrgb: false, ueNormalMap: false, description: "Unity macro/grime/mask data" },
  P: { name: "print", ueProperty: "PrintColor", colorSpace: "sRGB", compression: "Default", ueCompressionSettings: "TC_Default", ueSrgb: true, ueNormalMap: false, description: "Unity print/decal color" },
};
const channelKeys = Object.keys(channelSpec);

const walk = (dir) => fs.readdirSync(dir, { withFileTypes: true }).flatMap((entry) => {
  const full = path.join(dir, entry.name);
  return entry.isDirectory() ? walk(full) : [full];
});
const guidToSource = new Map();
for (const file of walk(path.join(root, "Assets"))) {
  if (!file.endsWith(".meta")) continue;
  const guid = fs.readFileSync(file, "utf8").match(/^guid:\s*([0-9a-f]+)\s*$/m)?.[1];
  if (guid) guidToSource.set(guid, file.slice(0, -5));
}
const suffixOf = (source) => {
  const match = path.basename(source).match(/_([ANSEMP])\.[^.]+$/i);
  return match?.[1]?.toUpperCase() ?? null;
};
const sourceChannelOf = (source) => {
  const suffix = suffixOf(source);
  if (suffix) return suffix;
  // Room variants keep the placard's emissive channel before the room marker.
  if (/\/Prop_EvacPlan_E_Room(?:Phase0)?\.png$/i.test(source)) return "E";
  // The Unity brand logo is a UI/print asset rather than a linear material
  // mask.  Preserve its sRGB intent when it has no A/N/S/E/M/P suffix.
  if (/\/Brand\//i.test(source)) return "P";
  // Any future unsuffixed surface input gets the conservative color default;
  // material property names still win for profile references below.
  return "A";
};
const unitySrgb = (source) => {
  const importer = path.join(root, source + ".meta");
  // A detail map of our own holds slopes and gloss, not colour.
  if (!fs.existsSync(importer)) return /_D\.png$/.test(source) ? false : null;
  const value = fs.readFileSync(importer, "utf8").match(/^\s*sRGBTexture:\s*([01])\s*$/m)?.[1];
  return value === undefined ? null : value === "1";
};
const ueSettingsFor = (channel, source) => {
  const spec = channel ? channelSpec[channel] : null;
  if (!spec) return null;
  const useImporterColorSpace = ["A", "P", "E"].includes(channel);
  return {
    compressionSettings: spec.ueCompressionSettings,
    sRGB: (useImporterColorSpace ? unitySrgb(source) : null) ?? spec.ueSrgb,
    normalMap: spec.ueNormalMap,
    ...(channel === "N" ? { flipGreenChannel: true } : {}),
    ...(channel === "M" ? { compressionNoAlpha: false } : {}),
    textureGroup: "TEXTUREGROUP_World",
  };
};
// How a map is stored, which changes no material. BC1 shows blocks and colour steps on smooth paint, paper and enamel, so the
// colour maps that Unity keeps in its high quality format become BC7. Masks stay TC_Masks: that sampler type is compiled into
// every material that reads them, and BC1 costs them two steps in 255.
const surfaceArt = /^Assets\/Resources\/(Surfaces|Props|Rendering\/LiteInterior)\//;
// Art with one copy per language is compared with its pinned format by the print bakes.
const translated = new Set(importedTextures
  .map(({ source }) => source.match(/^Assets\/Resources\/WorldText\/[^/]+\/(.+)$/)?.[1])
  .filter(Boolean).map((tail) => "Assets/Resources/" + tail));
// Two unrelated slopes per texel: any block format turns up to a third of this relief into noise, and the maps are small.
const packedRelief = /\/(Rooms_BlockPores_D|Office_PaintStipple_D|Office_Suede_D|PoolTile_Face_F|Metal_Handled_D)\.png$/;
const unityHighQuality = (source) => {
  const importer = path.join(root, source + ".meta");
  if (!fs.existsSync(importer)) return false;
  const platforms = new Map(fs.readFileSync(importer, "utf8").split(/^  - serializedVersion: \d+$/m).slice(1).map((block) => {
    const value = (key) => block.match(new RegExp(`^    ${key}: (.*)$`, "m"))?.[1];
    return [value("buildTarget"), { overridden: value("overridden") === "1", format: Number(value("textureFormat")), compression: value("textureCompression") }];
  }));
  const desktop = platforms.get("Standalone")?.overridden ? platforms.get("Standalone") : platforms.get("DefaultTexturePlatform");
  // 24 to 27 are BC6H, BC7, BC4 and BC5. Without a fixed format, 2 is high quality and 0 is uncompressed.
  return desktop ? (desktop.format > 0 ? desktop.format >= 24 && desktop.format <= 27 : ["0", "2"].includes(desktop.compression)) : false;
};
const importSettingsFor = (channel, source) => {
  const settings = ueSettingsFor(channel, source);
  if (settings?.compressionSettings !== "TC_Default" || translated.has(source)) return settings;
  if (packedRelief.test(source)) return { ...settings, compressionSettings: "TC_VectorDisplacementmap" };
  return surfaceArt.test(source) && unityHighQuality(source) ? { ...settings, compressionSettings: "TC_BC7" } : settings;
};
const propertyFallback = (property) => {
  if (property === "_FR_DamageMap" || property === "_LampFieldMap") return "M";
  if (/normal|bump/i.test(property)) return "N";
  if (/emission/i.test(property)) return "E";
  if (/print/i.test(property)) return "P";
  if (/mask|macro|grime|occlusion|metallic|spec/i.test(property)) return "M";
  if (/base|main|albedo/i.test(property)) return "A";
  return null;
};

const textureEntries = new Map();
const resolveTexture = (property, ref) => {
  const source = guidToSource.get(ref.guid);
  if (!source) return { property, guid: ref.guid, channel: propertyFallback(property), source: null, ueAsset: null };
  const relative = path.relative(root, source).replaceAll("\\", "/");
  const channel = suffixOf(source) ?? propertyFallback(property);
  const entry = {
    property,
    guid: ref.guid,
    source: relative,
    channel,
    ueAsset: assetBySource.get(relative) ?? null,
    ueTextureSettings: ueSettingsFor(channel, relative),
    ...(ref.scale ? { scale: ref.scale, offset: ref.offset } : {}),
  };
  if (entry.ueAsset && (channel || !textureEntries.has(relative))) {
    // A custom shader property can be unmapped while the texture still
    // needs its source color space and standard Unreal texture settings.
    const assetChannel = channel ?? sourceChannelOf(relative);
    textureEntries.set(relative, {
      source: relative,
      channel: assetChannel,
      ueAsset: entry.ueAsset,
      ueTextureSettings: importSettingsFor(assetChannel, relative),
    });
  }
  return entry;
};

const materials = profiles.profiles.map((profile) => {
  const channels = Object.fromEntries(channelKeys.map((key) => [key, []]));
  const textures = Object.entries(profile.textures ?? {}).map(([property, ref]) => {
    const resolved = resolveTexture(property, ref);
    if (resolved.channel && channels[resolved.channel]) channels[resolved.channel].push(resolved);
    return resolved;
  });
  const scalarParameters = { ...(profile.floats ?? {}) };
  const ueParameters = {};
  if (Number.isFinite(scalarParameters._Smoothness)) ueParameters.Roughness = 1 - scalarParameters._Smoothness;
  if (Number.isFinite(scalarParameters._Metallic)) ueParameters.Metallic = scalarParameters._Metallic;
  if (Number.isFinite(scalarParameters._OcclusionStrength)) ueParameters.OcclusionStrength = scalarParameters._OcclusionStrength;
  if (Number.isFinite(scalarParameters._Cutoff)) ueParameters.OpacityMaskClipValue = scalarParameters._Cutoff;
  if (profile.colors?._BaseColor) ueParameters.BaseColor = profile.colors._BaseColor;
  if (profile.colors?._EmissionColor) ueParameters.EmissiveColor = profile.colors._EmissionColor;
  return {
    name: profile.name,
    source: profile.source,
    sourceSha256: profile.sourceSha256,
    shaderGuid: profile.shaderGuid,
    textures,
    channels,
    scalarParameters,
    colorParameters: profile.colors ?? {},
    ueParameters,
  };
});

const channelCounts = Object.fromEntries(channelKeys.map((key) => [key, 0]));
for (const entry of textureEntries.values()) if (entry.channel && channelCounts[entry.channel] !== undefined) channelCounts[entry.channel]++;
const sourceTextures = importedTextures.map((file) => ({
  source: file.source,
  channel: sourceChannelOf(file.source),
  ueAsset: file.unrealAsset,
}));
// Profiles only reference the textures used by a material.  The import
// contract must still configure every Unity texture that was staged into UE,
// including source textures that are currently unreferenced (for example a
// future room variant).  Add those entries to the same deterministic factory
// list so the commandlet cannot silently leave an imported texture at the UE
// default settings.
for (const entry of sourceTextures) {
  if (!textureEntries.has(entry.source)) {
    textureEntries.set(entry.source, {
      source: entry.source,
      channel: entry.channel,
      ueAsset: entry.ueAsset,
      ueTextureSettings: importSettingsFor(entry.channel, entry.source),
    });
  }
}
const sourceChannelCounts = Object.fromEntries(channelKeys.map((key) => [key, 0]));
for (const entry of sourceTextures) if (entry.channel && sourceChannelCounts[entry.channel] !== undefined) sourceChannelCounts[entry.channel]++;
const unresolved = materials.flatMap((material) => material.textures.filter((texture) => !texture.ueAsset).map((texture) => `${material.name}:${texture.property}:${texture.guid}`));
const payload = {
  schema: "frontrooms.unreal.material-factory",
  schemaVersion: 1,
  targetEngine: "5.8",
  targetPlatforms: ["Win64"],
  sourceProfile: path.basename(profilePath),
  destination: "/Game/FrontRooms/UnityImported/Textures",
  channelSemantics: channelSpec,
  textures: [...textureEntries.values()].sort((a, b) => a.source.localeCompare(b.source)),
  textureCount: textureEntries.size,
  channelCounts,
  sourceTextureCount: sourceTextures.length,
  sourceTextures,
  sourceChannelCounts,
  unresolvedTextures: unresolved,
  materials,
  notes: [
    "Import textures with the generated texture settings before applying this manifest.",
    "A/N/S/E/M/P suffix is authoritative; property names are only a fallback for unsuffixed Unity references.",
    "S is Unity smoothness and must be inverted when driving UE Roughness.",
  ],
};
fs.mkdirSync(path.dirname(output), { recursive: true });
fs.writeFileSync(output, JSON.stringify(payload, null, 2) + "\n");
console.log(`wrote ${output} (${materials.length} material profiles, ${textureEntries.size} textures, ${unresolved.length} unresolved)`);
if (!materials.length || !textureEntries.size) process.exitCode = 1;
