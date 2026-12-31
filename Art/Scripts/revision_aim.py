import bpy, sys, math, os
sys.path.append(r"C:/Users/defaultuser0/Documents/Unreal Projects/PrototipAI/Art/Scripts")
from lib import reposo
from mathutils import Vector

DEST = r"C:/Users/defaultuser0/AppData/Local/Temp/claude/s/939686629906/scratchpad/blender"
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
sc = bpy.context.scene

# El .blend guarda el ragdoll montado (objetos RB-, JNT-, SUELO-rb). Hay que
# esconderlos a mano o salen en el render (aviso de CLAUDE.md).
for o in bpy.data.objects:
    if o.name.startswith(('RB-', 'JNT-', 'SUELO-rb', 'P_')) or o.name.startswith('LGT'):
        o.hide_render = True

reposo(arm)
aim = bpy.data.actions['A_Aim']
arm.animation_data_create()
arm.animation_data.action = aim
if aim.slots:
    arm.animation_data.action_slot = aim.slots[0]

# Camara propia, para no tocar la que ya existe
cam_data = bpy.data.cameras.new('CAM-revaim')
cam_data.lens = 50
cam = bpy.data.objects.new('CAM-revaim', cam_data)
sc.collection.objects.link(cam)
sc.camera = cam

sol_data = bpy.data.lights.new('LGT-revaim', type='SUN')
sol_data.energy = 4.0
sol = bpy.data.objects.new('LGT-revaim', sol_data)
sol.rotation_euler = (math.radians(55), 0, math.radians(35))
sc.collection.objects.link(sol)
sol.hide_render = False

sc.render.engine = 'BLENDER_WORKBENCH'
sc.render.resolution_x = 900
sc.render.resolution_y = 1100
sc.render.film_transparent = False

objetivo = Vector((0.0, -0.25, 1.25))
VISTAS = {
    'frente': Vector((0.0, -2.6, 1.35)),
    'tresquartos': Vector((-1.5, -1.5, 1.45)),
    'arriba': Vector((-0.6, -1.5, 2.1)),
}

sc.frame_set(1)
bpy.context.view_layer.update()

for nombre, pos in VISTAS.items():
    cam.location = pos
    d = objetivo - pos
    cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = os.path.join(DEST, 'aim_' + nombre + '.png')
    bpy.ops.render.render(write_still=True)
    print('RENDER', nombre)
print('LISTO')
