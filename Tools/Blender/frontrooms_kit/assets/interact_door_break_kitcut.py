"""Shared code for the door-break families built FROM THE INTACT KIT (production P3 steel leaves and P4 frame strike-zone
inserts, 2026-10-30; research/door_break/50_rethink.md 3.5-3.7, 52_production.md).

NOT AN ASSET: no NAME and no build(). The P1 veneer family lofts its own body from the D1.6 section; P3 and P4 instead run
the intact D1.6 generator in this Blender (kitlib, byte-identical recipe), take its finished LOD meshes and cut them with
planes (bmesh bisect, no booleans):
  body     the intact mesh minus a window (every face whose centre is inside it): the same vertices, UVs, fr_wear colours,
           kick plates, pivot plates and screws as the intact kit, and the intact kit's own corner normals (carried through
           the cuts, see to_object), so the swap changes only the window;
  window   the faces inside, refined by a plane grid (only the slots that bend) and then deformed per stage by analytic
           fields (bow, dish, crush, peel for the steel leaf; split, dent, flare, fin bend for the frames). The window's
           boundary vertices sit where the fields are zero, so body + window close exactly; where a field is zero the window
           keeps the intact normals too, and where it moves the surface the intact normal turns with it.
Normals (3D建模, 2026-12-05, W/modeling/break_normals): build_intact stores each intact corner's final normal in a corner
attribute (INTACT_NORMAL) that bmesh interpolates along every cut edge; deform() keeps each vertex's rest position
(Piece.rest). to_object then gives every corner the intact normal turned by the rotation that takes the piece's recipe normal
at rest to the recipe normal deformed (identity on undeformed geometry, so body and ins_INTACT carry the intact normals
exactly). Rebuilding the recipe normals on a cut piece (as before) drifted from the intact kit by up to 18 deg on the steel
frames' corner bends (the head's above all), 5-6 deg on the leaves' latch arris and 14 deg at the TORN cassette's seam, which
showed as a highlight jump on the swap frame.
Levels (3D建模, 2026-12-05, W/modeling/break_generators): build_intact applies the module's LOD_LEVELS (kitlod.rebuild) right
after its LOD step, exactly as build_asset.py does, so every break level is cut from the level the intact kit ships.
Pieces are bmesh copies (Piece) with their slot names; Geo parts (interact_door_break_common: leak cards, debris, teeth)
export beside them. Frames: Unity door root (+X face S = the canonical burst face, +Y up, +Z along the opening);
Blender = dc.U(Unity).
"""

import math

import bmesh
import bpy
from mathutils import Vector

import interact_door_break_common as bc
import kitlib
import kitlod

INTACT_NORMAL = "fr_intact_normal"   # corner attribute (Blender frame): the intact kit's final corner normal


def to_unity(co):
    return (-co[0], co[2], -co[1])


def to_bl(p):
    return (-p[0], -p[2], p[1])


def s3(t):
    """Smoothstep on [0, 1] (zero slope at both ends)."""
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)


def bump(y, a, b, pk):
    """0 at a and b (zero slope), 1 at pk."""
    if y <= a or y >= b:
        return 0.0
    if y <= pk:
        return s3((y - a) / max(1e-9, pk - a))
    return s3((b - y) / max(1e-9, b - pk))


class Piece:
    """A bmesh and its slot names (material index -> slot)."""

    def __init__(self, bm, slots):
        self.bm = bm
        self.slots = list(slots)
        # every cut piece gets new normals in to_object: a plane cut interpolates the kit's ENCODED custom normals at the new
        # vertices, which darkened the body below the window by 8 levels at the swap (smoke3 2026-10-30); the intact
        # normals themselves ride along in the INTACT_NORMAL corner attribute (plain vectors, so interpolating them is right)
        self.renormal = True
        # the vertices' positions before deform() (Blender frame, bmesh order), None while undeformed: a list, not a bmesh
        # layer, because adding a layer re-creates the vertices' Python handles that the generators key dicts by
        self.rest = None

    def copy(self):
        p = Piece(self.bm.copy(), self.slots)
        p.renormal = self.renormal
        p.rest = list(self.rest) if self.rest is not None else None
        return p

    def tris(self):
        return sum(len(f.verts) - 2 for f in self.bm.faces)

    def slot(self, name):
        if name not in self.slots:
            self.slots.append(name)
        return self.slots.index(name)

    def faces_of(self, names):
        idx = {i for i, s in enumerate(self.slots) if s in names}
        return [f for f in self.bm.faces if f.material_index in idx]


