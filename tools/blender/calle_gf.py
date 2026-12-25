# Las calles por donde van los hinchas a la cancha en la presentación y la bandera que llevan en la mano. El juego pone una
# frente a cualquier estadio (src/onthepitch/intro.cpp, que antes despeja ese lugar): un barrio, un pueblo o el centro de una
# ciudad, según cuál sea. Los banderines y los trapos usan las texturas de la hinchada, que el juego pinta con los colores,
# el escudo y el nombre del local.
#
#   blender -b -P tools/blender/calle_gf.py [-- --render <carpeta>]
#
# Genera en data/media/objects/stadiums/hinchada/: calle_barrio.ase, calle_pueblo.ase y calle_ciudad.ase (el estadio queda
# hacia +Y; de y = -72 a -16 hay casas y de ahí a -5 sigue la calle abierta, para que se lo vea) y bandera_mano_local.ase /
# bandera_mano_visita.ase (origen en la mano, la tela en el plano x = 0). Y en la carpeta de cada estadio con letrero.png,
# cartel.ase: su nombre, para colgarlo en la fachada que se ve desde la calle (origen en el centro, mira a -Y).

import bpy, bmesh, math, os, random, sys
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.abspath(os.path.join(HERE, "..", "..", "data"))
OUT = os.path.join(DATA, "media", "objects", "stadiums", "hinchada")
sys.path.insert(0, HERE)
import ase_export

bpy.ops.wm.read_factory_settings(use_empty=True)
UV01 = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]


def mat(name, diffuse, shine=0.1, strength=0.05):
    m = bpy.data.materials.new(name)
    m["gf_diffuse"], m["gf_bump"], m["gf_specular"] = diffuse, "", ""
    m["gf_selfillum"], m["gf_shine"], m["gf_shinestrength"] = 0.0, shine, strength
    return m


B = "media/objects/stadiums/barrio/"
F = "media/objects/stadiums/bombonera/"
METAL = mat("metal", B + "metal.jpg", 0.4, 0.3)
DARK = mat("oscuro", B + "oscuro.jpg")
WHITE = mat("blanco", B + "blanco.jpg")
ROAD = mat("calle", B + "calle.jpg")
WALK = mat("vereda", B + "vereda.jpg")
GRASS = mat("pasto", B + "pasto.jpg")
FLATROOF = mat("azotea", B + "azotea.jpg")
TILES = mat("teja", B + "teja.jpg")
WOOD = mat("madera", B + "madera.jpg")
TRUNK = mat("tronco", B + "tronco.jpg")
TREE = mat("arbol", B + "arbol.jpg")
SHEET = mat("chapa", B + "chapa.jpg", 0.3, 0.2)
GLASS = mat("vidrio", B + "vidrio.jpg", 0.3, 0.5)
LAMP = mat("foco", B + "foco.png")
LAMP["gf_selfillum"] = 1.0
HOUSES = [mat("casa_%d" % i, B + "casa_%d.png" % i) for i in range(6)]       # 8 x 4 m, una puerta y dos ventanas
BLOCKS = [mat(n, F + n + ".png") for n in ("fachada_blanca", "fachada_beige", "fachada_gris", "fachada_vidrio")]   # 12 x 24 m
CARS = [WHITE, mat("dorado", B + "dorado.jpg", 0.4, 0.4), mat("negro", B + "negro.jpg", 0.4, 0.4), mat("rojo", "media/objects/stadiums/wembley/acento.jpg", 0.4, 0.4),
        mat("celeste", "media/objects/stadiums/centenario/acento.jpg", 0.4, 0.4)]
CLOTH = mat("trapo_local", "media/objects/stadiums/hinchada/trapo_local.png")
FLAG = {s: mat("bandera_" + s, "media/objects/stadiums/hinchada/bandera_%s.png" % s) for s in ("local", "visita")}
MATS = [METAL, DARK, WHITE, ROAD, WALK, GRASS, FLATROOF, TILES, WOOD, TRUNK, TREE, SHEET, GLASS, LAMP, *HOUSES, *BLOCKS, *CARS[1:],
        CLOTH, FLAG["local"], FLAG["visita"]]

def new_bm():
    bm = bmesh.new()
    return bm, bm.loops.layers.uv.new("UVMap")


