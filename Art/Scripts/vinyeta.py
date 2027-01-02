"""La vinyeta de dano: un marco rojo que solo vive en los bordes.

Se dibuja, no se renderiza. Lo importante del diseno es que el CENTRO sea
completamente transparente: una vinyeta que tine la pantalla entera tapa
justo lo que el jugador necesita ver cuando le queda poca vida, que es al
enemigo. Por eso la opacidad arranca en cero hasta el 55% del radio y solo
entonces sube.

El borde no es un circulo perfecto sino una elipse algo mas ancha que alta,
porque la pantalla lo es: con un circulo, las esquinas de arriba y abajo
quedan mas oscuras que las de los lados y se nota.

    blender --background --python Art/Scripts/vinyeta.py
"""
import math
import os

SALIDA = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                      'Source', 'UI', 'Vinyeta')
LADO = 512
DENTRO = 0.55      # hasta aqui, nada
FUERA = 1.02       # aqui, opacidad plena
ROJO = (0.55, 0.02, 0.02)


def main():
    import bpy
    os.makedirs(SALIDA, exist_ok=True)
    px = []
    for j in range(LADO):
        y = (j + 0.5) / LADO * 2.0 - 1.0
        for i in range(LADO):
            x = ((i + 0.5) / LADO * 2.0 - 1.0) * 0.86   # elipse, no circulo
            r = math.hypot(x, y)
            t = (r - DENTRO) / (FUERA - DENTRO)
            t = min(1.0, max(0.0, t))
            # smoothstep al cuadrado: el arranque es muy suave, asi que la
            # vinyeta no tiene un canto visible donde empieza
            a = (t * t * (3.0 - 2.0 * t)) ** 1.6
            px.extend([ROJO[0], ROJO[1], ROJO[2], a])
    img = bpy.data.images.new('vinyeta', width=LADO, height=LADO, alpha=True)
    img.pixels = px
    img.alpha_mode = 'STRAIGHT'
    img.filepath_raw = os.path.join(SALIDA, 'T_UI_VinyetaDano.png')
    img.file_format = 'PNG'
    img.save()
    print('VINYETA %s %d bytes' % (img.filepath_raw, os.path.getsize(img.filepath_raw)))


main()
