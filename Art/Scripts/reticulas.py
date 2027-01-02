"""Genera una mira por familia de arma.

Se dibujan, no se renderizan: una mira es geometria de interfaz, no una foto
de nada. Mismo metodo que los iconos del inventario -- funciones de distancia
sobre una rejilla, rasterizadas al cuadruple y bajadas despues, que es el
antialias.

DOS COSAS QUE LA PRIMERA VERSION HIZO MAL, y las dos se ven en partida:

1. El trazo era de 0,015 en coordenadas -1..1, o sea 2 px sobre 256. A los
   72 px a los que el HUD pinta la mira eso es MEDIO PIXEL: el fusil salia
   como una rayita vertical y los brazos horizontales no se veian. El trazo
   se dimensiona ahora desde el tamano en pantalla hacia atras.
2. Era blanco puro sin contorno. El suelo lunar es claro y el cielo oscuro,
   asi que una mira de un solo tono desaparece en la mitad de los encuadres.
   Ahora cada forma lleva un HALO OSCURO alrededor, que es lo que hace que
   se lea sobre cualquier fondo. Es la misma leccion que el contorno de 1 px
   del texto del HUD.

    blender --background --python Art/Scripts/reticulas.py
"""

import math
import os

SALIDA = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                      'Source', 'UI', 'Reticulas')
LADO = 256
SUPER = 4          # se dibuja a 1024 y se baja a 256
BLANCO = (0.95, 0.96, 0.98)
OSCURO = (0.02, 0.02, 0.03)
ALFA_HALO = 0.80

# El HUD pinta la mira a 96 px. 1 unidad de -1..1 son 48 px en pantalla, asi
# que un trazo de 0,062 son 3 px: el minimo que se lee sin parecer un pelo.
HALO = 0.030       # cuanto sobresale el halo oscuro, en las mismas unidades


# --- funciones de distancia, en coordenadas -1..1 -------------------------

def d_circulo(x, y, cx, cy, r):
    return math.hypot(x - cx, y - cy) - r


def d_segmento(x, y, ax, ay, bx, by, grosor):
    vx, vy = bx - ax, by - ay
    wx, wy = x - ax, y - ay
    largo2 = vx * vx + vy * vy
    t = 0.0 if largo2 == 0 else max(0.0, min(1.0, (wx * vx + wy * vy) / largo2))
    return math.hypot(wx - t * vx, wy - t * vy) - grosor * 0.5


def d_arco(x, y, r, grosor, centro_deg, medio_ancho_deg):
    """Un trozo de anillo, para el cono del disgregador."""
    ang = math.degrees(math.atan2(y, x))
    delta = (ang - centro_deg + 180.0) % 360.0 - 180.0
    if abs(delta) > medio_ancho_deg:
        # Fuera del sector, la distancia es a la punta del arco, no infinito:
        # con 1e9 el halo se cortaba en seco y el arco quedaba con los
        # extremos planos y sin contorno.
        ex = r * math.cos(math.radians(centro_deg + medio_ancho_deg * (1 if delta > 0 else -1)))
        ey = r * math.sin(math.radians(centro_deg + medio_ancho_deg * (1 if delta > 0 else -1)))
        return math.hypot(x - ex, y - ey) - grosor * 0.5
    return abs(math.hypot(x, y) - r) - grosor * 0.5


def union(*ds):
    return min(ds)


# --- las cuatro miras ------------------------------------------------------

def pistola(x, y):
    """Punto central y cuatro marcas cortas. Tiro preciso y corto."""
    g = 0.058
    return union(
        d_circulo(x, y, 0.0, 0.0, 0.048),
        d_segmento(x, y, 0.20, 0.0, 0.44, 0.0, g),
        d_segmento(x, y, -0.20, 0.0, -0.44, 0.0, g),
        d_segmento(x, y, 0.0, 0.20, 0.0, 0.44, g),
        d_segmento(x, y, 0.0, -0.20, 0.0, -0.44, g),
    )


