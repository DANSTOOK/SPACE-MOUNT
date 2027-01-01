# -*- coding: utf-8 -*-
"""Una pose de guardia por familia de arma.

Hasta aqui las cuatro armas se sostenian con A_Aim, que es la guardia de
PISTOLA: brazo derecho extendido, izquierda envolviendo a la derecha. Un fusil
de 75 cm sujeto asi se ve ridiculo — la culata flota en el aire y la mano
izquierda no toca el guardamanos.

Se generan tres acciones nuevas, cada una con su postura:

  A_AimRifle   carabina      culata al hombro, izquierda lejos en el canyon
  A_AimSMG     avispa        compacta, las dos manos juntas y bajas
  A_AimHeavy   disgregador   armada baja y trabada, para aguantar el culatazo

Como en el resto del proyecto, las poses NO se escriben en grados: se fija
DONDE tiene que caer cada muneca y un descenso por coordenadas busca los
angulos. Lo que se escribe a mano es la orientacion del hueso hand_r, porque
el solver solo persigue la posicion y dejaba el canyon mirando al suelo (ver
CLAUDE.md, "La muneca salia girada 56 grados").

Correr:  blender CH_Astronaut.blend --background --python Art/Scripts/poses_guardia.py
"""
import bpy
import json
import math
import os
import sys

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from lib import channelbag_for, reposo
from mathutils import Euler, Matrix, Vector

SALIDA = r"C:/Users/defaultuser0/AppData/Local/Temp/claude/s/939686629906/scratchpad/poses.json"
log = {}

arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
sc = bpy.context.scene
DER = ('clavicle_r', 'upperarm_r', 'lowerarm_r')
IZQ = ('clavicle_l', 'upperarm_l', 'lowerarm_l')
for n in DER + IZQ + ('hand_r', 'hand_l'):
    arm.pose.bones[n].rotation_mode = 'XYZ'

FOTOGRAMAS = 24            # lo mismo que A_Aim, 1 s a 24 fps


def refrescar():
    bpy.context.view_layer.update()


def m_mundo(nombre):
    return arm.matrix_world @ arm.pose.bones[nombre].matrix


def cabeza(nombre):
    return arm.matrix_world @ arm.pose.bones[nombre].head


# --------------------------------------------------------------- el solver
LIMITES = {'clavicle': (0.30, 0.30, 0.30),
           'upperarm': (2.20, 1.40, 2.20),
           'lowerarm': (0.20, 0.20, 2.40)}


def resolver(cadena, hueso_mano, objetivo, semilla=None):
    """Angulos de la cadena que llevan la muneca al objetivo."""
    if semilla is not None:
        for n in cadena:
            arm.pose.bones[n].rotation_euler = Euler(semilla[n], 'XYZ')

    def coste():
        refrescar()
        # En CENTIMETROS: en metros la distancia vale 0,04 contra una
        # penalizacion de 0,12 y manda la penalizacion, asi que el brazo no se
        # mueve. Es el fallo documentado del desenfunde.
        d = (cabeza(hueso_mano) - objetivo).length * 100.0
        pen = 0.0
        for n in cadena:
            pen += sum(a * a for a in arm.pose.bones[n].rotation_euler) * 0.6
        return d * d + pen

    mejor = coste()
    paso = 0.35
    for _ in range(90):
        mejoro = False
        for n in cadena:
            pb = arm.pose.bones[n]
            tope = LIMITES[n.rsplit('_', 1)[0]]
            for eje in range(3):
                for signo in (1.0, -1.0):
                    v0 = pb.rotation_euler[eje]
                    v1 = max(-tope[eje], min(tope[eje], v0 + signo * paso))
                    if v1 == v0:
                        continue
                    pb.rotation_euler[eje] = v1
                    c = coste()
                    if c < mejor - 1e-7:
                        mejor = c
                        mejoro = True
                    else:
                        pb.rotation_euler[eje] = v0
        if not mejoro:
            paso *= 0.5
            if paso < 1e-4:
                break
    refrescar()
    return ({n: tuple(arm.pose.bones[n].rotation_euler) for n in cadena},
            (cabeza(hueso_mano) - objetivo).length)


