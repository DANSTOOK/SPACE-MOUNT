# Space Mount - Art/Scripts/skybox_equirect.py
#
# Convierte las seis caras del cubemap SKYGALAXY en un panorama
# equirectangular .hdr, que es lo UNICO que Unreal sabe leer como TextureCube.
#
# Por que hacia falta: el cielo estaba montado como seis PLANOS con una
# textura cada uno. Seis planos tienen seis juntas, y por mucho solape que se
# les ponga el cielo se lee como una caja. Un cubemap sobre una esfera se
# muestrea por DIRECCION, asi que no tiene juntas: no hay seis mallas.
#
# Unreal no importa seis ficheros sueltos como un TextureCube. Lo que si lee
# es un panorama long-lat en .hdr o .dds, y lo convierte el solo. De ahi este
# script.
#
# El detalle fino lo pone un campo de estrellas generado AQUI, en coordenadas
# esfericas, y no una textura repetida en el material: repetida se ve el
# mosaico, y ademas no puede cruzar la junta entre caras porque no la hay.
# Las caras de origen son de 512 px y no hay ajuste de import que invente
# detalle que no esta; las estrellas si lo aportan, y son gratis.
#
# Correr:  blender --background --python Art/Scripts/skybox_equirect.py

import bpy
import json
import math
import os

import numpy as np

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ORIGEN = os.path.join(RAIZ, 'Art', 'Source', 'Skybox')
SALIDA = os.path.join(ORIGEN, 'T_SkyGalaxy_Panorama.hdr')

ANCHO = 4096
ALTO = 2048

# Convencion de cubemap de OpenGL, que es la que siguen los seis ficheros:
# cada cara trae su vector central, su eje horizontal de imagen y el vertical.
# Ejes en el marco de trabajo Y-arriba; la conversion a Unreal la hace el
# motor al leer el panorama.
CARAS = {
    'px': ('SKYGALAXY_right1',  (1, 0, 0),  (0, 0, -1), (0, -1, 0)),
    'nx': ('SKYGALAXY_left2',   (-1, 0, 0), (0, 0, 1),  (0, -1, 0)),
    'py': ('SKYGALAXY_top3',    (0, 1, 0),  (1, 0, 0),  (0, 0, 1)),
    'ny': ('SKYGALAXY_bottom4', (0, -1, 0), (1, 0, 0),  (0, 0, -1)),
    'pz': ('SKYGALAXY_front5',  (0, 0, 1),  (1, 0, 0),  (0, -1, 0)),
    'nz': ('SKYGALAXY_back6',   (0, 0, -1), (-1, 0, 0), (0, -1, 0)),
}


def cargar(nombre):
    ruta = os.path.join(ORIGEN, nombre + '.exr')
    img = bpy.data.images.load(ruta)
    w, h = img.size
    buf = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(buf)
    # Blender entrega las filas de abajo arriba; la imagen se quiere al reves.
    a = buf.reshape(h, w, 4)[::-1, :, :3].copy()
    bpy.data.images.remove(img)
    return a


caras = {k: cargar(v[0]) for k, v in CARAS.items()}
LADO = caras['px'].shape[0]

# --- direcciones del panorama -------------------------------------------------
v = (np.arange(ALTO, dtype=np.float64) + 0.5) / ALTO          # 0 arriba
u = (np.arange(ANCHO, dtype=np.float64) + 0.5) / ANCHO
theta = v * math.pi                                            # 0 = cenit
phi = u * 2.0 * math.pi
T, P = np.meshgrid(theta, phi, indexing='ij')

dy = np.cos(T)
dx = np.sin(T) * np.sin(P)
dz = np.sin(T) * np.cos(P)

salida = np.zeros((ALTO, ANCHO, 3), dtype=np.float32)

# --- muestreo con fundido en las juntas ---------------------------------------
#
# Antes cada pixel tomaba UNA cara, la del eje dominante. Medido sobre las doce
# aristas del cubo, las seis caras de origen NO son continuas entre si: la junta
# px|nz discrepa 0,038 y px|py 0,024, contra 0,002 de las buenas. Con seleccion
# dura eso se ve como una V en el cielo al mirar hacia arriba.
#
# Y no es que una cara este girada: se probaron las OCHO orientaciones de cada
# una contra sus vecinas (4 giros x 2 espejos) y rot0 gana en las seis. El salto
# esta en el contenido. Lo que si se puede es repartirlo: cerca de una arista se
# mezclan las dos caras, asi que el escalon se convierte en un degradado.

MARGEN = 0.055          # ~3,1 grados de fundido a cada lado de la arista


def suave(t):
    """1 dentro de la cara, 0,5 justo en la arista, 0 pasado el margen."""
    x = np.clip((1.0 + MARGEN - t) / (2.0 * MARGEN), 0.0, 1.0)
    return x * x * (3.0 - 2.0 * x)


