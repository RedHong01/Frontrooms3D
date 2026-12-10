build_mats()
MATS['Stair_DoorFrameInside'] = MATS['Stair_DoorFrame']
MATS['Prop_Rubber'] = MATS['Prop_PlasticBlack']
MATS['Prop_KickPlate630'] = MATS['Prop_StainlessSatin']
MATS['Prop_Stainless630'] = MATS['Prop_StainlessSatin']
for s in ('Stair_DoorSteel', 'Stair_DoorFrame', 'Prop_SteelBrown', 'Prop_ChromeSatin', 'Prop_Paper'):
    kitlib.register_slot(s)
kc.register_slots()

ring = import_kit('Kit_KeyRing')
key_door = import_kit('Kit_Key_RoundBow')
key_stair = import_kit('Kit_Key_Zone_Nickel')
tag_round_white = import_kit('Kit_KeyTag_Round_White')
tag_long_white = import_kit('Kit_KeyTag_Long_White')
for s in tag_long_white.material_slots:
    if s.material and s.material.name.split('.')[0] == 'Prop_KeyTagNo':
        s.material = MATS['KeyTagNo_Stair']

YT = -0.0045
tags = {
    'door_today': tag_round_white,
    'door_rec': build_tag('door_rec', ('round', 0.038, YT), ('rect', 0.0045, 0.025, 0.001, YT - 0.019), 'Prop_SteelBrown', 'Prop_ChromeSatin', 'paper'),
    'door_token': build_tag('door_token', ('round', 0.038, YT), ('round', 0.026, YT - 0.019), 'Prop_SteelBrown', 'Prop_ChromeSatin', 'token'),
    'door_B': build_tag('door_B', ('rect', 0.0127, 0.0635, 0.002, YT), ('rect', 0.004, 0.050, 0.001, YT - 0.03175), 'Prop_SteelBrown', None, 'paper'),
    'stair_today': tag_long_white,
    'stair_rec': build_tag('stair_rec', ('rect', 0.038, 0.038, 0.003, YT), ('rect', 0.024, 0.024, 0.001, YT - 0.019), 'Stair_DoorSteel', 'Stair_DoorFrame', 'stairA'),
    'stair_long': build_tag('stair_long', ('rect', 0.076, 0.022, 0.005, YT), ('rect', 0.050, 0.014, 0.0015, YT - 0.011), 'Stair_DoorSteel', 'Stair_DoorFrame', 'strip', 'STAIR A'),
    'stair_token': build_tag('stair_token', ('rect', 0.038, 0.038, 0.003, YT), ('rect', 0.024, 0.024, 0.001, YT - 0.019), 'Stair_DoorSteel', 'Stair_DoorFrame', 'token'),
}
keys = {'door': (key_door, (0, 0.0005, -0.025)), 'stair': (key_stair, (0, 0.0005, -0.0265))}

