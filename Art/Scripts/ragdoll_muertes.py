# Tres muertes por simulacion, no por angulos escritos a mano.
#
# Por que: la version anterior escribia la pose final a ojo y luego subia la
# pelvis hasta que el vertice mas bajo tocara el suelo. Eso garantiza que UN
# punto toque, no que el cuerpo se apoye: 'A_Death_Back' acababa con los pies
# a 38,6 cm y la cadera a 30,4, es decir flotando con las piernas en alto.
#
# Aqui el suelo es un cuerpo rigido de verdad. El personaje se anima a mano
# solo el primer tramo (el golpe, el instante dramatico) y a partir de ahi se
# suelta el ragdoll: los contactos los encuentra el solver.
#
# Las cajas de colision NO se inventan: cada una es la caja envolvente de los
# vertices que el skin pesa a esos huesos, medida en el espacio del hueso. Por
# eso el torso incluye la mochila (26 cm por detras) y el cuerpo tumbado se
# apoya en ella, que es lo que pasaria de verdad.
import bpy, json, sys, math, os
from mathutils import Vector, Matrix, Euler
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in dir() else '.')
from lib import channelbag_for, reposo

R = math.radians
arm = bpy.data.objects['ARM-astronaut']
malla = bpy.data.objects['GEO-astronaut_gameres']
sc = bpy.context.scene
log = {}

# Gravedad terrestre a proposito: el mismo clip se reproduce en Luna, Marte y
# Fobos, asi que no hay una gravedad "correcta" que hornear. A 9,81 la caida
# dura lo que dura un clip jugable; a 1,62 duraria 2,5 veces mas y el cuerpo se
# esfumaria antes de posarse. Queda anotado como cabo suelto.
sc.gravity = (0.0, 0.0, -9.81)

# ---------------------------------------------------------------- 1. cuerpos
# (nombre, grupos de vertices, hueso de referencia, hueso padre del cuerpo)
PIEZAS = [
    ('pelvis',     ['pelvis'],                               'pelvis',     None),
    ('torso',      ['spine_01','spine_02','spine_03','clavicle_l','clavicle_r'], 'spine_01', 'pelvis'),
    ('head',       ['neck_01','head'],                       'neck_01',    'torso'),
    ('upperarm_l', ['upperarm_l'],                           'upperarm_l', 'torso'),
    ('lowerarm_l', ['lowerarm_l','hand_l'],                  'lowerarm_l', 'upperarm_l'),
    ('upperarm_r', ['upperarm_r'],                           'upperarm_r', 'torso'),
    ('lowerarm_r', ['lowerarm_r','hand_r'],                  'lowerarm_r', 'upperarm_r'),
    ('thigh_l',    ['thigh_l'],                              'thigh_l',    'pelvis'),
    ('calf_l',     ['calf_l'],                               'calf_l',     'thigh_l'),
    ('foot_l',     ['foot_l','ball_l'],                      'foot_l',     'calf_l'),
    ('thigh_r',    ['thigh_r'],                              'thigh_r',    'pelvis'),
    ('calf_r',     ['calf_r'],                               'calf_r',     'thigh_r'),
    ('foot_r',     ['foot_r','ball_r'],                      'foot_r',     'calf_r'),
]
# limites angulares del constraint, en grados, sobre los ejes del hueso hijo:
# Y es el eje largo del hueso (torsion); X y Z son las dos flexiones.
LIM = {
    'torso':      ((-30,30),  (-25,25),  (-30,30)),
    'head':       ((-45,45),  (-50,50),  (-45,45)),
    # Hombro: el mismo error que la cadera, visto en el render. Con +-85 el
    # brazo de arriba se quedaba CLAVADO VERTICAL al caer de costado, porque
    # para colgar hacia el suelo tiene que separarse del cuerpo unos 90 y el
    # tope lo frenaba justo antes. Un hombro humano abduce casi 180.
    # Hombro SIN limites: None = rotula libre. Con +-85 el brazo de arriba se
    # quedaba clavado vertical al caer de costado; con +-150 seguia colgado y
    # ademas oscilando (medido: el antebrazo subia y bajaba entre 60 y 76 cm
    # con el torso ya quieto a 25). Un hombro muerto no tiene tope util en una
    # caida, y el codo si lo conserva, que es el que evita la pose imposible.
    'upperarm_l': None,
    'upperarm_r': None,
    'lowerarm_l': ((-10,10),  (-15,15),  (0,140)),    # codo: bisagra en Z
    'lowerarm_r': ((-10,10),  (-15,15),  (-140,0)),   # espejado, como el rig
    # Cadera: flexiona mucho (rodilla al pecho) y extiende poco. Lo tuve al
    # reves, (-90, 45), y con la pelvis volcada -91 grados boca arriba la
    # pierna necesita +90 para quedar plana: el tope de 45 la dejaba clavada
    # en el aire. Es lo que hacia que los pies acabaran mas altos que la
    # cadera, que era el defecto original de toda esta tanda.
    'thigh_l':    ((-25,120), (-40,40),  (-45,45)),
    'thigh_r':    ((-25,120), (-40,40),  (-45,45)),
    'calf_l':     ((-150,0),  (-10,10),  (-10,10)),   # rodilla: bisagra en -X
    'calf_r':     ((-150,0),  (-10,10),  (-10,10)),
    'foot_l':     ((-40,40),  (-15,15),  (-20,20)),
    'foot_r':     ((-40,40),  (-15,15),  (-20,20)),
}

