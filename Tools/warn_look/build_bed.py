"""lighting_zones r14 (2026-12-20): the pixels as real objects (Red 12-20 00:1x: make every pixel real, with a normal map, so it has a texture and answers to the lights; then bake it and mask it
into the game). One tile of an ordinary 1990 colour set's slot-mask screen: upright glass lamps, red, green, blue, in a black grille, the next triad half a step lower.
Unit: P = 1 = the width of one red-green-blue triad. Sizes of the ordinary 1990 set at home in the USA, 19 to 20 inch (crt_research/10_crt_boundary.md 6: RCA and Mitsubishi tube papers; triad .84 mm,
a lamp about .155 x .75 mm, .84 mm from step to step, half the area black): a lamp .185 x .89 P, nearly five times as tall as wide, the step 1 P, the next triad half a step lower. (v1, .25 x .655,
step .78, came from one photograph of a European set and read as square.)
Run: blender -b --factory-startup -noaudio --python build_bed.py -- <mode> <out dir>      mode: maps | beauty"""
import math, os, sys
import bpy
import numpy as np

mode, OUT = sys.argv[sys.argv.index('--') + 1:][:2]
os.makedirs(OUT, exist_ok=True)
V = 1.0                       # vertical period
HW, HH, RC = .0925, .445, .075   # a lamp's half width, half height, corner radius
DOME = .075                   # how far the glass stands out of the grille
SOCK, LIP = .018, .018        # the gap round it and the grille's bevel
DEEP = .065                   # the socket's depth
COL = [(1.0, .10, .04), (.06, 1.0, .10), (.08, .22, 1.0)]

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene


def sd(x, y, hw, hh, r):
    qx, qy = np.abs(x) - hw + r, np.abs(y) - hh + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


def lamp_mesh(name, n=22, m=56):
    """a pillow of glass: rings of the rounded outline shrinking to the middle, its height a quarter ellipse; a flat bottom skirt down into the socket"""
    ts = np.linspace(0, 2 * math.pi, m, endpoint=False)
    # the outline, walked by angle on a superellipse close to the rounded box
    def outline(k):
        hw, hh = HW * k, HH - HW * (1 - k)
        e = 3.2
        c, s = np.cos(ts), np.sin(ts)
        x = hw * np.sign(c) * np.abs(c) ** (2 / e); y = hh * np.sign(s) * np.abs(s) ** (2 / e)
        return x, y
    verts, faces = [], []
    ks = np.sin(np.linspace(0, math.pi / 2, n))          # 0 middle .. 1 rim
    ks[0] = .02
    for k in ks:
        x, y = outline(k)
        z = DOME * math.sqrt(max(1 - k ** 2.4, 0))
        for i in range(m): verts.append((x[i], y[i], z))
    x, y = outline(1.0)
    for i in range(m): verts.append((x[i], y[i], -DEEP))
    for j in range(n):
        for i in range(m):
            a, b = j * m + i, j * m + (i + 1) % m
            faces.append((a, a + m, b + m, b))
    faces.append(tuple(range(m)))
    me = bpy.data.meshes.new(name); me.from_pydata(verts, [], faces); me.update()
    for p in me.polygons: p.use_smooth = True
    return me


def grille_mesh(x0, x1, y0, y1, res):
    """the black plate: flat, with a bevelled slot round every lamp"""
    nx, ny = int((x1 - x0) * res) + 1, int((y1 - y0) * res) + 1
    gx, gy = np.meshgrid(np.linspace(x0, x1, nx), np.linspace(y0, y1, ny))
    tri = np.floor(gx); fx = gx - tri
    k = np.clip(np.floor(fx * 3), 0, 2)
    lx = fx - (k + .5) / 3
    ly = (gy / V + .5 * np.mod(tri, 2)); ly = (ly - np.floor(ly) - .5) * V
    d = sd(lx, ly, HW + SOCK, HH + SOCK, RC + SOCK)
    t = np.clip(-d / LIP + .5, 0, 1); t = t * t * (3 - 2 * t)
    z = -DEEP * t
    # the plate itself is not dead flat: a soft rise between the slots
    z = z + .010 * np.clip(d / .05, 0, 1) * (1 - t)
    v = np.stack([gx.ravel(), gy.ravel(), z.ravel()], 1)
    idx = np.arange(nx * ny).reshape(ny, nx)
    f = np.stack([idx[:-1, :-1].ravel(), idx[:-1, 1:].ravel(), idx[1:, 1:].ravel(), idx[1:, :-1].ravel()], 1)
    me = bpy.data.meshes.new('grille'); me.vertices.add(len(v)); me.vertices.foreach_set('co', v.astype(np.float32).ravel())
    me.loops.add(f.size); me.loops.foreach_set('vertex_index', f.astype(np.int32).ravel())
    me.polygons.add(len(f)); me.polygons.foreach_set('loop_start', np.arange(0, f.size, 4, dtype=np.int32)); me.polygons.foreach_set('loop_total', np.full(len(f), 4, np.int32))
    me.update(calc_edges=True); me.validate()
    for p in me.polygons: p.use_smooth = True
    return me


