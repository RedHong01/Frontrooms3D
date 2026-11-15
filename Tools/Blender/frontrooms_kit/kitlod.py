"""Structured lower levels for the prop kit (KIT-LOD1, 2026-11-13; Red 11-13 00:31: no level may be swapped in where the
player can see it change).

A kit's LOD1 / LOD2 made by kitlib's collapse-decimate (``LOD1 = 0.42``), by a hand-built level set or by an authored
stand-in can lose what a player reads at the switch distance: the CRT's tube and back, the keyboard's keys, the
copier's body, a drawer's folders, the cable tray's rungs. Here a lower level is the SAME module built again with the
same parts, only at a coarser quality: every round section and every bevel arc gets the fewest segments that stay within
half a pixel of LOD0 where the level is first seen (the LODGroup's switch height times REF_LINES screen lines), parts
under DROP_PX of a pixel are left out, UVs come from the same generators (metres or decal), so textures, slots,
silhouette and features stay where LOD0 had them. LOD0 is built exactly as before and never touched.

A kit module opts in with module attributes (read by build_asset.py after its usual LOD step):

* ``LOD_LEVELS = {1: "q", 2: "q"}``  per level: "q" = the structured rebuild at that level's quality, "old1" = the
  level the module made before as LOD1 (an authored stand-in that reads right further out), "keep" = the module's own
  level as it was. Levels missing from the dict are dropped; the FBX holds LOD0 plus every listed level.
* ``LOD_MOVE = (d01, d12, dcull)``  optional: the sidecar's lodDistances (metres at vFOV 76, times lodBias in
  Unity; FrontRoomsKitImporter), only for a kit whose switches move (a level shown too early, a cull too early).
* ``LOD_SLOTS = {2: {"Prop_PlasticBlack": "Prop_PlasticGrey"}}``  optional: per level, slots folded into another so a
  far level draws fewer submeshes (only where the folded slot is under a pixel there).
* ``LOD_KEEP = ("screen glass",)``  optional: part names never dropped as sub-pixel.

Hand-built level kits (_run_b_common.levels, fr_lods marks) are rebuilt from their LOD0 pass (fn(kit, 0)) with
_run_b_common.segs / bev answering at the coarser quality; authored LOD1 stand-ins (_deskgear.lod1_only faces) are left
out of the rebuild. ASCII only.
"""

import contextlib
import inspect
import math
import sys

import bpy
import bmesh

import kitlib

REF_LINES = 1440.0          # screen lines the half-pixel rule is held at (1080p desktop and iPhone 1206 sit under it)
ERR_PX = 0.5                # chord / bevel error allowed, in pixels at the switch
DROP_PX = 0.6               # parts whose largest side is under this many pixels at the switch are left out
CLASS_PX = 1.5              # a round section this many pixels wide keeps LOD0's shading class (smooth stays smooth); bevels always
TAN38 = math.tan(math.radians(38.0))
EMISSIVE_HINTS = ("LED", "Lit", "Lamp", "Glow", "Neon", "Lens", "Pilot", "Jewel")

_q = {"px": 0.0, "on": False, "smooth": 35.0}


def _err():
    return ERR_PX * _q["px"]


def _bevel(width, segments):
    """(width, segments) for a kitlib bevel at the current quality."""
    if not _q["on"] or width <= 0:
        return width, segments
    # A bevel always stays (one segment at least): modules reach for their part's "bevel" modifier
    # (office_desk._bevel_outer_only), and a one-segment chamfer under a pixel costs little.
    e = _err()
    if e >= width:
        n = 1
    else:
        n = int(math.ceil((math.pi / 4.0) / math.acos(max(-1.0, 1.0 - e / width))))
    # Shading class: a bevel whose segments meet under the kit's smooth angle shades round and carries the large faces'
    # normals with it; fewer segments would turn it into sharp facets and relight the whole face (TV bracket, 11-13).
    smooth = _q["smooth"]
    if segments > 0 and 90.0 / segments < smooth:
        # always, however narrow: the bevel's normals carry into its large faces (the map walk, 11-13: a CRT's LOD2 with
        # one-segment bevels relit its housing by 26-103 px at 9.6 m)
        n = max(n, int(math.floor(90.0 / smooth)) + 1)
    return width, max(1, min(int(segments), n))