def bilineal(img, sc, tc):
    # A 512 px por cara, el vecino mas proximo deja escalones gruesos en un
    # panorama de 4096. El 1 - t es porque el eje vertical de imagen va hacia
    # abajo: sin eso cada cara sale del reves.
    x = np.clip((sc * 0.5 + 0.5) * (LADO - 1), 0, LADO - 1)
    y = np.clip((1.0 - (tc * 0.5 + 0.5)) * (LADO - 1), 0, LADO - 1)
    x0 = np.floor(x).astype(np.int32)
    y0 = np.floor(y).astype(np.int32)
    x1 = np.minimum(x0 + 1, LADO - 1)
    y1 = np.minimum(y0 + 1, LADO - 1)
    fx = (x - x0)[:, None]
    fy = (y - y0)[:, None]
    return (img[y0, x0] * (1 - fx) * (1 - fy) + img[y0, x1] * fx * (1 - fy) +
            img[y1, x0] * (1 - fx) * fy + img[y1, x1] * fx * fy)


# Por franjas de filas: las seis caras sobre 8,4 millones de direcciones de
# golpe no caben comodas en memoria.
PASO = 128
for fa in range(0, ALTO, PASO):
    fb = min(fa + PASO, ALTO)
    d = np.stack([dx[fa:fb], dy[fa:fb], dz[fa:fb]], axis=-1).reshape(-1, 3)
    acum = np.zeros((d.shape[0], 3), dtype=np.float64)
    peso = np.zeros(d.shape[0], dtype=np.float64)
    for clave, (_, n, r, arriba) in CARAS.items():
        n = np.array(n, dtype=np.float64)
        r = np.array(r, dtype=np.float64)
        a = np.array(arriba, dtype=np.float64)
        s = d @ n
        delante = s > 1e-6
        ss = np.where(delante, s, 1.0)
        sc = (d @ r) / ss
        tc = (d @ a) / ss
        w = np.where(delante, suave(np.abs(sc)) * suave(np.abs(tc)), 0.0)
        hay = w > 0.0
        if not hay.any():
            continue
        acum[hay] += bilineal(caras[clave], sc[hay], tc[hay]) * w[hay][:, None]
        peso[hay] += w[hay]
    salida[fa:fb] = (acum / np.maximum(peso, 1e-9)[:, None]).reshape(
        fb - fa, ANCHO, 3).astype(np.float32)

base_media = float(salida.mean())

# --- estrellas ----------------------------------------------------------------
#
# Repartidas de verdad por la esfera: una v uniforme en [0,1] con
# theta = acos(1-2v) no amontona estrellas en los polos, que es lo que pasa si
# se sortea theta directamente.

rng = np.random.default_rng(90211)

def sembrar(cuantas, brillo_min, brillo_max, radio):
    vv = rng.random(cuantas)
    th = np.arccos(1.0 - 2.0 * vv)
    ph = rng.random(cuantas) * 2.0 * math.pi
    jj = np.clip((th / math.pi * ALTO).astype(np.int32), 0, ALTO - 1)
    ii = np.clip((ph / (2.0 * math.pi) * ANCHO).astype(np.int32), 0, ANCHO - 1)
    br = rng.random(cuantas) ** 3.2                      # ley de potencia
    br = brillo_min + br * (brillo_max - brillo_min)
    # Cuatro tonos, como las estrellas de verdad: azuladas, blancas, amarillas
    # y rojizas.
    tonos = np.array([[0.72, 0.82, 1.00], [1.00, 1.00, 1.00],
                      [1.00, 0.94, 0.78], [1.00, 0.80, 0.65]])
    tono = tonos[rng.integers(0, 4, cuantas)]
    for dy_ in range(-radio, radio + 1):
        for dx_ in range(-radio, radio + 1):
            caida = math.exp(-(dx_ * dx_ + dy_ * dy_) / max(0.35, radio * radio * 0.5))
            if caida < 0.02:
                continue
            j2 = np.clip(jj + dy_, 0, ALTO - 1)
            i2 = (ii + dx_) % ANCHO
            np.add.at(salida, (j2, i2), (tono * (br * caida)[:, None]).astype(np.float32))

# La densidad se compensa por latitud al sembrar uniforme en la esfera, asi
# que estos numeros son estrellas reales, no por pixel.
sembrar(26000, 0.04, 0.55, 0)
sembrar(2600, 0.25, 1.30, 1)
sembrar(240, 0.80, 4.00, 2)

# --- guardar ------------------------------------------------------------------
img = bpy.data.images.new('T_SkyGalaxy_Panorama', width=ANCHO, height=ALTO,
                          alpha=False, float_buffer=True)
plano = np.ones((ALTO, ANCHO, 4), dtype=np.float32)
plano[:, :, :3] = salida[::-1]            # Blender guarda de abajo arriba
img.pixels.foreach_set(plano.reshape(-1))
img.file_format = 'HDR'
img.filepath_raw = SALIDA
img.save()

# --- comprobaciones -----------------------------------------------------------
#
# Una junta mal pegada se ve como un salto grande y localizado en el gradiente
# horizontal. Si el mayor salto esta en el mismo orden que los habituales, no
# hay costura.
grad = np.abs(np.diff(salida.mean(axis=2), axis=1))
res = {
    'panorama': [ANCHO, ALTO],
    'cara_origen_px': LADO,
    'bytes': os.path.getsize(SALIDA),
    'luminancia_media_sin_estrellas': round(base_media, 5),
    'luminancia_media_final': round(float(salida.mean()), 5),
    'gradiente_mediano': round(float(np.median(grad)), 6),
    'gradiente_p999': round(float(np.percentile(grad, 99.9)), 6),
    'gradiente_maximo': round(float(grad.max()), 6),
}
print('JSON_START')
print(json.dumps(res, indent=1))
print('JSON_END')