def link(me, name, mat, loc=(0, 0, 0)):
    ob = bpy.data.objects.new(name, me); ob.location = loc; sc.collection.objects.link(ob)
    if mat and not me.materials: me.materials.append(mat)
    return ob


def emis(name, rgb, s=1.0):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    o = nt.nodes.new('ShaderNodeOutputMaterial'); e = nt.nodes.new('ShaderNodeEmission'); e.inputs[0].default_value = (*rgb, 1); e.inputs[1].default_value = s
    nt.links.new(e.outputs[0], o.inputs[0]); return m


def lamps(x0, x1, y0, y1, mats, level=None):
    base = lamp_mesh('lamp'); obs = []
    for t in range(int(math.floor(x0)) - 1, int(math.ceil(x1)) + 1):
        for r in range(int(math.floor(y0 / V)) - 2, int(math.ceil(y1 / V)) + 2):
            for k in range(3):
                me = base.copy(); me.materials.clear()
                y = (r + .5 - .5 * (t % 2)) * V
                me.materials.append(mats(k, t, r))
                obs.append(link(me, 'lamp_%d_%d_%d' % (t, r, k), None, (t + (k + .5) / 3, y, 0)))
    return obs


def ortho(w, h, cx, cy, rx, ry):
    cam = bpy.data.cameras.new('c'); cam.type = 'ORTHO'; cam.ortho_scale = max(w, h); cam.clip_end = 20
    ob = bpy.data.objects.new('c', cam); ob.location = (cx, cy, 5); sc.collection.objects.link(ob); sc.camera = ob
    sc.render.resolution_x, sc.render.resolution_y = rx, ry
    # the tile's own proportions stretched over a square texture
    sc.render.pixel_aspect_x, sc.render.pixel_aspect_y = (1.0, (h / ry) / (w / rx)) if (h / ry) >= (w / rx) else ((w / rx) / (h / ry), 1.0)


sc.render.engine = 'CYCLES'
sc.cycles.device = 'CPU'
sc.render.threads_mode = 'FIXED'; sc.render.threads = 8
sc.view_settings.view_transform = 'Raw' if mode == 'maps' else 'Standard'

if mode == 'maps':
    # one tile: two triads wide, two periods high, seen from straight above. Each map is an emission render of the real geometry, read back as raw numbers (bed_<map>.npy)
    TW, TH, N = 2.0, 2 * V, 1024
    sc.cycles.use_denoising = False; sc.cycles.filter_width = 1.0
    mats = [emis('m%d' % k, [(1, 0, 0), (0, 1, 0), (0, 0, 1)][k]) for k in range(3)]
    lamps(-1, 3, -2 * V, 4 * V, lambda k, t, r: mats[k])
    link(grille_mesh(-1.0, 3.0, -1.0, 3.0, 200), 'grille', emis('mg', (0, 0, 0)))
    w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True
    w.node_tree.nodes['Background'].inputs[0].default_value = (0, 0, 0, 1)
    ortho(TW, TH, TW / 2, TH / 2, N, N)
    vl = sc.view_layers[0]

    def probe(kind):
        m = bpy.data.materials.new('probe_' + kind); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
        o = nt.nodes.new('ShaderNodeOutputMaterial'); e = nt.nodes.new('ShaderNodeEmission'); nt.links.new(e.outputs[0], o.inputs[0])
        if kind == 'ao':
            a = nt.nodes.new('ShaderNodeAmbientOcclusion'); a.samples = 32; a.inputs['Distance'].default_value = .22; nt.links.new(a.outputs['AO'], e.inputs[0])
        else:
            g = nt.nodes.new('ShaderNodeNewGeometry')
            v = nt.nodes.new('ShaderNodeVectorMath'); v.operation = 'MULTIPLY_ADD'; v.inputs[1].default_value = (.5, .5, .5); v.inputs[2].default_value = (.5, .5, .5)
            nt.links.new(g.outputs['Normal' if kind == 'normal' else 'Position'], v.inputs[0])
            if kind == 'height': v.inputs[1].default_value = (0, 0, 1 / .2); v.inputs[2].default_value = (.5, .5, .5)      # -.1 .. .1 P -> 0 .. 1
            nt.links.new(v.outputs[0], e.inputs[0])
        return m
    sc.render.image_settings.file_format = 'OPEN_EXR'; sc.render.image_settings.color_depth = '32'; sc.render.image_settings.color_mode = 'RGB'
    for name, mat, spp in (('mask', None, 64), ('normal', probe('normal'), 64), ('height', probe('height'), 64), ('ao', probe('ao'), 48)):
        vl.material_override = mat; sc.cycles.samples = spp
        sc.render.filepath = os.path.join(OUT, 'bed_%s.exr' % name)
        bpy.ops.render.render(write_still=True)
        im = bpy.data.images.load(sc.render.filepath); im.colorspace_settings.name = 'Non-Color'
        a = np.empty(N * N * im.channels, np.float32); im.pixels.foreach_get(a)
        np.save(os.path.join(OUT, 'bed_%s.npy' % name), a.reshape(N, N, im.channels)[..., :3])       # row 0 at the bottom
        print('MAP', name, a.reshape(N, N, -1)[..., :3].reshape(-1, 3).mean(0), flush=True)
