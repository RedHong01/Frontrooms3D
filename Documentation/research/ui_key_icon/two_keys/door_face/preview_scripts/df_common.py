"""Door-face (门脸) preview renders, 2026-12-09, 关卡设计 A for Red. Scratch only: nothing here writes into the project.
Shared setup: kit builder on the copied frontrooms_kit, the project's own textures (read only), tag variants, hung assemblies."""
import bpy, sys, os, math
from mathutils import Vector, Matrix

SC = '/private/tmp/claude-501/s/449665369366/scratchpad/door_face'
KIT = SC + '/kit'
sys.path.insert(0, KIT)
sys.path.insert(0, KIT + '/assets')
sys.dont_write_bytecode = True
import kitlib
import interact_key_common as kc

FD = '/Volumes/Mac2026/Projects/ArtCenter/Fall26T7/EGAM-401A-01 Individual Game Project/Frontrooms3D'
RES = FD + '/Assets/Resources'
MOD = RES + '/Props/Models'
TEX = RES + '/Surfaces/Textures'
OUT = SC + '/renders'
os.makedirs(OUT, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
kitlib.Kit._reset_scene = lambda self: None   # every kit stays in this one scene

# ------------------------------------------------------------------ materials
def _bsdf_mat(name):
    m = bpy.data.materials.get(name)
    if m is None:
        m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    b = nt.nodes.new('ShaderNodeBsdfPrincipled')
    nt.links.new(b.outputs['BSDF'], out.inputs['Surface'])
    return m, nt, b

def tex_mat(name, img=None, tint=(1, 1, 1), rough=0.5, metal=0.0, offset=None, emit=0.0):
    m, nt, b = _bsdf_mat(name)
    b.inputs['Roughness'].default_value = rough
    b.inputs['Metallic'].default_value = metal
    if img:
        t = nt.nodes.new('ShaderNodeTexImage')
        t.image = bpy.data.images.load(img, check_existing=True)
        src = t.outputs['Color']
        if offset is not None:
            tc = nt.nodes.new('ShaderNodeTexCoord')
            mp = nt.nodes.new('ShaderNodeMapping')
            mp.inputs['Location'].default_value = (offset[0], offset[1], 0.0)
            nt.links.new(tc.outputs['UV'], mp.inputs['Vector'])
            nt.links.new(mp.outputs['Vector'], t.inputs['Vector'])
        if tuple(tint) != (1, 1, 1):
            vm = nt.nodes.new('ShaderNodeVectorMath')
            vm.operation = 'MULTIPLY'
            nt.links.new(src, vm.inputs[0])
            vm.inputs[1].default_value = tint
            src = vm.outputs['Vector']
        nt.links.new(src, b.inputs['Base Color'])
        if emit > 0:
            nt.links.new(src, b.inputs['Emission Color'])
            b.inputs['Emission Strength'].default_value = emit
    else:
        b.inputs['Base Color'].default_value = (*tint, 1.0)
        if emit > 0:
            b.inputs['Emission Color'].default_value = (*tint, 1.0)
            b.inputs['Emission Strength'].default_value = emit
    return m

def srgb(c):
    return tuple(((x / 255.0 + 0.055) / 1.055) ** 2.4 if x / 255.0 > 0.04045 else x / 255.0 / 12.92 for x in c)

MATS = {}
def build_mats():
    MATS['Prop_SteelBrown'] = tex_mat('Prop_SteelBrown', TEX + '/Prop_SteelBrown_A.png', rough=0.55)
    MATS['Stair_DoorSteel'] = tex_mat('Stair_DoorSteel', TEX + '/PaintedMetal_A.png', (0.8698, 0.8606, 0.8369), rough=0.5)
    MATS['Stair_DoorSteelInside'] = MATS['Stair_DoorSteel']
    MATS['Stair_DoorFrame'] = tex_mat('Stair_DoorFrame', TEX + '/PaintedMetal_A.png', (0.4568, 0.4462, 0.4325), rough=0.5)
    MATS['Prop_ChromeSatin'] = tex_mat('Prop_ChromeSatin', None, (0.75, 0.75, 0.74), rough=0.3, metal=1.0)
    MATS['Prop_Chrome'] = tex_mat('Prop_Chrome', None, (0.8, 0.8, 0.8), rough=0.15, metal=1.0)
    MATS['Prop_StainlessSatin'] = tex_mat('Prop_StainlessSatin', None, (0.7, 0.7, 0.69), rough=0.35, metal=1.0)
    MATS['Prop_Aluminium'] = tex_mat('Prop_Aluminium', None, (0.72, 0.72, 0.72), rough=0.35, metal=1.0)
    MATS['Prop_Brass'] = tex_mat('Prop_Brass', None, (0.62, 0.45, 0.2), rough=0.45, metal=1.0)
    MATS['Prop_KeyTagNo'] = tex_mat('Prop_KeyTagNo', TEX + '/Prop_KeyTagNo_A.png', rough=0.8)
    MATS['KeyTagNo_Stair'] = tex_mat('KeyTagNo_Stair', TEX + '/Prop_KeyTagNo_A.png', rough=0.8, offset=(0.9, -0.85))
    MATS['Prop_PlasticWhite'] = tex_mat('Prop_PlasticWhite', TEX + '/Prop_PlasticWhite_A.png', rough=0.4)
    MATS['Prop_Paper'] = tex_mat('Prop_Paper', None, (0.85, 0.84, 0.78), rough=0.8)
    MATS['Prop_SteelAlmond'] = tex_mat('Prop_SteelAlmond', TEX + '/Prop_SteelPutty_A.png', rough=0.55)   # the game remaps it (PuttySteel)
    MATS['Prop_SteelPutty'] = MATS['Prop_SteelAlmond']
    MATS['StairPlateA'] = tex_mat('StairPlateA', RES + '/Print/Stair/stair_letter_A_albedo.png', rough=0.6)
    MATS['StripBlack'] = tex_mat('StripBlack', None, srgb((28, 28, 28)), rough=0.6)
    MATS['StripInk'] = tex_mat('StripInk', None, srgb((236, 234, 228)), rough=0.6)
    MATS['Glass_WiredBalanced'] = tex_mat('Glass_WiredBalanced', None, srgb((40, 44, 42)), rough=0.08)
    MATS['Glass_Wired'] = MATS['Glass_WiredBalanced']
    MATS['Prop_PlasticBlack'] = tex_mat('Prop_PlasticBlack', None, (0.02, 0.02, 0.02), rough=0.6)
    MATS['Prop_SteelLaminated'] = tex_mat('Prop_SteelLaminated', None, (0.03, 0.03, 0.03), rough=0.45, metal=0.6)
    MATS['Prop_SteelBlack'] = MATS['Prop_SteelLaminated']
    MATS['ExitSign_Housing'] = tex_mat('ExitSign_Housing', None, srgb((205, 200, 190)), rough=0.5)
    MATS['ExitSign_Face'] = tex_mat('ExitSign_Face', TEX + '/ExitSign_Face_A.png', rough=0.4, emit=0.6)
    MATS['ExitSign_Diffuser'] = tex_mat('ExitSign_Diffuser', None, srgb((240, 236, 228)), rough=0.3)
    MATS['Stair_Hinge'] = MATS['Prop_ChromeSatin']
    MATS['Door_Enamel'] = MATS['Stair_DoorSteel']
    MATS['Painted_Metal'] = MATS['Stair_DoorSteel']
    MATS['Wall'] = tex_mat('Wall', None, srgb((120, 128, 122)), rough=0.85)
    MATS['WallBeige'] = tex_mat('WallBeige', None, srgb((168, 158, 118)), rough=0.85)

def remat(obj):
    """Every slot to the preview's material of the same slot name (a suffix like .001 ignored)."""
    for s in obj.material_slots:
        if s.material is None:
            continue
        base = s.material.name.split('.')[0]
        if base in MATS:
            s.material = MATS[base]

# ------------------------------------------------------------------ kits
def import_kit(name):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=MOD + '/' + name + '.fbx')
    new = [o for o in bpy.data.objects if o not in before]
    meshes = [o for o in new if o.type == 'MESH']
    lod0 = [o for o in meshes if 'LOD1' not in o.name and 'LOD2' not in o.name] or meshes
    for o in new:
        if o.parent is not None:
            mw = o.matrix_world.copy()
            o.parent = None
            o.matrix_world = mw
    for o in [x for x in new if x not in lod0]:
        bpy.data.objects.remove(o, do_unlink=True)
    obj = lod0[0]
    if len(lod0) > 1:
        bpy.ops.object.select_all(action='DESELECT')
        for o in lod0:
            o.select_set(True)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.join()
    obj.name = name
    # bake the importer's object transform so the mesh sits in the kit's own frame (front -Y, up +Z)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    remat(obj)
    return obj