def _round(r, n, lo=6, even=True):
    """Segments for a full round section of radius r (no more than LOD0's n)."""
    if not _q["on"] or r <= 0:
        return n
    e = _err()
    need = 4 if e >= r else int(math.ceil(math.pi / math.acos(max(-1.0, 1.0 - e / r))))
    # Shading class: a round section smooth-shaded at LOD0 (sides meeting under the smooth angle) stays smooth; a
    # hexagon of a 24-sided pipe would shade as six flat facets and move its highlight along the whole length.
    smooth = _q["smooth"]
    if n > 0 and 360.0 / n < smooth and r >= CLASS_PX * _q["px"]:
        need = max(need, int(math.floor(360.0 / smooth)) + 1)
    if even and need % 2:
        need += 1
    return max(min(lo, n), min(int(n), max(lo, need)))


def _wrap(orig, adjust):
    sig = inspect.signature(orig)

    def wrapper(*args, **kwargs):
        ba = sig.bind(*args, **kwargs)
        ba.apply_defaults()
        if _q["on"]:
            adjust(ba.arguments)
        return orig(**ba.arguments)
    wrapper.__wrapped__ = orig
    return wrapper


def _adj_box(a):
    size = a["size"]
    a["bevel"], a["segments"] = _bevel(min(a["bevel"], min(size) * 0.45), a["segments"])


def _adj_cyl(a):
    a["verts"] = _round(max(a["radius"], a.get("radius_top") or 0.0), a["verts"])
    a["bevel"], a["segments"] = _bevel(min(a["bevel"], a["radius"] * 0.4, a["depth"] * 0.4), a["segments"])


def _adj_loft(a):
    a["bevel"], a["segments"] = _bevel(min(a["bevel"], min(list(a["front_size"]) + list(a["back_size"])) * 0.3), a["segments"])


def _adj_frame(a):
    a["bevel"], a["segments"] = _bevel(min(a["bevel"], a["depth"] * 0.4), a["segments"])


def _adj_extrude(a):
    a["bevel"], a["segments"] = _bevel(min(a["bevel"], a["depth"] * 0.4), a["segments"])


def _adj_soft(a):
    r = max(a["size"]) * 0.5
    seg = _round(r, a["segments"], lo=8)
    seg = max(8, int(math.ceil(seg / 4.0)) * 4)
    a["segments"] = min(a["segments"], seg)
    a["rings"] = min(a["rings"], max(4, int(math.ceil(seg / 2.0 / 2.0)) * 2))


def _adj_bulge(a):
    e = _err()
    b = abs(a["bulge"])
    need = 1 if e <= 0 else int(math.ceil(math.sqrt(max(b, 1e-6) / e)))
    # glass and screens: the sheen follows the normals, so the curve keeps at least 8 segments (or LOD0's)
    a["segments"] = max(min(a["segments"], 8), min(a["segments"], need))


def _adj_lathe(a):
    r = max(p[0] for p in a["profile"])
    a["verts"] = _round(r, a["verts"])


def _adj_tube(a):
    a["verts"] = _round(a["radius"], a["verts"], lo=4)


_KIT_PRIMS = {"box": _adj_box, "cylinder": _adj_cyl, "loft_box": _adj_loft, "frame": _adj_frame, "extrude": _adj_extrude,
              "soft_box": _adj_soft, "bulged_panel": _adj_bulge, "lathe": _adj_lathe, "tube": _adj_tube}


