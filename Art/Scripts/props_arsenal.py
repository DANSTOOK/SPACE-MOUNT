# Space Mount - Art/Scripts/props_arsenal.py
#
# Genera los props de los items del inventario y las tres armas nuevas, y los
# exporta a Art/Export/Props/ y Art/Export/Weapons/.
#
# Por que por script y no modelando a mano: son quince mallas de greybox cuyo
# unico requisito es LEERSE a 64 px en una casilla y a dos metros en el suelo.
# Un script se vuelve a correr cuando cambie una medida, y ademas deja escrito
# de donde sale cada tamano.
#
# Convenciones que NO son negociables:
#
#  - Todo en metros, que es la escena de Blender. El exportador ya multiplica
#    por cien al sacar el FBX y Unreal lo lee en centimetros.
#  - PROPS: origen en el centro del volumen, como el cubo al que sustituyen,
#    para que los pickups ya colocados en el mapa no se muevan.
#  - ARMAS: origen EN LA EMPUNYADURA, barril hacia +Y de Blender (que es el
#    -Y de Unreal, el mismo eje que el blaster) y la empunyadura colgando
#    hacia -Z. Asi las tres comparten el giro de agarre que ya estaba medido
#    para el blaster y no hay que volver a resolverlo por arma.
#
# Correr:  blender --background --python Art/Scripts/props_arsenal.py

import bpy
import bmesh
import json
import math
import os

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DEST_PROPS = os.path.join(RAIZ, 'Art', 'Export', 'Props')
DEST_ARMAS = os.path.join(RAIZ, 'Art', 'Export', 'Weapons')
os.makedirs(DEST_PROPS, exist_ok=True)
os.makedirs(DEST_ARMAS, exist_ok=True)

TAU = math.tau
Y90 = (math.pi / 2, 0.0, 0.0)   # cilindro de Z a Y


# ----------------------------------------------------------------- utilidades

def limpiar():
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete(use_global=False)
    for bloque in (bpy.data.meshes, bpy.data.materials):
        for d in list(bloque):
            if d.users == 0:
                bloque.remove(d)


def material(nombre, color, rugosidad=0.6, metal=0.0, emision=0.0):
    m = bpy.data.materials.get(nombre)
    if m is None:
        m = bpy.data.materials.new(nombre)
        m.use_nodes = True
        p = m.node_tree.nodes.get('Principled BSDF')
        if p is not None:
            p.inputs['Base Color'].default_value = (*color, 1.0)
            p.inputs['Roughness'].default_value = rugosidad
            p.inputs['Metallic'].default_value = metal
            if emision > 0.0:
                p.inputs['Emission Color'].default_value = (*color, 1.0)
                p.inputs['Emission Strength'].default_value = emision
    return m


def caja(size, loc=(0, 0, 0), rot=(0, 0, 0), mat=None, bisel=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=loc, rotation=rot)
    o = bpy.context.object
    o.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if bisel > 0.0:
        m = o.modifiers.new('bisel', 'BEVEL')
        m.width = bisel
        m.segments = 1
        bpy.ops.object.modifier_apply(modifier=m.name)
    if mat is not None:
        o.data.materials.append(mat)
    return o


def cil(r, h, loc=(0, 0, 0), rot=(0, 0, 0), seg=12, mat=None):
    bpy.ops.mesh.primitive_cylinder_add(radius=r, depth=h, vertices=seg, location=loc, rotation=rot)
    o = bpy.context.object
    if mat is not None:
        o.data.materials.append(mat)
    return o


def esfera(r, loc=(0, 0, 0), seg=12, anillos=8, mat=None):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=r, segments=seg, ring_count=anillos, location=loc)
    o = bpy.context.object
    if mat is not None:
        o.data.materials.append(mat)
    return o


def cono(r, h, loc=(0, 0, 0), rot=(0, 0, 0), seg=12, mat=None, r2=0.0):
    bpy.ops.mesh.primitive_cone_add(radius1=r, radius2=r2, depth=h, vertices=seg, location=loc, rotation=rot)
    o = bpy.context.object
    if mat is not None:
        o.data.materials.append(mat)
    return o