def U(X, Y, Z):
    return Vector(kc.U(X, Y, Z))

def _outline(body):
    if body[0] == 'rect':
        _, W, H, R, y_top = body
        return kc.rounded_rect(W, H, R, 5, 0.0, y_top - H / 2)
    _, D, y_top = body
    return kc.circle(0.0, y_top - D / 2, D / 2, 48, start=math.pi / 2)

def _inset(poly, d):
    a0 = abs(kc.poly_area(poly))
    p = kc.offset_poly(poly, d)
    if abs(kc.poly_area(p)) > a0:
        p = kc.offset_poly(poly, -d)
    return kc.ccw(p) if hasattr(kc, 'ccw') else p

def build_tag(name, body, window, body_slot, band_slot=None, insert='token', strip_text=None):
    """A tag on the project's own builder (kc.build_tag) plus, for the door-face rules, a 1.5 mm face band 0.3 mm proud (R2) and the insert's
    content: 'token' (the typed atlas, cell 00), 'paper' (blank), 'stairA' (the door's STAIR A plate art), 'strip' (black, typed text)."""
    k = kitlib.Kit(name)
    kc.build_tag(k, body, window, (0.56, 0.56), body_slot=body_slot)
    if band_slot:
        outer = _inset(_outline(body), 0.0003)
        inner = _inset(_outline(body), 0.0018)
        z0 = kc.TAG_T / 2 + 0.00015
        kc.slab(k, kc.ccw(outer), 0.0003, band_slot, lambda u, v, w: kc.U(u, v, w + z0), round_r=0.0001, round_segs=1,
                holes=[{"poly": kc.ccw(inner), "chamfer": 0.0}], name="band")
    k.finish()
    obj = k.object
    obj.name = name
    remat(obj)
    _insert(obj, window, insert, strip_text)
    return obj

