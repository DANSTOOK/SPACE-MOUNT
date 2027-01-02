"""Genera una mira por familia de arma.

Se dibujan, no se renderizan: una mira es geometria de interfaz, no una foto
de nada. Mismo metodo que los iconos del inventario -- funciones de distancia
sobre una rejilla, rasterizadas al cuadruple y bajadas despues, que es el
antialias.

Blanco roto con alfa, sin color: el color lo pone el HUD si algun dia hace
falta, y cuatro decisiones de color mas habrian peleado con el resto.

    blender --background --python Art/Scripts/reticulas.py
"""

import math
import os
import sys

SALIDA = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                      'Source', 'UI', 'Reticulas')
LADO = 256
SUPER = 4          # se dibuja a 1024 y se baja a 256
BLANCO = (0.92, 0.94, 0.96)


# --- funciones de distancia, en coordenadas -1..1 -------------------------

def d_circulo(x, y, cx, cy, r):
    return math.hypot(x - cx, y - cy) - r


def d_anillo(x, y, cx, cy, r, grosor):
    return abs(math.hypot(x - cx, y - cy) - r) - grosor * 0.5


def d_segmento(x, y, ax, ay, bx, by, grosor):
    vx, vy = bx - ax, by - ay
    wx, wy = x - ax, y - ay
    largo2 = vx * vx + vy * vy
    t = 0.0 if largo2 == 0 else max(0.0, min(1.0, (wx * vx + wy * vy) / largo2))
    return math.hypot(wx - t * vx, wy - t * vy) - grosor * 0.5


def d_arco(x, y, r, grosor, centro_deg, medio_ancho_deg):
    """Un trozo de anillo, para las esquinas del disgregador."""
    ang = math.degrees(math.atan2(y, x))
    delta = (ang - centro_deg + 180.0) % 360.0 - 180.0
    if abs(delta) > medio_ancho_deg:
        return 1e9
    return abs(math.hypot(x, y) - r) - grosor * 0.5


def union(*ds):
    return min(ds)


# --- las cuatro miras ------------------------------------------------------

def pistola(x, y):
    """Punto central y cuatro marcas cortas. Arma de tiro preciso y corto."""
    punto = d_circulo(x, y, 0.0, 0.0, 0.035)
    g = 0.022
    marcas = union(
        d_segmento(x, y, 0.14, 0.0, 0.30, 0.0, g),
        d_segmento(x, y, -0.14, 0.0, -0.30, 0.0, g),
        d_segmento(x, y, 0.0, 0.14, 0.0, 0.30, g),
        d_segmento(x, y, 0.0, -0.14, 0.0, -0.30, g),
    )
    return union(punto, marcas)


def fusil(x, y):
    """Cruz fina y larga con hueco al centro, mas un punto. Precision."""
    g = 0.015
    brazos = union(
        d_segmento(x, y, 0.08, 0.0, 0.62, 0.0, g),
        d_segmento(x, y, -0.08, 0.0, -0.62, 0.0, g),
        d_segmento(x, y, 0.0, 0.08, 0.0, 0.52, g),
        d_segmento(x, y, 0.0, -0.08, 0.0, -0.62, g),
    )
    return union(brazos, d_circulo(x, y, 0.0, 0.0, 0.020))


def subfusil(x, y):
    """Cuatro corchetes abiertos: cono estrecho pero cadencia alta."""
    # Los dos brazos de cada esquina TIENEN que compartir el vertice: sin eso
    # salen cuatro cruces pequenas en vez de cuatro corchetes.
    g = 0.030
    fuera, dentro = 0.48, 0.26
    piezas = []
    for sx, sy in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
        piezas.append(d_segmento(x, y, sx * fuera, sy * fuera, sx * dentro, sy * fuera, g))
        piezas.append(d_segmento(x, y, sx * fuera, sy * fuera, sx * fuera, sy * dentro, g))
    return union(*piezas)


def pesada(x, y):
    """Cuatro arcos anchos: el cono de los cuatro perdigones, a la vista."""
    arcos = union(
        d_arco(x, y, 0.62, 0.045, 45.0, 26.0),
        d_arco(x, y, 0.62, 0.045, 135.0, 26.0),
        d_arco(x, y, 0.62, 0.045, 225.0, 26.0),
        d_arco(x, y, 0.62, 0.045, 315.0, 26.0),
    )
    return union(arcos, d_circulo(x, y, 0.0, 0.0, 0.030))


MIRAS = {
    'T_UI_Reticula_Pistola': pistola,
    'T_UI_Reticula_Fusil': fusil,
    'T_UI_Reticula_Subfusil': subfusil,
    'T_UI_Reticula_Pesada': pesada,
}


def pintar(fn, ruta):
    import bpy
    alto = LADO * SUPER
    acum = [0.0] * (LADO * LADO)
    paso = 2.0 / alto
    for j in range(alto):
        y = -1.0 + (j + 0.5) * paso
        fila = j // SUPER
        for i in range(alto):
            x = -1.0 + (i + 0.5) * paso
            if fn(x, y) <= 0.0:
                acum[fila * LADO + i // SUPER] += 1.0
    n = float(SUPER * SUPER)
    px = []
    for j in range(LADO):
        for i in range(LADO):
            a = min(1.0, acum[j * LADO + i] / n)
            px.extend([BLANCO[0], BLANCO[1], BLANCO[2], a])
    img = bpy.data.images.new(os.path.basename(ruta), width=LADO, height=LADO, alpha=True)
    img.pixels = px
    img.alpha_mode = 'STRAIGHT'
    img.filepath_raw = ruta
    img.file_format = 'PNG'
    img.save()
    bpy.data.images.remove(img)


def main():
    os.makedirs(SALIDA, exist_ok=True)
    hechas = []
    for nombre, fn in MIRAS.items():
        ruta = os.path.join(SALIDA, nombre + '.png')
        pintar(fn, ruta)
        hechas.append((nombre, os.path.getsize(ruta)))
    for nombre, tam in hechas:
        print('RETICULA %s %d bytes' % (nombre, tam))


main()
