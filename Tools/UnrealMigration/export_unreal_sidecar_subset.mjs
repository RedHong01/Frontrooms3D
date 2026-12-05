#!/usr/bin/env node
/** Stage source sidecars the current Unreal sidecar commandlet can consume verbatim. */
import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";

const root = path.resolve(process.argv[2]);
const run = path.resolve(process.argv[3]);
const directory = path.join(run, "sidecars");
const bridge = JSON.parse(fs.readFileSync(path.join(run, "asset_bridge.json"), "utf8"));
const meshes = new Set(bridge.files.filter((file) => file.kind === "mesh" && file.unrealFolder).map((file) => file.source));
const axes = new Set(["+X", "-X", "+Y", "-Y", "+Z", "-Z"]);
const finite = (value) => typeof value === "number" && Number.isFinite(Math.fround(value));
const vec = (value, count) => Array.isArray(value) && value.length === count && value.every(finite);
const text = (value) => typeof value === "string" && value.length > 0;
const lodList = (value, upper) => Array.isArray(value) && value.length > 0 &&
  value.every((entry) => entry === null || (finite(entry) && entry <= upper &&
    (upper === 1 ? entry >= -1 : (entry === -1 || entry >= 0))));

function unsupported(record, stem) {
  if (!record || !text(record.name) || record.name !== stem) return "missing name or name differs from the mesh filename";
  if (!axes.has(record.frontAxis) || !text(record.placement)) return "missing or invalid authored front axis or placement";
  if (!vec(record.boundsMin, 3) || !vec(record.boundsMax, 3) ||
      !vec(record.footprintCentre, 2) || !vec(record.footprintSize, 2)) return "missing or malformed authored bounds or footprint";
  if (record.boundsMax.some((max, index) => max <= record.boundsMin[index]) ||
      record.footprintSize.some((size) => size <= 0) || record.minCeiling < 0) return "non-positive bounds, footprint or ceiling";
  if (!finite(record.triangles) || record.triangles < 0 || record.triangles > 2147483647 ||
      (finite(record.trianglesLod1) && (record.trianglesLod1 < 0 || record.trianglesLod1 > record.triangles))) return "invalid triangle counts";
  if (!Array.isArray(record.colliders) || (record.noCollider === true && record.colliders.length > 0) ||
      record.colliders.some((box) => !vec(box?.centre, 3) || !vec(box?.size, 3) || box.size.some((size) => size <= 0))) {
    return "unsupported collider data";
  }
  if (!Array.isArray(record.anchors)) return "missing anchors array";
  const anchors = new Set();
  for (const anchor of record.anchors) {
    if (!text(anchor?.name) || !vec(anchor.pos, 3)) return "invalid anchor data";
    const name = anchor.name.toLowerCase();
    if (name === "none" || anchors.has(name)) return "invalid or duplicate anchor name";
    anchors.add(name);
  }
  const hasDistances = Object.hasOwn(record, "lodDistances");
  const hasRatios = Object.hasOwn(record, "lodRatios");
  if (hasDistances && !lodList(record.lodDistances, Infinity) ||
      hasRatios && (!hasDistances || !lodList(record.lodRatios, 1) || record.lodRatios.length > record.lodDistances.length)) {
    return "unsupported LOD metadata";
  }
  return null;
}

fs.mkdirSync(directory, { recursive: true });
const accepted = [];
const deferred = [];
for (const file of bridge.files.filter((item) => item.kind === "sidecar")) {
  const current = path.join(root, file.source);
  const stem = path.basename(file.source, ".json");
  const data = fs.readFileSync(current);
  if (crypto.createHash("sha256").update(data).digest("hex") !== file.sha256) {
    throw new Error("Sidecar changed after asset inventory: " + file.source);
  }
  let record;
  try {
    record = JSON.parse(data.toString("utf8").replace(/^\uFEFF/, ""));
  } catch (error) {
    deferred.push({ source: file.source, reason: error.message });
    continue;
  }
  const reason = !meshes.has(file.source.slice(0, -5) + ".fbx")
    ? "no static FBX matched the sidecar"
    : unsupported(record, stem);
  if (reason) {
    deferred.push({ source: file.source, reason });
    continue;
  }
  fs.writeFileSync(path.join(directory, stem + ".json"), data);
  accepted.push(file.source);
}

if (!accepted.length) throw new Error("No sidecars support the current Unreal commandlet schema");
const plan = { schema: "frontrooms.unreal.sidecar-batch", schemaVersion: 1, accepted, deferred };
fs.writeFileSync(path.join(run, "sidecar-plan.json"), JSON.stringify(plan, null, 2) + "\n");
console.log(`Prepared ${accepted.length} source sidecars; deferred ${deferred.length} with explicit reasons`);