def _insert(obj, window, kind, strip_text):
    me = obj.data
    idx = None
    for i, s in enumerate(obj.material_slots):
        if s.material and s.material.name.split('.')[0] == 'Prop_KeyTagNo':
            idx = i
    if idx is None:
        return
    if kind == 'token':
        return
    if kind == 'paper':
        obj.material_slots[idx].material = MATS['Prop_Paper']
        return
    if kind in ('stairA', 'strip'):
        obj.material_slots[idx].material = MATS['StairPlateA'] if kind == 'stairA' else MATS['StripBlack']
        polys = [p for p in me.polygons if p.material_index == idx]
        xs = [me.vertices[v].co.x for p in polys for v in p.vertices]
        zs = [me.vertices[v].co.z for p in polys for v in p.vertices]
        x0, x1, z0, z1 = min(xs), max(xs), min(zs), max(zs)
        uv = me.uv_layers.active
        for p in polys:
            for li in p.loop_indices:
                co = me.vertices[me.loops[li].vertex_index].co
                uv.data[li].uv = ((co.x - x0) / (x1 - x0), (co.z - z0) / (z1 - z0))
        if kind == 'strip':
            ys = [me.vertices[v].co.y for p in polys for v in p.vertices]
            cu = bpy.data.curves.new(obj.name + '_text', 'FONT')
            cu.body = strip_text or 'STAIR A'
            try:
                cu.font = bpy.data.fonts.load('/System/Library/Fonts/Supplemental/Arial Bold.ttf', check_existing=True)
            except Exception:
                pass
            cu.align_x = 'CENTER'
            cu.align_y = 'CENTER'
            h = (z1 - z0) * 0.62
            cu.size = h
            t = bpy.data.objects.new(obj.name + '_text', cu)
            bpy.context.scene.collection.objects.link(t)
            t.data.materials.append(MATS['StripInk'])
            t.rotation_euler = (math.radians(90), 0, 0)
            t.location = ((x0 + x1) / 2, min(ys) - 0.00005, (z0 + z1) / 2 - h * 0.02)
            # fit the width
            bpy.context.view_layer.update()
            w = t.dimensions.x
            if w > (x1 - x0) * 0.86:
                s = (x1 - x0) * 0.86 / w
                t.scale = (s, s, s)
            t.parent = obj
            t.matrix_parent_inverse = obj.matrix_world.inverted()

# ------------------------------------------------------------------ hung assembly: ring on a hook, key and tag on the ring
def place(obj, loc, rz=0.0, rx=0.0, scale=1.0):
    obj.rotation_mode = 'XYZ'
    obj.rotation_euler = (rx, 0.0, rz)
    obj.scale = (scale, scale, scale)
    obj.location = loc

def copy_obj(src, name):
    o = src.copy()
    o.data = src.data.copy()
    o.name = name
    bpy.context.scene.collection.objects.link(o)
    for c in src.children:
        cc = c.copy()
        cc.data = c.data.copy()
        bpy.context.scene.collection.objects.link(cc)
        cc.parent = o
        cc.matrix_parent_inverse = c.matrix_parent_inverse.copy()
    return o

RING_KEY = Vector(kc.U(-0.004, -0.0215, 0.0))   # ring anchors (Unity) in Blender, ring at yaw 0
RING_TAG = Vector(kc.U(0.004, -0.0213, 0.0))

