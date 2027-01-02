# -*- coding: utf-8 -*-
"""La mano izquierda sujeta el arma en A_Aim, A_Draw y A_Holster.

El apoyo NO se escribe en grados: se fija donde tiene que caer la muneca
izquierda RESPECTO a la mano derecha, y un descenso por coordenadas busca los
angulos de clavicula, hombro y codo que la llevan ahi. Como el objetivo se
recalcula en cada fotograma a partir de la mano derecha de verdad, las dos
manos no pueden separarse aunque el brazo derecho respire.
"""
import bpy, sys, json, math
sys.path.append(r"C:/Users/defaultuser0/Documents/Unreal Projects/PrototipAI/Art/Scripts")
from lib import fcurves_of, channelbag_for, reposo
from mathutils import Vector, Matrix, Euler

SALIDA = r"C:/Users/defaultuser0/AppData/Local/Temp/claude/s/939686629906/scratchpad/blender/dos_manos.json"
log = {'pasos': []}

arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
sc = bpy.context.scene
CADENA = ('clavicle_l', 'upperarm_l', 'lowerarm_l')

for n in CADENA + ('hand_l',):
    arm.pose.bones[n].rotation_mode = 'XYZ'

def poner_accion(accion):
    arm.animation_data_create()
    arm.animation_data.action = accion
    if accion.slots:
        arm.animation_data.action_slot = accion.slots[0]

def refrescar():
    bpy.context.view_layer.update()

def m_mundo(nombre):
    return arm.matrix_world @ arm.pose.bones[nombre].matrix

def cabeza(nombre):
    return arm.matrix_world @ arm.pose.bones[nombre].head

# ---------------------------------------------------------------- el objetivo
# Se define UNA vez, en la guardia, y se guarda en el espacio de la mano
# derecha: asi vale para cualquier fotograma de cualquiera de las tres
# acciones sin volver a decidir nada.
aim = bpy.data.actions['A_Aim']
reposo(arm)
poner_accion(aim)
sc.frame_set(1)
refrescar()

mr = m_mundo('hand_r')
muneca_d = cabeza('hand_r')
hombro_i = cabeza('upperarm_l')

# Apoyo de dos manos. El punto se da en el marco del hueso hand_r, NO en
# coordenadas de mundo: X baja por el mango, Y es el canyon, Z el lateral de
# la palma. Con el punto de mundo fijo que habia antes la muneca izquierda
# caia a 12,1 cm al COSTADO del arma y 6,2 cm POR DETRAS, o sea una mano
# flotando al lado en vez de envolviendo. Se vio jugando, no en el render.
#   x  +3,5 cm  justo debajo de la derecha, por el mango
#   y  +2,5 cm  algo adelantada, cubriendo los dedos de la derecha
#   z  -6,5 cm  el grosor de una mano: envuelve, no se aparta
APOYO_LOCAL = Vector((0.035, 0.025, -0.065))
objetivo_mundo = mr @ APOYO_LOCAL
alcance = (cabeza('lowerarm_l') - hombro_i).length + (cabeza('hand_l') - cabeza('lowerarm_l')).length
log['alcance_brazo_izq_m'] = round(alcance, 4)
log['estiramiento'] = round((objetivo_mundo - hombro_i).length / alcance, 3)
log['muneca_der_guardia'] = [round(c, 4) for c in muneca_d]

OFFSET_LOCAL = mr.inverted() @ objetivo_mundo          # punto, no vector

# Orientacion de la mano de apoyo, tambien relativa a la derecha. Los ejes del
# hueso se MIDEN, no se deducen: el pulgar dice hacia donde cae la palma.
ml_reposo = arm.matrix_world @ arm.pose.bones['hand_l'].bone.matrix_local
pulgar = (arm.matrix_world @ arm.pose.bones['thumb_01_l'].bone.matrix_local).translation
rel_pulgar = ml_reposo.inverted() @ pulgar
log['pulgar_en_espacio_hand_l'] = [round(c, 4) for c in rel_pulgar]

# La PALMA mira al arma y los dedos van a lo largo del canyon. Al reves
# —dedos apuntando al arma— la mano sale de plano con la palma al cielo, que
# fue el primer intento y se vio en el render.
#
# Para hand_r la palma es el -Z del hueso (medido en su dia). El rig izquierdo
# es el espejo del derecho, que niega la X: si X se invierte e Y no, Z = X x Y
# se invierte tambien, asi que para hand_l la palma es el +Z.
z_mundo = (muneca_d - objetivo_mundo).normalized()          # palma al arma
canyon = (mr.to_3x3() @ Vector((0.0, 1.0, 0.0))).normalized()   # Y del hueso = canyon
y_mundo = (canyon - canyon.dot(z_mundo) * z_mundo).normalized() # dedos por el canyon
x_mundo = y_mundo.cross(z_mundo).normalized()
rot_apoyo = Matrix((x_mundo, y_mundo, z_mundo)).transposed().to_4x4()
REL_MANO = mr.to_3x3().inverted() @ rot_apoyo.to_3x3()

