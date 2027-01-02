# Exporta el personaje con el esqueleto en CENTIMETROS.
#
# El problema: el exportador FBX de Blender mete el x100 de metros-a-centimetros
# en la transformada del OBJETO armature, y Unreal lo importa como escala 100 del
# hueso root. Medido: pelvis a 0,95 en local con escala de componente 100. Ninguna
# opcion del import lo deshace (convert_scene_unit e import_uniform_scale probadas:
# la segunda multiplica la escala del root, no la hornea).
#
# Con el esqueleto en metros, el generador del physics asset no sirve: filtra por
# Min Bone Size en centimetros contra huesos que miden decimas, y dimensiona las
# capsulas desde vertices que si estan en centimetros. Salian 2 cuerpos, y forzando
# 28 las capsulas envolvian al personaje en medio metro.
#
# La salida: escalar los DATOS x100 aqui, en memoria, y cancelar el x100 del
# exportador con global_scale=0.01. El .blend se queda en metros —es lo correcto
# para Blender, y el rig del retrato y el ragdoll dependen de ello—, asi que las dos
# versiones no pueden divergir: no hay segunda version.
#
#   blender -b CH_Astronaut.blend --python export_cm.py -- malla|todo
import bpy, json, sys, os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in dir() else '.')
from lib import reposo, fcurves_of

K = 100.0
MODO = sys.argv[-1] if '--' in sys.argv else 'todo'
DEST = r"C:/Users/defaultuser0/Documents/Unreal Projects/PrototipAI/Art/Export"
os.makedirs(DEST, exist_ok=True)

arm = bpy.data.objects['ARM-astronaut']
malla = bpy.data.objects['GEO-astronaut_gameres']

# Los cuerpos del ragdoll y el suelo de la simulacion no pueden viajar en el FBX.
for o in bpy.data.objects:
    if o.name.startswith('RB-') or o.name.startswith('JNT-') or o.name in ('SUELO-rb', 'VIS-suelo'):
        o.hide_render = True

reposo(arm)
if arm.animation_data:
    arm.animation_data.action = None

# --- 1. los huesos ---------------------------------------------------------
# Los huesos conectados comparten punto: mover un hijo arrastra la cola del padre,
# asi que escalar en sitio multiplica una vez por nivel de profundidad (medido:
# spine_03 salia a 12800 en vez de 128). Se toma la foto, se desconecta, se escribe
# todo y se reconecta.
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode='EDIT')
eb = arm.data.edit_bones
foto = {b.name: (b.head.copy(), b.tail.copy(), b.roll, b.use_connect) for b in eb}
for b in eb:
    b.use_connect = False
for b in eb:
    h, t, r, _ = foto[b.name]
    b.head = h * K
    b.tail = t * K
    b.roll = r
for b in eb:
    b.use_connect = foto[b.name][3]
bpy.ops.object.mode_set(mode='OBJECT')

# --- 2. los vertices -------------------------------------------------------
for v in malla.data.vertices:
    v.co = v.co * K
malla.data.update()

# --- 3. las curvas de posicion --------------------------------------------
# pose_bone.location va en unidades del armature, asi que con el reposo x100 las
# claves viejas moverian la centesima parte. Las rotaciones no se tocan: son
# invariantes a la escala.
curvas = 0
for act in bpy.data.actions:
    for fc in fcurves_of(act):
        if not fc.data_path.endswith('.location') and fc.data_path != 'location':
            continue
        curvas += 1
        for kp in fc.keyframe_points:
            kp.co.y *= K
            kp.handle_left.y *= K
            kp.handle_right.y *= K

FLAGS = dict(use_selection=True, object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False,
             bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False,
             bake_anim_use_all_actions=False, bake_anim_force_startend_keying=True,
             bake_anim_step=1.0, primary_bone_axis='Y', secondary_bone_axis='X',
             mesh_smooth_type='FACE', apply_unit_scale=True, global_scale=0.01,
             apply_scale_options='FBX_SCALE_NONE', axis_forward='-Z', axis_up='Y')


