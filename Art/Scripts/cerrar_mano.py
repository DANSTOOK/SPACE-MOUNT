"""Cierra la mano sobre el arma en las poses de guardia.

El rig tiene DOS huesos de dedo por mano: middle_01 y thumb_01. No se pueden
anadir nudillos sin rehacer el esqueleto y reexportar las 22 acciones, pero
esos dos llevan el peso de toda la masa de los dedos, asi que girarlos cierra
la mano de verdad -- no es un apano, es el unico control que el rig ofrece.

Hasta ahora estaban en reposo, o sea la mano ABIERTA, y por eso el arma se ve
atravesando los dedos en los primeros planos.

El eje no se adivina: se mide girando el hueso y viendo adonde va su punta,
que es el mismo metodo con el que se midieron los del brazo.

    blender --background --python Art/Scripts/cerrar_mano.py
"""
import json
import math
import os
import sys

BLEND = r"C:/Users/defaultuser0/Documents/Unreal Projects/PrototipAI/Art/Working/CH_Astronaut.blend"
EXPORT = r"C:/Users/defaultuser0/Documents/Unreal Projects/PrototipAI/Art/Export"

# Las cuatro guardias y el desenfunde. El resto de acciones no se tocan: una
# mano cerrada andando sin arma se ve como un puno apretado sin motivo.
POSES = {
    'A_Aim': 'A_Astronaut_Aim',
    'A_AimRifle': 'A_Astronaut_AimRifle',
    'A_AimSMG': 'A_Astronaut_AimSMG',
    'A_AimHeavy': 'A_Astronaut_AimHeavy',
}

CIERRE_MEDIO = math.radians(62.0)   # los cuatro dedos
CIERRE_PULGAR = math.radians(38.0)  # el pulgar cruza menos


sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))


def medir_eje(arm, hueso):
    """Devuelve (indice_eje, signo) del giro que CIERRA el dedo.

    Cerrar es llevar la punta hacia la palma. La palma de hand_r mira a -Z del
    hueso (medido en su dia para el agarre del blaster), asi que el eje bueno
    es el que mueve la punta en esa direccion.
    """
    import bpy
    from mathutils import Vector
    pb = arm.pose.bones[hueso]
    palma = (arm.matrix_world @ arm.pose.bones['hand_r'].matrix).to_3x3() @ Vector((0, 0, -1))
    base = (arm.matrix_world @ pb.matrix) @ Vector((0, pb.length, 0))
    mejor = None
    for eje in range(3):
        for signo in (1.0, -1.0):
            ang = [0.0, 0.0, 0.0]
            ang[eje] = signo * math.radians(30.0)
            pb.rotation_mode = 'XYZ'
            pb.rotation_euler = ang
            bpy.context.view_layer.update()
            punta = (arm.matrix_world @ pb.matrix) @ Vector((0, pb.length, 0))
            avance = (punta - base).dot(palma)
            if mejor is None or avance > mejor[2]:
                mejor = (eje, signo, avance)
            pb.rotation_euler = (0.0, 0.0, 0.0)
            bpy.context.view_layer.update()
    return mejor


def main():
    import bpy
    bpy.ops.wm.open_mainfile(filepath=BLEND)
    arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
    bpy.context.view_layer.objects.active = arm
    arm.animation_data_create()
    arm.animation_data.action = None
    for pb in arm.pose.bones:
        pb.rotation_mode = 'XYZ'
        pb.rotation_euler = (0.0, 0.0, 0.0)
        pb.location = (0.0, 0.0, 0.0)
        pb.scale = (1.0, 1.0, 1.0)
    bpy.context.view_layer.update()

    ejes = {}
    for h in ('middle_01_r', 'thumb_01_r', 'middle_01_l', 'thumb_01_l'):
        if h in arm.pose.bones:
            e, s, a = medir_eje(arm, h)
            ejes[h] = {'eje': 'XYZ'[e], 'indice': e, 'signo': s, 'avance_cm': round(a * 100, 2)}
    print('EJES ' + json.dumps(ejes))

    hechas = {}
    for accion_nombre, fbx in POSES.items():
        acc = bpy.data.actions.get(accion_nombre)
        if acc is None:
            continue
        ini = int(acc.frame_range[0])
        fin = int(acc.frame_range[1])
        for h, cierre in (('middle_01_r', CIERRE_MEDIO), ('thumb_01_r', CIERRE_PULGAR),
                          ('middle_01_l', CIERRE_MEDIO * 0.8), ('thumb_01_l', CIERRE_PULGAR * 0.8)):
            if h not in ejes:
                continue
            idx = ejes[h]['indice']
            val = ejes[h]['signo'] * cierre
            ruta = 'pose.bones["%s"].rotation_euler' % h
            # Una sola clave en el primer fotograma: la mano agarra igual todo
            # el clip, no hay motivo para animarla. Con una clave, Blender la
            # sostiene en todo el rango.
            import lib
            _slot, cb = lib.channelbag_for(acc, arm)
            fc = cb.fcurves.find(ruta, index=idx)
            if fc is None:
                fc = cb.fcurves.new(ruta, index=idx)
            for k in list(fc.keyframe_points)[::-1]:
                fc.keyframe_points.remove(k)
            fc.keyframe_points.insert(ini, val)
            fc.keyframe_points.insert(fin, val)
            fc.update()
        acc.use_fake_user = True
        hechas[accion_nombre] = [ini, fin]
    print('POSES ' + json.dumps(hechas))

    bpy.ops.wm.save_mainfile(filepath=BLEND)
    print('LISTO guardado')


main()