def poner_matriz(hueso, deseada_3x3):
    """Clava la orientacion de MUNDO de un hueso, respetando a su padre."""
    pb = arm.pose.bones[hueso]
    padre = arm.matrix_world @ pb.parent.matrix
    base = (pb.parent.bone.matrix_local.inverted() @ pb.bone.matrix_local).to_3x3()
    objetivo_local = padre.to_3x3().inverted() @ deseada_3x3
    pb.rotation_euler = (base.inverted() @ objetivo_local).to_euler('XYZ')
    refrescar()
    return tuple(pb.rotation_euler)


# La orientacion de la mano derecha en guardia. Medida en su dia, no deducida:
# el canyon del arma va por el +Y del hueso y el mango por el +X.
MANO_GUARDIA = Matrix(((0.0, 0.0, -1.0),
                       (0.0, -1.0, 0.0),
                       (-1.0, 0.0, 0.0))).transposed()

# --------------------------------------------------------------- las poses
#
# La muneca derecha dice COMO se empunya y la izquierda DONDE apoya. Los dos
# puntos se comprueban contra el alcance real del brazo antes de resolver: un
# objetivo fuera de alcance no da error, da un brazo estirado y una pose mala.
POSES = {
    'A_AimRifle':  {'der': Vector((-0.21, -0.32, 1.30)),
                    'izq': Vector((-0.14, -0.52, 1.25)), 'ext_izq': 0.86,
                    'resp': (0.018, 0.022)},
    'A_AimSMG':    {'der': Vector((-0.24, -0.40, 1.21)),
                    'izq': Vector((-0.15, -0.54, 1.17)), 'ext_izq': 0.80,
                    'resp': (0.030, 0.034)},
    'A_AimHeavy':  {'der': Vector((-0.26, -0.42, 1.14)),
                    'izq': Vector((-0.13, -0.58, 1.12)), 'ext_izq': 0.84,
                    'resp': (0.012, 0.016)},
}

ALCANCE_MAX = 0.95      # fraccion del brazo estirado que se considera sana


def alcance(cadena, hueso_mano):
    h = cabeza(cadena[1])
    return (cabeza(cadena[2]) - h).length + (cabeza(hueso_mano) - cabeza(cadena[2])).length


def acercar(objetivo, hombro, largo, extension=None):
    """Coloca el objetivo a una extension DADA del brazo, conservando su
    direccion. Recortar solo lo inalcanzable dejaba los tres apoyos al 95%,
    que es un brazo tieso; la direccion lleva la intencion (donde cae la mano
    sobre el arma) y la distancia la pone la anatomia."""
    d = objetivo - hombro
    if extension is not None:
        return hombro + d.normalized() * (largo * extension), True
    tope = largo * ALCANCE_MAX
    if d.length <= tope:
        return objetivo, False
    return hombro + d.normalized() * tope, True


resultados = {}
reposo(arm)
refrescar()
largo_d = alcance(DER, 'hand_r')
largo_i = alcance(IZQ, 'hand_l')
hombro_d = cabeza('upperarm_r')
hombro_i = cabeza('upperarm_l')
log['brazo_der_m'] = round(largo_d, 4)
log['brazo_izq_m'] = round(largo_i, 4)