def unir(nombre, objs, origen='GEOMETRIA'):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()

    o = bpy.context.object
    o.name = nombre
    o.data.name = 'MSH-' + nombre

    # Normales hacia fuera y nada de caras sueltas dentro: una malla generada a
    # base de primitivas superpuestas trae vertices dobles en las juntas.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.remove_doubles(threshold=0.0005)
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode='OBJECT')

    if origen == 'GEOMETRIA':
        bpy.ops.object.origin_set(type='ORIGIN_GEOMETRY', center='BOUNDS')
    else:
        # Origen en el punto que el constructor dejo en (0,0,0): la empunyadura.
        bpy.context.scene.cursor.location = (0.0, 0.0, 0.0)
        bpy.ops.object.origin_set(type='ORIGIN_CURSOR')

    # UV automatico: sin esto las texturas de Unreal se muestrean en un punto,
    # que es el fallo del telon del retrato otra vez.
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=1.15, island_margin=0.02)
    bpy.ops.object.mode_set(mode='OBJECT')

    return o


def medidas(o):
    d = o.dimensions
    return {'cm': [round(d.x * 100, 1), round(d.y * 100, 1), round(d.z * 100, 1)],
            'tris': len(o.data.loop_triangles) if o.data.loop_triangles else sum(
                max(0, len(p.vertices) - 2) for p in o.data.polygons)}


def exportar(o, carpeta):
    bpy.ops.object.select_all(action='DESELECT')
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    ruta = os.path.join(carpeta, o.name + '.fbx')
    bpy.ops.export_scene.fbx(
        filepath=ruta, use_selection=True, object_types={'MESH'},
        mesh_smooth_type='FACE', apply_unit_scale=True, global_scale=1.0,
        add_leaf_bones=False, bake_anim=False,
        axis_forward='-Z', axis_up='Y', use_triangles=True)
    return os.path.getsize(ruta) if os.path.exists(ruta) else 0


# ------------------------------------------------------------------- paletas

MAT_PROP = None
MAT_CUERPO = None
MAT_ACENTO = None


def paletas():
    global MAT_PROP, MAT_CUERPO, MAT_ACENTO
    # Un solo hueco de material en los props: Unreal le mete encima el
    # WorldMaterial del item, que ya esta puesto en los 23 del catalogo.
    MAT_PROP = material('MAT-prop', (0.55, 0.56, 0.58), 0.55, 0.2)
    MAT_CUERPO = material('MAT-arma_cuerpo', (0.09, 0.10, 0.12), 0.42, 0.85)
    MAT_ACENTO = material('MAT-arma_acento', (0.95, 0.42, 0.12), 0.30, 0.1, emision=3.0)


# --------------------------------------------------------------------- props
#
# Las medidas salen de lo que el objeto ES, no de un tamano de casilla: un
# bidon de Helio-3 mide lo que mide un bidon y una placa de circuito cabe en
# una mano. El tamano con el que cae al suelo lo corrige WorldScale en el
# catalogo, que es donde se sabe cuanto mide cada cosa.

def prop_bidon():
    """Bidon presurizado: Helio-3, cartucho de oxigeno."""
    piezas = [cil(0.075, 0.30, (0, 0, 0), mat=MAT_PROP, seg=14)]
    for z in (-0.10, 0.10):
        piezas.append(cil(0.081, 0.022, (0, 0, z), mat=MAT_PROP, seg=14))
    piezas.append(cil(0.020, 0.06, (0, 0, 0.175), mat=MAT_PROP, seg=8))    # valvula
    piezas.append(caja((0.05, 0.012, 0.012), (0, 0, 0.195), mat=MAT_PROP))  # llave
    return unir('SM_Prop_Bidon', piezas)


def prop_caja():
    """Caja de chapa: chatarra, raciones."""
    piezas = [caja((0.30, 0.22, 0.18), mat=MAT_PROP, bisel=0.012)]
    for x in (-0.145, 0.145):
        piezas.append(caja((0.014, 0.23, 0.19), (x, 0, 0), mat=MAT_PROP))
    piezas.append(caja((0.31, 0.04, 0.012), (0, 0, 0.092), mat=MAT_PROP))
    return unir('SM_Prop_Caja', piezas)


def prop_lingote():
    """Lingote biselado: aleacion de titanio, fibra de carbono."""
    o = caja((0.26, 0.11, 0.055), mat=MAT_PROP, bisel=0.016)
    extra = caja((0.20, 0.07, 0.056), (0, 0, 0.004), mat=MAT_PROP, bisel=0.008)
    return unir('SM_Prop_Lingote', [o, extra])


