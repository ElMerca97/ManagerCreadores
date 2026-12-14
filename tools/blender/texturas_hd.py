# Texturas con detalle para los estadios, en lugar de los colores lisos de 8 x 8: hormigón pintado, butacas, chapa,
# baldosas, pasto, asfalto, metal cepillado, vidrio, tejas, follaje... Se repiten sin costura (ruido periódico hecho
# con FFT) y cada baldosa de la textura son 4 m del estadio (las UV de los scripts van a 0.25 por metro), o sea 128 px
# por metro a 512. Salen en JPG: con ruido, un PNG pesaría 5 veces más. El motor les hace mipmaps al cargarlas.
#
#   import texturas_hd; ruta = texturas_hd.make("celeste", "4aa8dc", OUT, REL)      # el tipo sale del nombre
#
# El color que se pasa es el promedio de la textura: los estadios mantienen sus colores.

import os
import bpy
import numpy as np

N = 512
KIND = {
    "celeste": "painted", "marino": "painted", "blanco": "painted", "fosa": "painted", "oscuro": "painted",
    "azul": "painted", "amarillo": "painted", "bordo": "painted", "gris": "painted",
    "metal": "metal", "techo": "roof", "explanada": "paving", "vereda": "paving", "suelo": "paving",
    "parque": "grass", "campo": "grass", "calle": "asphalt", "ruta": "asphalt", "arbol": "foliage",
    "tronco": "bark", "teja": "tiles", "arena": "sand", "mar": "water", "vidrio": "glass", "foco": "flat",
    "ladrillo": "brick", "madera": "wood", "tierra": "dirt",
}


def noise(rng, fx, fy=None):
    """Ruido periódico de media 0 y desvío 1 con frecuencias hasta fx (en x) y fy (en y) ciclos por textura."""
    fy = fx if fy is None else fy
    f = np.fft.fftfreq(N) * N
    gx, gy = np.meshgrid(f, f)
    spec = np.fft.fft2(rng.standard_normal((N, N))) * np.exp(-((gx / fx) ** 2 + (gy / fy) ** 2))
    n = np.real(np.fft.ifft2(spec))
    return (n - n.mean()) / (n.std() + 1e-9)


def fbm(rng, base, octaves=4):
    return sum(noise(rng, base * 2 ** o) * 0.55 ** o for o in range(octaves)) / 1.6


