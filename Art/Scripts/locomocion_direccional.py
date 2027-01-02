# -*- coding: utf-8 -*-
"""Genera las animaciones que le faltaban a la locomocion y al combate.

  A_StrafeL / A_StrafeR  andar de lado, ciclicas
  A_WalkBack             andar hacia atras, ciclica
  A_Dash                 el impulso de la mochila, cuerpo entero, una pasada
  A_Reload               purgar el calor del arma, sobre la pose de guardia

Ninguna se escribe a ojo. Las tres de andar SALEN DE A_Walk escalando y
desfasando sus curvas, que es lo que el proyecto ya hizo con A_Sprint: asi el
ritmo y el cierre del ciclo se conservan por construccion. Las dos de combate
se construyen como deltas sobre una pose base, con el primer y el ultimo
fotograma a delta cero, que es lo que hace que el montaje entre y salga sin
salto (el metodo de enemigo_animaciones.py).

Y LOS EJES SE MIDEN, no se deducen: rotando cada hueso y viendo adonde se
mueve su punta. El proyecto ya se ha equivocado una vez suponiendo que el
balanceo del brazo estaba espejado, y costo una tanda entera.

  blender CH_Astronaut.blend --background --python Art/Scripts/locomocion_direccional.py
"""
import bpy, json, math, os, sys
from mathutils import Vector, Matrix, Euler

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from lib import fcurves_of, channelbag_for, reposo

ARM = bpy.data.objects['ARM-astronaut']
res = {}


# ---------------------------------------------------------------- utilidades
def curvas_por_hueso(act):
    """{hueso: {indice: fcurve}} de las curvas de rotacion euler."""
    out = {}
    for fc in fcurves_of(act):
        dp = fc.data_path
        if not dp.startswith('pose.bones[') or not dp.endswith('rotation_euler'):
            continue
        out.setdefault(dp.split('"')[1], {})[fc.array_index] = fc
    return out


def desplazar(act, hueso, eje, grados, ini, fin):
    """Suma un desplazamiento CONSTANTE a una curva, creandola si no existe.

    Se toma una foto de los valores ANTES de escribir nada. Leyendo la curva
    dentro del bucle, fc.evaluate(f) sobre una curva que se esta construyendo
    devuelve la ultima clave escrita, asi que el desplazamiento se suma una
    vez por fotograma: 32 veces en un ciclo de andar. Salieron 128 grados de
    desajuste en el cierre, y no dio ningun error.
    """
    slot, cb = channelbag_for(act, ARM)
    dp = 'pose.bones["%s"].rotation_euler' % hueso
    fc = cb.fcurves.find(dp, index=eje)
    foto = {}
    if fc is None:
        fc = cb.fcurves.new(dp, index=eje)
    else:
        foto = {f: fc.evaluate(f) for f in range(ini, fin + 1)}
    for f in range(ini, fin + 1):
        fc.keyframe_points.insert(f, foto.get(f, 0.0) + math.radians(grados), options={'FAST'})
    fc.update()


def escalar_alrededor_media(fc, g):
    vals = [kp.co.y for kp in fc.keyframe_points]
    if not vals:
        return
    m = sum(vals) / len(vals)
    for kp in fc.keyframe_points:
        kp.co.y = m + (kp.co.y - m) * g
        kp.handle_left.y = m + (kp.handle_left.y - m) * g
        kp.handle_right.y = m + (kp.handle_right.y - m) * g


def sumar_seno(act, hueso, eje, amp_grados, fase, ini, fin):
    """Anade un seno de un ciclo exacto. Cierra por construccion: sin(2pi)=sin(0)."""
    slot, cb = channelbag_for(act, ARM)
    dp = 'pose.bones["%s"].rotation_euler' % hueso
    fc = cb.fcurves.find(dp, index=eje) or cb.fcurves.new(dp, index=eje)
    ciclo = fin - ini
    base = {}
    for kp in fc.keyframe_points:
        base[round(kp.co.x)] = kp.co.y
    for f in range(ini, fin + 1):
        t = (f - ini) / float(ciclo)
        v = base.get(f, 0.0) + math.radians(amp_grados) * math.sin(2.0 * math.pi * t + fase)
        fc.keyframe_points.insert(f, v, options={'FAST'})
    fc.update()