def build_intact(module):
    """Run an intact kit generator (kitlib, as build_asset.py does, its LOD_LEVELS included) and return {level: Piece} of its
    finished LOD meshes."""
    kit = kitlib.Kit(module.NAME)
    module.build(kit)
    kit.finish(getattr(module, "SMOOTH_ANGLE", 35.0))
    kit.make_lods(getattr(module, "LODS", None))
    # 3D建模, 2026-12-05 (W/modeling/break_generators): the module's LOD_LEVELS, applied as build_asset.py applies them right
    # after its LOD step, so the break levels are the intact kit's shipped levels. Until now the cut took the module's
    # hand-built levels: kit_lod1_fix (11-13) rebuilt the intact Kit_DoorFrame_Wood_DA's LOD2 but its break L2 stayed cut from
    # the old 252-tri level, and the FINAL swap past 12 m changed the whole frame (711 px over 8 levels outside the strike
    # zone at 12 m, 189 at 24 m). kitlod.rebuild returns None at once for a module without LOD_LEVELS (every other source today).
    kitlod.rebuild(kit, module, getattr(module, "SMOOTH_ANGLE", 35.0))
    objs = {0: kit.object}
    for lv, o in kit.lods.items():
        if o is not None:
            objs[lv] = o
    out = {}
    for lv, o in objs.items():
        keep_intact_normals(o.data)
        bm = bmesh.new()
        bm.from_mesh(o.data)
        out[lv] = Piece(bm, [m.name if m is not None else "Prop_Default" for m in o.data.materials])
    return out, kit


def keep_intact_normals(me):
    """Store the finished intact mesh's corner normals (what its FBX holds) in the INTACT_NORMAL corner attribute."""
    buf = [0.0] * (3 * len(me.loops))
    me.corner_normals.foreach_get("vector", buf)
    att = me.attributes.get(INTACT_NORMAL) or me.attributes.new(INTACT_NORMAL, "FLOAT_VECTOR", "CORNER")
    att.data.foreach_set("vector", buf)


def _plane(axis, value):
    if axis == "X":
        return (-value, 0.0, 0.0), (1.0, 0.0, 0.0)
    if axis == "Y":
        return (0.0, 0.0, value), (0.0, 0.0, 1.0)
    return (0.0, -value, 0.0), (0.0, 1.0, 0.0)


def cut(piece, axis, value, faces=None):
    """Bisect by the Unity plane axis = value (all geometry, or only these faces)."""
    bm = piece.bm
    if faces is None:
        geom = list(bm.verts) + list(bm.edges) + list(bm.faces)
    else:
        fs = list(faces)
        if not fs:
            return
        es = {e for f in fs for e in f.edges}
        vs = {v for f in fs for v in f.verts}
        geom = list(vs) + list(es) + fs
    co, no = _plane(axis, value)
    bmesh.ops.bisect_plane(bm, geom=geom, dist=1e-7, plane_co=co, plane_no=no, clear_inner=False, clear_outer=False)


def centre(f):
    return to_unity(f.calc_center_median())


def split(piece, inside):
    """(outside, inside) copies by each face's centre (Unity) and the face: inside(c, f) -> bool."""
    bm = piece.bm
    bm.faces.ensure_lookup_table()
    flags = [bool(inside(centre(f), f)) for f in bm.faces]
    out = []
    for keep in (False, True):
        pc = piece.copy()
        pc.bm.faces.ensure_lookup_table()
        doomed = [pc.bm.faces[i] for i, fl in enumerate(flags) if fl != keep]
        if doomed:
            bmesh.ops.delete(pc.bm, geom=doomed, context="FACES")
        out.append(pc)
    return out[0], out[1]


