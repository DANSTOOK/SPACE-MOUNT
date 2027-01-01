# Space Mount - Art/Scripts/iconos_armas.py
#
# Los tres iconos de las armas nuevas, al mismo estilo que los 23 que ya hay:
# dibujo vectorial por funciones de distancia, blanco roto con alfa, sin color
# —el color lo pone el borde de la casilla segun la familia—, rasterizado a
# 512 y bajado a 128, que es el antialias.
#
# La trampa que costo seis iconos la primera vez y conviene no repetir: el
# detalle interior se RESTA de la silueta, no se une. Una union es el minimo de
# las dos distancias, y dentro de una forma rellena la distancia ya es negativa,
# asi que una linea unida no cambia nada y el icono sale liso.
#
# Correr:  blender --background --python Art/Scripts/iconos_armas.py

import bpy
import math
import os

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DEST = os.path.join(RAIZ, 'Art', 'Source', 'UI', 'Icons')
os.makedirs(DEST, exist_ok=True)

GRANDE = 512
FINAL = 128
FACTOR = GRANDE // FINAL


# ------------------------------------------------------- funciones de distancia

def caja(p, centro, medio, giro=0.0):
    dx = p[0] - centro[0]
    dy = p[1] - centro[1]
    if giro != 0.0:
        c, s = math.cos(-giro), math.sin(-giro)
        dx, dy = dx * c - dy * s, dx * s + dy * c
    qx = abs(dx) - medio[0]
    qy = abs(dy) - medio[1]
    fuera = math.hypot(max(qx, 0.0), max(qy, 0.0))
    return fuera + min(max(qx, qy), 0.0)


def circulo(p, centro, r):
    return math.hypot(p[0] - centro[0], p[1] - centro[1]) - r


def anillo(p, centro, r, grosor):
    return abs(circulo(p, centro, r)) - grosor


def segmento(p, a, b, r):
    px, py = p[0] - a[0], p[1] - a[1]
    bx, by = b[0] - a[0], b[1] - a[1]
    largo2 = bx * bx + by * by
    h = 0.0 if largo2 == 0.0 else max(0.0, min(1.0, (px * bx + py * by) / largo2))
    return math.hypot(px - bx * h, py - by * h) - r


def une(*ds):
    return min(ds)


def resta(a, b):
    return max(a, -b)


# ------------------------------------------------------------------- iconos
#
# Todos miran a la derecha y se dibujan en [-1, 1], con la empunyadura abajo a
# la izquierda: asi los tres se leen como la misma familia en la rejilla.

def carabina(p):
    cuerpo = caja(p, (-0.02, 0.10), (0.42, 0.115), 0.0)
    canyon = caja(p, (0.52, 0.12), (0.30, 0.050), 0.0)
    bocacha = caja(p, (0.80, 0.12), (0.075, 0.085), 0.0)
    culata = caja(p, (-0.62, 0.02), (0.22, 0.135), -0.10)
    mango = caja(p, (-0.10, -0.34), (0.095, 0.26), 0.20)
    carril = caja(p, (-0.04, 0.29), (0.26, 0.055), 0.0)
    visor = caja(p, (-0.04, 0.40), (0.20, 0.085), 0.0)
    silueta = une(cuerpo, canyon, bocacha, culata, mango, carril, visor)
    # Huecos: la linea de mira, la ranura del cajon y las aletas de la bocacha.
    hueco = une(caja(p, (-0.04, 0.40), (0.135, 0.028), 0.0),
                caja(p, (0.04, 0.10), (0.16, 0.035), 0.0),
                caja(p, (0.80, 0.12), (0.10, 0.022), 0.0),
                caja(p, (-0.62, 0.02), (0.12, 0.045), -0.10))
    return resta(silueta, hueco)


