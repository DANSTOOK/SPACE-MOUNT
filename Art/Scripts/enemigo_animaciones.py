# Tres animaciones de combate para el enemigo, construidas SOBRE la pose de
# guardia que ya resolvio dos_manos.py. Partir de la guardia y volver a ella es
# lo que permite que se reproduzcan como montaje encima de la capa de guardia
# sin que el brazo pegue un salto al entrar ni al salir.
#
# Ejes, medidos en tandas anteriores y anotados en CLAUDE.md:
#   upperarm  X = aduccion (negativo pega el brazo al cuerpo)
#             Z = balanceo adelante/atras, ESPEJADO entre lados
#   lowerarm  Z = flexion del codo
#   spine_*   X = flexion de la columna
import bpy, json, sys, os, math
sys.path.insert(0, r"C:/Users/defaultuser0/Documents/Unreal Projects/PrototipAI/Art/Scripts")
from lib import reposo, channelbag_for, fcurves_of

arm = bpy.data.objects['ARM-astronaut']
malla = bpy.data.objects['GEO-astronaut_gameres']
DEST = r"C:/Users/defaultuser0/Documents/Unreal Projects/PrototipAI/Art/Export"
os.makedirs(DEST, exist_ok=True)
res = {}

# --- 1. Leer la pose de guardia EVALUANDO A_Aim, no reescribiendola a mano ---
guardia_act = bpy.data.actions['A_Aim']
reposo(arm)
arm.animation_data.action = guardia_act
try:
    arm.animation_data.action_slot = guardia_act.slots[0]
except Exception:
    pass
sc = bpy.context.scene
sc.frame_set(1)
bpy.context.view_layer.update()

GUARDIA = {}
for pb in arm.pose.bones:
    e = pb.rotation_euler
    GUARDIA[pb.name] = (e.x, e.y, e.z)
res['huesos_en_guardia'] = sum(1 for v in GUARDIA.values() if any(abs(c) > 1e-6 for c in v))

R = math.radians

def construir(nombre, n_frames, deltas):
    """deltas: {hueso: [(frame, dx, dy, dz) en grados]}. Todo relativo a la
    guardia, asi que el fotograma 1 y el ultimo valen la guardia exacta."""
    if nombre in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions[nombre])
    act = bpy.data.actions.new(nombre)
    act.use_fake_user = True  # sin esto la accion se purga al guardar
    slot, cb = channelbag_for(act, arm)

    # Todo hueso que la guardia toca necesita sus tres curvas, o al reproducirse
    # el montaje los canales que falten se quedan en el reposo del rig y el
    # brazo se descuelga.
    huesos = set(h for h in GUARDIA if any(abs(c) > 1e-6 for c in GUARDIA[h]))
    huesos |= set(deltas.keys())

    for hueso in sorted(huesos):
        base = GUARDIA.get(hueso, (0.0, 0.0, 0.0))
        ruta = 'pose.bones["%s"].rotation_euler' % hueso
        claves = deltas.get(hueso, [])
        # el cierre: el ultimo fotograma vuelve a la guardia
        marcas = {1: (0.0, 0.0, 0.0), n_frames: (0.0, 0.0, 0.0)}
        for (f, dx, dy, dz) in claves:
            marcas[f] = (dx, dy, dz)
        for eje in range(3):
            fc = cb.fcurves.new(ruta, index=eje)
            for f in sorted(marcas):
                fc.keyframe_points.insert(f, base[eje] + R(marcas[f][eje]))
            for kp in fc.keyframe_points:
                kp.interpolation = 'BEZIER'
            fc.update()
    return act

# --- 2. El retroceso del disparo ---
# El arma patea hacia arriba y atras y vuelve. Dos fotogramas de golpe y seis
# de recuperacion: el golpe tiene que ser mas rapido que la vuelta o se lee
# como un saludo en vez de como un disparo.
A_FIRE = construir('A_Fire', 9, {
    'upperarm_r': [(3, 6.0, 0.0, -7.0), (5, 2.5, 0.0, -3.0)],
    'lowerarm_r': [(3, 0.0, 0.0, 14.0), (5, 0.0, 0.0, 6.0)],
    'spine_03':   [(3, -4.0, 0.0, 0.0), (5, -1.5, 0.0, 0.0)],
    'head':       [(3, -2.0, 0.0, 0.0), (5, -0.5, 0.0, 0.0)],
})