def prop_vial():
    """Vial de inyeccion: estimulante."""
    piezas = [cil(0.024, 0.11, (0, 0, 0), mat=MAT_PROP, seg=10),
              cil(0.028, 0.014, (0, 0, 0.060), mat=MAT_PROP, seg=10),
              cil(0.012, 0.026, (0, 0, 0.078), mat=MAT_PROP, seg=8),
              cil(0.030, 0.010, (0, 0, -0.056), mat=MAT_PROP, seg=10)]
    return unir('SM_Prop_Vial', piezas)


def prop_cristal():
    """Esquirla facetada: cristal de silicio, fragmento alienigena."""
    piezas = []
    bpy.ops.mesh.primitive_cone_add(radius1=0.055, radius2=0.012, depth=0.20, vertices=6, location=(0, 0, 0.02))
    piezas.append(bpy.context.object)
    piezas[0].data.materials.append(MAT_PROP)
    bpy.ops.mesh.primitive_cone_add(radius1=0.050, radius2=0.0, depth=0.07, vertices=6, location=(0, 0, -0.065),
                                    rotation=(math.pi, 0, 0))
    piezas.append(bpy.context.object)
    piezas[1].data.materials.append(MAT_PROP)
    # Dos esquirlas menores, inclinadas: una sola punta se lee como un cono.
    piezas.append(cono(0.026, 0.10, (0.045, 0.01, -0.01), (0.0, 0.55, 0.0), seg=5, mat=MAT_PROP, r2=0.004))
    piezas.append(cono(0.020, 0.075, (-0.040, -0.015, -0.02), (0.0, -0.62, 0.4), seg=5, mat=MAT_PROP, r2=0.003))
    return unir('SM_Prop_Cristal', piezas)


def prop_roca():
    """Terron irregular: regolito, hielo de agua."""
    bpy.ops.mesh.primitive_ico_sphere_add(radius=0.10, subdivisions=2, location=(0, 0, 0))
    o = bpy.context.object
    o.data.materials.append(MAT_PROP)

    # Desplazamiento por vertice con una semilla fija: la misma roca cada vez
    # que se corra el script, que es lo que permite volver a exportarla igual.
    import random
    random.seed(40711)
    bm = bmesh.new()
    bm.from_mesh(o.data)
    for v in bm.verts:
        v.co *= random.uniform(0.74, 1.22)
        v.co.z *= 0.82
    bm.to_mesh(o.data)
    bm.free()
    return unir('SM_Prop_Roca', [o])


def prop_celda():
    """Celda de energia: bateria con bornes y ventana."""
    piezas = [caja((0.10, 0.10, 0.20), mat=MAT_PROP, bisel=0.010)]
    for x in (-0.028, 0.028):
        piezas.append(cil(0.016, 0.022, (x, 0, 0.105), mat=MAT_PROP, seg=8))
    piezas.append(caja((0.042, 0.102, 0.12), (0, 0, -0.01), mat=MAT_PROP))
    piezas.append(caja((0.105, 0.105, 0.014), (0, 0, -0.085), mat=MAT_PROP))
    return unir('SM_Prop_Celda', piezas)


def prop_placa():
    """Placa de circuito: nucleo de datos, placa."""
    piezas = [caja((0.18, 0.13, 0.010), mat=MAT_PROP)]
    piezas.append(caja((0.055, 0.055, 0.012), (0.03, 0.0, 0.010), mat=MAT_PROP))
    for y in (-0.040, 0.040):
        piezas.append(caja((0.09, 0.016, 0.009), (-0.04, y, 0.009), mat=MAT_PROP))
    piezas.append(caja((0.022, 0.09, 0.008), (0.072, 0.0, 0.008), mat=MAT_PROP))
    return unir('SM_Prop_Placa', piezas)


def prop_maletin():
    """Maletin con asa: botiquin, kit de parches."""
    piezas = [caja((0.26, 0.17, 0.12), mat=MAT_PROP, bisel=0.012)]
    piezas.append(caja((0.265, 0.175, 0.012), (0, 0, 0.005), mat=MAT_PROP))
    # Asa: dos montantes y un puente. Es lo que lo distingue de la caja.
    for x in (-0.045, 0.045):
        piezas.append(caja((0.014, 0.018, 0.05), (x, 0, 0.082), mat=MAT_PROP))
    piezas.append(caja((0.105, 0.018, 0.014), (0, 0, 0.103), mat=MAT_PROP))
    piezas.append(caja((0.05, 0.012, 0.014), (0.0, -0.088, 0.02), mat=MAT_PROP))
    return unir('SM_Prop_Maletin', piezas)