# Cuanto se estrecha la caja de cada pieza. Los brazos son los que de verdad
# se solapan con el torso (la caja de un brazo incluye la hombrera), las
# piernas apenas, y el torso no se toca porque su fondo ES la mochila: 26 cm
# por detras que son los que sostienen el cuerpo tumbado boca arriba.
ENCOGE = {'upperarm_l': 0.55, 'upperarm_r': 0.55, 'lowerarm_l': 0.55, 'lowerarm_r': 0.55,
          'thigh_l': 0.78, 'thigh_r': 0.78, 'calf_l': 0.78, 'calf_r': 0.78,
          'foot_l': 0.9, 'foot_r': 0.9, 'pelvis': 0.92, 'torso': 0.92, 'head': 0.92}
EJES_MUNDO = {'foot_l', 'foot_r'}

def limpiar():
    for o in list(bpy.data.objects):
        if o.name.startswith('RB-') or o.name.startswith('JNT-') or o.name == 'SUELO-rb':
            bpy.data.objects.remove(o, do_unlink=True)
    if sc.rigidbody_world:
        bpy.ops.rigidbody.world_remove()

def matriz_reposo(hueso):
    return arm.matrix_world @ arm.pose.bones[hueso].matrix

def caja_de(grupos, hueso):
    """Caja envolvente de los vertices pesados a esos huesos, en espacio del hueso."""
    idxs = set()
    for g in grupos:
        vg = malla.vertex_groups.get(g)
        if vg:
            idxs.add(vg.index)
    if not idxs:
        return Vector((0,0,0)), Vector((0.1,0.1,0.1))
    Minv = matriz_reposo(hueso).inverted()
    lo = Vector((1e9,1e9,1e9)); hi = Vector((-1e9,-1e9,-1e9))
    n = 0
    for v in malla.data.vertices:
        if any(g.group in idxs and g.weight > 0.35 for g in v.groups):
            p = Minv @ (malla.matrix_world @ v.co)
            for i in range(3):
                lo[i] = min(lo[i], p[i]); hi[i] = max(hi[i], p[i])
            n += 1
    if n < 8:
        return Vector((0,0,0)), Vector((0.08,0.08,0.08))
    centro = (lo + hi) * 0.5
    dim = Vector((max(hi[i]-lo[i], 0.04) for i in range(3)))
    return centro, dim

