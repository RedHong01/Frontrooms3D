exec(open('/private/tmp/claude-501/s/449665369366/scratchpad/door_face/df_common.py').read())
exec(open('/private/tmp/claude-501/s/449665369366/scratchpad/door_face/df_tags.py').read())
import bmesh

def text_on(obj, txt, width, centre_z, z_front, mat, height_frac=None, size=None):
    cu = bpy.data.curves.new(obj.name + '_txt', 'FONT')
    cu.body = txt
    try:
        cu.font = bpy.data.fonts.load('/System/Library/Fonts/Supplemental/Arial Bold.ttf', check_existing=True)
    except Exception:
        pass
    cu.align_x = 'CENTER'; cu.align_y = 'CENTER'
    cu.size = size or 0.006
    t = bpy.data.objects.new(obj.name + '_txt', cu)
    bpy.context.scene.collection.objects.link(t)
    t.data.materials.append(mat)
    t.rotation_euler = (math.radians(90), 0, 0)
    t.location = (0.0, z_front, centre_z)
    bpy.context.view_layer.update()
    if t.dimensions.x > width:
        s = width / t.dimensions.x
        t.scale = (s, s, s)
    t.parent = obj
    t.matrix_parent_inverse = obj.matrix_world.inverted()
    return t

YT = -0.0045
D = 0.038
cz = YT - D / 2                         # the disc's centre (Blender z = Unity y)
front = -(kc.TAG_T / 2) - 0.00035       # just proud of the band (Blender -y is the front)
# 1) SECURITY printed straight on the bronze disc: the tag without a window (a 0.1 mm blind recess covered by the body's own finish)
d1 = build_tag('door_security_print', ('round', D, YT), ('rect', 0.0001, 0.0001, 0.00002, cz), 'Prop_SteelBrown', 'Prop_ChromeSatin', 'paper')
for s in d1.material_slots:
    if s.material and s.material.name.split('.')[0] == 'Prop_Paper':
        s.material = MATS['Prop_SteelBrown']
text_on(d1, 'SECURITY', 0.029, cz, front, MATS['StripInk'], size=0.0062)
# 2) a black plate in a window, white SECURITY, as the stair fob's STAIR A plate
d2 = build_tag('door_security_plate', ('round', D, YT), ('rect', 0.030, 0.010, 0.001, cz), 'Prop_SteelBrown', 'Prop_ChromeSatin', 'strip', 'SECURITY')

for o in [ring, key_door, key_stair] + list(tags.values()) + [d1, d2]:
    o.location = (0, 5, -5)
scene_setup(world_grey=0.105)
sun('key', (0.35, -1.0, 0.75), strength=2.4)
sun('fill', (-0.6, -1.0, 0.1), strength=0.6)
groups = {}
for i, (n, t, k, hole) in enumerate([('door_security_print', d1, key_door, (0, 0.0005, -0.025)), ('door_security_plate', d2, key_door, (0, 0.0005, -0.025))]):
    hook = Vector((i * 0.2, 0.0, 1.0))
    groups[n] = (hook, hang(hook, ring, k, hole, t, tag_scale=1.0, tag_twist=0.0, ring_yaw=150.0, tag_name='hung_' + n))
for n, (hook, objs) in groups.items():
    c = hook + Vector((0, 0, -0.05))
    cam = camera('cam_' + n, c + Vector((0, -1.0, 0)), c, ortho=0.12)
    render(cam, OUT + '/fob_' + n + '.png', 720, 720, show=objs)
    # a 3x close-up of the face alone
    camz = camera('camz_' + n, hook + Vector((0, -1.0, -0.0235)), hook + Vector((0, 0, -0.0235)), ortho=0.05)
    render(camz, OUT + '/fobz_' + n + '.png', 720, 720, show=objs)
for o in list(bpy.data.objects):
    if o.name.startswith('hung_') or o.name.startswith('ring_') or o.name.startswith('key_'):
        if o.name in bpy.data.objects: bpy.data.objects.remove(o, do_unlink=True)

# the cabinet at 1.5 m with Red's picks: SECURITY on hook 8, the STAIR A square on hook 11, 1.5x
cab = import_kit('Kit_KeyCabinet')
wall = bpy.data.objects.new('cab_wall', bpy.data.meshes.new('cab_wall'))
bm = bmesh.new(); bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=2.6); bm.to_mesh(wall.data); bm.free()
bpy.context.scene.collection.objects.link(wall); wall.rotation_euler = (math.radians(90), 0, 0); wall.location = (0.2, 0.0005, 1.5); wall.data.materials.append(MATS['Wall'])
H8 = U(-0.1014, 1.535, 0.0228); H11 = U(-0.2574, 1.535, 0.0228)
eye = Vector((0.1794, -1.5, 1.62))
for n, dt in (('print', d1), ('plate', d2)):
    objs = hang(H8, ring, key_door, (0, 0.0005, -0.025), dt, tag_scale=1.5, ring_yaw=120.0, tag_name='cabd_' + n) + hang(H11, ring, key_stair, (0, 0.0005, -0.0265), tags['stair_rec'], tag_scale=1.5, ring_yaw=120.0, tag_name='cabs_' + n)
    render(camera('cz_' + n, eye, Vector((0.1794, 0.0, 1.47)), vfov=12), OUT + '/cab_red_' + n + '_zoom.png', 1000, 700, show=objs + [cab, wall])
    render(camera('cf_' + n, eye, Vector((0.1794, 0.0, 1.50)), vfov=76), OUT + '/cab_red_' + n + '_full.png', 1600, 900, show=objs + [cab, wall])
    for o in objs:
        for c in list(o.children): bpy.data.objects.remove(c, do_unlink=True)
        bpy.data.objects.remove(o, do_unlink=True)