def delete_faces(piece, pred):
    doomed = [f for f in piece.bm.faces if pred(centre(f), f)]
    if doomed:
        bmesh.ops.delete(piece.bm, geom=doomed, context="FACES")
    return len(doomed)


def grid(piece, axis, values, faces_fn):
    """Bisect by several planes, each over the faces faces_fn() returns now (the cut faces are new faces)."""
    for v in values:
        cut(piece, axis, v, faces_fn())


def deform(piece, fn):
    """fn(P_unity, vert) -> P_unity for every vertex (fields read the ORIGINAL position). The first call keeps each vertex's
    rest position in piece.rest (to_object turns the intact normals by the deformation)."""
    if piece.rest is None:
        piece.rest = [tuple(v.co) for v in piece.bm.verts]
    for v in piece.bm.verts:
        v.co = to_bl(fn(to_unity(v.co), v))
    piece.renormal = True


def weld_rip(piece, edges):
    """Disconnect a chain of edges (a crack), so the faces either side move apart; the chain's ends stay shared."""
    if edges:
        bmesh.ops.split_edges(piece.bm, edges=list(edges))


# ===================================================================== export
def to_object(piece, name, smooth_angle=35.0):
    """A Blender object from a Piece. Its normals: the intact kit's own corner normals (INTACT_NORMAL), turned on deformed
    geometry by the deformation (carry_intact_normals), so every surface the piece shares with the intact kit shades exactly
    as the intact kit, and a dent or bend shades as the intact surface bent. A piece without INTACT_NORMAL keeps the kit's
    recipe (recipe_normals)."""
    me = bpy.data.meshes.new(name)
    big = [f for f in piece.bm.faces if len(f.verts) > 4]
    if big:
        # the plane cuts leave n-gons; the FBX exporter writes no tangents for them (the kit recipe triangulates too)
        bmesh.ops.triangulate(piece.bm, faces=big, quad_method="BEAUTY", ngon_method="BEAUTY")
    piece.bm.to_mesh(me)
    for s in piece.slots:
        me.materials.append(bc.material(s))
    obj = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(obj)
    if piece.renormal:
        if me.attributes.get(INTACT_NORMAL) is not None:
            carry_intact_normals(obj, piece.rest, smooth_angle)
            me.attributes.remove(me.attributes[INTACT_NORMAL])   # not in the FBX: it holds what it held before
        else:
            recipe_normals(obj, smooth_angle)
    return obj


def recipe_normals(obj, smooth_angle=35.0):
    """The kit's own normal recipe (interact_door_common.finalize: smooth, sharp by angle, a face-area weighted normal
    keeping sharp edges) over the whole object."""
    me = obj.data
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    if me.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    me.shade_smooth()
    me.set_sharp_from_angle(angle=math.radians(smooth_angle))
    m = obj.modifiers.new("wn", "WEIGHTED_NORMAL")
    m.mode = "FACE_AREA"
    m.weight = 50
    m.keep_sharp = True
    bpy.ops.object.modifier_apply(modifier=m.name)


def corner_normals(me):
    buf = [0.0] * (3 * len(me.loops))
    me.corner_normals.foreach_get("vector", buf)
    return [Vector(buf[3 * i:3 * i + 3]) for i in range(len(me.loops))]


def turn(v, a, b):
    """v turned by the shortest rotation that takes unit vector a to unit vector b (Rodrigues); v itself when a == b."""
    c = a.dot(b)
    k = a.cross(b)
    s = k.length
    if s < 1e-9:
        return v.copy() if c > 0.0 else b.copy()
    u = k / s
    return (v * c + u.cross(v) * s + u * (u.dot(v) * (1.0 - c))).normalized()


