import bpy, json, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in dir() else '.')
from lib import reposo
arm = bpy.data.objects['ARM-astronaut']
malla = bpy.data.objects['GEO-astronaut_gameres']
DEST = r"C:/Users/defaultuser0/Documents/Unreal Projects/PrototipAI/Art/Export"
os.makedirs(DEST, exist_ok=True)
# los cuerpos del ragdoll no pueden viajar en el FBX
for o in bpy.data.objects:
    if o.name.startswith('RB-') or o.name.startswith('JNT-') or o.name in ('SUELO-rb', 'VIS-suelo'):
        o.hide_render = True
exp = {}
for accion, fichero in [('A_Death_Knees', 'A_Astronaut_DeathKnees'),
                        ('A_Death_Back', 'A_Astronaut_DeathBack'),
                        ('A_Death_Slump', 'A_Astronaut_DeathSlump')]:
    reposo(arm)
    act = bpy.data.actions[accion]
    arm.animation_data.action = act
    try:
        arm.animation_data.action_slot = act.slots[0]
    except Exception:
        pass
    # el rango sale de la accion, no de una tabla: cada muerte dura lo que
    # tarda la simulacion en asentarse y eso cambia en cada tanda
    ini, fin = int(act.frame_range[0]), int(act.frame_range[1])
    sc = bpy.context.scene
    sc.frame_start, sc.frame_end = ini, fin
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True); malla.select_set(True)
    bpy.context.view_layer.objects.active = arm
    ruta = os.path.join(DEST, fichero + '.fbx')
    bpy.ops.export_scene.fbx(filepath=ruta, use_selection=True,
        object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False, bake_anim=True,
        bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False,
        bake_anim_use_all_actions=False, bake_anim_force_startend_keying=True,
        bake_anim_step=1.0, primary_bone_axis='Y', secondary_bone_axis='X',
        mesh_smooth_type='FACE', apply_unit_scale=True, global_scale=1.0,
        axis_forward='-Z', axis_up='Y')
    exp[fichero] = {'frames': [ini, fin], 'seg': round((fin - ini) / 24.0, 3),
                    'bytes': os.path.getsize(ruta) if os.path.exists(ruta) else 0}
reposo(arm)
arm.animation_data.action = None
print('JSON_START'); print(json.dumps(exp, indent=1)); print('JSON_END')