def exportar(fichero, accion=None):
    reposo(arm)
    if accion is None:
        if arm.animation_data:
            arm.animation_data.action = None
        ini = fin = 1
    else:
        act = bpy.data.actions[accion]
        if arm.animation_data is None:
            arm.animation_data_create()
        arm.animation_data.action = act
        try:
            arm.animation_data.action_slot = act.slots[0]
        except Exception:
            pass
        ini, fin = int(act.frame_range[0]), int(act.frame_range[1])
    sc = bpy.context.scene
    sc.frame_start, sc.frame_end = ini, fin
    sc.frame_set(ini)
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    malla.select_set(True)
    bpy.context.view_layer.objects.active = arm
    ruta = os.path.join(DEST, fichero + '.fbx')
    bpy.ops.export_scene.fbx(filepath=ruta, bake_anim=(accion is not None), **FLAGS)
    return {'frames': [ini, fin], 'bytes': os.path.getsize(ruta) if os.path.exists(ruta) else 0}


ACCIONES = [
    ('A_Idle', 'A_Astronaut_Idle'), ('A_Walk', 'A_Astronaut_Walk'), ('A_Run', 'A_Astronaut_Run'),
    ('A_Jump', 'A_Astronaut_Jump'), ('A_JumpStart', 'A_Astronaut_JumpStart'),
    ('A_JumpLoop', 'A_Astronaut_JumpLoop'), ('A_JumpLand', 'A_Astronaut_JumpLand'),
    ('A_Crouch', 'A_Astronaut_Crouch'), ('A_CrouchIdle', 'A_Astronaut_CrouchIdle'),
    ('A_Draw', 'A_Astronaut_Draw'), ('A_Holster', 'A_Astronaut_Holster'), ('A_Aim', 'A_Astronaut_Aim'),
    ('A_Fire', 'A_Astronaut_Fire'), ('A_Hit', 'A_Astronaut_Hit'), ('A_Alert', 'A_Astronaut_Alert'),
    ('A_Death_Knees', 'A_Astronaut_DeathKnees'), ('A_Death_Back', 'A_Astronaut_DeathBack'),
    ('A_Death_Slump', 'A_Astronaut_DeathSlump'),
    ('A_AimRifle', 'A_Astronaut_AimRifle'), ('A_AimSMG', 'A_Astronaut_AimSMG'),
    ('A_AimHeavy', 'A_Astronaut_AimHeavy'), ('A_Sprint', 'A_Astronaut_Sprint'),
    ('A_StrafeL', 'A_Astronaut_StrafeL'), ('A_StrafeR', 'A_Astronaut_StrafeR'),
    ('A_WalkBack', 'A_Astronaut_WalkBack'), ('A_Dash', 'A_Astronaut_Dash'),
    ('A_Reload', 'A_Astronaut_Reload'),
]

# 'poses' exporta solo las guardias por arma, sin la malla: reexportar las 18
# y el personaje entero para tres acciones nuevas cuesta minutos y no cambia nada.
SOLO_POSES = ('A_AimRifle', 'A_AimSMG', 'A_AimHeavy', 'A_Sprint')
# 'guardia' reexporta solo las tres que tocan el apoyo a dos manos.
SOLO_GUARDIA = ('A_Aim', 'A_Draw', 'A_Holster')
# 'sprint' reexporta solo el ciclo de carrera rapida.
SOLO_SPRINT = ('A_Sprint',)
# 'manos' reexporta las cuatro guardias tras cerrar los dedos sobre el arma.
SOLO_MANOS = ('A_Aim', 'A_AimRifle', 'A_AimSMG', 'A_AimHeavy')
# 'direccional' exporta solo lo nuevo: andar de lado y atras, el dash y la recarga.
SOLO_DIRECCIONAL = ('A_StrafeL', 'A_StrafeR', 'A_WalkBack', 'A_Dash', 'A_Reload')
SIN_MALLA = ('poses', 'guardia', 'sprint', 'manos', 'direccional')

res = {'curvas_de_posicion_escaladas': curvas,
       'comprobacion_cm': {n: round(arm.data.bones[n].head_local.z, 2)
                           for n in ['pelvis', 'spine_03', 'head', 'foot_r']}}
if MODO not in SIN_MALLA:
    res['SK_Astronaut'] = exportar('SK_Astronaut')
if MODO != 'malla':
    for accion, fichero in ACCIONES:
        if MODO == 'poses' and accion not in SOLO_POSES:
            continue
        if MODO == 'guardia' and accion not in SOLO_GUARDIA:
            continue
        if MODO == 'sprint' and accion not in SOLO_SPRINT:
            continue
        if MODO == 'manos' and accion not in SOLO_MANOS:
            continue
        if MODO == 'direccional' and accion not in SOLO_DIRECCIONAL:
            continue
        if accion not in bpy.data.actions:
            res[fichero] = 'FALTA LA ACCION'
            continue
        res[fichero] = exportar(fichero, accion)

print('RESULTADO_JSON' + json.dumps(res))