def to_object(name, bm):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for m in MATS:
        mesh.materials.append(m)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def quad(bm, uvl, pts, material, uvs=None, scale=0.5):
    f = bm.faces.new([bm.verts.new(p) for p in pts])
    f.material_index = MATS.index(material)
    f.normal_update()
    if not uvs:  # proyección por la cara dominante
        n = f.normal
        ax = max(range(3), key=lambda k: abs(n[k]))
        a, b = [k for k in range(3) if k != ax]
        uvs = [(l.vert.co[a] * scale, l.vert.co[b] * scale) for l in f.loops]
    for l, uv in zip(f.loops, uvs):
        l[uvl].uv = uv


def box(bm, uvl, center, size, material):
    (cx, cy, cz), (sx, sy, sz) = center, [s / 2.0 for s in size]
    v = [(cx + dx * sx, cy + dy * sy, cz + dz * sz) for dz in (-1, 1) for dy in (-1, 1) for dx in (-1, 1)]
    for idx in ((0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)):
        quad(bm, uvl, [v[i] for i in idx], material)


def cloth_y(bm, uvl, x0, x1, y, z0, z1, material):
    """Tela de dos caras en el plano y = cte, de frente a -Y."""
    quad(bm, uvl, [(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], material, UV01)
    quad(bm, uvl, [(x0, y + 0.02, z1), (x1, y + 0.02, z1), (x1, y + 0.02, z0), (x0, y + 0.02, z0)], material, UV01[::-1])


def cloth_x(bm, uvl, x, y0, y1, z0, z1, material):
    """Tela de dos caras en el plano x = cte."""
    quad(bm, uvl, [(x, y1, z0), (x, y0, z0), (x, y0, z1), (x, y1, z1)], material, UV01)
    quad(bm, uvl, [(x - 0.02, y1, z1), (x - 0.02, y0, z1), (x - 0.02, y0, z0), (x - 0.02, y1, z0)], material, UV01[::-1])


Y0, Y1, OPEN = -72.0, -16.0, -5.0             # las casas van de Y0 a Y1; la calle sigue hasta OPEN
ROAD_X, WALK_X = 5.0, 8.0                    # medio ancho de la calzada; hasta dónde llega la vereda


def wall(bm, uvl, sx, x, y0, y1, z0, z1, material, uv=(0.0, 0.0, 1.0, 1.0)):
    """Pared en x = cte que mira a la calle (hacia el eje): sx = de qué lado está. uv = recorte de la textura."""
    u0, v0, u1, v1 = uv
    a, b = (y0, y1) if sx < 0 else (y1, y0)
    quad(bm, uvl, [(x, a, z0), (x, b, z0), (x, b, z1), (x, a, z1)], material, [(u0, v0), (u1, v0), (u1, v1), (u0, v1)])


PLAIN = (0.01, 0.2, 0.05, 0.9)               # el revoque de las texturas de casa, sin puerta ni ventanas


def side_walls(bm, uvl, sx, x, depth, y0, y1, z1, material, uv):
    """Las medianeras (las dos caras que dan a lo largo de la calle)."""
    u0, v0, u1, v1 = uv
    xa, xb = min(x, x + sx * depth), max(x, x + sx * depth)
    uvs = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
    quad(bm, uvl, [(xa, y0, 0.0), (xb, y0, 0.0), (xb, y0, z1), (xa, y0, z1)], material, uvs)
    quad(bm, uvl, [(xb, y1, 0.0), (xa, y1, 0.0), (xa, y1, z1), (xb, y1, z1)], material, uvs)


def house(bm, uvl, rng, sx, x, y0, y1, material, floors, gable):
    """Casa: planta baja con puerta; el piso de arriba, sólo ventanas. Techo de tejas a dos aguas o azotea con baranda."""
    depth, h = 8.0, 3.8
    wall(bm, uvl, sx, x, y0, y1, 0.0, h, material)
    if floors > 1:
        u = (0.2, 0.72) if HOUSES.index(material) % 2 == 0 else (0.36, 0.9)   # el tramo de las ventanas, sin la puerta
        wall(bm, uvl, sx, x, y0, y1, h, h + 3.2, material, (u[0], 0.2, u[1], 1.0))
        yc = y0 + (y1 - y0) * rng.uniform(0.35, 0.65)                       # el balcón, con su baranda
        box(bm, uvl, (x - sx * 0.55, yc, h + 0.06), (1.1, 3.6, 0.16), WHITE)
        for k in range(10):
            box(bm, uvl, (x - sx * 1.04, yc - 1.75 + k * 3.5 / 9, h + 0.55), (0.05, 0.05, 0.85), DARK)
        box(bm, uvl, (x - sx * 1.04, yc, h + 1.0), (0.08, 3.6, 0.07), DARK)
        for s in (-1, 1):
            box(bm, uvl, (x - sx * 0.55, yc + s * 1.77, h + 1.0), (1.0, 0.07, 0.07), DARK)
        h += 3.2
    door = (0.83, 0.17)[HOUSES.index(material) % 2]                          # dónde está la puerta en la textura
    yd = y0 + (y1 - y0) * (door if sx < 0 else 1.0 - door)
    box(bm, uvl, (x - sx * 0.3, yd, 0.12), (0.6, 1.5, 0.24), WALK)           # escalón y alero de la puerta
    box(bm, uvl, (x - sx * 0.4, yd, 2.75), (0.8, 1.7, 0.1), TILES)
    side_walls(bm, uvl, sx, x, depth, y0, y1, h, material, PLAIN)
    xa, xb, xm = x - sx * 0.5, x + sx * (depth + 0.5), x + sx * depth / 2.0
    if gable:
        top = h + 2.2
        for xe in (xa, xb):                                                  # las dos aguas
            pts = [(xe, y0 - 0.3, h - 0.1), (xe, y1 + 0.3, h - 0.1), (xm, y1 + 0.3, top), (xm, y0 - 0.3, top)]
            quad(bm, uvl, pts if xe > xm else pts[::-1], TILES, None, 0.25)
        for y, s in ((y0, -1), (y1, 1)):                                    # los triángulos de las puntas
            pts = [(min(xa, xb) + 0.5, y, h), (max(xa, xb) - 0.5, y, h), (xm, y, top - 0.1)]
            quad(bm, uvl, pts if s < 0 else pts[::-1], material, [(0.01, 0.3), (0.05, 0.3), (0.03, 0.6)])
        box(bm, uvl, (xm + sx * 1.6, y0 + 1.8, top), (0.7, 0.7, 1.8), WHITE)  # la chimenea
        box(bm, uvl, (xm + sx * 1.6, y0 + 1.8, top + 0.95), (0.9, 0.9, 0.14), DARK)
    else:
        lo, hi = min(x, x + sx * depth), max(x, x + sx * depth)
        quad(bm, uvl, [(lo, y0, h), (hi, y0, h), (hi, y1, h), (lo, y1, h)], FLATROOF, None, 0.25)
        box(bm, uvl, (x + sx * 0.1, (y0 + y1) / 2.0, h + 0.4), (0.2, y1 - y0, 0.8), WHITE)
        if rng.random() < 0.5:                                               # el tanque de agua
            box(bm, uvl, (x + sx * 4.0, y0 + 2.5, h + 1.0), (1.6, 1.6, 2.0), SHEET)


def block(bm, uvl, sx, x, y0, y1, h, material):
    """Edificio de ciudad: vidriera y toldo abajo, pisos con ventanas arriba."""
    depth, w = 9.0, (y1 - y0) / 12.0
    wall(bm, uvl, sx, x, y0, y1, 0.0, 3.4, GLASS, (0.0, 0.0, (y1 - y0) / 4.0, 0.85))
    wall(bm, uvl, sx, x, y0, y1, 3.4, h, material, (0.0, 3.4 / 24.0, w, h / 24.0))
    box(bm, uvl, (x - sx * 0.7, (y0 + y1) / 2.0, 3.35), (1.4, y1 - y0 - 1.6, 0.12), rng_awning[int(abs(y0)) % len(rng_awning)])
    for k in range(4):                                                       # pilares entre las vidrieras y balcones arriba
        box(bm, uvl, (x - sx * 0.08, y0 + 0.25 + k * (y1 - y0 - 0.5) / 3, 1.7), (0.3, 0.5, 3.4), WHITE)
    for f in range(int((h - 3.4) // 3)):
        z, yc = 3.9 + f * 3.0, y0 + (y1 - y0) * 0.5
        box(bm, uvl, (x - sx * 0.5, yc, z), (1.0, 3.4, 0.14), WHITE)
        box(bm, uvl, (x - sx * 0.96, yc, z + 0.5), (0.06, 3.4, 0.85), GLASS)
    side_walls(bm, uvl, sx, x, depth, y0, y1, h, material, (0.0, 0.0, depth / 12.0, h / 24.0))
    lo, hi = min(x, x + sx * depth), max(x, x + sx * depth)
    quad(bm, uvl, [(lo, y0, h), (hi, y0, h), (hi, y1, h), (lo, y1, h)], FLATROOF, None, 0.25)
    box(bm, uvl, (x + sx * 0.1, (y0 + y1) / 2.0, h + 0.4), (0.3, y1 - y0, 0.8), WHITE)


rng_awning = [CARS[1], CARS[3], SHEET, DARK]


def out(bm, uvl, pts, material, center, uvs=None, scale=0.5):
    """Cara que mira para afuera de center, sin tener que pensar el orden de los puntos."""
    a, b, c = Vector(pts[0]), Vector(pts[1]), Vector(pts[2])
    if (b - a).cross(c - a).dot((a + b + c) / 3.0 - Vector(center)) < 0:
        pts, uvs = pts[::-1], uvs[::-1] if uvs else None
    quad(bm, uvl, pts, material, uvs, scale)


def blob(bm, uvl, rng, x, y, z, r, k=7):
    """Un bollo de hojas: cuatro anillos desparejos."""
    rows = [[(x, y, z - r * 0.75)] * k]
    for q, dz in ((0.8, -0.45), (1.0, 0.1), (0.7, 0.65)):
        a0 = rng.uniform(0.0, 1.0)
        rows.append([(x + math.cos(a0 + i * 2 * math.pi / k) * r * q * rng.uniform(0.82, 1.15), y + math.sin(a0 + i * 2 * math.pi / k) * r * q * rng.uniform(0.82, 1.15),
                      z + r * (dz + rng.uniform(-0.1, 0.1))) for i in range(k)])
    rows.append([(x, y, z + r)] * k)
    for a, b in zip(rows, rows[1:]):
        for i in range(k):
            n = (i + 1) % k
            pts = [a[i], b[n], b[i]] if a is rows[0] else [a[i], a[n], b[i]] if b is rows[-1] else [a[i], a[n], b[n], b[i]]
            out(bm, uvl, pts, TREE, (x, y, z), None, 0.35)


def tree(bm, uvl, rng, x, y, s):
    box(bm, uvl, (x, y, 1.5 * s), (0.26 * s, 0.26 * s, 3.0 * s), TRUNK)
    a = rng.uniform(0.0, 6.28)
    blob(bm, uvl, rng, x, y, 4.3 * s, 1.6 * s, 8)
    for i, (d, z, r) in enumerate(((1.1, 3.7, 1.05), (1.0, 4.9, 1.0), (1.2, 3.9, 0.95))):
        blob(bm, uvl, rng, x + math.cos(a + i * 2.1) * d * s, y + math.sin(a + i * 2.1) * d * s, z * s, r * s, 6)


def lamp_post(bm, uvl, sx, y):
    box(bm, uvl, (sx * (ROAD_X + 0.6), y, 3.0), (0.14, 0.14, 6.0), DARK)
    box(bm, uvl, (sx * (ROAD_X - 0.2), y, 5.95), (1.7, 0.1, 0.1), DARK)
    box(bm, uvl, (sx * (ROAD_X - 0.9), y, 5.85), (0.6, 0.25, 0.12), LAMP)


def car(bm, uvl, x, y, material, ahead=1):
    """Auto: carrocería por secciones (trompa, capó, puertas, baúl), cabina de vidrio inclinada, ruedas redondas, luces y patente."""
    p = lambda dx, dy, z: (x + dx, y + dy * ahead, z)
    mid = (x, y, 0.6)
    rows = []
    for dy, lo, hi, w in ((2.12, 0.38, 0.62, 0.70), (1.92, 0.26, 0.76, 0.82), (0.95, 0.24, 0.90, 0.87), (-1.45, 0.24, 0.95, 0.87), (-1.95, 0.28, 0.90, 0.82), (-2.12, 0.42, 0.74, 0.74)):
        rows.append([p(-w, dy, lo), p(w, dy, lo), p(w, dy, hi - 0.16), p(w - 0.12, dy, hi), p(-w + 0.12, dy, hi), p(-w, dy, hi - 0.16)])
    for a, b in zip(rows, rows[1:]):
        for i in range(6):
            out(bm, uvl, [a[i], a[(i + 1) % 6], b[(i + 1) % 6], b[i]], DARK if i == 0 else material, mid)
    out(bm, uvl, rows[0], material, mid)
    out(bm, uvl, rows[-1], material, mid)
    base = [p(-0.76, 0.95, 0.88), p(0.76, 0.95, 0.88), p(0.76, -1.75, 0.92), p(-0.76, -1.75, 0.92)]                       # la cabina
    roof = [p(-0.60, 0.15, 1.42), p(0.60, 0.15, 1.42), p(0.60, -1.15, 1.42), p(-0.60, -1.15, 1.42)]
    for i in range(4):
        out(bm, uvl, [base[i], base[(i + 1) % 4], roof[(i + 1) % 4], roof[i]], GLASS, (x, y, 1.0), [(0.03, 0.03), (0.23, 0.03), (0.23, 0.22), (0.03, 0.22)])   # un solo paño del vidrio
    box(bm, uvl, p(0.0, -0.5, 1.44), (1.24, 1.36, 0.05), material)
    for sx in (-1, 1):
        out(bm, uvl, [p(sx * 0.775, -0.36, 0.9), p(sx * 0.775, -0.48, 0.9), p(sx * 0.615, -0.48, 1.43), p(sx * 0.615, -0.36, 1.43)], material, (x, y, 1.0))   # parante
        box(bm, uvl, p(sx * 0.52, 2.08, 0.60), (0.30, 0.10, 0.14), LAMP)
        box(bm, uvl, p(sx * 0.55, -2.08, 0.68), (0.28, 0.10, 0.14), CARS[3])
        box(bm, uvl, p(sx * 0.92, 0.70, 0.98), (0.16, 0.10, 0.12), DARK)      # espejo
        for dy in (-1.32, 1.32):                                             # rueda y llanta
            ring = [(math.cos(k * math.pi / 5) * 0.33, 0.33 + math.sin(k * math.pi / 5) * 0.33) for k in range(10)]
            xi, xo = sx * 0.68, sx * 0.90
            for k in range(10):
                (a, za), (b, zb) = ring[k], ring[(k + 1) % 10]
                out(bm, uvl, [p(xi, dy + a, za), p(xi, dy + b, zb), p(xo, dy + b, zb), p(xo, dy + a, za)], DARK, p(sx * 0.79, dy, 0.33))
            out(bm, uvl, [p(xo, dy + a, z) for a, z in ring], DARK, p(0.0, dy, 0.33))
            out(bm, uvl, [p(xo + sx * 0.01, dy + a * 0.55, 0.33 + (z - 0.33) * 0.55) for a, z in ring], METAL, p(0.0, dy, 0.33))
    box(bm, uvl, p(0.0, -2.11, 0.52), (0.46, 0.06, 0.13), WHITE)
    box(bm, uvl, p(0.0, 2.11, 0.46), (0.46, 0.06, 0.11), WHITE)


def bunting(bm, uvl, y, z):
    """Banderines con los colores del local, de vereda a vereda."""
    n = 22
    at = lambda i: (-WALK_X + 2 * WALK_X * i / n, z - 1.1 * math.sin(math.pi * i / n))
    for i in range(n):
        (xa, za), (xb, zb) = at(i), at(i + 1)
        quad(bm, uvl, [(xa, y, za - 0.03), (xb, y, zb - 0.03), (xb, y, zb), (xa, y, za)], DARK)
        quad(bm, uvl, [(xb, y, za - 0.03), (xa, y, zb - 0.03), (xa, y, zb), (xb, y, za)], DARK)
        c = (i % 3) / 3.0
        uv = [(c, 0.95), (c + 0.33, 0.95), (c + 0.16, 0.1)]
        a, b, tip = (xa + 0.06, y, za - 0.02), (xb - 0.06, y, zb - 0.02), ((xa + xb) / 2.0, y, (za + zb) / 2.0 - 0.6)
        quad(bm, uvl, [tip, b, a], FLAG["local"], uv[::-1])
        quad(bm, uvl, [tip, a, b], FLAG["local"], [uv[2], uv[0], uv[1]])


def street(kind):
    for o in list(bpy.context.scene.objects):
        bpy.data.objects.remove(o)
    rng = random.Random({"barrio": 7, "pueblo": 11, "ciudad": 23}[kind])
    g, gu = new_bm()
    flat = lambda x0, y0, x1, y1, z, m: quad(g, gu, [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], m, None, 0.25)
    flat(-ROAD_X, Y0, ROAD_X, OPEN, 0.05, ROAD)
    for i in range(int((OPEN - Y0) / 4)):                                    # la línea del medio
        flat(-0.07, Y0 + 1.0 + i * 4, 0.07, Y0 + 3.0 + i * 4, 0.07, WHITE)
    for sx in (-1, 1):                                                       # cordón y vereda
        box(g, gu, (sx * (ROAD_X + (WALK_X - ROAD_X) / 2.0), (Y0 + OPEN) / 2.0, 0.07), (WALK_X - ROAD_X, OPEN - Y0, 0.16), WALK)
        lo, hi = sorted((sx * WALK_X, sx * 17.0))
        flat(lo, Y0, hi, Y1, 0.06, GRASS if kind == "pueblo" else WALK)
        lot = 8.0 if kind == "barrio" else 12.0
        y, i = Y1 - lot * int((Y1 - Y0) / lot), 0 if sx < 0 else 3
        while y < Y1 - 1.0:
            if kind == "barrio":                                             # casas pegadas, de uno o dos pisos
                house(g, gu, rng, sx, sx * WALK_X, y, y + 8.0, HOUSES[i % 6], 2 if rng.random() < 0.35 else 1, rng.random() < 0.3)
                y += 8.0
            elif kind == "pueblo":                                           # casas sueltas con jardín, cerco y tejas
                house(g, gu, rng, sx, sx * (WALK_X + 1.8), y + 1.5, y + 9.5, HOUSES[(i * 5) % 6], 1, True)
                for k in range(9):
                    if k not in (4,):
                        box(g, gu, (sx * (WALK_X + 0.1), y + 1.2 + k * 1.15, 0.5), (0.08, 0.95, 0.75), WOOD)
                tree(g, gu, rng, sx * (WALK_X + 0.9), y + 11.0, rng.uniform(0.8, 1.0))
                y += 12.0
            else:                                                            # edificios, más bajos cerca del estadio
                far = (Y1 - y) / (Y1 - Y0)
                block(g, gu, sx, sx * WALK_X, y, y + 12.0, 9.0 + 3.0 * round(far * 1.5 + rng.random()), BLOCKS[i % 4])
                y += 12.0
            i += 1
    for k, y in enumerate(range(int(Y0) + 6, int(OPEN), 11)):
        lamp_post(g, gu, -1 if k % 2 else 1, y)
        if kind != "pueblo":
            tree(g, gu, rng, (1 if k % 2 else -1) * (ROAD_X + 1.1), y + 2.0, rng.uniform(0.65, 0.8))
    first = rng.randrange(5)
    for k, (sx, y) in enumerate(((-1, -28.0), (1, -22.0), (-1, -14.0), (1, -10.0))):   # lejos de donde pasa la cámara
        car(g, gu, sx * (ROAD_X - 1.05), y, CARS[(first + k) % 5], sx)
    for y in (-52.0, -39.0):                                                 # más adelante taparían el cartel del estadio
        bunting(g, gu, y, 6.9)
    for sx, y in ((1, -41.0), (-1, -26.0), (1, -13.0)):                      # bancos y papeleras en la vereda
        box(g, gu, (sx * (WALK_X - 0.9), y, 0.5), (0.5, 1.8, 0.08), WOOD)
        box(g, gu, (sx * (WALK_X - 0.66), y, 0.85), (0.07, 1.8, 0.4), WOOD)
        for dy in (-0.7, 0.7):
            box(g, gu, (sx * (WALK_X - 0.9), y + dy, 0.3), (0.45, 0.08, 0.4), DARK)
        box(g, gu, (sx * (WALK_X - 0.9), y + 1.6, 0.6), (0.42, 0.42, 0.9), DARK)
    for sx, y in ((-1, -46.0), (1, -34.0), (-1, -30.0), (1, -56.0)):         # trapos y banderas del local en las casas
        x = sx * (WALK_X + (1.75 if kind == "pueblo" else -0.06))
        wall(g, gu, sx, x, y - 1.3, y + 1.3, 2.75, 3.7, CLOTH)
    for sx, y in ((1, -40.0), (-1, -51.0), (1, -48.0), (-1, -25.0)):
        beam_x = sx * (WALK_X - 0.7)
        box(g, gu, (beam_x, y, 1.9), (0.06, 0.06, 3.8), METAL)
        cloth_y(g, gu, min(beam_x, beam_x - sx * 1.5), max(beam_x, beam_x - sx * 1.5), y, 2.7, 3.7, FLAG["local"])
    to_object("calle_" + kind, g)
    ase_export.export(os.path.join(OUT, "calle_%s.ase" % kind))


RENDER = sys.argv[sys.argv.index("--render") + 1] if "--render" in sys.argv else None
for kind in ("barrio", "pueblo", "ciudad"):
    street(kind)
    if RENDER:
        for m in MATS:
            m.use_nodes = True
            m.use_backface_culling = True
            img = m.node_tree.nodes.new("ShaderNodeTexImage")
            img.image = bpy.data.images.load(os.path.join(DATA, *m["gf_diffuse"].split("/")), check_existing=True)
            m.node_tree.nodes.active = img
        scene = bpy.context.scene
        scene.render.engine = 'BLENDER_WORKBENCH'
        scene.display.shading.color_type = 'TEXTURE'
        scene.display.shading.show_backface_culling = True
        scene.render.resolution_x, scene.render.resolution_y = 960, 540
        scene.view_settings.view_transform = 'Standard'
        cam_data = bpy.data.cameras.new("cam")
        cam_data.angle = math.radians(55)
        cam_data.clip_end = 1000.0
        cam = bpy.data.objects.new("cam", cam_data)
        scene.collection.objects.link(cam)
        scene.camera = cam
        cam.location = (2.6, -44.0, 3.2)
        cam.rotation_euler = (Vector((0.0, -20.0, 3.0)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
        scene.render.filepath = os.path.join(RENDER, "calle_%s.png" % kind)
        bpy.ops.render.render(write_still=True)
        cam.location = (0.6, -17.5, 1.7)
        cam.rotation_euler = (Vector((-4.0, -13.0, 0.8)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
        scene.render.filepath = os.path.join(RENDER, "auto_%s.png" % kind)
        bpy.ops.render.render(write_still=True)

# --- el cartel con el nombre de cada estadio ---
STADIUMS = os.path.dirname(OUT)
for name in sorted(os.listdir(STADIUMS)):
    if name == "barrio" or not os.path.exists(os.path.join(STADIUMS, name, "letrero.png")):   # barrio: la carpeta de texturas
        continue
    for o in list(bpy.context.scene.objects):
        bpy.data.objects.remove(o)
    sign = mat("letrero_" + name, "media/objects/stadiums/%s/letrero.png" % name)
    sign["gf_selfillum"] = 0.15
    MATS.append(sign)
    c, cu = new_bm()
    box(c, cu, (0.0, 0.1, 0.0), (24.6, 0.2, 2.5), DARK)
    quad(c, cu, [(-12.0, -0.2, -0.95), (12.0, -0.2, -0.95), (12.0, -0.2, 0.95), (-12.0, -0.2, 0.95)], sign, UV01)
    to_object("cartel_" + name, c)
    ase_export.export(os.path.join(STADIUMS, name, "cartel.ase"))

# --- la bandera de mano: el palo desde la mano y la tela arriba ---
for side in ("local", "visita"):
    for o in list(bpy.context.scene.objects):
        bpy.data.objects.remove(o)
    f, fu = new_bm()
    box(f, fu, (0.0, 0.0, 0.85), (0.035, 0.035, 2.2), METAL)
    cloth_x(f, fu, 0.0, 0.02, 1.3, 1.15, 1.95, FLAG[side])
    to_object("bandera_mano_" + side, f)
    ase_export.export(os.path.join(OUT, "bandera_mano_%s.ase" % side))
print("calles y banderas listas")