def construir_ragdoll():
    limpiar()
    reposo(arm)
    bpy.context.view_layer.update()
    bpy.ops.rigidbody.world_add()
    rw = sc.rigidbody_world
    rw.substeps_per_frame = 30
    rw.solver_iterations = 100
    cuerpos = {}
    offs = {}
    for nombre, grupos, hueso, _ in PIEZAS:
        centro, dim = caja_de(grupos, hueso)
        # Los miembros se estrechan: la caja envolvente de un brazo incluye la
        # hombrera y se mete dentro del torso, y dos cuerpos que nacen
        # solapados el solver los separa de un golpe. El primer intento mando
        # medio esqueleto a diez metros por esto. El indice 1 es el eje largo
        # del hueso y no se toca: acortar un miembro moveria la articulacion.
        f = ENCOGE.get(nombre, 0.9)
        dim = Vector((dim.x * f, dim.y, dim.z * f))
        M = matriz_reposo(hueso)
        if nombre in EJES_MUNDO:
            # El pie va con la caja alineada al MUNDO, no al hueso. El hueso
            # del pie baja inclinado unos 28 grados, asi que una caja orientada
            # a el tiene esquinas 10 cm por debajo de la suela: de pie, quieto,
            # los pies ya estaban enterrados y el solver los expulsaba. Medido:
            # -9,77 cm con la caja del hueso, 0 con la del mundo.
            Mm = Matrix.Translation(M.translation)
            Minv = Mm.inverted()
            lo = Vector((1e9, 1e9, 1e9)); hi = Vector((-1e9, -1e9, -1e9))
            idxs = {malla.vertex_groups[g].index for g in grupos if g in malla.vertex_groups}
            for v in malla.data.vertices:
                if any(g.group in idxs and g.weight > 0.35 for g in v.groups):
                    p = Minv @ (malla.matrix_world @ v.co)
                    for i in range(3):
                        lo[i] = min(lo[i], p[i]); hi[i] = max(hi[i], p[i])
            centro = (lo + hi) * 0.5
            dim = Vector((max(hi[i] - lo[i], 0.04) for i in range(3)))
            M = Mm
        rot = M.to_quaternion().to_matrix().to_4x4()
        loc = M @ centro
        bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0,0,0))
        ob = bpy.context.active_object
        ob.name = 'RB-' + nombre
        ob.matrix_world = Matrix.Translation(loc) @ rot @ Matrix.Diagonal(dim.to_4d())
        ob.display_type = 'WIRE'
        ob.hide_render = True
        bpy.ops.rigidbody.object_add()
        rb = ob.rigid_body
        rb.collision_shape = 'BOX'
        # Masa acotada a proposito. Por volumen el torso sale a 70 kg y la
        # cabeza a 4: con esa diferencia la articulacion del cuello gana al
        # contacto con el suelo y el solver mete la cabeza 26 cm bajo tierra.
        # Acotar a [3, 26] kg no es realista pero si estable, que es lo que
        # decide si la animacion sirve.
        suelo_masa = 7.0 if nombre.startswith(('upperarm', 'lowerarm')) else 3.0
        rb.mass = min(max(dim.x * dim.y * dim.z * 900.0, suelo_masa), 26.0)
        rb.friction = 0.9
        rb.restitution = 0.02
        # Amortiguacion alta a proposito. Con 0,04 el cuerpo tardaba 5,6 s en
        # quedarse quieto y el ultimo tercio era un brazo oscilando: para una
        # muerte eso son dos segundos de clip que nadie quiere ver. Subirla
        # acorta la cola fisicamente, que es mejor que cortar el clip a
        # medias y dejar a Unreal sosteniendo un fotograma en movimiento.
        rb.linear_damping = 0.16
        rb.angular_damping = 0.42
        rb.use_margin = True
        rb.collision_margin = 0.01
        ob.rotation_mode = 'QUATERNION'
        cuerpos[nombre] = ob
        # offset fijo cuerpo -> hueso, para devolver la pose despues
        offs[nombre] = ob.matrix_world.inverted() @ M
    # articulaciones
    for nombre, grupos, hueso, padre in PIEZAS:
        if padre is None:
            continue
        M = matriz_reposo(hueso)
        e = bpy.data.objects.new('JNT-' + nombre, None)
        sc.collection.objects.link(e)
        e.matrix_world = Matrix.Translation(M.translation) @ M.to_quaternion().to_matrix().to_4x4()
        e.empty_display_size = 0.04
        bpy.context.view_layer.objects.active = e
        e.select_set(True)
        bpy.ops.rigidbody.constraint_add()
        c = e.rigid_body_constraint
        c.type = 'GENERIC'
        c.object1 = cuerpos[padre]
        c.object2 = cuerpos[nombre]
        c.disable_collisions = True
        for eje in 'xyz':
            setattr(c, 'use_limit_lin_' + eje, True)
            setattr(c, 'limit_lin_%s_lower' % eje, 0.0)
            setattr(c, 'limit_lin_%s_upper' % eje, 0.0)
        lim = LIM[nombre]
        if lim is None:
            for eje in 'xyz':
                setattr(c, 'use_limit_ang_' + eje, False)
        else:
            for eje, (a, b) in zip('xyz', lim):
                setattr(c, 'use_limit_ang_' + eje, True)
                setattr(c, 'limit_ang_%s_lower' % eje, R(a))
                setattr(c, 'limit_ang_%s_upper' % eje, R(b))
        e.select_set(False)
    # Apagar la colision entre piezas del propio cuerpo.
    #
    # Blender decide con quien choca cada cuerpo por una mascara de colecciones,
    # que es simetrica: no hay forma de decir "chocad con el suelo pero no entre
    # vosotros". Lo que si vale es que un constraint con disable_collisions
    # apaga esa pareja, asi que se crea uno por cada par que no sea una
    # articulacion de verdad, SIN ningun limite activado: no ata nada, solo
    # desactiva el choque.
    #
    # Hace falta porque las poses de suelta son encogidas: de rodillas el talon
    # queda dentro de la caja de la pelvis, y el solver saca esa penetracion
    # lanzando el cuerpo a dos metros. Se pierde que un brazo no atraviese el
    # pecho; los limites angulares ya evitan lo peor y la estabilidad importa
    # mas en una caida de dos segundos.
    reales = set()
    for nom2, _g, _h, padre2 in PIEZAS:
        if padre2:
            reales.add(frozenset((nom2, padre2)))
    nombres = list(cuerpos)
    for i in range(len(nombres)):
        for j in range(i + 1, len(nombres)):
            a, b = nombres[i], nombres[j]
            if frozenset((a, b)) in reales:
                continue
            e = bpy.data.objects.new('JNT-nc-%s-%s' % (a, b), None)
            sc.collection.objects.link(e)
            e.location = (cuerpos[a].matrix_world.translation + cuerpos[b].matrix_world.translation) * 0.5
            e.empty_display_size = 0.01
            bpy.context.view_layer.objects.active = e
            e.select_set(True)
            bpy.ops.rigidbody.constraint_add()
            c = e.rigid_body_constraint
            c.type = 'GENERIC'
            c.object1 = cuerpos[a]
            c.object2 = cuerpos[b]
            c.disable_collisions = True
            for eje in 'xyz':
                setattr(c, 'use_limit_lin_' + eje, False)
                setattr(c, 'use_limit_ang_' + eje, False)
            e.select_set(False)
    # suelo
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0,0,-0.5))
    suelo = bpy.context.active_object
    suelo.name = 'SUELO-rb'
    suelo.scale = (12, 12, 1)
    suelo.display_type = 'WIRE'
    suelo.hide_render = True
    bpy.ops.rigidbody.object_add(type='PASSIVE')
    suelo.rigid_body.collision_shape = 'BOX'
    suelo.rigid_body.friction = 1.0
    suelo.rigid_body.restitution = 0.0
    return cuerpos, offs, suelo