# --- 3. El respingo al recibir un impacto ---
# La columna se va hacia atras y los hombros suben; la cabeza llega un
# fotograma TARDE, que es lo que da la sensacion de latigazo.
A_HIT = construir('A_Hit', 13, {
    'spine_01':   [(3, -7.0, 0.0, 0.0), (6, -3.0, 0.0, 0.0), (9, -1.0, 0.0, 0.0)],
    'spine_02':   [(3, -6.0, 0.0, 4.0), (6, -2.5, 0.0, 1.5)],
    'spine_03':   [(3, -5.0, 0.0, 5.0), (6, -2.0, 0.0, 2.0)],
    'head':       [(4, -9.0, 0.0, 7.0), (7, -3.0, 0.0, 2.0)],
    'upperarm_r': [(3, 9.0, 0.0, 5.0), (7, 3.0, 0.0, 2.0)],
    'upperarm_l': [(3, 9.0, 0.0, -5.0), (7, 3.0, 0.0, -2.0)],
    'clavicle_r': [(3, 0.0, 0.0, -5.0), (7, 0.0, 0.0, -2.0)],
    'clavicle_l': [(3, 0.0, 0.0, 5.0), (7, 0.0, 0.0, 2.0)],
})

# --- 4. El momento en que te ve ---
# Se yergue y gira la cabeza hacia ti. Mas lenta que las otras dos: esta se
# tiene que leer como una decision, no como un reflejo.
A_ALERT = construir('A_Alert', 17, {
    'spine_01':   [(6, 4.0, 0.0, 0.0), (12, 3.0, 0.0, 0.0)],
    'spine_02':   [(6, 3.0, 0.0, -3.0), (12, 2.0, 0.0, -2.0)],
    'head':       [(5, 3.0, 0.0, -14.0), (9, 2.0, 0.0, -10.0), (13, 1.0, 0.0, -4.0)],
    'upperarm_r': [(7, -5.0, 0.0, 4.0), (13, -2.0, 0.0, 1.5)],
    'lowerarm_r': [(7, 0.0, 0.0, 10.0), (13, 0.0, 0.0, 4.0)],
})

# --- 5. Medir, no fiarse: cuanto se mueve la muneca y si el ciclo cierra ---
def medir(act, n):
    reposo(arm)
    arm.animation_data.action = act
    try:
        arm.animation_data.action_slot = act.slots[0]
    except Exception:
        pass
    pos = []
    for f in range(1, n + 1):
        sc.frame_set(f)
        bpy.context.view_layer.update()
        pos.append(arm.matrix_world @ arm.pose.bones['hand_r'].head.copy())
    desvio_cierre = (pos[-1] - pos[0]).length * 100.0
    recorrido = max((p - pos[0]).length for p in pos) * 100.0
    return {'frames': n, 'seg': round(n / 24.0, 3),
            'recorrido_muneca_cm': round(recorrido, 2),
            'desvio_primer_ultimo_cm': round(desvio_cierre, 3)}

res['A_Fire'] = medir(A_FIRE, 9)
res['A_Hit'] = medir(A_HIT, 13)
res['A_Alert'] = medir(A_ALERT, 17)

# --- 6. Exportar ---
for o in bpy.data.objects:
    if o.name.startswith('RB-') or o.name.startswith('JNT-') or o.name in ('SUELO-rb', 'VIS-suelo'):
        o.hide_render = True

for accion, fichero, n in [('A_Fire', 'A_Astronaut_Fire', 9),
                           ('A_Hit', 'A_Astronaut_Hit', 13),
                           ('A_Alert', 'A_Astronaut_Alert', 17)]:
    reposo(arm)
    act = bpy.data.actions[accion]
    arm.animation_data.action = act
    try:
        arm.animation_data.action_slot = act.slots[0]
    except Exception:
        pass
    sc.frame_start, sc.frame_end = 1, n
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
    res[fichero + '_bytes'] = os.path.getsize(ruta) if os.path.exists(ruta) else 0

reposo(arm)
arm.animation_data.action = None
bpy.ops.wm.save_mainfile()
print('JSON_START'); print(json.dumps(res, indent=1)); print('JSON_END')