@contextlib.contextmanager
def quality(px, smooth=35.0):
    """kitlib primitives (and the Run! B / structures helpers, when loaded) at the quality of a switch whose pixel is
    ``px`` metres: LOD0's parts, coarser."""
    saved = []
    for name, adjust in _KIT_PRIMS.items():
        orig = getattr(kitlib.Kit, name)
        saved.append((kitlib.Kit, name, orig))
        setattr(kitlib.Kit, name, _wrap(orig, adjust))
    B = sys.modules.get("_run_b_common")
    if B is not None:
        o_segs, o_bev, o_levels = B.segs, B.bev, B.levels
        saved += [(B, "segs", o_segs), (B, "bev", o_bev), (B, "levels", o_levels)]

        def segs(r, lv=0, lo=8, step=4):
            n0 = o_segs(r, 0, lo, step)
            return _round(r, n0, lo=min(6, lo))

        def bev(w, lv=0):
            w0, s0 = o_bev(w, 0)
            return _bevel(w0, s0)

        def levels(kit, fn, which=(0, 1, 2)):
            n0 = len(kit.parts)
            fn(kit, 0)
            for p in kit.parts[n0:]:
                p["fr_lods"] = "0"
        B.segs, B.bev, B.levels = segs, bev, levels
    dg = sys.modules.get("_deskgear")
    if dg is not None and hasattr(dg, "tube"):
        o_tube = dg.tube
        saved.append((dg, "tube", o_tube))
        sig = inspect.signature(o_tube)

        def dtube(*args, **kwargs):
            ba = sig.bind(*args, **kwargs)
            ba.apply_defaults()
            ba.arguments["verts"] = _round(ba.arguments["radius"], ba.arguments["verts"], lo=4)
            return o_tube(**ba.arguments)
        dg.tube = dtube
    _q["on"] = True
    _q["smooth"] = float(smooth)
    try:
        yield
    finally:
        _q["on"] = False
        for owner, name, orig in reversed(saved):
            setattr(owner, name, orig)


def switch_heights(n_levels, size, distances):
    """Screen-relative heights FrontRoomsKitImporter gives the levels (index i = where level i hands over)."""
    if distances and len(distances) >= n_levels:
        hs = []
        for i in range(n_levels):
            d = distances[-1] if i == n_levels - 1 else distances[i]
            d = float(d or 0.0)                 # a null in the sidecar is 0 in Unity's JsonUtility: never cull
            hs.append(size / (2.0 * d * TAN38) if d > 0 else 0.0)
        return hs
    hs = [0.10, 0.03 if size < 0.6 else 0.02]
    while len(hs) < n_levels:
        hs.append(0.01)
    return hs


def _tris(obj):
    return sum(len(p.vertices) - 2 for p in obj.data.polygons)


def _size_of(meta):
    lo, hi = meta["boundsMin"], meta["boundsMax"]
    return max(hi[i] - lo[i] for i in range(3))


def _is_emissive(obj):
    for m in obj.data.materials:
        if m is not None and any(h in m.name for h in EMISSIVE_HINTS):
            return True
    return False


def _drop_faces_with(obj, attr, value=None):
    me = obj.data
    if me.attributes.get(attr) is None:
        return
    bm = bmesh.new()
    bm.from_mesh(me)
    layer = bm.faces.layers.int.get(attr)
    if layer is not None and value is not None:
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f[layer] == value], context="FACES")
    bm.to_mesh(me)
    bm.free()
    if me.attributes.get(attr) is not None:
        me.attributes.remove(me.attributes[attr])


def _prune_slots(obj):
    me = obj.data
    used = sorted({p.material_index for p in me.polygons})
    if len(used) == len(me.materials):
        return
    remap = {old: new for new, old in enumerate(used)}
    idx = [remap[p.material_index] for p in me.polygons]
    keep = [me.materials[i] for i in used]
    me.materials.clear()
    for m in keep:
        me.materials.append(m)
    me.polygons.foreach_set("material_index", idx)
    me.update()


def _fold_slots(kit, obj, fold):
    """Fold slots into others (LOD_SLOTS): faces take the target slot, empty slots go."""
    if not fold:
        return
    me = obj.data
    names = [m.name if m is not None else "" for m in me.materials]
    for src, dst in fold.items():
        if src not in names:
            continue
        if dst not in names:
            me.materials.append(kit._material(dst))
            names.append(dst)
        si, di = names.index(src), names.index(dst)
        idx = [di if p.material_index == si else p.material_index for p in me.polygons]
        me.polygons.foreach_set("material_index", idx)
    me.update()
    _prune_slots(obj)