def cerrar_ciclo(act, ini, fin):
    """Clave en fin+1 con el valor del ini. Sin esto el bucle pega un tiron."""
    for fc in fcurves_of(act):
        if not fc.keyframe_points:
            continue
        v0 = fc.evaluate(ini)
        fc.keyframe_points.insert(fin + 1, v0, options={'FAST'})
        fc.update()


def nueva_desde(origen, nombre):
    if nombre in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions[nombre])
    a = bpy.data.actions[origen].copy()
    a.name = nombre
    a.use_fake_user = True      # sin esto Blender la purga al guardar
    return a


# ------------------------------------------------- 1. medir los ejes de verdad
def medir_eje(hueso, hijo):
    """Que eje del hueso mueve su punta hacia donde, en el mundo."""
    reposo(ARM)
    bpy.context.view_layer.update()
    pb = ARM.pose.bones[hueso]
    p0 = ARM.matrix_world @ ARM.pose.bones[hijo].head.copy()
    out = {}
    for eje, nom in ((0, 'X'), (1, 'Y'), (2, 'Z')):
        reposo(ARM)
        e = [0.0, 0.0, 0.0]
        e[eje] = math.radians(25.0)
        pb.rotation_mode = 'XYZ'
        pb.rotation_euler = Euler(e, 'XYZ')
        bpy.context.view_layer.update()
        p1 = ARM.matrix_world @ ARM.pose.bones[hijo].head.copy()
        d = p1 - p0
        out[nom] = [round(d.x * 100, 2), round(d.y * 100, 2), round(d.z * 100, 2)]
    reposo(ARM)
    bpy.context.view_layer.update()
    return out


res['eje_thigh_l'] = medir_eje('thigh_l', 'calf_l')
res['eje_spine_01'] = medir_eje('spine_01', 'spine_02')

# El personaje mira a -Y (medido en su dia por la direccion de ball_l), asi que
# el lateral es X. Se elige el eje cuyo giro mueve mas la rodilla en X.
def eje_lateral(m):
    return max(((abs(v[0]), k) for k, v in m.items()))[1]

EJE_ABD = {'X': 0, 'Y': 1, 'Z': 2}[eje_lateral(res['eje_thigh_l'])]
EJE_INC = {'X': 0, 'Y': 1, 'Z': 2}[eje_lateral(res['eje_spine_01'])]
res['eje_abduccion_pierna'] = eje_lateral(res['eje_thigh_l'])
res['eje_inclinacion_lateral'] = eje_lateral(res['eje_spine_01'])

# El signo tambien se mide: +25 grados en ese eje, ¿la rodilla va a +X o a -X?
SIGNO_ABD = 1.0 if res['eje_thigh_l'][res['eje_abduccion_pierna']][0] > 0 else -1.0
res['signo_abduccion'] = SIGNO_ABD


# ------------------------------------------------------- 2. andar de lado
WALK = bpy.data.actions['A_Walk']
WINI, WFIN = int(WALK.frame_range[0]), int(WALK.frame_range[1])
# A_Walk son 32 fotogramas de ciclo mas la clave de cierre en el 33.
CICLO_W = WFIN - WINI
res['ciclo_walk'] = CICLO_W