for nombre, cfg in POSES.items():
    accion = bpy.data.actions.get(nombre)
    if accion is not None:
        bpy.data.actions.remove(accion)
    accion = bpy.data.actions.new(nombre)
    accion.use_fake_user = True          # sin esto se purga sola al guardar

    objetivo_d, recortado_d = acercar(cfg['der'], hombro_d, largo_d)
    objetivo_i_base, recortado_i = acercar(cfg['izq'], hombro_i, largo_i, cfg['ext_izq'])

    reposo(arm)
    refrescar()
    ang_d, err_d = resolver(DER, 'hand_r', objetivo_d)
    mano_d = poner_matriz('hand_r', MANO_GUARDIA)

    # La izquierda se ata a la DERECHA, no al mundo: asi la respiracion del
    # brazo derecho arrastra a la mano de apoyo y las dos no se separan.
    mr = m_mundo('hand_r')
    offset_izq = mr.inverted() @ objetivo_i_base

    # Palma al arma y dedos por el canyon. Para hand_l la palma es el +Z del
    # hueso: el rig izquierdo niega la X, asi que Z = X x Y tambien se invierte.
    claves = {b: {} for b in DER + IZQ + ('hand_r', 'hand_l')}
    errores_i = []
    semilla_i = None
    amp_x, amp_z = cfg['resp']

    for f in range(1, FOTOGRAMAS + 1):
        # Respiracion: un seno sobre el hombro y el codo derechos. CIERRA por
        # construccion, porque sin(2*pi) = sin(0): es lo que hace que el bucle
        # no de el tiron que daba A_JumpLoop.
        fase = 2.0 * math.pi * (f - 1) / float(FOTOGRAMAS)
        s = math.sin(fase)
        ang_f = {n: list(ang_d[n]) for n in DER}
        ang_f['upperarm_r'][0] += amp_x * s
        ang_f['lowerarm_r'][2] += amp_z * s

        reposo(arm)
        for n in DER:
            arm.pose.bones[n].rotation_euler = Euler(ang_f[n], 'XYZ')
        refrescar()
        mano_d_f = poner_matriz('hand_r', MANO_GUARDIA)
        mr_f = m_mundo('hand_r')
        objetivo_i = mr_f @ offset_izq

        for b in IZQ:
            arm.pose.bones[b].rotation_euler = (0.0, 0.0, 0.0)
        arm.pose.bones['hand_l'].rotation_euler = (0.0, 0.0, 0.0)
        refrescar()
        ang_i, err_i = resolver(IZQ, 'hand_l', objetivo_i, semilla_i)
        semilla_i = ang_i
        errores_i.append(err_i)

        muneca_d = cabeza('hand_r')
        z_mundo = (muneca_d - objetivo_i).normalized()
        canyon = (mr_f.to_3x3() @ Vector((0.0, 1.0, 0.0))).normalized()
        y_mundo = (canyon - canyon.dot(z_mundo) * z_mundo).normalized()
        x_mundo = y_mundo.cross(z_mundo).normalized()
        mano_i = poner_matriz('hand_l',
                              Matrix((x_mundo, y_mundo, z_mundo)).transposed())

        for b in DER:
            claves[b][f] = tuple(ang_f[b])
        claves['hand_r'][f] = mano_d_f
        for b in IZQ:
            claves[b][f] = tuple(ang_i[b])
        claves['hand_l'][f] = mano_i

    slot, cb = channelbag_for(accion, arm)
    for b, porframe in claves.items():
        ruta = 'pose.bones["%s"].rotation_euler' % b
        for eje in range(3):
            fc = cb.fcurves.find(ruta, index=eje)
            if fc is None:
                fc = cb.fcurves.new(ruta, index=eje)
            for f, val in porframe.items():
                fc.keyframe_points.insert(float(f), val[eje], options={'FAST'})
            fc.update()

    # Comprobar la pose ya escrita, no la que creo haber escrito.
    arm.animation_data_create()
    arm.animation_data.action = accion
    if accion.slots:
        arm.animation_data.action_slot = accion.slots[0]
    separaciones = []
    desvios = []
    munecas = []
    for f in (1, 7, 13, 19, 24):
        sc.frame_set(f)
        refrescar()
        separaciones.append((cabeza('hand_l') - cabeza('hand_r')).length * 100.0)
        munecas.append(cabeza('hand_r').copy())
        canyon = (m_mundo('hand_r').to_3x3() @ Vector((0.0, 1.0, 0.0))).normalized()
        # El personaje mira a -Y (medido por la direccion de ball_l).
        desvios.append(math.degrees(math.acos(max(-1.0, min(1.0, canyon.dot(Vector((0, -1, 0))))))))

    resultados[nombre] = {
        'error_muneca_der_mm': round(err_d * 1000.0, 2),
        'error_muneca_izq_mm': round(max(errores_i) * 1000.0, 2),
        'objetivo_der_recortado': recortado_d,
        'objetivo_izq_recortado': recortado_i,
        'extension_der': round((objetivo_d - hombro_d).length / largo_d, 3),
        'extension_izq': round((objetivo_i_base - hombro_i).length / largo_i, 3),
        'separacion_manos_cm': [round(v, 1) for v in separaciones],
        'canyon_fuera_del_frente_grados': [round(v, 1) for v in desvios],
        # La separacion entre manos es constante POR CONSTRUCCION (la izquierda
        # se ata a la derecha), asi que no dice si la respiracion se mueve.
        # Esto si: cuanto recorre la muneca derecha en el ciclo.
        'respiracion_recorrido_mm': round(max((a - b).length for a in munecas for b in munecas) * 1000.0, 2),
    }

reposo(arm)
arm.animation_data.action = None
bpy.ops.wm.save_mainfile()
log['resultados'] = resultados
log['guardado'] = True
print('JSON_START')
print(json.dumps(log, indent=1))
print('JSON_END')