def avispa(p):
    cuerpo = caja(p, (-0.04, 0.14), (0.34, 0.145), 0.0)
    canyon = caja(p, (0.42, 0.16), (0.24, 0.048), 0.0)
    boca = caja(p, (0.68, 0.16), (0.055, 0.075), 0.0)
    mango = caja(p, (-0.22, -0.34), (0.105, 0.28), 0.22)
    tambor = circulo(p, (0.02, -0.18), 0.215)
    silueta = une(cuerpo, canyon, boca, mango, tambor)
    # El tambor se lee por su anillo interior; sin el es un circulo y ya esta.
    hueco = une(anillo(p, (0.02, -0.18), 0.105, 0.034),
                caja(p, (-0.06, 0.26), (0.13, 0.030), 0.0),
                caja(p, (0.42, 0.16), (0.17, 0.016), 0.0))
    return resta(silueta, hueco)


def disgregador(p):
    cuerpo = caja(p, (-0.16, 0.10), (0.34, 0.150), 0.0)
    canyon = caja(p, (0.30, 0.12), (0.22, 0.105), 0.0)
    # La boca acampanada es lo unico que hay que reconocer de esta arma.
    boca1 = caja(p, (0.58, 0.12), (0.10, 0.195), 0.0)
    boca2 = caja(p, (0.70, 0.12), (0.075, 0.265), 0.0)
    boca3 = caja(p, (0.82, 0.12), (0.070, 0.340), 0.0)
    mango = caja(p, (-0.32, -0.36), (0.105, 0.28), 0.20)
    deposito = caja(p, (-0.10, -0.18), (0.30, 0.085), 0.0)
    silueta = une(cuerpo, canyon, boca1, boca2, boca3, mango, deposito)
    hueco = une(caja(p, (0.86, 0.12), (0.055, 0.255), 0.0),
                caja(p, (-0.10, -0.18), (0.22, 0.030), 0.0),
                caja(p, (-0.20, 0.10), (0.16, 0.040), 0.0))
    return resta(silueta, hueco)


# ------------------------------------------------------------------ rasterizado

def pintar(nombre, fn):
    # Distancia al borde en pixeles grandes: el antialias sale de bajar de 512
    # a 128 promediando, asi que aqui basta con un corte duro.
    alto = [0.0] * (GRANDE * GRANDE)
    for j in range(GRANDE):
        y = (j / (GRANDE - 1.0)) * 2.0 - 1.0
        for i in range(GRANDE):
            x = (i / (GRANDE - 1.0)) * 2.0 - 1.0
            alto[j * GRANDE + i] = 1.0 if fn((x, y)) <= 0.0 else 0.0

    # Bajada a 128 promediando bloques de 4x4.
    pix = []
    for j in range(FINAL):
        for i in range(FINAL):
            s = 0.0
            for dj in range(FACTOR):
                fila = (j * FACTOR + dj) * GRANDE + i * FACTOR
                for di in range(FACTOR):
                    s += alto[fila + di]
            a = s / (FACTOR * FACTOR)
            # Blanco roto, como los 23 que ya estaban: 0,93 de luminancia.
            pix.extend((0.93, 0.93, 0.93, a))

    img = bpy.data.images.new(nombre, width=FINAL, height=FINAL, alpha=True)
    img.pixels = pix
    img.alpha_mode = 'STRAIGHT'
    img.filepath_raw = os.path.join(DEST, nombre + '.png')
    img.file_format = 'PNG'
    img.save()
    lleno = sum(pix[3::4]) / float(FINAL * FINAL)
    return {'relleno': round(lleno, 4), 'bytes': os.path.getsize(img.filepath_raw)}


res = {}
for nombre, fn in (('T_Icon_CarabinaKrahe', carabina),
                   ('T_Icon_Avispa', avispa),
                   ('T_Icon_Disgregador', disgregador)):
    res[nombre] = pintar(nombre, fn)

import json
print('JSON_START')
print(json.dumps(res, indent=1))
print('JSON_END')