# ------------------------------------------------- 2. el tramo animado a mano
DE_PIE = dict(upperarm_l=(-14,0,8), upperarm_r=(-14,0,-8),
              lowerarm_l=(0,0,22), lowerarm_r=(0,0,-22), spine_01=(2,0,0))

RODILLAS = [
 (1,  dict(**DE_PIE)),
 (5,  dict(pelvis=(-8,0,0), pelvis_loc=(0,-0.02,-0.02), spine_01=(-14,0,0), spine_02=(-10,0,0),
           spine_03=(-6,0,0), neck_01=(-18,0,0), upperarm_l=(16,0,-28), upperarm_r=(16,0,28),
           lowerarm_l=(0,0,36), lowerarm_r=(0,0,-36))),
 (15, dict(pelvis=(8,0,0), pelvis_loc=(0,-0.20,0.03), spine_01=(14,0,0), spine_02=(10,0,0),
           spine_03=(5,0,0), neck_01=(14,0,0), thigh_l=(6,0,0), thigh_r=(4,0,0),
           calf_l=(-62,0,0), calf_r=(-54,0,0), foot_l=(-14,0,0), foot_r=(-12,0,0),
           upperarm_l=(-4,0,18), upperarm_r=(-4,0,-18), lowerarm_l=(0,0,48), lowerarm_r=(0,0,-48))),
 (27, dict(pelvis=(14,0,0), pelvis_loc=(0,-0.40,0.06), spine_01=(10,0,0), spine_02=(6,0,0),
           neck_01=(22,0,0), thigh_l=(4,0,0), thigh_r=(3,0,0),
           calf_l=(-92,0,0), calf_r=(-90,0,0), foot_l=(-24,0,0), foot_r=(-22,0,0),
           upperarm_l=(-20,0,6), upperarm_r=(-20,0,-6), lowerarm_l=(0,0,22), lowerarm_r=(0,0,-22))),
 (33, dict(pelvis=(22,0,0), pelvis_loc=(0,-0.42,0.07), spine_01=(18,0,0), spine_02=(11,0,0),
           neck_01=(26,0,0), thigh_l=(4,0,0), thigh_r=(3,0,0),
           calf_l=(-94,0,0), calf_r=(-92,0,0), foot_l=(-24,0,0), foot_r=(-22,0,0),
           upperarm_l=(-24,0,2), upperarm_r=(-24,0,-2), lowerarm_l=(0,0,16), lowerarm_r=(0,0,-16))),
]
ATRAS = [
 (1,  dict(**DE_PIE)),
 (4,  dict(pelvis=(-10,0,0), pelvis_loc=(0,0.01,-0.05), spine_01=(-24,0,0), spine_02=(-16,0,0),
           spine_03=(-10,0,0), neck_01=(-26,0,0), upperarm_l=(38,0,-42), upperarm_r=(38,0,42),
           lowerarm_l=(0,0,18), lowerarm_r=(0,0,-18))),
 (12, dict(pelvis=(-30,0,0), pelvis_loc=(0,-0.14,-0.12), spine_01=(-16,0,0), spine_02=(-10,0,0),
           neck_01=(-18,0,0), thigh_l=(30,0,0), thigh_r=(24,0,0), calf_l=(-26,0,0), calf_r=(-20,0,0),
           upperarm_l=(48,0,-30), upperarm_r=(48,0,30))),
 (18, dict(pelvis=(-46,0,0), pelvis_loc=(0,-0.26,-0.18), spine_01=(-12,0,0), spine_02=(-8,0,0),
           neck_01=(-14,0,0), thigh_l=(34,0,0), thigh_r=(28,0,0), calf_l=(-30,0,0), calf_r=(-24,0,0),
           upperarm_l=(46,0,-22), upperarm_r=(46,0,22))),
]
# Tercera muerte: de bruces hacia delante.
#
# Era "se agarra el pecho y cae de costado", y la descarte despues de cinco
# intentos: al caer de lado el brazo de arriba se quedaba suspendido por
# encima del hombro oscilando entre 60 y 68 cm con el torso ya quieto a 26, y
# no encontre que lo sostenia (el hombro acabo sin limites y siguio igual).
# Una caida hacia delante usa la misma dinamica que las otras dos, que si
# asientan, y da una muerte distinta igual: te disparan por la espalda y te
# vas de boca sin meter las manos.
ADELANTE = [
 (1,  dict(**DE_PIE)),
 # el impacto por detras: el tronco se dobla hacia delante y los brazos salen
 (5,  dict(pelvis=(-6,0,0), spine_01=(-12,0,0), spine_02=(-8,0,0), neck_01=(-20,0,0),
           upperarm_l=(24,0,-34), upperarm_r=(24,0,34), lowerarm_l=(0,0,30), lowerarm_r=(0,0,-30))),
 # pasa el punto de equilibrio; las piernas se quedan atras
 (12, dict(pelvis=(22,0,0), pelvis_loc=(0,-0.10,0.04), spine_01=(20,0,0), spine_02=(12,0,0),
           neck_01=(10,0,0), thigh_l=(-10,0,0), thigh_r=(-6,0,0), calf_l=(-24,0,0), calf_r=(-16,0,0),
           upperarm_l=(10,0,-18), upperarm_r=(8,0,16), lowerarm_l=(0,0,46), lowerarm_r=(0,0,-44))),
 # ya se va de boca: a partir de aqui manda la fisica
 (20, dict(pelvis=(46,0,0), pelvis_loc=(0,-0.24,0.10), spine_01=(24,0,0), spine_02=(14,0,0),
           neck_01=(4,0,0), thigh_l=(-18,0,0), thigh_r=(-10,0,0), calf_l=(-40,0,0), calf_r=(-26,0,0),
           foot_l=(-18,0,0), upperarm_l=(20,0,-40), upperarm_r=(18,0,38),
           lowerarm_l=(0,0,56), lowerarm_r=(0,0,-54))),
]
MUERTES = [('A_Death_Knees', RODILLAS, 33), ('A_Death_Back', ATRAS, 18), ('A_Death_Slump', ADELANTE, 20)]

