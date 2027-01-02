# -*- coding: utf-8 -*-
"""Genera A_Sprint a partir de A_Run.

No se anima de cero: se ESCALA la amplitud de A_Run, que es lo que el proyecto
ya hizo para quitar el encorvado. Asi el ritmo y el cierre del ciclo se
conservan por construccion, y solo cambia la zancada.

Un sprint no es correr mas deprisa: es zancada mas larga, codo mas cerrado y
mas inclinacion. La velocidad que representa el clip se MIDE al final
(separacion maxima entre pies / duracion del ciclo), como se midio la de
A_Walk (105 cm/s) y A_Run (146).

  blender CH_Astronaut.blend --background --python Art/Scripts/sprint.py
"""
import bpy, json, math, os, sys
from mathutils import Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from lib import fcurves_of, channelbag_for, reposo

ARM = bpy.data.objects['ARM-astronaut']
MALLA = bpy.data.objects['GEO-astronaut_gameres']

ORIGEN = 'A_Run'
NUEVA = 'A_Sprint'

# Cuanto se agranda cada cosa respecto a correr. Las piernas mandan: son las
# que fijan la zancada y por tanto la velocidad que el clip representa.
GANANCIA = {
    'thigh_l': 1.55, 'thigh_r': 1.55,
    'calf_l': 1.22, 'calf_r': 1.22,
    'upperarm_l': 1.75, 'upperarm_r': 1.75,
    'lowerarm_l': 1.40, 'lowerarm_r': 1.40,
}
# Inclinacion extra hacia delante, en grados, sumada al reposo de la curva.
# Correr ya va a 14,5 grados de columna; un sprint pide algo mas, pero no los
# 30 que tenia antes de corregirse, que era postura de velocista.
INCLINACION = {'spine_01': 6.0, 'spine_02': 4.0, 'neck_01': -5.5}

res = {}
src = bpy.data.actions[ORIGEN]
if NUEVA in bpy.data.actions:
    bpy.data.actions.remove(bpy.data.actions[NUEVA])
act = src.copy()
act.name = NUEVA
act.use_fake_user = True        # sin usuario falso, Blender la purga al guardar

ini, fin = int(src.frame_range[0]), int(src.frame_range[1])
# A_Run son 24 fotogramas MAS la clave de cierre en el 25, que vale lo que el
# 1. El ciclo dura 24; el 25 no cuenta para la duracion ni se exporta.
CICLO = fin - ini
res['rango'] = [ini, fin]
res['fotogramas_del_ciclo'] = CICLO

cambiadas = 0
for fc in fcurves_of(act):
    dp = fc.data_path
    if not dp.startswith('pose.bones['):
        continue
    hueso = dp.split('"')[1]
    if dp.endswith('rotation_euler'):
        if hueso in GANANCIA and fc.array_index == 0:
            # Se escala alrededor de la MEDIA del ciclo, no de cero: escalar
            # sobre cero movería también la pose de reposo del hueso.
            vals = [kp.co.y for kp in fc.keyframe_points]
            medio = sum(vals) / len(vals)
            g = GANANCIA[hueso]
            for kp in fc.keyframe_points:
                kp.co.y = medio + (kp.co.y - medio) * g
                kp.handle_left.y = medio + (kp.handle_left.y - medio) * g
                kp.handle_right.y = medio + (kp.handle_right.y - medio) * g
            cambiadas += 1
        elif hueso in GANANCIA and fc.array_index == 2:
            g = 1.0 + (GANANCIA[hueso] - 1.0) * 0.8
            vals = [kp.co.y for kp in fc.keyframe_points]
            medio = sum(vals) / len(vals)
            for kp in fc.keyframe_points:
                kp.co.y = medio + (kp.co.y - medio) * g
                kp.handle_left.y = medio + (kp.handle_left.y - medio) * g
                kp.handle_right.y = medio + (kp.handle_right.y - medio) * g
            cambiadas += 1
        elif hueso in INCLINACION and fc.array_index == 0:
            # Aqui si se SUMA: la inclinacion es un desplazamiento de la pose
            # entera, no una amplitud. Solo sobre huesos que ya tienen curva:
            # crear una donde no la habia mete una pose nueva.
            d = math.radians(INCLINACION[hueso])
            for kp in fc.keyframe_points:
                kp.co.y += d
                kp.handle_left.y += d
                kp.handle_right.y += d
            cambiadas += 1
