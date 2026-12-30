# Renderiza las tres muertes CON SUELO A LA VISTA.
#
# La tanda anterior se juzgo con renders sin suelo y por eso colaron tres poses
# flotando: sin una referencia de apoyo, un cuerpo a 30 cm del suelo y uno
# apoyado se ven igual. El plano de aqui es la unica diferencia que importa.
import bpy, json, sys, os, math
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in dir() else '.')
from lib import reposo

arm = bpy.data.objects['ARM-astronaut']
sc = bpy.context.scene
DEST = r"C:/Users/defaultuser0/Documents/Unreal Projects/PrototipAI/Art/Previews"

# suelo visible: rejilla clara para que se note el contacto
if 'VIS-suelo' in bpy.data.objects:
    bpy.data.objects.remove(bpy.data.objects['VIS-suelo'], do_unlink=True)
bpy.ops.mesh.primitive_plane_add(size=8.0, location=(0, 0, 0))
suelo = bpy.context.active_object
suelo.name = 'VIS-suelo'
mat = bpy.data.materials.new('MAT-visuelo')
mat.use_nodes = False
mat.diffuse_color = (0.22, 0.24, 0.27, 1.0)
suelo.data.materials.append(mat)

# los cuerpos del ragdoll no deben salir en el render
for o in bpy.data.objects:
    if o.name.startswith('RB-') or o.name.startswith('JNT-') or o.name == 'SUELO-rb':
        o.hide_render = True

for o in bpy.data.objects:
    if o.name.startswith('GEO-helmet') or o.name == 'SM_AstronautHelmet' or o.name == 'GEO-astronaut_highpoly' or o.name.startswith('P_'):
        o.hide_render = True

if 'CAM-muerte' in bpy.data.objects:
    bpy.data.objects.remove(bpy.data.objects['CAM-muerte'], do_unlink=True)
cam_d = bpy.data.cameras.new('CAM-muerte')
cam_d.type = 'ORTHO'
cam_d.ortho_scale = 2.6
cam = bpy.data.objects.new('CAM-muerte', cam_d)
sc.collection.objects.link(cam)
# tres cuartos desde arriba: una camara de perfil pura esconde si el cuerpo
# esta girado, y una cenital esconde la altura. Esta ensena las dos cosas.
cam.location = (3.4, -3.0, 1.9)
d = Vector((0, 0, 0.35)) - Vector(cam.location)
cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
sc.camera = cam

sc.render.engine = 'BLENDER_WORKBENCH'
sc.render.resolution_x = 520
sc.render.resolution_y = 400
sc.render.resolution_percentage = 100
sc.render.film_transparent = False
sc.display.shading.light = 'STUDIO'
sc.display.shading.show_shadows = True

out = {}
for nombre, corto in [('A_Death_Knees','Knees'), ('A_Death_Back','Back'), ('A_Death_Slump','Slump')]:
    act = bpy.data.actions.get(nombre)
    if act is None:
        out[corto] = 'NO EXISTE'
        continue
    reposo(arm)
    arm.animation_data.action = act
    try:
        arm.animation_data.action_slot = act.slots[0]
    except Exception:
        pass
    fin = int(act.frame_range[1])
    frames = [1, max(2, int(fin*0.35)), max(3, int(fin*0.65)), fin]
    for fr in frames:
        sc.frame_set(fr)
        sc.render.filepath = os.path.join(DEST, 'Muerte2_%s_f%02d.png' % (corto, fr))
        bpy.ops.render.render(write_still=True)
    out[corto] = {'fin': fin, 'frames': frames}
print('JSON_START'); print(json.dumps(out)); print('JSON_END')