HUESOS = ['pelvis','spine_01','spine_02','spine_03','neck_01','head','clavicle_l','upperarm_l',
          'lowerarm_l','hand_l','clavicle_r','upperarm_r','lowerarm_r','hand_r',
          'thigh_l','calf_l','foot_l','ball_l','thigh_r','calf_r','foot_r','ball_r']
# hueso -> cuerpo que lo manda durante el ragdoll (los que faltan se congelan)
MANDA = {'pelvis':'pelvis','spine_01':'torso','neck_01':'head',
         'upperarm_l':'upperarm_l','lowerarm_l':'lowerarm_l',
         'upperarm_r':'upperarm_r','lowerarm_r':'lowerarm_r',
         'thigh_l':'thigh_l','calf_l':'calf_l','foot_l':'foot_l',
         'thigh_r':'thigh_r','calf_r':'calf_r','foot_r':'foot_r'}
ORDEN = ['pelvis','spine_01','neck_01','upperarm_l','lowerarm_l','upperarm_r','lowerarm_r',
         'thigh_l','calf_l','foot_l','thigh_r','calf_r','foot_r']

def accion_mano(nombre, claves, fin):
    if nombre in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions[nombre])
    act = bpy.data.actions.new(nombre)
    act.use_fake_user = True
    if arm.animation_data is None:
        arm.animation_data_create()
    slot, cb = channelbag_for(act, arm)
    arm.animation_data.action = act
    try:
        arm.animation_data.action_slot = slot
    except Exception:
        pass
    usados = set()
    for _, kv in claves:
        usados |= {k for k in kv if k != 'pelvis_loc'}
    reposo(arm)
    for f, kv in claves:
        bpy.context.scene.frame_set(f)
        reposo(arm)
        for h in usados:
            pb = arm.pose.bones.get(h)
            if not pb:
                continue
            pb.rotation_mode = 'XYZ'
            x, y, z = kv.get(h, (0, 0, 0))
            pb.rotation_euler = Euler((R(x), R(y), R(z)), 'XYZ')
            pb.keyframe_insert('rotation_euler', frame=f)
        pb = arm.pose.bones['pelvis']
        pb.location = Vector(kv.get('pelvis_loc', (0, 0, 0)))
        pb.keyframe_insert('location', frame=f)
    return act