for nombre, lado in (('A_StrafeL', -1.0), ('A_StrafeR', 1.0)):
    act = nueva_desde('A_Walk', nombre)
    cur = curvas_por_hueso(act)
    # Andar de lado conserva el ritmo pero casi no adelanta el pie: la zancada
    # fore-aft se recorta y lo que aparece es la apertura lateral.
    for h, g in (('thigh_l', 0.35), ('thigh_r', 0.35),
                 ('calf_l', 0.55), ('calf_r', 0.55),
                 ('upperarm_l', 0.45), ('upperarm_r', 0.45)):
        fc = cur.get(h, {}).get(0 if h.startswith(('thigh', 'calf')) else 2)
        if fc:
            escalar_alrededor_media(fc, g)
    # Las dos piernas abren y cierran en oposicion: eso ES el paso lateral.
    sumar_seno(act, 'thigh_l', EJE_ABD, SIGNO_ABD * lado * 15.0, 0.0, WINI, WFIN)
    sumar_seno(act, 'thigh_r', EJE_ABD, SIGNO_ABD * lado * -15.0, 0.0, WINI, WFIN)
    # Y el torso se inclina hacia donde vas, que es lo que lo hace leerse como
    # desplazamiento y no como andar raro.
    for hueso, grados in (('spine_01', 5.0), ('spine_02', 3.5)):
        desplazar(act, hueso, EJE_INC, grados * lado * SIGNO_ABD, WINI, WFIN)
    # A_Walk YA cierra en el 33: su clave de cierre esta puesta desde la tanda
    # del ciclo de carrera. Anadir otra en el 34 sostendria la pose dos
    # fotogramas en cada vuelta, que es el fallo que tuvo A_JumpLoop.
    res[nombre] = {'rango': [WINI, WFIN], 'curvas': len(fcurves_of(act))}


# ------------------------------------------------------ 3. andar hacia atras
act = nueva_desde('A_Walk', 'A_WalkBack')
cur = curvas_por_hueso(act)
# Andar hacia atras no es andar al reves reproducido: es el MISMO ritmo con la
# pierna alcanzando por detras en vez de por delante. Eso es negar el balanceo
# alrededor de su media, que deja el doblez de rodilla intacto -- una rodilla
# siempre dobla hacia el mismo lado.
for h in ('thigh_l', 'thigh_r'):
    fc = cur.get(h, {}).get(0)
    if fc:
        escalar_alrededor_media(fc, -1.0)
for h in ('upperarm_l', 'upperarm_r'):
    fc = cur.get(h, {}).get(2)
    if fc:
        escalar_alrededor_media(fc, -1.0)
# Y el peso va detras: el torso se endereza y se echa un poco atras.
for hueso, grados in (('spine_01', -7.0), ('spine_02', -4.0), ('neck_01', 4.0)):
    desplazar(act, hueso, 0, grados, WINI, WFIN)
res['A_WalkBack'] = {'rango': [WINI, WFIN]}


# ----------------------------------------------------------- 4. el dash
# Cuerpo entero y una sola pasada: el dash es una accion de todo el cuerpo y
# pasa en el aire, donde las piernas estan en JumpLoop y no hay nada que
# preservar. Primer y ultimo fotograma a delta cero para que entre y salga
# sin salto.
DASH = {
    # hueso        eje   (frame, grados) ...
    'spine_01':  (0, [(1, 0), (3, 16), (6, 11), (14, 0)]),
    'spine_02':  (0, [(1, 0), (3, 10), (6, 7), (14, 0)]),
    'neck_01':   (0, [(1, 0), (3, -12), (6, -8), (14, 0)]),
    'thigh_l':   (0, [(1, 0), (3, -38), (6, -26), (14, 0)]),
    'thigh_r':   (0, [(1, 0), (4, -30), (7, -20), (14, 0)]),
    'calf_l':    (0, [(1, 0), (3, 52), (6, 34), (14, 0)]),
    'calf_r':    (0, [(1, 0), (4, 44), (7, 28), (14, 0)]),
    'upperarm_l': (2, [(1, 0), (3, -26), (6, -18), (14, 0)]),
    'upperarm_r': (2, [(1, 0), (3, 26), (6, 18), (14, 0)]),
    'lowerarm_l': (2, [(1, 0), (3, 34), (6, 24), (14, 0)]),
    'lowerarm_r': (2, [(1, 0), (3, -34), (6, -24), (14, 0)]),
}
if 'A_Dash' in bpy.data.actions:
    bpy.data.actions.remove(bpy.data.actions['A_Dash'])