def prop_herramienta():
    """Herramienta de mano: multiherramienta, escaner, cortador, llave."""
    piezas = [caja((0.075, 0.048, 0.095), (0, 0, 0), mat=MAT_PROP, bisel=0.010)]   # mango
    piezas.append(caja((0.055, 0.042, 0.055), (0.0, 0.0, 0.072), mat=MAT_PROP, bisel=0.008))
    piezas.append(cil(0.013, 0.12, (0.0, 0.0, 0.155), mat=MAT_PROP, seg=10))       # vastago
    piezas.append(cono(0.020, 0.05, (0.0, 0.0, 0.235), seg=10, mat=MAT_PROP, r2=0.004))
    piezas.append(caja((0.028, 0.050, 0.030), (0.0, 0.040, 0.03), mat=MAT_PROP))   # gatillo
    return unir('SM_Prop_Herramienta', piezas)


def prop_baliza():
    """Baliza de rescate: base troncoconica y antena."""
    piezas = [cono(0.095, 0.12, (0, 0, -0.06), seg=12, mat=MAT_PROP, r2=0.060)]
    piezas.append(cil(0.062, 0.09, (0, 0, 0.045), mat=MAT_PROP, seg=12))
    piezas.append(esfera(0.045, (0, 0, 0.105), mat=MAT_PROP))
    piezas.append(cil(0.008, 0.16, (0, 0, 0.21), mat=MAT_PROP, seg=6))
    for a in range(3):
        ang = a * TAU / 3.0
        piezas.append(caja((0.055, 0.014, 0.014),
                           (math.cos(ang) * 0.075, math.sin(ang) * 0.075, -0.105),
                           (0, 0, ang), mat=MAT_PROP))
    return unir('SM_Prop_Baliza', piezas)


def prop_artefacto():
    """Artefacto alienigena: poliedro con anillo. Moscovio, llave Krahe."""
    bpy.ops.mesh.primitive_ico_sphere_add(radius=0.072, subdivisions=1, location=(0, 0, 0))
    o = bpy.context.object
    o.data.materials.append(MAT_PROP)
    piezas = [o]
    bpy.ops.mesh.primitive_torus_add(major_radius=0.095, minor_radius=0.010,
                                     major_segments=16, minor_segments=6, location=(0, 0, 0))
    t = bpy.context.object
    t.data.materials.append(MAT_PROP)
    t.rotation_euler = (0.38, 0.0, 0.0)
    piezas.append(t)
    piezas.append(cil(0.012, 0.19, (0, 0, 0), (0.0, math.pi / 2, 0.0), mat=MAT_PROP, seg=6))
    return unir('SM_Prop_Artefacto', piezas)


# --------------------------------------------------------------------- armas
#
# Origen en la empunyadura, barril hacia +Y, cuerpo hacia +Z. Ver la cabecera.

def grip(alto=0.135, ancho=0.042, fondo=0.055, inclinacion=0.22):
    """La empunyadura, centrada en el origen y colgando hacia abajo."""
    return [caja((ancho, fondo, alto), (0.0, 0.010, -alto * 0.42),
                 (inclinacion, 0.0, 0.0), mat=MAT_CUERPO, bisel=0.008)]


def arma_carabina():
    """Carabina Krahe: canyon largo, culata y visor. Precision."""
    p = grip(alto=0.140)
    p.append(caja((0.060, 0.30, 0.085), (0.0, 0.115, 0.055), mat=MAT_CUERPO, bisel=0.010))  # cajon
    p.append(cil(0.018, 0.30, (0.0, 0.41, 0.062), Y90, mat=MAT_CUERPO, seg=12))             # canyon
    p.append(cil(0.026, 0.05, (0.0, 0.555, 0.062), Y90, mat=MAT_CUERPO, seg=12))            # bocacha
    p.append(caja((0.050, 0.17, 0.060), (0.0, -0.085, 0.030), (-0.10, 0, 0), mat=MAT_CUERPO, bisel=0.012))  # culata
    p.append(caja((0.030, 0.12, 0.030), (0.0, 0.085, 0.112), mat=MAT_CUERPO, bisel=0.006))  # carril
    p.append(cil(0.022, 0.10, (0.0, 0.085, 0.135), Y90, mat=MAT_ACENTO, seg=10))            # visor
    p.append(caja((0.036, 0.085, 0.030), (0.0, 0.24, 0.018), mat=MAT_ACENTO, bisel=0.006))  # celda
    p.append(caja((0.028, 0.050, 0.028), (0.0, 0.045, -0.002), mat=MAT_CUERPO))             # guardamonte
    return unir('SM_Weapon_Carabina', p, origen='CURSOR')


