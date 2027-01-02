# -*- coding: utf-8 -*-
"""Lleva la guardia hacia la linea central del cuerpo.

La guardia sostenia el arma a 25 cm a la derecha del eje, que es una pose de
UNA mano. Con el apoyo izquierdo puesto encima del arma, el brazo izquierdo
tenia que estirarse al 97,7 % -- tieso. Medido el barrido, mover la muneca
derecha a x = -0,14 deja el izquierdo en 0,86 y el derecho practicamente
igual (0,757 contra 0,758): el arma viene al centro y los dos brazos trabajan.

No se reescribe la pose: se DESPLAZA el objetivo de la muneca y se vuelve a
resolver la cadena partiendo de los angulos que ya habia, penalizando
separarse de ellos. Asi el arco del desenfunde se conserva y solo cambia
donde acaba la mano. La rotacion de mundo de hand_r se restituye despues,
porque es la que deja el canyon a 0 grados del frente.
"""
import bpy, sys, json
sys.path.append(r"C:/Users/defaultuser0/Documents/Unreal Projects/PrototipAI/Art/Scripts")
from lib import channelbag_for, reposo
from mathutils import Vector, Euler

SALIDA = r"C:/Users/defaultuser0/AppData/Local/Temp/claude/s/939686629906/scratchpad/blender/guardia_centrar.json"
log = {}

arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
sc = bpy.context.scene
CADENA = ('clavicle_r', 'upperarm_r', 'lowerarm_r')
for n in CADENA + ('hand_r',):
    arm.pose.bones[n].rotation_mode = 'XYZ'

DESPLAZAMIENTO = Vector((0.11, 0.0, 0.0))   # hacia el centro del cuerpo

# Los topes son RELATIVOS a los angulos que ya tenia la pose, no absolutos.
# Con topes absolutos el solver encontro una configuracion del brazo que
# alcanzaba el objetivo retorciendo el codo y la muneca: la distancia se mide
# en cm al cuadrado (cientos) y la penalizacion valia 0,6, o sea nada. Acotar
# la CORRECCION hace la contorsion imposible por construccion, y 0,30 rad
# sobran: mover la muneca 11 cm con un brazo de 58 pide unos 0,19 en el hombro.
TOPE_DELTA = 0.30

# El mismo reparto que usa dos_manos.py, para que las tres acciones empalmen.
PLAN = {'A_Aim':     lambda f, n: 1.0,
        'A_Draw':    lambda f, n: max(0.0, min(1.0, (f - 6.0) / 7.0)),
        'A_Holster': lambda f, n: max(0.0, min(1.0, (n - 2.0 - f) / 7.0))}


def refrescar():
    bpy.context.view_layer.update()

def m_mundo(n):
    return arm.matrix_world @ arm.pose.bones[n].matrix

def cabeza(n):
    return arm.matrix_world @ arm.pose.bones[n].head


def resolver(objetivo, origen):
    """Descenso por coordenadas. La penalizacion mide la distancia a los
    angulos ORIGINALES, no a cero: se busca la correccion minima que alcanza
    el objetivo, no una pose nueva."""
    def coste():
        refrescar()
        d = (cabeza('hand_r') - objetivo).length * 100.0
        pen = 0.0
        for n in CADENA:
            e = arm.pose.bones[n].rotation_euler
            pen += sum((e[i] - origen[n][i]) ** 2 for i in range(3)) * 8.0
        return d * d + pen

    mejor = coste()
    paso = 0.25
    for _ in range(90):
        mejoro = False
        for n in CADENA:
            pb = arm.pose.bones[n]
            for eje in range(3):
                lo = origen[n][eje] - TOPE_DELTA
                hi = origen[n][eje] + TOPE_DELTA
                for signo in (1.0, -1.0):
                    v0 = pb.rotation_euler[eje]
                    v1 = max(lo, min(hi, v0 + signo * paso))
                    if v1 == v0:
                        continue
                    pb.rotation_euler[eje] = v1
                    c = coste()
                    if c < mejor - 1e-7:
                        mejor, mejoro = c, True
                    else:
                        pb.rotation_euler[eje] = v0
        if not mejoro:
            paso *= 0.5
            if paso < 1e-4:
                break
    refrescar()
    return {n: tuple(arm.pose.bones[n].rotation_euler) for n in CADENA}, \
           (cabeza('hand_r') - objetivo).length


def reorientar(nombre, deseada_mundo):
    """Devuelve al hueso su rotacion de MUNDO tras haberse movido su padre."""
    pb = arm.pose.bones[nombre]
    padre = arm.matrix_world @ pb.parent.matrix
    base = (pb.parent.bone.matrix_local.inverted() @ pb.bone.matrix_local).to_3x3()
    objetivo_local = padre.to_3x3().inverted() @ deseada_mundo
    pb.rotation_euler = (base.inverted() @ objetivo_local).to_euler('XYZ')
    refrescar()
    return tuple(pb.rotation_euler)


resultados = {}
for nombre, ramp in PLAN.items():
    accion = bpy.data.actions.get(nombre)
    if accion is None:
        resultados[nombre] = {'error': 'no existe'}
        continue

    reposo(arm)
    arm.animation_data_create()
    arm.animation_data.action = accion
    if accion.slots:
        arm.animation_data.action_slot = accion.slots[0]

    f0, f1 = int(accion.frame_range[0]), int(accion.frame_range[1])
    claves = {b: {} for b in CADENA + ('hand_r',)}
    errores = []

    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        refrescar()
        origen = {n: tuple(arm.pose.bones[n].rotation_euler) for n in CADENA}
        rot_mundo = m_mundo('hand_r').to_3x3()
        k = ramp(float(f), float(f1))
        objetivo = cabeza('hand_r') + DESPLAZAMIENTO * k

        if k <= 1e-6:
            claves_f = origen
            err = 0.0
            mano = tuple(arm.pose.bones['hand_r'].rotation_euler)
        else:
            claves_f, err = resolver(objetivo, origen)
            mano = reorientar('hand_r', rot_mundo)

        for b in CADENA:
            claves[b][f] = claves_f[b]
        claves['hand_r'][f] = mano
        errores.append(err)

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

    accion.use_fake_user = True
    resultados[nombre] = {'frames': [f0, f1],
                          'error_max_mm': round(max(errores) * 1000.0, 2)}

log['resultados'] = resultados

# ------------------------------------------------------------- comprobacion
reposo(arm)
arm.animation_data.action = bpy.data.actions['A_Aim']
if bpy.data.actions['A_Aim'].slots:
    arm.animation_data.action_slot = bpy.data.actions['A_Aim'].slots[0]
sc.frame_set(1)
refrescar()
hd, hi = cabeza('upperarm_r'), cabeza('upperarm_l')
largo = (cabeza('lowerarm_r') - hd).length + (cabeza('hand_r') - cabeza('lowerarm_r')).length
md = cabeza('hand_r')
canyon = (m_mundo('hand_r').to_3x3() @ Vector((0.0, 1.0, 0.0))).normalized()
log['muneca_der'] = [round(c, 4) for c in md]
log['extension_der'] = round((md - hd).length / largo, 3)
log['canyon_fuera_del_frente_grados'] = round(
    __import__('math').degrees(canyon.angle(Vector((0.0, -1.0, 0.0)))), 2)

bpy.ops.wm.save_mainfile()
with open(SALIDA, 'w', encoding='utf-8') as fh:
    json.dump(log, fh, indent=1, ensure_ascii=False)
print("ESCRITO", SALIDA)
