exec(open('/private/tmp/claude-501/s/449665369366/scratchpad/door_face/df_common.py').read())
exec(open('/private/tmp/claude-501/s/449665369366/scratchpad/door_face/df_tags.py').read())
import bmesh

PART = os.environ.get('DF_PART', 'all')
for o in [ring, key_door, key_stair] + list(tags.values()):
    o.location = (0, 5, -5)

def quad(name, x0, x1, z0, z1, y, mat, uv=True):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    vs = [bm.verts.new((x0, y, z0)), bm.verts.new((x1, y, z0)), bm.verts.new((x1, y, z1)), bm.verts.new((x0, y, z1))]
    f = bm.faces.new(vs)
    if uv:
        lay = bm.loops.layers.uv.new()
        for loop, c in zip(f.loops, [(0, 0), (1, 0), (1, 1), (0, 1)]):
            loop[lay].uv = c
    bm.normal_update()
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    o.data.materials.append(mat)
    return o

def wall_around(name, x0, x1, ztop, y, mat, w=3.0, h=3.2):
    """A wall face at y with a door opening x0..x1, 0..ztop."""
    return [quad(name + '_l', x0 - w, x0, 0, h, y, mat, False), quad(name + '_r', x1, x1 + w, 0, h, y, mat, False),
            quad(name + '_t', x0, x1, ztop, h, y, mat, False)]

def torus(name, loc, rot, R=0.011, r=0.0032, mat=None):
    bpy.ops.mesh.primitive_torus_add(major_radius=R, minor_radius=r, major_segments=20, minor_segments=8, location=loc, rotation=rot)
    o = bpy.context.active_object
    o.name = name
    o.data.materials.append(mat)
    return o

scene_setup(world_grey=0.06)
sun('key', (0.15, -0.7, 1.0), strength=2.3)
sun('fill', (-0.5, -1.0, 0.2), strength=0.5)

# ---------------------------------------------------------------- the key cabinet, 1.5 m off, as the player stands at it
if PART in ('all', 'cabinet'):
    cab = import_kit('Kit_KeyCabinet')
    wall = quad('cab_wall', -2.5, 2.8, 0.0, 3.0, 0.0005, MATS['Wall'], False)
    H8 = U(-0.1014, 1.535, 0.0228)
    H11 = U(-0.2574, 1.535, 0.0228)
    eye = Vector((0.1794, -1.5, 1.62))
    aim = Vector((0.1794, 0.0, 1.50))
    cam_full = camera('cab_full', eye, aim, vfov=76)
    cam_zoom = camera('cab_zoom', eye, Vector((0.1794, 0.0, 1.47)), vfov=12)
    sets = [
        ('today', [('door_today', 2.0, 150.0), ('stair_today', 1.5, 0.0)]),
        ('rec15', [('door_rec', 1.5, 0.0), ('stair_rec', 1.5, 0.0)]),
        ('rec10', [('door_rec', 1.0, 0.0), ('stair_rec', 1.0, 0.0)]),
        ('long15', [('door_rec', 1.5, 0.0), ('stair_long', 1.5, 0.0)]),
        ('token15', [('door_token', 1.5, 0.0), ('stair_token', 1.5, 0.0)]),
        ('B10', [('door_B', 1.0, 0.0), ('stair_rec', 1.0, 0.0)]),
    ]
    for sname, items in sets:
        objs = []
        for (tname, sc, tw), hook in zip(items, (H8, H11)):
            k, hole = keys['door' if tname.startswith('door') else 'stair']
            objs += hang(hook, ring, k, hole, tags[tname], tag_scale=sc, tag_twist=tw, ring_yaw=120.0, tag_name=sname + '_' + tname)
        render(cam_full, OUT + '/cab_' + sname + '_full.png', 1600, 900, show=objs + [cab, wall])
        render(cam_zoom, OUT + '/cab_' + sname + '_zoom.png', 1000, 700, show=objs + [cab, wall])
        for o in objs:
            for c in list(o.children):
                bpy.data.objects.remove(c, do_unlink=True)
            bpy.data.objects.remove(o, do_unlink=True)