MAXF = 110

def min_z_cuerpos(cuerpos):
    """Punto mas bajo de las cajas de colision, no de la malla."""
    m = 1e9
    for ob in cuerpos.values():
        M = ob.matrix_world
        for c in ob.bound_box:
            m = min(m, (M @ Vector(c)).z)
    return m

def plantar_tramo(nombre, claves, suelta, cuerpos, offs):
    """Sube el tramo animado a mano hasta que ninguna caja entre en el suelo.

    Sin esto el ragdoll nace penetrando el suelo: Bullet saca esa penetracion
    de un impulso y el cuerpo sale disparado. Es lo que mando dos de las tres
    muertes a diez metros de altura en el primer intento. No es cosmetico.
    """
    accion_mano('TMP0_' + nombre, claves, suelta)
    peor = 1e9
    for f in range(1, suelta + 1):
        sc.frame_set(f)
        bpy.context.view_layer.update()
        for nom, grupos, hueso, _ in PIEZAS:
            cuerpos[nom].matrix_world = (arm.matrix_world @ arm.pose.bones[hueso].matrix) @ offs[nom].inverted()
        bpy.context.view_layer.update()
        peor = min(peor, min_z_cuerpos(cuerpos))
    dz = max(0.0, 0.005 - peor)
    if dz > 0.0:
        # el indice 1 de pelvis_loc es el ARRIBA del mundo (medido, no supuesto)
        nuevas = []
        for f, kv in claves:
            kv = dict(kv)
            pl = list(kv.get('pelvis_loc', (0.0, 0.0, 0.0)))
            pl[1] += dz
            kv['pelvis_loc'] = tuple(pl)
            nuevas.append((f, kv))
        claves = nuevas
    return claves, round(peor * 100, 2), round(dz * 100, 2)