def arma_avispa():
    """Avispa: repetidor compacto de cadencia alta."""
    p = grip(alto=0.125, ancho=0.038)
    p.append(caja((0.055, 0.165, 0.080), (0.0, 0.070, 0.050), mat=MAT_CUERPO, bisel=0.010))
    p.append(cil(0.013, 0.12, (0.0, 0.205, 0.056), Y90, mat=MAT_CUERPO, seg=10))
    p.append(cil(0.019, 0.035, (0.0, 0.275, 0.056), Y90, mat=MAT_CUERPO, seg=10))
    p.append(cil(0.048, 0.034, (0.0, 0.055, 0.005), (0.0, math.pi / 2, 0.0), mat=MAT_CUERPO, seg=14))  # tambor
    p.append(cil(0.030, 0.038, (0.0, 0.055, 0.005), (0.0, math.pi / 2, 0.0), mat=MAT_ACENTO, seg=14))
    p.append(caja((0.026, 0.055, 0.022), (0.0, 0.120, 0.098), mat=MAT_ACENTO, bisel=0.005))
    p.append(caja((0.026, 0.048, 0.026), (0.0, 0.040, -0.004), mat=MAT_CUERPO))
    return unir('SM_Weapon_Avispa', p, origen='CURSOR')


def arma_disgregador():
    """Disgregador: boca ancha y dos depositos. Perdigones de plasma."""
    p = grip(alto=0.145, ancho=0.048, fondo=0.062)
    p.append(caja((0.075, 0.21, 0.095), (0.0, 0.095, 0.058), mat=MAT_CUERPO, bisel=0.012))
    p.append(cil(0.034, 0.16, (0.0, 0.265, 0.060), Y90, mat=MAT_CUERPO, seg=14))
    p.append(cono(0.072, 0.09, (0.0, 0.375, 0.060), (-math.pi / 2, 0, 0), seg=14, mat=MAT_CUERPO, r2=0.034))
    p.append(cil(0.062, 0.02, (0.0, 0.418, 0.060), Y90, mat=MAT_ACENTO, seg=14))   # boca
    for x in (-0.050, 0.050):
        p.append(cil(0.028, 0.15, (x, 0.055, 0.055), Y90, mat=MAT_CUERPO, seg=10))
        p.append(cil(0.030, 0.020, (x, 0.130, 0.055), Y90, mat=MAT_ACENTO, seg=10))
    p.append(caja((0.032, 0.055, 0.030), (0.0, 0.045, -0.002), mat=MAT_CUERPO))
    return unir('SM_Weapon_Disgregador', p, origen='CURSOR')


# ----------------------------------------------------------------------- main

limpiar()
paletas()

res = {'props': {}, 'armas': {}}

for fn in (prop_bidon, prop_caja, prop_lingote, prop_vial, prop_cristal, prop_roca,
           prop_celda, prop_placa, prop_maletin, prop_herramienta, prop_baliza, prop_artefacto):
    o = fn()
    res['props'][o.name] = medidas(o)
    res['props'][o.name]['bytes'] = exportar(o, DEST_PROPS)

for fn in (arma_carabina, arma_avispa, arma_disgregador):
    o = fn()
    m = medidas(o)
    # La boca del canyon: el vertice mas adelantado en Y, que es lo que Unreal
    # necesita para MuzzleOffset. Se mide, no se estima.
    vs = [o.matrix_world @ v.co for v in o.data.vertices]
    frente = max(vs, key=lambda v: v.y)
    m['boca_cm'] = [round(frente.x * 100, 2), round(frente.y * 100, 2), round(frente.z * 100, 2)]
    m['grip_en_origen'] = [round(o.location.x, 4), round(o.location.y, 4), round(o.location.z, 4)]
    m['bytes'] = exportar(o, DEST_ARMAS)
    res['armas'][o.name] = m

print('JSON_START')
print(json.dumps(res, indent=1))
print('JSON_END')