# ---------------------------------------------------------------- the two doors, front elevations (orthographic)
if PART in ('all', 'doors'):
    # E1, the reception door, station face (cylinder side) to the camera
    e1 = []
    for k in ('Kit_DoorFrame_SteelTall_DA', 'Kit_DoorLeaf_ReceptionTall_DA'):
        o = import_kit(k)
        o.rotation_euler = (0, 0, math.radians(90))
        e1.append(o)
    rose = import_kit('Kit_Lock_Rose'); rose.location = (0.92, -0.025, 0.94)
    lever = import_kit('Kit_Lock_Lever'); lever.location = (0.92, -0.035, 0.94)
    cyl = import_kit('Kit_Lock_CylinderRound'); cyl.location = (0.92, -0.025 - 0.007, 0.94 + 0.0635)
    e1 += [rose, lever, cyl]
    e1 += wall_around('e1_wall', -0.03, 1.03, 2.47, -0.06, MATS['Wall'])
    e1.append(quad('e1_beyond', -1, 2, 0, 3, 0.6, tex_mat('Corridor', None, srgb((150, 140, 90)), rough=0.9), False))
    cam = camera('e1_cam', Vector((0.5, -4.0, 1.3)), Vector((0.5, 0.0, 1.3)), ortho=2.9)
    render(cam, OUT + '/door_E1.png', 900, 1100, show=e1)
    camz = camera('e1_cam_z', Vector((0.5, -4.0, 1.52)), Vector((0.5, 0.0, 1.52)), ortho=1.45)
    render(camz, OUT + '/door_E1_zoom.png', 900, 1100, show=e1)
    for o in e1:
        o.location.x += 20

    # the EXIT (STAIR A), push face (the maze side) to the camera
    ex = []
    for k in ('Kit_DoorFrame_StairExit', 'Kit_DoorLeaf_Stair', 'Kit_DoorLite_Exit'):
        o = import_kit(k)
        o.rotation_euler = (0, 0, math.radians(-90))
        ex.append(o)
    bar = import_kit('Kit_ExitDevice_Crossbar')
    bar.rotation_euler = (0, math.radians(180), 0)
    bar.location = (-0.94, -0.026, 1.0)
    kick = import_kit('Kit_DoorKickPlate_Map')
    kick.location = (-0.5, -0.026, 0.147)
    sign = import_kit('Kit_ExitSign')
    sign.location = (-0.5, -0.061, 2.2)
    body = import_kit('Kit_Padlock_Body')
    body.location = (-0.9, -0.118, 0.955)
    shackle = import_kit('Kit_Padlock_Shackle')
    shackle.location = body.location + U(-0.017, 0.0, 0.0)
    plate = quad('stairA_plate', -0.5 - 0.076, -0.5 + 0.076, 1.524 - 0.076, 1.524 + 0.076, -0.0275, MATS['StairPlateA'])
    chain = []
    p0 = Vector((-0.9, -0.105, 1.0))
    p1 = Vector((-1.16, -0.065, 1.03))
    for i in range(10):
        t = i / 9.0
        p = p0.lerp(p1, t)
        chain.append(torus('chain_%d' % i, p, (0, math.radians(90) if i % 2 else 0, math.radians(90)), mat=MATS['Prop_SteelLaminated']))
    ex += [bar, kick, sign, body, shackle, plate] + chain
    ex += wall_around('ex_wall', -1.03, 0.03, 2.13, -0.06, MATS['WallBeige'])
    ex.append(quad('ex_beyond', -2, 1, 0, 3, 0.6, tex_mat('Stairwell', None, srgb((200, 196, 186)), rough=0.9), False))
    cam = camera('ex_cam', Vector((-0.5, -4.0, 1.25)), Vector((-0.5, 0.0, 1.25)), ortho=2.6)
    render(cam, OUT + '/door_EXIT.png', 900, 1100, show=ex)
    camz = camera('ex_cam_z', Vector((-0.5, -4.0, 1.35)), Vector((-0.5, 0.0, 1.35)), ortho=1.3)
    render(camz, OUT + '/door_EXIT_zoom.png', 900, 1100, show=ex)
    # proposal B: an F14 10 x 10 in square lite instead of F13 (a mock over the leaf)
    cover = quad('f13_cover', -0.81, -0.65, 1.24, 1.935, -0.0262, MATS['Stair_DoorSteel'], False)
    f14_frame = quad('f14_frame', -0.827 - 0.019, -0.573 + 0.019, 1.448 - 0.019, 1.702 + 0.019, -0.0266, MATS['Stair_DoorSteel'], False)
    f14_glass = quad('f14_glass', -0.827, -0.573, 1.448, 1.702, -0.0268, MATS['Glass_Wired'], False)
    plateB = quad('stairA_plateB', -0.44 - 0.076, -0.44 + 0.076, 1.524 - 0.076, 1.524 + 0.076, -0.0275, MATS['StairPlateA'])
    exB = [o for o in ex if o is not plate] + [cover, f14_frame, f14_glass, plateB]
    render(cam, OUT + '/door_EXIT_B.png', 900, 1100, show=exB)