def simular(nombre, claves, suelta, cuerpos, offs):
    act = accion_mano('TMP_' + nombre, claves, suelta)
    sc.frame_start, sc.frame_end = 1, MAXF
    rw = sc.rigidbody_world
    rw.point_cache.frame_start = 1
    rw.point_cache.frame_end = MAXF
    # pasada 1: guardar el tramo a mano y dejar los cuerpos EN la pose de
    # suelta, quietos.
    #
    # El intento anterior conducia los cuerpos como cinematicos durante todo el
    # tramo y los soltaba luego, para heredar la velocidad. Reventaba: dos de
    # las tres muertes salian disparadas a tres metros cuatro fotogramas
    # despues de soltar. Arrancar parado pierde esa inercia, pero la suelta
    # cae en un momento de poca velocidad a proposito (el instante en que el
    # cuerpo se queda suspendido antes de vencerse), asi que no se nota.
    for ob in cuerpos.values():
        ob.animation_data_clear()
        ob.rigid_body.kinematic = False
    pose_mano = {}
    for f in range(1, suelta + 1):
        sc.frame_set(f)
        bpy.context.view_layer.update()
        pose_mano[f] = {h: (tuple(arm.pose.bones[h].rotation_euler),
                            tuple(arm.pose.bones[h].location)) for h in HUESOS if h in arm.pose.bones}
    sc.frame_set(suelta)
    bpy.context.view_layer.update()
    for nom, grupos, hueso, _ in PIEZAS:
        cuerpos[nom].matrix_world = (arm.matrix_world @ arm.pose.bones[hueso].matrix) @ offs[nom].inverted()
    bpy.context.view_layer.update()
    # pasada 2: correr la simulacion y grabar
    try:
        bpy.ops.ptcache.free_bake_all()
    except Exception:
        pass
    grabado = {}
    quietos = 0
    fin = MAXF
    prev = None
    diag = {'traza': [], 'reventon': None}
    # el fotograma 1 de la simulacion ES el de suelta: se graba ya indexado
    # por fotograma de la animacion, para que no haya dos numeraciones
    for f in range(1, MAXF + 1):
        sc.frame_set(f)
        bpy.context.view_layer.update()
        fa = suelta + f - 1
        mats = {n: cuerpos[n].matrix_world.copy() for n in cuerpos}
        grabado[fa] = mats
        zmax = max(m.translation.z for m in mats.values())
        if diag['reventon'] is None and zmax > 2.6:
            diag['reventon'] = [fa, round(zmax, 2)]
        if f > 3:
            v = max((mats[n].translation - prev[n].translation).length for n in mats)
            if f % 5 == 0:
                diag['traza'].append([fa, round(v * 100, 2), round(zmax * 100, 1)])
                diag.setdefault('brazo', []).append(
                    [fa, round(mats['upperarm_l'].translation.z * 100, 1),
                         round(mats['lowerarm_l'].translation.z * 100, 1),
                         round(mats['torso'].translation.z * 100, 1)])
            # Se corta en cuanto el cuerpo casi no se mueve, no cuando se para
            # del todo: esperar a la quietud absoluta daba clips de 5,9 s para
            # una muerte, y el ultimo segundo era el cuerpo asentandose un
            # milimetro. Unreal sostiene el ultimo fotograma, asi que ese
            # resto no se ve.
            if v < 0.012:
                quietos += 1
                if quietos >= 4:
                    fin = fa
                    break
            else:
                quietos = 0
        prev = mats
    else:
        fin = suelta + MAXF - 1
    return pose_mano, grabado, fin, diag

def min_z_malla():
    dg = bpy.context.evaluated_depsgraph_get()
    dg.update()
    ev = malla.evaluated_get(dg)
    me = ev.to_mesh()
    z = min((malla.matrix_world @ v.co).z for v in me.vertices)
    ev.to_mesh_clear()
    return z

