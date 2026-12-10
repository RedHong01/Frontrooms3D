exec(open('/private/tmp/claude-501/s/449665369366/scratchpad/door_face/df_common.py').read())

exec(open('/private/tmp/claude-501/s/449665369366/scratchpad/door_face/df_tags.py').read())

# library objects out of the way
for o in [ring, key_door, key_stair] + list(tags.values()):
    o.location = (0, 5, -5)

scene_setup(world_grey=0.105)
bpy.context.scene.view_settings.exposure = 0.0
back = None
order = ['door_today', 'door_rec', 'door_token', 'door_B', 'stair_today', 'stair_rec', 'stair_long', 'stair_token']
groups = {}
for i, n in enumerate(order):
    hook = Vector((i * 0.2, 0.0, 1.0))
    kind = 'door' if n.startswith('door') else 'stair'
    k, hole = keys[kind]
    groups[n] = (hook, hang(hook, ring, k, hole, tags[n], tag_scale=1.0, tag_twist=0.0, ring_yaw=150.0, tag_name='hung_' + n))

sun('key', (0.35, -1.0, 0.75), strength=2.4)
sun('fill', (-0.6, -1.0, 0.1), strength=0.6)

for n in order:
    hook, objs = groups[n]
    centre = hook + Vector((0, 0, -0.05))
    cam = camera('cam_' + n, centre + Vector((0, -1.0, 0)), centre, ortho=0.12)
    render(cam, OUT + '/fob_' + n + '.png', 720, 720, show=objs)