res['curvas_tocadas'] = cambiadas

# --- plantar los pies ---------------------------------------------------------
# Alargar la zancada mete los pies bajo el suelo. Se mide el vertice mas bajo
# en cada fotograma y se compensa la altura de la pelvis, iterando: es el mismo
# metodo con el que se plantaron las seis acciones originales.
reposo(ARM)
ARM.animation_data_create()
ARM.animation_data.action = act
try:
    ARM.animation_data.action_slot = act.slots[0]
except Exception:
    pass

dep = bpy.context.evaluated_depsgraph_get()

def suela(f):
    bpy.context.scene.frame_set(f)
    bpy.context.view_layer.update()
    ob = MALLA.evaluated_get(bpy.context.evaluated_depsgraph_get())
    m = ob.to_mesh()
    mw = MALLA.matrix_world
    z = min((mw @ v.co).z for v in m.vertices)
    ob.to_mesh_clear()
    return z

pelvis = ARM.pose.bones['pelvis']
slot, cb = channelbag_for(act, ARM)

# Cual de los tres ejes de 'location' de la pelvis sube en el MUNDO. No es la
# Z: location de un hueso va en ejes del hueso, y el de la pelvis apunta hacia
# arriba por su eje Y. Se mide en vez de suponerlo.
bpy.context.scene.frame_set(ini)
bpy.context.view_layer.update()
base = suela(ini)
EJE, FACTOR = 2, 1.0
mejor = 0.0
for i in range(3):
    v = [0.0, 0.0, 0.0]; v[i] = 0.1
    pelvis.location = v
    bpy.context.view_layer.update()
    dz = suela(ini) - base
    if abs(dz) > abs(mejor):
        EJE, mejor, FACTOR = i, dz, 0.1 / dz if abs(dz) > 1e-9 else 1.0
    pelvis.location = (0.0, 0.0, 0.0)
bpy.context.view_layer.update()
res['eje_de_subida'] = EJE
res['unidades_por_metro'] = round(FACTOR, 4)

res['curvas_pelvis_location'] = [fc.array_index for fc in fcurves_of(act) if fc.data_path == 'pose.bones["pelvis"].location']

def curva_pelvis(idx):
    # La que de verdad se evalua es la que enumera fcurves_of, no la que
    # devuelve cb.fcurves: con las ganancias de sprint el pie se hundia 1,6 cm
    # y el plantado no corregia nada, porque escribia en otro objeto. El
    # propio script lo delataba con mismo_objeto=False.
    for fc in fcurves_of(act):
        if fc.data_path == 'pose.bones["pelvis"].location' and fc.array_index == idx:
            return fc
    # Solo en la bolsa de canales ENLAZADA al slot que el armature usa.
    # fcurves_of recorre todas las capas y bolsas de la accion, y escribir en
    # una que no es la enlazada no mueve nada: las claves entran y la pose no
    # cambia, que es exactamente lo que pasaba.
    for fc in cb.fcurves:
        if fc.data_path == 'pose.bones["pelvis"].location' and fc.array_index == idx:
            return fc
    return cb.fcurves.new('pose.bones["pelvis"].location', index=idx)

antes = [round(suela(f) * 100, 2) for f in range(ini, fin + 1)]
fcz = curva_pelvis(EJE)
for _ in range(4):
    # Primero se MIDE toda la vuelta y luego se escribe: escribir mientras se
    # mide deja la pasada a medias leyendo una curva que ya cambio.
    faltan = {}
    for f in range(ini, fin + 1):
        z = suela(f)
        if z < -1e-4:
            faltan[f] = z
    res.setdefault('hundidos_por_pasada', []).append(len(faltan))
    if not faltan:
        break
    for f, z in faltan.items():
        # Ojo: options REPLACE solo sustituye una clave que YA exista, y en
        # los fotogramas sin clave no hace nada; con FAST se inserta.
        # El valor que ya tenia la curva ahi: A_Run lleva su propio balanceo de
        # pelvis y poner 0 lo borraria. fc.evaluate da el valor interpolado
        # exista o no clave en ese fotograma.
        fcz.keyframe_points.insert(f, fcz.evaluate(f) - z * FACTOR, options={'FAST'})
    fcz.update()
    # La clave de cierre tiene que seguir valiendo lo que la primera.
    fcz.keyframe_points.insert(fin, fcz.evaluate(ini), options={'FAST'})
    fcz.update()