def escribir(nombre, pose_mano, grabado, suelta, fin, cuerpos, offs):
    if nombre in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions[nombre])
    act = bpy.data.actions.new(nombre)
    act.use_fake_user = True
    slot, cb = channelbag_for(act, arm)
    arm.animation_data.action = act
    try:
        arm.animation_data.action_slot = slot
    except Exception:
        pass
    congelado = pose_mano[suelta]
    for f in range(1, fin + 1):
        sc.frame_set(f)
        reposo(arm)
        if f <= suelta:
            for h, (rot, loc) in pose_mano[f].items():
                pb = arm.pose.bones[h]
                pb.rotation_mode = 'XYZ'
                pb.rotation_euler = Euler(rot, 'XYZ')
                pb.location = Vector(loc)
        else:
            # los huesos sin cuerpo propio se quedan como estaban al soltar:
            # una mano muerta conserva su forma, no vuelve al reposo
            for h, (rot, loc) in congelado.items():
                if h in MANDA:
                    continue
                pb = arm.pose.bones[h]
                pb.rotation_mode = 'XYZ'
                pb.rotation_euler = Euler(rot, 'XYZ')
            bpy.context.view_layer.update()
            mats = grabado[f]
            for intento in range(3):
                for h in ORDEN:
                    pb = arm.pose.bones[h]
                    pb.rotation_mode = 'XYZ'
                    pb.matrix = arm.matrix_world.inverted() @ mats[MANDA[h]] @ offs[MANDA[h]]
                    bpy.context.view_layer.update()
                # El solver puede dejar un hueso por debajo del suelo cuando una
                # articulacion gana al contacto. Aqui se sube el cuerpo ENTERO
                # lo justo para que el vertice mas bajo quede en cero: no
                # deforma la pose, solo la apoya. Nunca baja, asi que durante la
                # caida no toca nada.
                bajo = min_z_malla()
                if bajo >= -0.002:
                    break
                for n in mats:
                    mats[n] = Matrix.Translation((0.0, 0.0, -bajo)) @ mats[n]
                log.setdefault('apoyo_' + nombre, []).append([f, round(-bajo * 100, 2)])
        for h in HUESOS:
            pb = arm.pose.bones.get(h)
            if not pb:
                continue
            pb.rotation_mode = 'XYZ'
            pb.keyframe_insert('rotation_euler', frame=f)
        arm.pose.bones['pelvis'].keyframe_insert('location', frame=f)
    return act

def medir(nombre, fin):
    sc.frame_set(fin)
    dg = bpy.context.evaluated_depsgraph_get()
    dg.update()
    ev = malla.evaluated_get(dg)
    me = ev.to_mesh()
    zs = [(malla.matrix_world @ v.co).z for v in me.vertices]
    ev.to_mesh_clear()
    h = {}
    for b in ['pelvis', 'head', 'hand_l', 'hand_r', 'foot_l', 'foot_r', 'spine_03']:
        h[b] = round((arm.matrix_world @ arm.pose.bones[b].head).z * 100, 1)
    return {'fin': fin, 'min_z_cm': round(min(zs) * 100, 2), 'huesos_z': h}

cuerpos, offs, suelo = construir_ragdoll()
log['cajas'] = {n: [round(v, 3) for v in cuerpos[n].dimensions] for n in cuerpos}
log['masas'] = {n: round(cuerpos[n].rigid_body.mass, 1) for n in cuerpos}
for nombre, claves, suelta in MUERTES:
    claves, peor, dz = plantar_tramo(nombre, claves, suelta, cuerpos, offs)
    pose_mano, grabado, fin, diag = simular(nombre, claves, suelta, cuerpos, offs)
    escribir(nombre, pose_mano, grabado, suelta, fin, cuerpos, offs)
    log[nombre] = medir(nombre, fin)
    log[nombre]['suelta'] = suelta
    log[nombre]['diag'] = diag
    log[nombre]['plantado'] = [peor, dz]
for k in list(bpy.data.actions):
    if k.name.startswith('TMP_') or k.name.startswith('TMP0_'):
        bpy.data.actions.remove(k)
reposo(arm)
arm.animation_data.action = None
bpy.ops.wm.save_mainfile()
print('JSON_START'); print(json.dumps(log, indent=1)); print('JSON_END')