def carry_intact_normals(obj, rest=None, smooth_angle=35.0):
    """Corner normals from INTACT_NORMAL (the intact kit's, interpolated along the cuts). A deformed piece (rest: its vertex
    positions before deform(), mesh order) turns each intact normal by the rotation from the recipe normal of the piece at rest
    to the recipe normal deformed: identity wherever the geometry did not move, the dent's or bend's own turn elsewhere. An
    unmoved vertex on an open edge whose ends both stayed (the cut boundary: every field is zero there with zero slope) keeps
    the intact normal outright, so the seam with the body is exact even where the first grid row next to it tilts (the TORN
    peel moved the 0.3 mm seam groove 0.2 mm one row in: 14 deg at the seam before). Deterministic: plain per-corner arithmetic
    on the recipe's results."""
    me = obj.data
    nl = len(me.loops)
    buf = [0.0] * (3 * nl)
    me.attributes[INTACT_NORMAL].data.foreach_get("vector", buf)
    target = [Vector(buf[3 * i:3 * i + 3]).normalized() for i in range(nl)]
    if rest is not None:
        assert len(rest) == len(me.vertices), "%s: %d rest positions for %d vertices" % (obj.name, len(rest), len(me.vertices))
        rco = [c for co in rest for c in co]
        me_rest = me.copy()
        me_rest.vertices.foreach_set("co", rco)
        me_rest.update()
        o_rest = bpy.data.objects.new(obj.name + "_rest", me_rest)
        bpy.context.scene.collection.objects.link(o_rest)
        recipe_normals(o_rest, smooth_angle)
        n_rest = corner_normals(me_rest)
        bpy.data.objects.remove(o_rest, do_unlink=True)
        bpy.data.meshes.remove(me_rest)
        recipe_normals(obj, smooth_angle)
        n_def = corner_normals(me)
        nv = len(me.vertices)
        stayed = [tuple(rest[i]) == tuple(me.vertices[i].co) for i in range(nv)]   # a zero field leaves co bit-identical
        uses = [0] * len(me.edges)
        for lp in me.loops:
            uses[lp.edge_index] += 1
        seam = set()
        for e in me.edges:
            a, b = e.vertices
            if uses[e.index] == 1 and stayed[a] and stayed[b]:
                seam.update((a, b))
        target = [target[i] if me.loops[i].vertex_index in seam else turn(target[i], n_rest[i], n_def[i]) for i in range(nl)]
    # the faces are smooth (the intact kit's); the corners of one smooth fan share one intact normal, and where two sides of
    # an edge carry different normals Blender marks the edge sharp itself
    me.normals_split_custom_set([tuple(n) for n in target])


def export(models, name, pieces, geos=None, meta=None, tags=()):
    """One FBX + sidecar: pieces {part name: Piece}, geos {part name: (Geo, origin)} (interact_door_break_common)."""
    import json
    import os
    bc.reset_scene()
    objs = []
    tris = {}
    for n, p in pieces.items():
        if p is None or len(p.bm.faces) == 0:
            continue
        objs.append(to_object(p, n))
        tris[n] = p.tris()
    for n, (g, o) in (geos or {}).items():
        if g is None or not g.f:
            continue
        objs.append(bc.to_blender(g, n, origin=o))
        tris[n] = g.tris()
    bc.export_fbx(objs, os.path.join(models, name + ".fbx"))
    slots = set()
    for o in objs:
        for m in o.data.materials:
            if m is not None:
                slots.add(m.name)
    side = {
        "name": name,
        "slots": sorted(slots),
        "anchors": [],
        "tags": ["door", "door_break"] + list(tags),
        "noCollider": True,
        "colliders": [],
        "frontAxis": "+Z",
        "lodDistances": [4.0, 12.0, -1.0],
        "triangles": 0, "trianglesLod1": 0,
        "partTris": [{"name": k, "tris": v} for k, v in sorted(tris.items())],
    }
    side.update(meta or {})
    with open(os.path.join(models, name + ".json"), "w", newline="\n") as f:
        json.dump(side, f, indent=1)
    return tris