def build_level(kit, module, level, px, smooth):
    """LOD0's module built again at the quality of a switch whose pixel is ``px`` metres; returns the joined object."""
    k2 = kitlib.Kit.__new__(kitlib.Kit)
    k2.name = kit.name
    k2.parts = []
    k2.meta = {"name": kit.name, "supports": [], "colliders": [], "anchors": {}, "tags": []}
    k2.lods = {}
    _q["px"] = px
    with quality(px, smooth):
        module.build(k2)
    keep_names = tuple(getattr(module, "LOD_KEEP", ()))
    dropped = []
    for p in list(k2.parts):
        lods = str(p.get("fr_lods", "0"))
        tiny = max(p.dimensions) < DROP_PX * px and not _is_emissive(p) and not any(p.name.startswith(n) for n in keep_names)
        if "0" not in lods or tiny:
            k2.parts.remove(p)
            if tiny:
                dropped.append(p.name.split(".")[0])
            bpy.data.objects.remove(p, do_unlink=True)
            continue
        p["fr_lods"] = "0"
    k2.finish(smooth)
    obj = k2.object
    _drop_faces_with(obj, "fr_lod", 2)          # _deskgear: the authored LOD1 stand-ins
    _drop_faces_with(obj, "fr_lod")             # what is left of the mark
    _drop_faces_with(obj, "fr_lod1_drop")       # _workstation_lod marks: kept (sub-pixel parts went above)
    for gname in ("fr_lod1_drop", "fr_lod2_drop", "fr_lod_keep"):
        vg = obj.vertex_groups.get(gname)
        if vg is not None:
            obj.vertex_groups.remove(vg)
    _prune_slots(obj)
    return obj, dropped


def rebuild(kit, module, smooth):
    """Apply the module's LOD_LEVELS after build_asset's own LOD step. LOD0 (kit.object) is never touched."""
    plan = getattr(module, "LOD_LEVELS", None)
    if not plan:
        return None
    old = {}
    if getattr(kit, "lod1", None) is not None:
        old[1] = kit.lod1
    for lv, o in kit.lods.items():
        if o is not None and lv not in old:
            old[lv] = o
    old_geom = {lv: o.data.name for lv, o in old.items()}
    n_levels = 1 + max(plan)
    distances = getattr(module, "LOD_MOVE", None) or kit.meta.get("lodDistances")
    size = _size_of(kit.meta)
    hs = switch_heights(n_levels, size, distances)
    report = {"size": size, "heights": hs}
    new = {}
    for lv in sorted(plan):
        how = plan[lv]
        if how == "q":
            h = hs[lv - 1]
            px = size / (max(h, 1e-4) * REF_LINES)
            obj, dropped = build_level(kit, module, lv, px, smooth)
            report["L%d" % lv] = "q px %.2f mm, %d tris, dropped %s" % (px * 1000, _tris(obj), sorted(set(dropped)))
        elif how == "old1":
            obj = old.get(1)
            assert obj is not None, "%s: no old LOD1 to reuse" % kit.name
            obj = obj.copy()
            obj.data = old[1].data.copy()
            bpy.context.scene.collection.objects.link(obj)
            report["L%d" % lv] = "old LOD1, %d tris" % _tris(obj)
        elif how == "keep":
            obj = old.get(lv)
            assert obj is not None, "%s: no level %d to keep" % (kit.name, lv)
            report["L%d" % lv] = "kept, %d tris" % _tris(obj)
        else:
            raise ValueError("LOD_LEVELS %r" % how)
        fold = (getattr(module, "LOD_SLOTS", {}) or {}).get(lv)
        if fold:
            _fold_slots(kit, obj, fold)
        new[lv] = obj
    for lv, o in old.items():
        if all(o is not n for n in new.values()):
            me = o.data
            bpy.data.objects.remove(o, do_unlink=True)
            if me is not None and me.users == 0:
                bpy.data.meshes.remove(me)
    kit.lod1 = None
    kit.lods = {}
    kit.object.name = kit.name + "_LOD0"
    for lv, obj in sorted(new.items()):
        obj.name = "%s_LOD%d" % (kit.name, lv)
        want = old_geom.get(lv, "%s_LOD%d" % (kit.name, lv))
        clash = bpy.data.meshes.get(want)
        if clash is not None and clash is not obj.data and clash.users == 0:
            bpy.data.meshes.remove(clash)
        obj.data.name = want
        kit.lods[lv] = obj
    # the sidecar keeps its key order: counts updated in place, a new level's count appended
    for lv in (1, 2):
        key = "trianglesLod%d" % lv
        if lv in new:
            kit.meta[key] = _tris(new[lv])
        else:
            kit.meta.pop(key, None)
    if getattr(module, "LOD_MOVE", None):
        kit.meta["lodDistances"] = [float(d) for d in module.LOD_MOVE]
    report["geom"] = {lv: kit.lods[lv].data.name for lv in kit.lods}
    return report