bpy.context.scene.frame_set(17)
bpy.context.view_layer.update()
res['pelvis_loc_en_17'] = [round(v, 4) for v in ARM.pose.bones['pelvis'].location]
res['claves_pelvis_tras_plantar'] = len(fcz.keyframe_points)
res['curva_en_uso'] = fcz.data_path + ':' + str(fcz.array_index)
res['mismo_objeto'] = any(fc is fcz for fc in fcurves_of(act))
despues = [round(suela(f) * 100, 2) for f in range(ini, fin + 1)]
res['suela_antes'] = antes
res['suela_despues'] = despues
res['suela_min_antes_cm'] = min(antes)
res['suela_min_despues_cm'] = min(despues)

# --- que velocidad representa -------------------------------------------------
#
# La zancada se mide con la MISMA funcion en A_Run y en A_Sprint y se usa la
# razon: el valor absoluto depende de como se mida (aqui, distancia 3D entre
# las puntas de los pies), y lo que hace falta es situar la muestra nueva en
# el BlendSpace respecto a las que ya estan, no un numero suelto.
RUN_DOC = 146.0          # cm/s que representa A_Run, segun CLAUDE.md


def zancada(accion):
    reposo(ARM)
    ARM.animation_data.action = accion
    try:
        ARM.animation_data.action_slot = accion.slots[0]
    except Exception:
        pass
    a0, b0 = int(accion.frame_range[0]), int(accion.frame_range[1])
    m = 0.0
    for f in range(a0, b0):
        bpy.context.scene.frame_set(f)
        bpy.context.view_layer.update()
        m = max(m, ((ARM.matrix_world @ ARM.pose.bones['ball_l'].head) -
                    (ARM.matrix_world @ ARM.pose.bones['ball_r'].head)).length)
    return m * 100.0


z_run = zancada(src)
z_spr = zancada(act)
res['zancada_run_cm'] = round(z_run, 1)
res['zancada_sprint_cm'] = round(z_spr, 1)
res['razon'] = round(z_spr / z_run, 3)
res['velocidad_representada_cm_s'] = round(RUN_DOC * z_spr / z_run, 1)

sep = 0.0
for f in range(ini, fin):
    bpy.context.scene.frame_set(f)
    bpy.context.view_layer.update()
    a = (ARM.matrix_world @ ARM.pose.bones['ball_l'].head)
    b = (ARM.matrix_world @ ARM.pose.bones['ball_r'].head)
    sep = max(sep, (a - b).length)
ciclo = CICLO / 24.0
res['zancada_cm'] = round(sep * 100, 1)
res['ciclo_s'] = round(ciclo, 3)
res['velocidad_cm_s'] = round(sep * 100 / ciclo, 1)

# Cierre del ciclo: el fotograma N+1 tiene que valer lo que el 1.
def pose_en(f):
    bpy.context.scene.frame_set(f)
    bpy.context.view_layer.update()
    return {pb.name: pb.matrix.copy() for pb in ARM.pose.bones}
# El cierre se mide contra la clave de cierre (fin), no contra fin+1, que ya
# esta fuera de la accion y solo repite la ultima clave.
p1, pn = pose_en(ini), pose_en(fin)
dif = max((p1[k].translation - pn[k].translation).length for k in p1)
res['cierre_mm'] = round(dif * 1000, 3)

reposo(ARM)
ARM.animation_data.action = None
bpy.ops.wm.save_mainfile()
res['guardado'] = True
print('JSON_START'); print(json.dumps(res, indent=1)); print('JSON_END')