def cells(rng, size, offset_rows=False):
    """Un valor al azar (-1..1) por celda de size px, y la posición dentro de la celda (0..1)."""
    y, x = np.mgrid[0:N, 0:N]
    row = y // size
    xs = x + (size // 2) * (row % 2) * offset_rows
    col = (xs // size) % (N // size)
    vals = rng.uniform(-1, 1, (N // size, N // size))
    return vals[row % (N // size), col], (xs % size) / size, (y % size) / size


def build(kind, rng):
    """Devuelve (luminancia relativa N x N, tinte RGB N x N x 3 o None)."""
    y, x = np.mgrid[0:N, 0:N]
    one = np.ones((N, N))
    if kind == "painted":
        lum = 1 + 0.05 * fbm(rng, 6) + 0.02 * noise(rng, 120)
        lum -= 0.03 * np.clip(noise(rng, 40, 3), 0, None)                       # chorreado de lluvia
        lum[(x % 256 < 2) | (y % 256 < 2)] *= 0.82                              # juntas cada 2 m
        return lum, None
    if kind == "seat":
        tint, u, _ = cells(rng, 64)                                             # 8 butacas por baldosa (0.5 m)
        lum = (0.9 + 0.16 * np.sin(np.pi * u)) * (1 + 0.06 * tint) + 0.025 * noise(rng, 100)
        lum[u < 0.07] *= 0.45                                                   # el hueco entre butacas
        lum -= 0.04 * np.clip(fbm(rng, 5), 0, None)                             # sol y mugre
        return lum, None
    if kind == "metal":
        return 1 + 0.06 * noise(rng, 200, 4) + 0.04 * fbm(rng, 4), None         # cepillado
    if kind == "roof":
        lum = 0.86 + 0.14 * np.sin(2 * np.pi * x / 24)                          # chapa ondulada, onda de 19 cm
        lum += 0.07 * fbm(rng, 5) - 0.05 * np.clip(noise(rng, 30, 2), 0, None)
        return lum, None
    if kind == "paving":
        tint, u, v = cells(rng, 64)                                             # baldosas de 50 cm
        lum = 1 + 0.05 * tint + 0.05 * noise(rng, 140) + 0.04 * fbm(rng, 4)
        lum[(u < 0.035) | (v < 0.035)] *= 0.72
        return lum, None
    if kind == "grass":
        hue = fbm(rng, 5)
        tint = np.stack([1 - 0.08 * hue, 1 + 0.05 * hue, 1 - 0.1 * hue], -1)
        return 1 + 0.12 * fbm(rng, 6) + 0.1 * noise(rng, 220), tint
    if kind == "asphalt":
        lum = 1 + 0.1 * noise(rng, 220) + 0.06 * fbm(rng, 4)
        lum += 0.25 * (noise(rng, 250) > 2.6)                                   # piedritas claras
        return lum, None
    if kind == "foliage":
        lum = 1 + 0.22 * fbm(rng, 14) + 0.12 * noise(rng, 120)
        hue = fbm(rng, 8)
        return lum, np.stack([1 + 0.06 * hue, one, 1 - 0.08 * hue], -1)
    if kind == "bark":
        return 1 + 0.18 * noise(rng, 60, 6) + 0.06 * noise(rng, 200), None
    if kind == "tiles":
        tint, u, v = cells(rng, 40, offset_rows=True)                           # tejas de 30 cm
        lum = (0.78 + 0.28 * v) * (1 + 0.07 * tint) + 0.04 * fbm(rng, 6)
        lum[u < 0.05] *= 0.7
        return lum, None
    if kind == "sand":
        return 1 + 0.05 * noise(rng, 220) + 0.05 * np.sin(2 * np.pi * (y + 12 * noise(rng, 4)) / 64), None
    if kind == "water":
        return 1 + 0.12 * noise(rng, 20, 90) + 0.05 * fbm(rng, 4), None
    if kind == "glass":
        _, u, v = cells(rng, 128)                                               # paños de 1 m
        lum = 0.9 + 0.35 * v + 0.05 * fbm(rng, 3)                               # el cielo reflejado arriba
        frame = (u < 0.04) | (v < 0.04)
        lum[frame] = 2.2                                                        # perfiles de aluminio
        return lum, np.where(frame[..., None], 1.0, np.array([0.92, 1.0, 1.15]))
    if kind == "brick":
        tint, u, v = cells(rng, 32, offset_rows=True)                           # ladrillos de 25 cm
        lum = (1 + 0.12 * tint) * (1 + 0.05 * noise(rng, 160)) + 0.03 * fbm(rng, 5)
        lum[((y % 16) < 3) | (u < 0.05)] = 1.35                                 # junta de mortero clara
        return lum, None
    if kind == "wood":
        tint, u, v = cells(rng, 64)                                             # tablones de 50 cm
        lum = (1 + 0.1 * tint) * (1 + 0.08 * noise(rng, 6, 120)) + 0.04 * fbm(rng, 5)
        lum[(y % 64) < 3] *= 0.55                                               # la luz entre tablones
        return lum, None
    if kind == "dirt":
        lum = 1 + 0.1 * fbm(rng, 6) + 0.08 * noise(rng, 220)
        lum += 0.2 * (noise(rng, 250) > 2.4)                                    # piedritas
        hue = fbm(rng, 4)
        return lum, np.stack([1 + 0.04 * hue, one, 1 - 0.06 * hue], -1)
    return one, None


def make(name, hexcolor, out_dir, rel, kind=None):
    """Escribe <out_dir>/<name>.jpg y devuelve su ruta para el juego (rel/<name>.jpg). Borra el PNG liso viejo."""
    kind = kind or KIND.get(name, "painted")
    rgb = np.array([int(hexcolor[i:i + 2], 16) / 255.0 for i in (0, 2, 4)])
    if kind == "flat":
        img = bpy.data.images.new(name, 8, 8, alpha=True)
        img.pixels.foreach_set(np.tile(np.append(rgb, 1.0), 64).astype(np.float32))
        img.filepath_raw = os.path.join(out_dir, name + ".png")
        img.file_format = 'PNG'
        img.save()
        return rel + "/" + name + ".png"
    rng = np.random.default_rng(sum(map(ord, name)) * 7919)              # siempre la misma textura
    lum, tint = build(kind, rng)
    lum = lum / lum.mean()                                                      # el promedio es el color pedido
    col = rgb[None, None, :] * lum[..., None] * (tint if tint is not None else 1.0)
    px = np.concatenate([np.clip(col, 0, 1), np.ones((N, N, 1))], -1).astype(np.float32)
    img = bpy.data.images.new(name, N, N, alpha=False)
    img.pixels.foreach_set(px.ravel())
    path = os.path.join(out_dir, name + ".jpg")
    img.filepath_raw = path
    img.file_format = 'JPEG'
    try:
        img.save(quality=90)
    except TypeError:
        img.save()
    old = os.path.join(out_dir, name + ".png")
    if os.path.exists(old):
        os.remove(old)
    return rel + "/" + name + ".jpg"


def crowd(name, seat_hex, out_dir, rel):
    """El público en alta (tools/creadores/grada.js) con las butacas de atrás del color de las del estadio."""
    data = os.path.normpath(os.path.join(out_dir, *[".."] * len(rel.split("/"))))   # out_dir = data/<rel>
    src = bpy.data.images.load(os.path.join(data, "media", "textures", "stadium", "publico_hd.png"), check_existing=True)
    w, h = src.size
    px = np.array(src.pixels[:], dtype=np.float32).reshape(h, w, 4)
    r, g, b, a = px[..., 0], px[..., 1], px[..., 2], px[..., 3]
    seat = (a > 0.4) & (g > r + 0.04) & (g > b + 0.04)
    rgb = np.array([int(seat_hex[i:i + 2], 16) / 255.0 for i in (0, 2, 4)])
    shade = np.clip(g / (84 / 255.0), 0, 1.2) * 0.85                            # el verde de grada.js ronda 84
    px[seat, :3] = rgb[None, :] * shade[seat][:, None]
    img = bpy.data.images.new(name, w, h, alpha=True)
    img.pixels.foreach_set(px.ravel())
    img.filepath_raw = os.path.join(out_dir, name + ".png")
    img.file_format = 'PNG'
    img.save()
    return rel + "/" + name + ".png"
