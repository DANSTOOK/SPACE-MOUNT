# Space Mount - Art/Scripts/siluetas_armas.py
#
# Una silueta por arma para el medidor de calor del HUD.
#
# Por que: la esquina del arma pintaba SIEMPRE T_UI_BlasterSilueta, que es un
# render del blaster. Con la carabina o el disgregador en la mano el medidor
# ensenyaba una pistola que no llevabas.
#
# Es un render ORTOGRAFICO de la malla de verdad, no un icono dibujado, que es
# como se hizo la del blaster: emision blanca sobre fondo transparente, para
# que el material del medidor la recorte por alfa y la tinte de verde a rojo.
#
# La camara se construye por los EJES PROPIOS de la pieza, no por la caja
# envolvente en mundo: el blaster venia girado en su .blend y la primera
# silueta salio un tubo en diagonal. Se mira por el eje mas fino, con el canyon
# horizontal.
#
# Correr:  blender --background --python Art/Scripts/siluetas_armas.py

import bpy
import json
import math
import os

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ENTRADA = os.path.join(RAIZ, 'Art', 'Export', 'Weapons')
SALIDA = os.path.join(RAIZ, 'Art', 'Source', 'UI', 'Siluetas')
os.makedirs(SALIDA, exist_ok=True)

ANCHO, ALTO = 512, 259           # el mismo lienzo que T_UI_BlasterSilueta
ARMAS = ['SM_Weapon_Carabina', 'SM_Weapon_Avispa', 'SM_Weapon_Disgregador']


def limpiar():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def material_emision():
    mat = bpy.data.materials.new('MAT-silueta')
    mat.use_nodes = True
    n = mat.node_tree.nodes
    l = mat.node_tree.links
    n.clear()
    sal = n.new('ShaderNodeOutputMaterial')
    emi = n.new('ShaderNodeEmission')
    emi.inputs['Color'].default_value = (1.0, 1.0, 1.0, 1.0)
    emi.inputs['Strength'].default_value = 1.0
    l.new(emi.outputs['Emission'], sal.inputs['Surface'])
    return mat


res = {}
for nombre in ARMAS:
    limpiar()
    esc = bpy.context.scene
    bpy.ops.import_scene.fbx(filepath=os.path.join(ENTRADA, nombre + '.fbx'))
    piezas = [o for o in bpy.context.scene.objects if o.type == 'MESH']

    # Rotacion a cero y transformada aplicada: la caja en mundo de una pieza
    # girada sale en diagonal y la silueta es ilegible.
    for o in piezas:
        o.rotation_euler = (0, 0, 0)
    bpy.context.view_layer.update()

    mat = material_emision()
    xs, ys, zs = [], [], []
    for o in piezas:
        o.data.materials.clear()
        o.data.materials.append(mat)
        for v in o.data.vertices:
            p = o.matrix_world @ v.co
            xs.append(p.x); ys.append(p.y); zs.append(p.z)

    centro = ((min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2, (min(zs) + max(zs)) / 2)
    dim = (max(xs) - min(xs), max(ys) - min(ys), max(zs) - min(zs))

    # El eje mas fino es por donde se mira; el canyon (eje largo) va horizontal.
    orden = sorted(range(3), key=lambda i: dim[i])
    fino, medio, largo = orden[0], orden[1], orden[2]

    cam_data = bpy.data.cameras.new('CAM-silueta')
    cam_data.type = 'ORTHO'
    # Un 8% de aire, para que el canto no toque el borde del lienzo.
    cam_data.ortho_scale = max(dim[largo], dim[medio] * ANCHO / ALTO) * 1.08
    cam = bpy.data.objects.new('CAM-silueta', cam_data)
    esc.collection.objects.link(cam)

    pos = list(centro)
    pos[fino] += max(dim) * 4.0
    cam.location = pos
    # Mirar al centro por el eje fino, con el eje largo tumbado en horizontal.
    if fino == 0:
        cam.rotation_euler = (math.pi / 2, 0, math.pi / 2)
    elif fino == 1:
        cam.rotation_euler = (math.pi / 2, 0, math.pi)
    else:
        cam.rotation_euler = (0, 0, 0)
    if largo != (2 if fino != 2 else 1):
        pass
    esc.camera = cam

    esc.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in \
        [i.identifier for i in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items] else 'CYCLES'
    esc.render.resolution_x = ANCHO
    esc.render.resolution_y = ALTO
    esc.render.film_transparent = True
    esc.render.image_settings.file_format = 'PNG'
    esc.render.image_settings.color_mode = 'RGBA'
    esc.view_settings.view_transform = 'Standard'
    destino = os.path.join(SALIDA, 'T_UI_Silueta' + nombre.replace('SM_Weapon_', '') + '.png')
    esc.render.filepath = destino
    bpy.ops.render.render(write_still=True)

    res[nombre] = {'dim_cm': [round(d * 100, 1) for d in dim],
                   'eje_fino': 'XYZ'[fino], 'eje_largo': 'XYZ'[largo],
                   'png': os.path.basename(destino),
                   'bytes': os.path.getsize(destino)}

print('JSON_START')
print(json.dumps(res, indent=1))
print('JSON_END')