def fusil(x, y):
    """Cruz con hueco y punto. El brazo de abajo es mas largo: da vertical
    sin tener que pensarla, que es lo que se quiere de un arma de alcance."""
    g = 0.050
    return union(
        d_circulo(x, y, 0.0, 0.0, 0.034),
        d_segmento(x, y, 0.16, 0.0, 0.66, 0.0, g),
        d_segmento(x, y, -0.16, 0.0, -0.66, 0.0, g),
        d_segmento(x, y, 0.0, 0.16, 0.0, 0.58, g),
        d_segmento(x, y, 0.0, -0.16, 0.0, -0.82, g),
    )


def subfusil(x, y):
    """Cuatro corchetes abiertos: cono estrecho pero cadencia alta."""
    # Los dos brazos de cada esquina TIENEN que compartir el vertice: sin eso
    # salen cuatro cruces pequenas en vez de cuatro corchetes.
    g = 0.062
    fuera, dentro = 0.52, 0.22
    piezas = [d_circulo(x, y, 0.0, 0.0, 0.040)]
    for sx, sy in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
        piezas.append(d_segmento(x, y, sx * fuera, sy * fuera, sx * dentro, sy * fuera, g))
        piezas.append(d_segmento(x, y, sx * fuera, sy * fuera, sx * fuera, sy * dentro, g))
    return union(*piezas)


def pesada(x, y):
    """Cuatro arcos anchos: el cono de los cuatro perdigones, a la vista."""
    arcos = union(
        d_arco(x, y, 0.62, 0.090, 45.0, 30.0),
        d_arco(x, y, 0.62, 0.090, 135.0, 30.0),
        d_arco(x, y, 0.62, 0.090, 225.0, 30.0),
        d_arco(x, y, 0.62, 0.090, 315.0, 30.0),
    )
    return union(arcos, d_circulo(x, y, 0.0, 0.0, 0.055))


MIRAS = {
    'T_UI_Reticula_Pistola': pistola,
    'T_UI_Reticula_Fusil': fusil,
    'T_UI_Reticula_Subfusil': subfusil,
    'T_UI_Reticula_Pesada': pesada,
}


def pintar(fn, ruta):
    import bpy
    alto = LADO * SUPER
    n_sub = float(SUPER * SUPER)
    blanco = [0.0] * (LADO * LADO)
    halo = [0.0] * (LADO * LADO)
    paso = 2.0 / alto
    for j in range(alto):
        y = -1.0 + (j + 0.5) * paso
        fila = (j // SUPER) * LADO
        for i in range(alto):
            d = fn(-1.0 + (i + 0.5) * paso, y)
            if d > HALO:
                continue
            k = fila + i // SUPER
            halo[k] += 1.0
            if d <= 0.0:
                blanco[k] += 1.0
    px = []
    for k in range(LADO * LADO):
        aw = min(1.0, blanco[k] / n_sub)
        ad = min(1.0, halo[k] / n_sub) * ALFA_HALO
        # Blanco encima del halo, alfa recta: sin esto el halo tine de gris
        # el trazo y la mira pierde el filo.
        a = aw + ad * (1.0 - aw)
        if a <= 0.0:
            px.extend([0.0, 0.0, 0.0, 0.0])
            continue
        pd = ad * (1.0 - aw)
        px.extend([(BLANCO[0] * aw + OSCURO[0] * pd) / a,
                   (BLANCO[1] * aw + OSCURO[1] * pd) / a,
                   (BLANCO[2] * aw + OSCURO[2] * pd) / a,
                   a])
    img = bpy.data.images.new(os.path.basename(ruta), width=LADO, height=LADO, alpha=True)
    img.pixels = px
    img.alpha_mode = 'STRAIGHT'
    img.filepath_raw = ruta
    img.file_format = 'PNG'
    img.save()
    bpy.data.images.remove(img)


def main():
    os.makedirs(SALIDA, exist_ok=True)
    for nombre, fn in MIRAS.items():
        ruta = os.path.join(SALIDA, nombre + '.png')
        pintar(fn, ruta)
        print('RETICULA %s %d bytes' % (nombre, os.path.getsize(ruta)))


main()
