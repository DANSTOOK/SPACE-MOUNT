# Utilidades comunes. Blender 5.x guarda las curvas en capas/slots, no en
# action.fcurves: esto devuelve las curvas venga de donde venga.
import bpy

def fcurves_of(action):
    try:
        return list(action.fcurves)
    except AttributeError:
        pass
    out = []
    for layer in action.layers:
        for strip in layer.strips:
            try:
                bags = strip.channelbags
            except AttributeError:
                bags = []
            for cb in bags:
                out.extend(cb.fcurves)
    return out

def channelbag_for(action, obj):
    """La bolsa de canales donde escribir curvas nuevas, creandola si falta."""
    if not action.layers:
        action.layers.new('Base')
    layer = action.layers[0]
    if not layer.strips:
        layer.strips.new(type='KEYFRAME')
    strip = layer.strips[0]
    if not action.slots:
        slot = action.slots.new(id_type='OBJECT', name=obj.name)
    else:
        slot = action.slots[0]
    try:
        cb = strip.channelbag(slot, ensure=True)
    except TypeError:
        cb = strip.channelbag(slot)
    return slot, cb

def reposo(arm):
    """Devuelve TODOS los huesos al reposo. Sin esto, una accion se lleva
    congelada la pose que dejo la anterior (ver CLAUDE.md)."""
    for pb in arm.pose.bones:
        pb.rotation_euler = (0.0, 0.0, 0.0)
        pb.rotation_quaternion = (1.0, 0.0, 0.0, 0.0)
        pb.location = (0.0, 0.0, 0.0)
        pb.scale = (1.0, 1.0, 1.0)