# ------------------------------------------------------------------ el solver
def coste(objetivo):
    refrescar()
    d = (cabeza('hand_l') - objetivo).length * 100.0      # en CENTIMETROS
    # En metros la distancia vale 0,04 y la penalizacion 0,12: mandaria la
    # penalizacion y el brazo no se moveria (ver CLAUDE.md). En cm vale 400.
    pen = 0.0
    for n in CADENA:
        pen += sum(a * a for a in arm.pose.bones[n].rotation_euler) * 0.6
    return d * d + pen

LIMITES = {
    'clavicle_l': (0.30, 0.30, 0.30),
    'upperarm_l': (2.20, 1.40, 2.20),
    'lowerarm_l': (0.20, 0.20, 2.40),
}

def resolver(objetivo, semilla=None):
    if semilla is not None:
        for n in CADENA:
            arm.pose.bones[n].rotation_euler = Euler(semilla[n], 'XYZ')
    mejor = coste(objetivo)
    paso = 0.35
    for _ in range(90):
        mejoro = False
        for n in CADENA:
            pb = arm.pose.bones[n]
            for eje in range(3):
                tope = LIMITES[n][eje]
                for signo in (1.0, -1.0):
                    v0 = pb.rotation_euler[eje]
                    v1 = max(-tope, min(tope, v0 + signo * paso))
                    if v1 == v0:
                        continue
                    pb.rotation_euler[eje] = v1
                    c = coste(objetivo)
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
    return {n: tuple(arm.pose.bones[n].rotation_euler) for n in CADENA}, \
           (cabeza('hand_l') - objetivo).length

def orientar_mano(mr_actual):
    """Pone hand_l con la palma al arma, en el espacio del hueso padre."""
    pb = arm.pose.bones['hand_l']
    deseada = mr_actual.to_3x3() @ REL_MANO
    padre = arm.matrix_world @ pb.parent.matrix
    local_reposo = pb.bone.matrix_local
    padre_reposo = pb.parent.bone.matrix_local
    base = (padre_reposo.inverted() @ local_reposo).to_3x3()
    objetivo_local = padre.to_3x3().inverted() @ deseada
    pb.rotation_euler = (base.inverted() @ objetivo_local).to_euler('XYZ')
    refrescar()
    return tuple(pb.rotation_euler)

# ------------------------------------------------------- resolver cada accion
# El ramp dice cuanto del apoyo se aplica: en A_Draw el brazo izquierdo sale
# del reposo y solo sube cuando el arma ya esta fuera, no desde el fotograma 1.
PLAN = {
    'A_Aim':     lambda f, n: 1.0,
    'A_Draw':    lambda f, n: max(0.0, min(1.0, (f - 6.0) / 7.0)),
    'A_Holster': lambda f, n: max(0.0, min(1.0, (n - 2.0 - f) / 7.0)),
}

resultados = {}
for nombre, ramp in PLAN.items():
    accion = bpy.data.actions.get(nombre)
    if accion is None:
        log['pasos'].append('FALTA ' + nombre)
        continue

    reposo(arm)
    poner_accion(accion)
    f0, f1 = int(accion.frame_range[0]), int(accion.frame_range[1])
    n_frames = f1 - f0 + 1

    claves = {b: {} for b in CADENA + ('hand_l',)}
    errores = []
    semilla = None

    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        # El brazo izquierdo vuelve al reposo antes de cada solve para que el
        # resultado no dependa del fotograma anterior.
        for b in CADENA:
            arm.pose.bones[b].rotation_euler = (0.0, 0.0, 0.0)
        arm.pose.bones['hand_l'].rotation_euler = (0.0, 0.0, 0.0)
        refrescar()

        mr_f = m_mundo('hand_r')
        objetivo = mr_f @ OFFSET_LOCAL

        ang, err = resolver(objetivo, semilla)
        semilla = ang
        mano = orientar_mano(mr_f)
        errores.append(err)

        k = ramp(float(f), float(f1))
        for b in CADENA:
            claves[b][f] = tuple(a * k for a in ang[b])
        claves['hand_l'][f] = tuple(a * k for a in mano)

    # Escribir las curvas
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

    accion.use_fake_user = True          # sin esto la accion se purga al guardar
    resultados[nombre] = {
        'frames': [f0, f1],
        'error_max_mm': round(max(errores) * 1000.0, 2),
        'error_medio_mm': round(sum(errores) / len(errores) * 1000.0, 2),
    }
    log['pasos'].append('resuelto ' + nombre)

log['resultados'] = resultados

# ------------------------------------------------------------- comprobacion
# Separacion entre las dos munecas en la guardia, ya con las curvas puestas.
reposo(arm)
poner_accion(aim)
comprob = {}
for f in (1, 7, 13, 19, 24):
    sc.frame_set(f)
    refrescar()
    comprob['f%d_separacion_cm' % f] = round((cabeza('hand_l') - cabeza('hand_r')).length * 100.0, 2)
log['separacion_munecas'] = comprob

bpy.ops.wm.save_mainfile()
log['guardado'] = True

with open(SALIDA, 'w', encoding='utf-8') as fh:
    json.dump(log, fh, indent=1, ensure_ascii=False)
print("ESCRITO", SALIDA)