def hang(hook, ring_src, key_src, key_hole_unity, tag_src, tag_scale=1.0, tag_twist=0.0, ring_yaw=120.0, tag_name='tag'):
    """At the hook (Blender point): the ring (ring_yaw about the vertical, as the cabinet's hungPose), the key tip down with its flats to the
    room, the tag face to the room (tag_twist about the vertical), scaled about its hole. Returns the objects."""
    rz = math.radians(ring_yaw)
    R = Matrix.Rotation(rz, 3, 'Z')
    ring = copy_obj(ring_src, 'ring_' + tag_name)
    place(ring, hook, rz=rz)
    key = copy_obj(key_src, 'key_' + tag_name)
    # key: tip down (Unity +Z -> Blender -Y, turned to -Z), flats to the room
    rx = math.radians(90)
    kh = Vector(kc.U(*key_hole_unity))
    Rk = Matrix.Rotation(math.radians(90), 3, 'Z') @ Matrix.Rotation(rx, 3, 'X')
    key.rotation_mode = 'XYZ'
    key.rotation_euler = Rk.to_euler()
    key.location = hook + R @ RING_KEY - Rk @ kh
    tag = copy_obj(tag_src, tag_name)
    tag.rotation_mode = 'XYZ'
    tag.rotation_euler = (0.0, 0.0, math.radians(tag_twist))
    tag.scale = (tag_scale, tag_scale, tag_scale)
    tag.location = hook + R @ RING_TAG
    return [ring, key, tag]

# ------------------------------------------------------------------ scene, light, camera, render
def scene_setup(world_grey=0.18, view='Standard', engine='BLENDER_EEVEE_NEXT'):
    sc = bpy.context.scene
    engine = os.environ.get('DF_ENGINE', engine)
    sc.render.engine = engine
    if engine == 'CYCLES':
        sc.cycles.device = 'CPU'
        sc.cycles.samples = 48
        sc.cycles.use_denoising = True
    sc.view_settings.view_transform = view
    sc.view_settings.look = 'None'
    if sc.world is None:
        sc.world = bpy.data.worlds.new('World')
    sc.world.use_nodes = True
    bg = sc.world.node_tree.nodes.get('Background')
    bg.inputs['Color'].default_value = (world_grey, world_grey, world_grey, 1.0)
    bg.inputs['Strength'].default_value = 1.0
    try:
        sc.eevee.taa_render_samples = 64
        sc.eevee.use_shadows = True
        sc.eevee.use_raytracing = True
    except Exception:
        pass
    sc.render.film_transparent = False

def sun(name, direction_to_light, strength=2.6, angle_deg=12.0):
    l = bpy.data.lights.new(name, 'SUN')
    l.energy = strength
    l.angle = math.radians(angle_deg)
    o = bpy.data.objects.new(name, l)
    bpy.context.scene.collection.objects.link(o)
    d = -Vector(direction_to_light).normalized()
    o.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    return o

def area_light(name, loc, target, power, size=0.5, colour=(1, 1, 1)):
    l = bpy.data.lights.new(name, 'AREA')
    l.energy = power
    l.size = size
    l.color = colour
    o = bpy.data.objects.new(name, l)
    bpy.context.scene.collection.objects.link(o)
    o.location = loc
    d = Vector(target) - Vector(loc)
    o.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    return o

def camera(name, loc, target, ortho=None, vfov=None, lens=None):
    c = bpy.data.cameras.new(name)
    if ortho:
        c.type = 'ORTHO'
        c.ortho_scale = ortho
    elif vfov:
        c.sensor_fit = 'VERTICAL'
        c.angle_y = math.radians(vfov)
    c.clip_start = 0.005
    c.clip_end = 50
    o = bpy.data.objects.new(name, c)
    bpy.context.scene.collection.objects.link(o)
    o.location = loc
    d = Vector(target) - Vector(loc)
    o.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    return o

def render(cam, path, w, h, show=None, hide=None):
    sc = bpy.context.scene
    sc.camera = cam
    sc.render.resolution_x = w
    sc.render.resolution_y = h
    sc.render.resolution_percentage = 100
    sc.render.image_settings.file_format = 'PNG'
    sc.render.filepath = path
    keep = {}
    if show is not None:
        for o in bpy.data.objects:
            if o.type in ('MESH', 'FONT'):
                keep[o.name] = o.hide_render
                o.hide_render = o not in show and (o.parent not in show)
    if hide:
        for o in hide:
            keep.setdefault(o.name, o.hide_render)
            o.hide_render = True
    bpy.ops.render.render(write_still=True)
    for n, v in keep.items():
        if n in bpy.data.objects:
            bpy.data.objects[n].hide_render = v
    print('RENDERED', path)