else:
    # a portrait of the bed: real glass lamps in the grille, some lit, one room lamp and a second light moving across
    sc.cycles.samples = 160; sc.cycles.use_denoising = True

    def glass(rgb, lit):
        # old glass lit from behind: the light is strongest where one looks straight into it, pale in the middle and deep in colour toward the rim; unlit it is only dark glass
        m = bpy.data.materials.new('g'); m.use_nodes = True; nt = m.node_tree; b = nt.nodes['Principled BSDF']
        b.inputs['Base Color'].default_value = (*[c * .10 + .010 for c in rgb], 1); b.inputs['Roughness'].default_value = .20
        for nm in ('Coat Weight', 'Clearcoat'):
            if nm in b.inputs: b.inputs[nm].default_value = .6
        lw = nt.nodes.new('ShaderNodeLayerWeight'); lw.inputs['Blend'].default_value = .42
        ramp = nt.nodes.new('ShaderNodeValToRGB'); e = ramp.color_ramp.elements
        e[0].position = .0; e[0].color = (*[min(1, c * .80 + .30) for c in rgb], 1)
        e[1].position = .62; e[1].color = (*[c * .16 for c in rgb], 1)
        mid = ramp.color_ramp.elements.new(.26); mid.color = (*[c * .72 + .035 for c in rgb], 1)
        nt.links.new(lw.outputs['Facing'], ramp.inputs[0])
        for nm in ('Emission Color', 'Emission'):
            if nm in b.inputs: nt.links.new(ramp.outputs[0], b.inputs[nm]); break
        b.inputs['Emission Strength'].default_value = lit
        return m
    rng = np.random.default_rng(7)
    cache = {}

    def pick(k, t, r):
        # a slope of light across the bed, as a picture has, and wear: levels differ lamp by lamp
        l = max(0.0, 1.05 - .24 * abs(t - 3.4 + .55 * r) + rng.uniform(-.14, .14)); l = 0.0 if rng.random() < .05 else l
        q = round(l * 8) / 8
        if (k, q) not in cache: cache[(k, q)] = glass(COL[k], .02 + 1.15 * q ** 2)
        return cache[(k, q)]
    lamps(-1, 10, -2, 7, pick)
    black = bpy.data.materials.new('black'); black.use_nodes = True; b = black.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value = (.012, .012, .013, 1); b.inputs['Roughness'].default_value = .48
    link(grille_mesh(-1.0, 10.0, -2.0, 7.0, 130), 'grille', black)
    w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.006, .006, .0065, 1); w.node_tree.nodes['Background'].inputs[1].default_value = 1
    for loc, size, e in (((1.5, 8.5, 5.0), 1.6, 120), ((9.5, 1.0, 3.0), .9, 30)):
        l = bpy.data.lights.new('l', 'AREA'); l.size = size; l.energy = e; lo = bpy.data.objects.new('l', l); lo.location = loc; sc.collection.objects.link(lo)
        d = np.array([4.5, 2.4, 0]) - np.array(loc); from mathutils import Vector; lo.rotation_euler = Vector(d).to_track_quat('-Z', 'Y').to_euler()
    cam = bpy.data.cameras.new('c'); cam.lens = 70; cam.dof.use_dof = True; cam.dof.aperture_fstop = .9
    ob = bpy.data.objects.new('c', cam); ob.location = (2.4, -2.9, 4.0); sc.collection.objects.link(ob); sc.camera = ob
    from mathutils import Vector
    tgt = Vector((4.1, 1.75, 0)); ob.rotation_euler = (tgt - ob.location).to_track_quat('-Z', 'Y').to_euler(); cam.dof.focus_distance = (tgt - ob.location).length
    sc.render.resolution_x, sc.render.resolution_y = 1600, 1000
    sc.render.image_settings.file_format = 'PNG'
    sc.render.filepath = os.path.join(OUT, 'bed_beauty.png')
    bpy.ops.render.render(write_still=True)
    print('WROTE', sc.render.filepath)
