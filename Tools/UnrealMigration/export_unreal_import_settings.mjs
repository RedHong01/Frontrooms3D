#!/usr/bin/env node
/** Generate UE ImportAssets groups from the Unity bridge. */
import fs from "node:fs";
import path from "node:path";

const root = path.resolve(process.argv[2] ?? path.join(import.meta.dirname, "../.."));
const outputDirectory = path.resolve(process.argv[3] ?? path.join(root, "Migration/exports"));
const bridge = JSON.parse(fs.readFileSync(path.join(outputDirectory, "asset_bridge.json"), "utf8"));

const groupsFor = (kind, ownOnly = false) => {
  const groups = new Map();
  for (const file of bridge.files) {
    if (file.kind !== kind || !file.unrealFolder || (ownOnly && !file.replacement && !file.unrealOnly)) continue;
    if (!groups.has(file.unrealFolder)) {
      const mesh = kind === "mesh";
      groups.set(file.unrealFolder, {
        GroupName: `FrontRooms_${kind}_${groups.size + 1}`,
        Filenames: [],
        DestinationPath: file.unrealFolder,
        bReplaceExisting: true,
        bSkipReadOnly: false,
        ...(mesh ? {
          FactoryName: "FbxFactory",
          ImportSettings: {
            bImportMesh: true,
            bImportAsSkeletal: false,
            bAutomatedImportShouldDetectType: false,
            bImportMaterials: false,
            bImportTextures: false,
            bConvertScene: true,
            bForceFrontXAxis: true,
            bConvertSceneUnit: true,
            StaticMeshImportData: {
              bConvertScene: true,
              bForceFrontXAxis: true,
              bConvertSceneUnit: true,
              bAutoGenerateCollision: false,
              bImportMeshLODs: true,
              bCombineMeshes: false,
            },
          },
        } : {}),
      });
    }
    groups.get(file.unrealFolder).Filenames.push(path.resolve(root, file.replacement ?? file.source));
  }
  return [...groups.values()];
};

// The third list holds the Unreal-only maps alone: enough after one of them changed.
for (const [kind, file, ownOnly] of [
  ["mesh", "unreal_import_settings.json"],
  ["texture", "unreal_texture_import_settings.json"],
  ["texture", "unreal_source_art_import_settings.json", true],
]) {
  const ImportGroups = groupsFor(kind, ownOnly);
  if (!ImportGroups.length && !ownOnly) throw new Error(`No ${kind} import groups were generated`);
  const output = path.join(outputDirectory, file);
  fs.writeFileSync(output, JSON.stringify({ ImportGroups }, null, 2) + "\n");
  console.log(`wrote ${output} (${ImportGroups.length} ${kind} groups)`);
}