act = bpy.data.actions.new('A_Dash')
act.use_fake_user = True
slot, cb = channelbag_for(act, ARM)
for hueso, (eje, claves) in DASH.items():
    dp = 'pose.bones["%s"].rotation_euler' % hueso
    fc = cb.fcurves.new(dp, index=eje)
    for f, g in claves:
        fc.keyframe_points.insert(f, math.radians(g), options={'FAST'})
    fc.update()
res['A_Dash'] = {'rango': [1, 14], 'huesos': len(DASH)}


# --------------------------------------------------------- 5. la recarga
# Sobre la POSE DE GUARDIA, no sobre el reposo: solo se purga el calor con el
# arma fuera. Se lee evaluando A_Aim en su primer fotograma, igual que hacen
# las tres del enemigo, y cada clave es un delta sobre esa pose.
AIM = bpy.data.actions['A_Aim']
reposo(ARM)
ARM.animation_data_create()
ARM.animation_data.action = AIM
try:
    ARM.animation_data.action_slot = AIM.slots[0]
except Exception:
    pass
bpy.context.scene.frame_set(1)
bpy.context.view_layer.update()
GUARDIA = {pb.name: Vector(pb.rotation_euler) for pb in ARM.pose.bones}

RECARGA = {
    # La izquierda suelta el guardamanos, gira y vuelve: eso es purgar.
    'upperarm_l': (2, [(1, 0), (5, -30), (11, -34), (18, -12), (24, 0)]),
    'lowerarm_l': (2, [(1, 0), (5, 42), (11, 48), (18, 20), (24, 0)]),
    'hand_l':     (1, [(1, 0), (5, -55), (11, 40), (18, -20), (24, 0)]),
    # La derecha sostiene: apenas se mueve, solo acusa el tiron.
    'upperarm_r': (2, [(1, 0), (7, 6), (13, -4), (24, 0)]),
    'lowerarm_r': (2, [(1, 0), (7, -8), (13, 5), (24, 0)]),
    'neck_01':    (0, [(1, 0), (7, 7), (14, 5), (24, 0)]),
}
if 'A_Reload' in bpy.data.actions:
    bpy.data.actions.remove(bpy.data.actions['A_Reload'])
act = bpy.data.actions.new('A_Reload')
act.use_fake_user = True
slot, cb = channelbag_for(act, ARM)
for hueso, (eje, claves) in RECARGA.items():
    base = GUARDIA.get(hueso, Vector((0, 0, 0)))
    # Se escriben los TRES canales, no solo el que cambia: escribir uno suelto
    # en una accion nueva deja los otros dos a cero y borra la guardia.
    for i in range(3):
        dp = 'pose.bones["%s"].rotation_euler' % hueso
        fc = cb.fcurves.new(dp, index=i)
        for f, g in claves:
            v = base[i] + (math.radians(g) if i == eje else 0.0)
            fc.keyframe_points.insert(f, v, options={'FAST'})
        fc.update()
# Y los huesos de la guardia que esta accion no toca se clavan, o el slot los
# dejaria en reposo y el brazo derecho se caeria al recargar.
for hueso in ('clavicle_l', 'clavicle_r', 'hand_r', 'spine_01', 'spine_02', 'spine_03'):
    if hueso in RECARGA or hueso not in GUARDIA:
        continue
    base = GUARDIA[hueso]
    for i in range(3):
        fc = cb.fcurves.new('pose.bones["%s"].rotation_euler' % hueso, index=i)
        fc.keyframe_points.insert(1, base[i], options={'FAST'})
        fc.keyframe_points.insert(24, base[i], options={'FAST'})
        fc.update()
res['A_Reload'] = {'rango': [1, 24], 'huesos': len(RECARGA)}

ARM.animation_data.action = None
reposo(ARM)

bpy.ops.wm.save_mainfile()
res['acciones'] = sorted(a.name for a in bpy.data.actions)
print('RESULTADO ' + json.dumps(res))
