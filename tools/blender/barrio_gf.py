# La cancha del club del usuario en el modo carrera, en 10 etapas: arranca como cancha de barrio (sin gradas, la gente
# de pie detrás de un alambre) y con cada mejora suma cosas en el mismo terreno hasta el súper estadio. Las etapas y
# lo que hay que cumplir para mejorar están en src/menu/career.cpp (la cancha del club).
#
#   1 potrero: tierra en las áreas, alambre bajo, vestuario de ladrillo con el cartel del club
#   2 alambrado olímpico, bancos de suplentes, cantina, más gente
#   3 columnas de luz y carteles de publicidad, el pasto parejo
#   4 tablones de madera en el lateral del vestuario
#   5 tablones en los dos laterales y taludes de tierra en las cabeceras
#   6 tribuna de material techada con el túnel (adiós vestuario), torres de luz
#   7 cancha cerrada: las dos populares de cemento (la hinchada de cada club) y el lateral de enfrente de cemento
#   8 platea con butacas negras y doradas, palcos vidriados, letrero y pantalla
#   9 estadio: una bandeja cerrada con butacas, techo en los laterales, dos pantallas, torres de luz grandes
#  10 súper estadio: dos bandejas, anillo de palcos, techo entero con anillo de luz, pantallas gigantes, fachada de vidrio
#
#   powershell -ExecutionPolicy Bypass -File tools/blender/texturas_barrio.ps1
#   blender -b -P tools/blender/barrio_gf.py -- --etapa 1 [--render <carpeta>]
#
# Genera data/media/objects/stadiums/barrioNN/ (barrioNN.ase, .object, pitch.ase y, desde la 6, manga.ase); las
# texturas compartidas van a stadiums/barrio/. Coordenadas del juego: X a lo largo, Y a lo ancho, Z arriba. La cámara
# de TV está del lado -Y; el túnel (o la puerta del vestuario) del lado +Y en x = 0 (la intro sale por ahí).

import bpy, bmesh, math, os, random, re, sys
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
DATA = os.path.join(ROOT, "data")
sys.path.insert(0, HERE)
import ase_export
import texturas_hd

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
E = int(argv[argv.index("--etapa") + 1]) if "--etapa" in argv else 1
RENDER = argv[argv.index("--render") + 1] if "--render" in argv else None
assert 1 <= E <= 10
NAME = "barrio%02d" % E
REL = "media/objects/stadiums/" + NAME
OUT = os.path.join(DATA, *REL.split("/"))
TEX_REL = "media/objects/stadiums/barrio"
TEX = os.path.join(DATA, *TEX_REL.split("/"))

PITCH_SCALE = 30.0 / 55.0
GRASS = (60.0 * PITCH_SCALE, 40.0 * PITCH_SCALE)
AD_Y, AD_X = 23.2, 34.0
FENCE_Y, FENCE_X = 24.4, 35.5          # alambrado
NY, EX0 = 25.0, 36.5                    # dónde empiezan las tribunas: laterales (|y|) y cabeceras (|x|)
T = 2.4                                 # medio ancho del túnel / de la puerta
MANGA_END = 22.6
os.makedirs(OUT, exist_ok=True)
os.makedirs(TEX, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
rng = random.Random(1906 + E)


def solid(name, hexcolor, kind=None):
    return texturas_hd.make(name, hexcolor, TEX, TEX_REL, kind)


def mat(name, diffuse, bump="", spec="", selfillum=0.0, shine=0.1, strength=0.05):
    m = bpy.data.materials.new(name)
    m["gf_diffuse"], m["gf_bump"], m["gf_specular"] = diffuse, bump, spec
    m["gf_selfillum"], m["gf_shine"], m["gf_shinestrength"] = selfillum, shine, strength
    m.use_nodes = True
    m.use_backface_culling = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    img = nt.nodes.new("ShaderNodeTexImage")
    img.image = bpy.data.images.load(os.path.join(DATA, *diffuse.split("/")), check_existing=True)
    nt.links.new(img.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(img.outputs["Alpha"], bsdf.inputs["Alpha"])
    if selfillum > 0:
        nt.links.new(img.outputs["Color"], bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = selfillum * 3.0
    nt.nodes.active = img
    return m


def save_png(name, px):
    """px: alto x ancho x 4 en 0..1, la fila 0 abajo (como Blender)."""
    h, w = px.shape[:2]
    img = bpy.data.images.new(name, w, h, alpha=True)
    img.pixels.foreach_set(np.clip(px, 0, 1).astype(np.float32).ravel())
    img.filepath_raw = os.path.join(TEX, name + ".png")
    img.file_format = 'PNG'
    img.save()
    return TEX_REL + "/" + name + ".png"


def standing_crowd():
    """Gente de pie (2048 x 512 = 7 m x 2 m): los torsos de publico_hd (grada.js) sin las butacas, con piernas."""
    src = bpy.data.images.load(os.path.join(DATA, "media", "textures", "stadium", "publico_hd.png"), check_existing=True)
    w, h = src.size
    s = np.array(src.pixels[:], dtype=np.float32).reshape(h, w, 4)
    r, g, b, a = s[..., 0], s[..., 1], s[..., 2], s[..., 3]
    lum = 0.3 * r + 0.59 * g + 0.11 * b
    seat = (a > 0.4) & (g > r + 0.04) & (g > b + 0.04) & (lum < 0.3)
    s[seat] = 0.0
    LEGS, TOP = 200, 56
    out = np.zeros((LEGS + h + TOP, w, 4), np.float32)
    out[LEGS:LEGS + h] = s
    prng = np.random.default_rng(7)
    pants = [(0.17, 0.24, 0.42), (0.09, 0.09, 0.11), (0.33, 0.34, 0.36), (0.55, 0.47, 0.36), (0.12, 0.15, 0.3), (0.2, 0.3, 0.5)]
    shoes = [(0.06, 0.06, 0.07), (0.85, 0.85, 0.85), (0.3, 0.2, 0.12)]
    person = s[2, :, 3] > 0.5                       # la fila de abajo de los torsos
    cell = w / 22.0
    for i in range(22):
        x0, x1 = int(i * cell), int((i + 1) * cell)
        xs = np.nonzero(person[x0:x1])[0]
        if xs.size < 6:
            continue
        lo, hi = x0 + xs.min(), x0 + xs.max()
        mid, half = (lo + hi) / 2.0, (hi - lo) / 2.0
        pc = np.array(pants[prng.integers(len(pants))])
        sc = np.array(shoes[prng.integers(len(shoes))])
        for row in range(LEGS):
            k = 0.78 + 0.22 * row / LEGS                # las piernas se afinan hacia abajo
            for sgn in (-1, 1):
                a0, a1 = mid + sgn * 0.05 * half, mid + sgn * 0.72 * half * k
                xa, xb = int(min(a0, a1)), int(max(a0, a1)) + 1
                xx = np.arange(max(0, xa), min(w, xb))
                if xx.size == 0:
                    continue
                edge = np.abs((xx - (xa + xb) / 2.0) / max(1.0, (xb - xa) / 2.0))
                shade = 1.0 - 0.35 * edge ** 2
                col = sc if row < 14 else pc
                out[row, xx, :3] = col[None, :] * shade[:, None]
                out[row, xx, 3] = 1.0
    return save_png("publico_pie", out)


def dirt_patch():
    """Mancha de tierra gastada con borde irregular (para las áreas y el círculo central del potrero)."""
    prng = np.random.default_rng(11)
    n = texturas_hd.N
    yy, xx = np.mgrid[0:n, 0:n] / (n - 1.0) - 0.5
    rad = np.hypot(xx, yy) * 2.0
    alpha = np.clip((1.0 - rad) * 2.2 + 0.7 * texturas_hd.fbm(prng, 5) - 0.6, 0, 1) * 0.92
    lum = 1 + 0.12 * texturas_hd.fbm(prng, 8)
    col = np.array([0.45, 0.36, 0.25])[None, None, :] * lum[..., None]
    return save_png("parche_tierra", np.concatenate([col, alpha[..., None]], -1))


# ---------- materiales ----------
CONCRETE = mat("hormigon", "media/textures/concrete/concrete.wall01a.jpg", "media/textures/concrete/concrete.wall01_normal.jpg",
               "media/textures/concrete/concrete.wall01_specular.jpg", shine=0.04, strength=0.06)
WHITE = mat("blanco", solid("blanco", "e9e9e9"))
DARK = mat("oscuro", solid("oscuro", "3a3d42"))
BLACK = mat("negro", solid("negro", "17181e", "painted"))
GOLD = mat("dorado", solid("dorado", "d4a73a", "painted"), shine=0.3, strength=0.3)
BRICK = mat("ladrillo", solid("ladrillo", "a45a3e"))
CHAPA = mat("chapa", solid("chapa", "8f959b", "roof"), shine=0.3, strength=0.2)
WOOD = mat("madera", solid("madera", "8a6a45"))
DIRT = mat("tierra", solid("tierra", "7b6449"))
LAWN = mat("pasto", solid("pasto", "5b7d3b", "grass"))
STREET = mat("calle", solid("calle", "3b3c3e", "asphalt"))
SIDEWALK = mat("vereda", solid("vereda", "9a968e", "paving"))
METAL = mat("metal", solid("metal", "9aa0a6"), shine=0.4, strength=0.3)
GLASS = mat("vidrio", solid("vidrio", "1a2c34"), selfillum=0.35, shine=0.3, strength=0.5)
LAMP = mat("foco", solid("foco", "fff6d6"), selfillum=1.0)
TREE = mat("arbol", solid("arbol", "3d6b33"))
TRUNK = mat("tronco", solid("tronco", "6b5a48"))
TILES = mat("teja", solid("teja", "a0503a", "tiles"))
ROOFTOP = mat("azotea", solid("azotea", "7d7a74", "painted"))
SEAT_BLACK = mat("butaca_negra", solid("butaca_negra", "1e1f26", "seat"), shine=0.25, strength=0.15)
SEAT_GOLD = mat("butaca_dorada", solid("butaca_dorada", "c99a32", "seat"), shine=0.25, strength=0.15)
AD = mat("publicidad", "media/textures/stadium/ad_placeholder.jpg", shine=0.1, strength=0.2)
TRACK = mat("piso", "media/textures/stadium/greenish_floor.png")
FENCE = mat("alambrado", TEX_REL + "/alambrado.png", shine=0.3, strength=0.2)
HOUSES = [mat("casa_%d" % k, TEX_REL + "/casa_%d.png" % k) for k in range(6)]
SIGN_CLUB = mat("cartel_club", TEX_REL + "/cartel_club.png")
SIGN = mat("letrero", TEX_REL + "/letrero.png", selfillum=0.4)
SCREEN = mat("pantalla", TEX_REL + "/pantalla.png", selfillum=0.9)
FLAG = mat("bandera", TEX_REL + "/bandera.png")
FACADES = [mat(n, "media/objects/stadiums/torre/%s.png" % n) for n in ("fachada_blanca", "fachada_beige", "fachada_gris")]
STANDING = mat("publico_pie", standing_crowd(), shine=0.1, strength=0.02)
PATCH = mat("parche_tierra", dirt_patch())
SEATED = mat("publico_barrio", texturas_hd.crowd("publico_barrio", "1e1f26", TEX, TEX_REL), "media/textures/stadium/publico_hd_normal.png",
             shine=0.18, strength=0.02)
STEPS_CROWD = mat("publico_cemento", texturas_hd.crowd("publico_cemento", "8c8a84", TEX, TEX_REL), "media/textures/stadium/publico_hd_normal.png",
                  shine=0.18, strength=0.02)
HINCHADA = "media/objects/stadiums/hinchada"
TEAM = {k: mat(k, HINCHADA + "/%s.png" % k) for k in ("trapo_local", "trapo_visita", "bandera_local", "bandera_visita")}
CROWD_SIDE = [mat("publico_" + k, HINCHADA + "/publico_%s.png" % k, "media/textures/stadium/publico_hd_normal.png", shine=0.18, strength=0.02)
              for k in ("local", "visita")]
MATS = [CONCRETE, WHITE, DARK, BLACK, GOLD, BRICK, CHAPA, WOOD, DIRT, LAWN, STREET, SIDEWALK, METAL, GLASS, LAMP, TREE, TRUNK,
        TILES, ROOFTOP, SEAT_BLACK, SEAT_GOLD, AD, TRACK, FENCE, *HOUSES, SIGN_CLUB, SIGN, SCREEN, FLAG, *FACADES, STANDING, PATCH,
        SEATED, STEPS_CROWD, *TEAM.values(), *CROWD_SIDE]
UV01 = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]


# ---------- geometría (como en torre_gf.py) ----------
def new_bm():
    bm = bmesh.new()
    return bm, bm.loops.layers.uv.new("UVMap")


def to_object(name, bm, skip=False):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for m in MATS:
        mesh.materials.append(m)
    obj = bpy.data.objects.new(name, mesh)
    if skip:
        obj["gf_skip"] = 1
    bpy.context.collection.objects.link(obj)
    return obj


def box_uv(f, uvl, scale=0.25):
    f.normal_update()
    n = f.normal
    ax = max(range(3), key=lambda k: abs(n[k]))
    a, b = [k for k in range(3) if k != ax]
    for l in f.loops:
        l[uvl].uv = (l.vert.co[a] * scale, l.vert.co[b] * scale)


def quad(bm, uvl, pts, material, uvs=None, scale=0.25):
    f = bm.faces.new([bm.verts.new(p) for p in pts])
    f.material_index = MATS.index(material)
    if uvs:
        for l, uv in zip(f.loops, uvs):
            l[uvl].uv = uv
    else:
        box_uv(f, uvl, scale)
    return f


def both(bm, uvl, pts, material, uvs):
    """Una cara que se ve de los dos lados (alambrado, carteles finos)."""
    quad(bm, uvl, pts, material, uvs)
    quad(bm, uvl, pts[::-1], material, uvs[::-1])


def box(bm, uvl, center, size, material):
    (cx, cy, cz), (sx, sy, sz) = center, [s / 2.0 for s in size]
    v = [(cx + dx * sx, cy + dy * sy, cz + dz * sz) for dz in (-1, 1) for dy in (-1, 1) for dx in (-1, 1)]
    for idx in ((0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)):
        quad(bm, uvl, [v[i] for i in idx], material)


def straight(a, b, normal):
    def at(t, d):
        return (a[0] + (b[0] - a[0]) * t + normal[0] * d, a[1] + (b[1] - a[1]) * t + normal[1] * d)
    return at, lambda d: math.dist(a, b)


def arc(center, r, th0, th1):
    def at(t, d):
        th = th0 + (th1 - th0) * t
        return (center[0] + math.cos(th) * (r + d), center[1] + math.sin(th) * (r + d))

    def length(d):
        return abs(th1 - th0) * (r + d)
    return at, length


def tier_profile(start, height, rows, depth, rise, steps, bottom=None, front=CONCRETE, back=CONCRETE, rail=1.4):
    """Contorno cerrado de una grada: [(d, h, material)], los escalones con los materiales de steps en franjas."""
    if bottom is None:
        bottom = height - 1.3 if start > 0 else 0.0
    pts = [(start, max(bottom, height - 1.3), front)]
    d, h = start, height
    for r in range(rows):
        m = steps[r % len(steps)]
        pts.append((d, h, m))
        d += depth
        pts.append((d, h, m))
        h += rise
    pts.append((d, h, back))
    pts.append((d + 0.4, h + rail, back))
    pts.append((d + 0.4, bottom, back))
    return pts


def slab(d0, z0, d1, z1, t, m):
    """Techo o voladizo: una losa de espesor t de (d0, z0) a (d1, z1)."""
    return [(d0, z0, m), (d0, z0 + t, m), (d1, z1 + t, m), (d1, z1, m)]


def build_band(name, path, profile, step=1.2, seats=()):
    bm, uvl = new_bm()
    rings, along = [], []
    s = 0.0
    for at, length in path:
        n = max(1, int(round(length(0.0) / step)))
        for i in range(n + 1):
            if rings and i == 0:
                continue
            if i > 0:
                s += length(0.0) / n
            rings.append([bm.verts.new((*at(i / n, d), h)) for d, h, _m in profile])
            along.append(s * 0.25)
    k = len(profile)
    prof = [0.0]
    for j in range(k):
        (d0, h0, _), (d1, h1, _) = profile[j], profile[(j + 1) % k]
        prof.append(prof[-1] + math.hypot(d1 - d0, h1 - h0) * 0.25)
    for r in range(len(rings) - 1):
        a, b = rings[r], rings[r + 1]
        for j in range(k):
            f = bm.faces.new((a[j], a[(j + 1) % k], b[(j + 1) % k], b[j]))
            m = profile[j][2]
            if m in seats and r % 10 == 5:
                m = CONCRETE                     # pasillo de escalera entre las butacas
            f.material_index = MATS.index(m)
            for l, uv in zip(f.loops, ((along[r], prof[j]), (along[r], prof[j + 1]),
                                       (along[r + 1], prof[j + 1]), (along[r + 1], prof[j]))):
                l[uvl].uv = uv
    for ring in (rings[0][::-1], rings[-1]):
        f = bm.faces.new(ring)
        f.material_index = MATS.index(DARK)
        box_uv(f, uvl)
    vol = 0.0
    for f in bm.faces:
        f.normal_update()
        vol += f.calc_area() * f.normal.dot(f.calc_center_median())
    assert vol > 0, "%s: caras hacia adentro (contorno antihorario?)" % name
    return to_object(name, bm)


st, st_uv = new_bm()
crowd_bm, crowd_uv = new_bm()


def crowd_rows(path, start, height, rows, depth, rise, first=0, spacing=3.0, density=0.8, material=SEATED, crowd_h=1.0):
    """Una tira de público por fila mirando a la cancha, con huecos. De pie: material STANDING y crowd_h 2.0."""
    for r in range(first, rows):
        d = start + r * depth + depth * 0.6
        z = height + r * rise + (0.15 if material is not STANDING else 0.0)
        u = rng.random()
        for at, length in path:
            n = max(1, int(round(length(d) / spacing)))
            for i in range(n):
                p0, p1 = at(i / n, d), at((i + 1) / n, d)
                seg = Vector(p1) - Vector(p0)
                u1 = u + seg.length / 7.0
                if rng.random() > density:
                    u = u1
                    continue
                out = Vector(at(i / n, d + 1.0)) - Vector(p0)
                pts = [(*p0, z), (*p1, z), (*p1, z + crowd_h), (*p0, z + crowd_h)]
                uvs = [(u, 0.0), (u1, 0.0), (u1, 1.0), (u, 1.0)]
                if seg.y * out.x - seg.x * out.y > 0:
                    pts.reverse()
                    uvs = [(-u, 1.0), (-u1, 1.0), (-u1, 0.0), (-u, 0.0)]
                quad(crowd_bm, crowd_uv, pts, material, uvs)
                u = u1


def standing(path, d, z=0.0, rows=1, density=0.6, gap=0.9):
    crowd_rows(path, d, z, rows, gap, 0.0, density=density, material=STANDING, crowd_h=2.0)


def hang(path, t, d, z_top, w, h, material):
    at, length = path
    dt = (w / 2.0) / length(d)
    p0, p1 = at(t - dt, d), at(t + dt, d)
    out = Vector(at(t, d + 1.0)) - Vector(at(t, d))
    seg = Vector(p1) - Vector(p0)
    if seg.y * out.x - seg.x * out.y > 0:
        p0, p1 = p1, p0
    quad(st, st_uv, [(*p0, z_top - h), (*p1, z_top - h), (*p1, z_top), (*p0, z_top)], material, UV01)


def team_flag(x, y, z0, side, facing, pole=3.6, w=1.6, h=1.0):
    """Bandera del club (hinchada/bandera_local|visita.png, la pinta el juego) en un palo que sostiene la gente.
    facing 'x': la tela en el plano x = cte (cabeceras); 'y': en y = cte, de frente a la cámara de TV."""
    top = z0 + pole
    box(st, st_uv, (x, y, z0 + pole / 2.0), (0.06, 0.06, pole), METAL)
    if facing == "x":
        front = [(x, y, top - h), (x, y + w, top - h), (x, y + w, top), (x, y, top)]
        back = [(px + 0.03, py, pz) for px, py, pz in front]
    else:
        front = [(x, y, top - h), (x + w, y, top - h), (x + w, y, top), (x, y, top)]
        back = [(px, py + 0.03, pz) for px, py, pz in front]
    quad(st, st_uv, front, TEAM["bandera_" + side], UV01)
    quad(st, st_uv, back[::-1], TEAM["bandera_" + side], UV01[::-1])


def frame(bm, uvl, inner, outer, material, scale, z=0.0):
    (ix, iy), (ox, oy) = inner, outer
    for x0, y0, x1, y1 in ((-ox, -oy, ox, -iy), (-ox, iy, ox, oy), (-ox, -iy, -ix, iy), (ix, -iy, ox, iy)):
        quad(bm, uvl, [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], material, scale=scale)


# los lados de la cancha (normal hacia afuera, recorridos en sentido antihorario visto desde arriba)
SOUTH = straight((-30.0, -NY), (30.0, -NY), (0, -1))
NORTH_R = straight((30.0, NY), (T + 4.0, NY), (0, 1))       # a los costados del vestuario / túnel
NORTH_L = straight((-T - 4.0, NY), (-30.0, NY), (0, 1))
EAST = straight((EX0, -20.0), (EX0, 20.0), (1, 0))
WEST = straight((-EX0, 20.0), (-EX0, -20.0), (-1, 0))

# ===================================================================================================
# hasta dónde llega cada etapa (para el barrio de alrededor) y qué tiene
EXTENT = {1: (38, 28), 2: (38, 28), 3: (38, 28), 4: (39, 31), 5: (42, 32), 6: (42, 37), 7: (49, 37), 8: (49, 45), 9: (55, 52), 10: (72, 60)}
EXT_X, EXT_Y = EXTENT[E]

# --- el piso de adentro: tierra en el potrero, pasto, y el piso de estadio desde la 7 ---
inner_floor = DIRT if E <= 2 else LAWN if E <= 6 else TRACK
frame(st, st_uv, GRASS, (EXT_X, EXT_Y), inner_floor, 0.25 if inner_floor is TRACK else 0.125)

# --- tierra gastada en las áreas y el medio (1 y 2) ---
if E <= 2:
    patches = [(-30.0, 0.0, 7.0, 9.0), (30.0, 0.0, 7.0, 9.0), (-26.0, 0.0, 4.0, 5.0), (26.0, 0.0, 4.0, 5.0)]
    if E == 1:
        patches += [(0.0, 0.0, 6.0, 6.0), (-12.0, -18.0, 5.0, 3.0), (14.0, 19.0, 6.0, 3.0), (5.0, -6.0, 3.0, 3.0)]
    for x, y, sx, sy in patches:
        x0, x1 = max(-GRASS[0], x - sx), min(GRASS[0], x + sx)
        u0, u1 = (x0 - (x - sx)) / (2 * sx), (x1 - (x - sx)) / (2 * sx)
        quad(st, st_uv, [(x0, y - sy, 0.03), (x1, y - sy, 0.03), (x1, y + sy, 0.03), (x0, y + sy, 0.03)], PATCH,
             [(u0, 0.0), (u1, 0.0), (u1, 1.0), (u0, 1.0)])

# --- alambre bajo (1) o alambrado olímpico (2 a 6 en todo; 7 y 8 solo delante de las populares) ---


def fence_line(a, b, height, gap=None):
    """Postes cada 3 m y el tejido de alambre (o dos hilos en el potrero) de a a b; gap = (desde, hasta) a lo largo."""
    length = math.dist(a, b)
    ux, uy = (b[0] - a[0]) / length, (b[1] - a[1]) / length
    n = max(1, int(round(length / 3.0)))
    for i in range(n + 1):
        s = length * i / n
        if gap and gap[0] < s < gap[1]:
            continue
        x, y = a[0] + ux * s, a[1] + uy * s
        if E == 1:
            box(st, st_uv, (x, y, height / 2.0), (0.12, 0.12, height), WOOD)
        else:
            box(st, st_uv, (x, y, height / 2.0), (0.08, 0.08, height), METAL)
    pieces = [(0.0, gap[0]), (gap[1], length)] if gap else [(0.0, length)]
    for s0, s1 in pieces:
        p0, p1 = (a[0] + ux * s0, a[1] + uy * s0), (a[0] + ux * s1, a[1] + uy * s1)
        if E == 1:
            for z in (0.5, 1.0):
                box(st, st_uv, ((p0[0] + p1[0]) / 2, (p0[1] + p1[1]) / 2, z), (abs(p1[0] - p0[0]) + 0.02, abs(p1[1] - p0[1]) + 0.02, 0.02), METAL)
        else:
            w = (s1 - s0) / 2.0
            both(st, st_uv, [(*p0, 0.0), (*p1, 0.0), (*p1, height), (*p0, height)], FENCE, [(0, 0), (w, 0), (w, height / 2.0), (0, height / 2.0)])
            box(st, st_uv, ((p0[0] + p1[0]) / 2, (p0[1] + p1[1]) / 2, height), (abs(p1[0] - p0[0]) + 0.06, abs(p1[1] - p0[1]) + 0.06, 0.06), METAL)


FH = 1.1 if E == 1 else 2.6
if E <= 6:
    door = (FENCE_X - 1.8, FENCE_X + 1.8)                        # la puerta del vestuario, frente al túnel
    if E <= 5:
        fence_line((FENCE_X, FENCE_Y), (-FENCE_X, FENCE_Y), FH, door)
    fence_line((-FENCE_X, -FENCE_Y), (FENCE_X, -FENCE_Y), FH)
if E <= 8:
    fence_line((-FENCE_X, FENCE_Y), (-FENCE_X, -FENCE_Y), FH)
    fence_line((FENCE_X, -FENCE_Y), (FENCE_X, FENCE_Y), FH)

# --- vestuario de ladrillo con el cartel del club (1 a 5): la puerta en x = 0, la fila de jugadores adentro ---
if E <= 5:
    y0, y1, H, D = 24.8, 31.5, 4.2, 1.4
    box(st, st_uv, (0.0, (y0 + y1) / 2.0, 0.01), (12.0, y1 - y0, 0.02), DARK)                 # piso
    for x0, x1 in ((-6.0, -D), (D, 6.0)):                                                     # frente con la puerta
        box(st, st_uv, ((x0 + x1) / 2.0, y0 + 0.15, H / 2.0), (x1 - x0, 0.3, H), BRICK)
    box(st, st_uv, (0.0, y0 + 0.15, (2.5 + H) / 2.0), (2 * D, 0.3, H - 2.5), BRICK)           # dintel
    box(st, st_uv, (0.0, y1 - 0.15, H / 2.0), (12.0, 0.3, H), BRICK)
    for sx in (-1, 1):
        box(st, st_uv, (sx * 5.85, (y0 + y1) / 2.0, H / 2.0), (0.3, y1 - y0, H), BRICK)
    box(st, st_uv, (0.0, (y0 + y1) / 2.0, H - 0.2), (11.4, y1 - y0 - 0.6, 0.05), DARK)       # cielorraso (adentro oscuro)
    box(st, st_uv, (0.0, y1 - 0.4, H / 2.0), (11.4, 0.1, H), DARK)
    roof = [(-6.6, y0 - 0.8, H + 0.1), (6.6, y0 - 0.8, H + 0.1), (6.6, y1 + 0.4, H + 0.6), (-6.6, y1 + 0.4, H + 0.6)]
    quad(st, st_uv, roof, CHAPA)
    quad(st, st_uv, roof[::-1], CHAPA)
    quad(st, st_uv, [(-3.4, y0 - 0.12, 2.65), (3.4, y0 - 0.12, 2.65), (3.4, y0 - 0.12, 4.05), (-3.4, y0 - 0.12, 4.05)], SIGN_CLUB, UV01)   # 12 cm: a 2 cm titilaba contra la pared
    quad(st, st_uv, [(-1.3, y0 + 0.3, 2.45), (1.3, y0 + 0.3, 2.45), (1.3, y0 + 0.3, 2.5), (-1.3, y0 + 0.3, 2.5)], LAMP)

# --- bancos de suplentes con techito de chapa (2 a 5) y la cantina (2 a 8) ---
if 2 <= E <= 5:
    for sx in (-1, 1):
        x = sx * 9.0
        box(st, st_uv, (x, 24.0, 0.45), (5.0, 0.5, 0.1), WOOD)
        box(st, st_uv, (x, 24.25, 0.75), (5.0, 0.06, 0.5), WOOD)
        for px in (-2.4, 2.4):
            box(st, st_uv, (x + px, 23.9, 1.0), (0.08, 0.08, 2.0), METAL)
        r = [(x - 2.6, 23.3, 2.0), (x + 2.6, 23.3, 2.0), (x + 2.6, 24.35, 2.2), (x - 2.6, 24.35, 2.2)]
        quad(st, st_uv, r, CHAPA)
        quad(st, st_uv, r[::-1], CHAPA)
if 2 <= E <= 8:
    cx, cy = -EX0 - 1.5 if E <= 6 else -EXT_X + 4.0, -NY - 3.5 if E <= 4 else -EXT_Y + 3.0
    box(st, st_uv, (cx, cy, 1.4), (4.0, 3.0, 2.8), HOUSES[2])
    r = [(cx - 2.6, cy - 2.1, 2.9), (cx + 2.6, cy - 2.1, 2.9), (cx + 2.6, cy + 2.1, 3.2), (cx - 2.6, cy + 2.1, 3.2)]
    quad(st, st_uv, r, CHAPA)
    quad(st, st_uv, r[::-1], CHAPA)

# --- carteles de publicidad (3 en adelante): uno por objeto, el juego les sortea un aviso ---
ad_n = 0


def ad_row(a, b, y_or_x, along_x, pieces):
    global ad_n
    for i in range(pieces):
        s0 = a + (b - a) * i / pieces
        s1 = a + (b - a) * (i + 1) / pieces
        bm, uvl = new_bm()
        p = (lambda s, o: (s, y_or_x + o)) if along_x else (lambda s, o: (y_or_x + o, s))
        for a0, a1 in ((s0, s1), (s1, s0)):
            quad(bm, uvl, [(*p(a0, 0.0), 0.0), (*p(a1, 0.0), 0.0), (*p(a1, 0.0), 1.0), (*p(a0, 0.0), 1.0)], AD, UV01)
        to_object("cartel_%02d" % ad_n, bm)
        ad_n += 1


if E >= 3:
    ad_row(-33.0, 33.0, -AD_Y, True, 4)
    ad_row(-33.0, -2.6, AD_Y, True, 2)
    ad_row(2.6, 33.0, AD_Y, True, 2)
    if E >= 6:
        ad_row(-22.0, 22.0, -AD_X, False, 3)
        ad_row(-22.0, 22.0, AD_X, False, 3)

# --- luces ---
if 3 <= E <= 5:
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = sx * 22.0, sy * (FENCE_Y + 1.2)
            box(st, st_uv, (x, y, 6.5), (0.4, 0.4, 13.0), CONCRETE)
            box(st, st_uv, (x, y - sy * 0.4, 13.0), (3.0, 0.4, 1.0), LAMP)
elif 6 <= E <= 9:
    H = {6: 25.0, 7: 30.0, 8: 30.0, 9: 40.0}[E]
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = sx * (EXT_X + 2.0), sy * (EXT_Y - 4.0 if E < 9 else EXT_Y - 8.0)
            box(st, st_uv, (x, y, H / 2.0), (1.0, 1.0, H), METAL)
            box(st, st_uv, (x - sx * 0.8, y - sy * 0.8, H + 1.0), (5.0, 5.0, 3.0), LAMP)

# --- gente de pie y gradas, según la etapa ---
S_N = [NORTH_R, NORTH_L]
density = {1: 0.55, 2: 0.6, 3: 0.68, 4: 0.72, 5: 0.78}.get(E, 0.85)
if E <= 3:
    standing(S_N, FENCE_Y + 0.7 - NY, rows=1 if E == 1 else 2, density=density)
    standing([SOUTH], FENCE_Y + 0.7 - NY, rows=1 if E == 1 else 2, density=density)
    standing([EAST, WEST], FENCE_X + 0.8 - EX0, rows=1 if E == 1 else 2, density=density * 0.7)
WOOD_ROWS = (6, 0.8, 0.38)                                   # tablones: filas, fondo, subida
if 4 <= E <= 5:
    rows, depth, rise = WOOD_ROWS
    for name, path in (("tablon_der", NORTH_R), ("tablon_izq", NORTH_L)):
        build_band(name, [path], tier_profile(0.3, 0.45, rows, depth, rise, [WOOD], front=WOOD, back=WOOD, rail=1.0))
    crowd_rows(S_N, 0.3, 0.45, rows, depth, rise, density=density, material=STANDING, crowd_h=2.0)
    if E == 4:
        standing([SOUTH], FENCE_Y + 0.7 - NY, rows=2, density=density)
        standing([EAST, WEST], FENCE_X + 0.8 - EX0, rows=2, density=density * 0.7)
    else:
        build_band("tablon_sur", [SOUTH], tier_profile(0.3, 0.45, rows, depth, rise, [WOOD], front=WOOD, back=WOOD, rail=1.0))
        crowd_rows([SOUTH], 0.3, 0.45, rows, depth, rise, density=density, material=STANDING, crowd_h=2.0)
        for name, path, side in (("talud_este", EAST, 1), ("talud_oeste", WEST, 0)):
            build_band(name, [path], tier_profile(0.4, 0.3, 4, 1.2, 0.5, [LAWN, DIRT], front=LAWN, back=LAWN, rail=0.0))
            crowd_rows([path], 0.4, 0.3, 4, 1.2, 0.5, density=density, material=STANDING, crowd_h=2.0)
        for path, side in ((WEST, "local"), (EAST, "visita")):
            for t in (0.25, 0.75):
                hang(path, t, FENCE_X - EX0 - 0.05, 2.4, 4.0, 1.4, TEAM["trapo_" + side])

# trapos de la hinchada local en el alambrado (1 a 4)
if E <= 4:
    for t in (0.3, 0.7):
        hang(WEST, t, FENCE_X - EX0 - 0.05, FH + 0.1 if E > 1 else 1.15, 4.0, 1.2 if E > 1 else 0.9, TEAM["trapo_local"])
    hang(SOUTH, 0.5, FENCE_Y - NY - 0.05, FH + 0.1 if E > 1 else 1.15, 4.0, 1.2 if E > 1 else 0.9, TEAM["trapo_local"])

# --- banderas del club en manos de la gente: local al oeste y en la mitad izquierda de enfrente, visita al revés
# (la 7 y la 8 ya las tienen en lo alto de las populares) ---
if E <= 6:
    if E <= 5:                                                    # enfrente de la cámara (en la 6 ahí está la platea)
        yN, zN = (26.0, 0.0) if E <= 3 else (NY + 0.3 + 4 * 0.8 + 0.48, 0.45 + 4 * 0.38)
        for x in (-26.0, -16.0):
            team_flag(x, yN, zN, "local", "y")
        for x in (14.4, 24.4):
            team_flag(x, yN, zN, "visita", "y")
    xE, zE = (EX0 + 0.7, 0.0) if E <= 4 else (EX0 + 0.4 + 2 * 1.2 + 0.72, 0.3 + 2 * 0.5)   # gente de pie / talud
    for y in (-11.0, 3.0):
        team_flag(-xE, y, zE, "local", "x")
        team_flag(xE, y, zE, "visita", "x")
elif E >= 9:
    d, z = 10 * 0.8 + 0.48, 1.5 + 10 * 0.45 + 0.15               # fila 10 de la bandeja, en las cabeceras
    for y in (-9.0, 1.0):
        team_flag(-(EX0 + d), y, z, "local", "x")
        team_flag(EX0 + d, y, z, "visita", "x")

# --- desde la 6: tribuna principal de cemento techada con el túnel ---
TUNNEL_ROW = 4
if E >= 6 and E <= 8:
    rows, depth, rise, h0 = 10, 0.8, 0.45, 1.3
    MAIN_R = straight((30.0, NY), (T, NY), (0, 1))
    TUN = straight((T, NY), (-T, NY), (0, 1))
    MAIN_L = straight((-T, NY), (-30.0, NY), (0, 1))
    steps = [CONCRETE] if E < 8 else [SEAT_BLACK, SEAT_BLACK, SEAT_GOLD, SEAT_BLACK, SEAT_BLACK, CONCRETE]
    crowd = STEPS_CROWD if E < 8 else SEATED
    for side, path in (("der", MAIN_R), ("izq", MAIN_L)):
        build_band("platea_" + side, [path], tier_profile(0.0, h0, rows, depth, rise, steps), seats=(SEAT_BLACK, SEAT_GOLD))
        crowd_rows([path], 0.0, h0, rows, depth, rise, material=crowd, density=0.85)
    build_band("platea_tunel", [TUN], tier_profile(TUNNEL_ROW * depth, h0 + TUNNEL_ROW * rise, rows - TUNNEL_ROW, depth, rise, steps, bottom=3.0))
    crowd_rows([TUN], 0.0, h0, rows, depth, rise, first=TUNNEL_ROW, material=crowd, density=0.85)
    top_d, top_z = rows * depth, h0 + rows * rise
    if E < 8:
        # techo de chapa sobre columnas
        for x in range(-30, 31, 10):
            box(st, st_uv, (x, NY + top_d + 0.6, (top_z + 4.5) / 2.0), (0.3, 0.3, top_z + 4.5), METAL)
        build_band("techo_platea", [straight((31.0, NY), (-31.0, NY), (0, 1))], slab(-1.5, top_z + 3.4, top_d + 1.0, top_z + 4.6, 0.15, CHAPA))
    else:
        # platea alta con palcos vidriados y letrero (8)
        wall = NY + top_d + 0.4
        up0 = top_z + 4.4
        build_band("platea_alta", [straight((30.0, wall), (-30.0, wall), (0, 1))],
                   tier_profile(0.0, up0, 8, 0.8, 0.55, steps, bottom=up0 - 0.4, front=WHITE), seats=(SEAT_BLACK, SEAT_GOLD))
        crowd_rows([straight((30.0, wall), (-30.0, wall), (0, 1))], 0.0, up0, 8, 0.8, 0.55, material=SEATED, density=0.85)
        box(st, st_uv, (0.0, wall + 0.15, (top_z + 2.7 + up0 - 0.4) / 2.0), (60.0, 0.1, up0 - 0.4 - top_z - 2.7), GLASS)
        box(st, st_uv, (0.0, wall + 3.5, (up0) / 2.0), (60.0, 6.6, up0), DARK)
        for i in range(-10, 11):
            box(st, st_uv, (i * 3.0, wall + 0.05, (top_z + up0) / 2.0), (0.2, 0.3, up0 - top_z), WHITE)
        up_top = up0 + 8 * 0.55
        quad(st, st_uv, [(-20.0, wall - 0.1, top_z + 1.45), (20.0, wall - 0.1, top_z + 1.45), (20.0, wall - 0.1, top_z + 2.6),
                         (-20.0, wall - 0.1, top_z + 2.6)], SIGN, UV01)
        for x in range(-30, 31, 10):
            box(st, st_uv, (x, wall + 7.2, (up_top + 6.0) / 2.0), (0.4, 0.4, up_top + 6.0), METAL)
        build_band("techo_platea", [straight((31.0, NY), (-31.0, NY), (0, 1))], slab(top_d - 3.0, up_top + 4.6, top_d + 8.0, up_top + 6.0, 0.25, CHAPA))
    # túnel
    tunnel_back = NY + top_d - 0.15
    roof_front = TUNNEL_ROW * depth
    box(st, st_uv, (0.0, NY + roof_front / 2.0, 3.2), (2 * T, roof_front, 0.4), CONCRETE)
    box(st, st_uv, (0.0, tunnel_back, 1.5), (2 * T, 0.3, 3.0), DARK)
    box(st, st_uv, (0.0, (NY + tunnel_back) / 2.0, 0.01), (2 * T, tunnel_back - NY, 0.02), DARK)
    for sx in (-1, 1):
        box(st, st_uv, (sx * (T + 0.1), (NY + tunnel_back) / 2.0, 1.6), (0.2, tunnel_back - NY, 3.2), CONCRETE)
    for x in (-0.9, 0.9):
        box(st, st_uv, (x, (NY + roof_front + tunnel_back) / 2.0, 2.96), (0.25, tunnel_back - NY - roof_front - 0.6, 0.06), LAMP)

if E in (6, ):
    # el lateral de enfrente sigue con tablones; las cabeceras con talud
    rows, depth, rise = WOOD_ROWS
    build_band("tablon_sur", [SOUTH], tier_profile(0.3, 0.45, rows, depth, rise, [WOOD], front=WOOD, back=WOOD, rail=1.0))
    crowd_rows([SOUTH], 0.3, 0.45, rows, depth, rise, density=0.8, material=STANDING, crowd_h=2.0)
    for name, path in (("talud_este", EAST), ("talud_oeste", WEST)):
        build_band(name, [path], tier_profile(0.4, 0.3, 4, 1.2, 0.5, [LAWN, DIRT], front=LAWN, back=LAWN, rail=0.0))
        crowd_rows([path], 0.4, 0.3, 4, 1.2, 0.5, density=0.8, material=STANDING, crowd_h=2.0)
    for path, side in ((WEST, "local"), (EAST, "visita")):
        for t in (0.25, 0.75):
            hang(path, t, FENCE_X - EX0 - 0.05, 2.4, 4.0, 1.4, TEAM["trapo_" + side])

if E in (7, 8):
    # populares de cemento (la hinchada de cada club) y el lateral de enfrente de cemento
    rows, depth, rise, h0 = 12, 0.8, 0.42, 1.0
    for name, path, k in (("popular_oeste", WEST, 0), ("popular_este", EAST, 1)):
        build_band(name, [path], tier_profile(0.0, h0, rows, depth, rise, [CONCRETE]))
        crowd_rows([path], 0.0, h0, rows, depth, rise, material=CROWD_SIDE[k], density=0.92)
        side = ("local", "visita")[k]
        for t in (0.2, 0.5, 0.8):
            hang(path, t, FENCE_X - EX0 - 0.05, 2.5, 4.0, 1.4, TEAM["trapo_" + side])
        at, _ = path
        for t in (0.25, 0.75):
            x, y = at(t, rows * depth + 0.2)
            z = h0 + rows * rise + 1.4
            box(st, st_uv, (x, y, z + 3.5), (0.15, 0.15, 7.0), METAL)
            quad(st, st_uv, [(x, y, z + 5.5), (x, y + 3.0, z + 5.5), (x, y + 3.0, z + 7.0), (x, y, z + 7.0)], TEAM["bandera_" + side], UV01)
            quad(st, st_uv, [(x + 0.03, y + 3.0, z + 5.5), (x + 0.03, y, z + 5.5), (x + 0.03, y, z + 7.0), (x + 0.03, y + 3.0, z + 7.0)], TEAM["bandera_" + side], UV01)
    rows_s = 10 if E == 7 else 14
    steps = [CONCRETE] if E == 7 else [SEAT_BLACK, SEAT_BLACK, SEAT_GOLD, SEAT_BLACK, SEAT_BLACK, CONCRETE]
    build_band("lateral_sur", [SOUTH], tier_profile(0.0, 1.3, rows_s, 0.8, 0.45, steps), seats=(SEAT_BLACK, SEAT_GOLD))
    crowd_rows([SOUTH], 0.0, 1.3, rows_s, 0.8, 0.45, material=STEPS_CROWD if E == 7 else SEATED, density=0.85)
    if E == 8:
        # la pantalla sobre la popular oeste
        z0 = h0 + rows * rise + 2.5
        x = -EX0 - rows * depth - 1.0
        for y in (-6.0, 6.0):
            box(st, st_uv, (x, y, z0 / 2.0 + 2.0), (0.4, 0.4, z0 + 4.0), METAL)
        box(st, st_uv, (x - 0.4, 0.0, z0 + 3.0), (0.6, 13.0, 6.6), DARK)
        quad(st, st_uv, [(x + 0.05, -6.0, z0), (x + 0.05, 6.0, z0), (x + 0.05, 6.0, z0 + 6.0), (x + 0.05, -6.0, z0 + 6.0)], SCREEN, UV01)

# --- 9 y 10: el estadio cerrado (óvalo de esquinas redondas) ---
if E >= 9:
    R = 10.0
    CXc, CYc = EX0 - R, NY - R
    ring = [straight((-T, NY), (-CXc, NY), (0, 1)), arc((-CXc, CYc), R, math.pi / 2, math.pi),
            straight((-EX0, CYc), (-EX0, -CYc), (-1, 0)), arc((-CXc, -CYc), R, math.pi, 1.5 * math.pi),
            straight((-CXc, -NY), (CXc, -NY), (0, -1)), arc((CXc, -CYc), R, 1.5 * math.pi, 2 * math.pi),
            straight((EX0, -CYc), (EX0, CYc), (1, 0)), arc((CXc, CYc), R, 0.0, math.pi / 2),
            straight((CXc, NY), (T, NY), (0, 1))]
    TUN = straight((T, NY), (-T, NY), (0, 1))
    steps = [SEAT_BLACK, SEAT_BLACK, SEAT_GOLD, SEAT_BLACK, SEAT_BLACK, CONCRETE]
    rows, depth, rise, h0 = 16, 0.8, 0.45, 1.5
    build_band("bandeja", ring, tier_profile(0.0, h0, rows, depth, rise, steps, front=BLACK), seats=(SEAT_BLACK, SEAT_GOLD))
    build_band("bandeja_tunel", [TUN], tier_profile(TUNNEL_ROW * depth, h0 + TUNNEL_ROW * rise, rows - TUNNEL_ROW, depth, rise, steps,
                                                    bottom=3.0, front=BLACK), seats=(SEAT_BLACK, SEAT_GOLD))
    crowd_rows([ring[0], ring[1], ring[3], ring[4], ring[5], ring[7], ring[8]], 0.0, h0, rows, depth, rise, material=SEATED, density=0.88)
    crowd_rows([ring[2]], 0.0, h0, rows, depth, rise, material=CROWD_SIDE[0], density=0.95)
    crowd_rows([ring[6]], 0.0, h0, rows, depth, rise, material=CROWD_SIDE[1], density=0.95)
    crowd_rows([TUN], 0.0, h0, rows, depth, rise, first=TUNNEL_ROW, material=SEATED, density=0.88)
    top_d, top_z = rows * depth + 0.4, h0 + rows * rise
    for path, side in ((ring[2], "local"), (ring[6], "visita")):
        for t in (0.15, 0.4, 0.6, 0.85):
            hang(path, t, -0.08, h0 - 0.05, 4.0, 1.3, TEAM["trapo_" + side])
    # túnel
    tunnel_back = NY + top_d - 0.5
    roof_front = TUNNEL_ROW * depth
    box(st, st_uv, (0.0, NY + roof_front / 2.0, 3.2), (2 * T, roof_front, 0.4), CONCRETE)
    box(st, st_uv, (0.0, tunnel_back, 1.5), (2 * T, 0.3, 3.0), DARK)
    box(st, st_uv, (0.0, (NY + tunnel_back) / 2.0, 0.01), (2 * T, tunnel_back - NY, 0.02), DARK)
    for sx in (-1, 1):
        box(st, st_uv, (sx * (T + 0.1), (NY + tunnel_back) / 2.0, 1.6), (0.2, tunnel_back - NY, 3.2), CONCRETE)
    for x in (-0.9, 0.9):
        box(st, st_uv, (x, (NY + roof_front + tunnel_back) / 2.0, 2.96), (0.25, tunnel_back - NY - roof_front - 0.6, 0.06), LAMP)
    full = [straight((0.0, NY), (-CXc, NY), (0, 1))] + ring[1:-1] + [straight((CXc, NY), (0.0, NY), (0, 1))]
    if E == 9:
        # palcos y platea alta solo en el lateral del túnel; techo en los dos laterales; fachada alrededor
        wall = NY + top_d
        up0 = top_z + 4.6
        MAIN_UP = straight((CXc, wall), (-CXc, wall), (0, 1))
        build_band("platea_alta", [MAIN_UP], tier_profile(0.0, up0, 9, 0.8, 0.55, steps, bottom=up0 - 0.4, front=WHITE), seats=(SEAT_BLACK, SEAT_GOLD))
        crowd_rows([MAIN_UP], 0.0, up0, 9, 0.8, 0.55, material=SEATED, density=0.85)
        box(st, st_uv, (0.0, wall + 0.15, (top_z + 2.8 + up0 - 0.4) / 2.0), (2 * CXc, 0.1, up0 - 0.4 - top_z - 2.8), GLASS)
        box(st, st_uv, (0.0, wall + 4.0, up0 / 2.0), (2 * CXc, 7.6, up0), DARK)
        quad(st, st_uv, [(-20.0, wall - 0.1, top_z + 1.5), (20.0, wall - 0.1, top_z + 1.5), (20.0, wall - 0.1, top_z + 2.7),
                         (-20.0, wall - 0.1, top_z + 2.7)], SIGN, UV01)
        up_top = up0 + 9 * 0.55
        build_band("techo_norte", [straight((CXc + 4, NY), (-CXc - 4, NY), (0, 1))], slab(2.0, up_top + 5.5, top_d + 9.0, up_top + 7.0, 0.3, CHAPA))
        build_band("techo_sur", [straight((-CXc - 4, -NY), (CXc + 4, -NY), (0, -1))], slab(2.0, top_z + 8.0, top_d + 1.0, top_z + 9.5, 0.3, CHAPA))
        for x in range(-24, 25, 12):
            box(st, st_uv, (x, -NY - top_d - 0.6, (top_z + 9.5) / 2.0), (0.5, 0.5, top_z + 9.5), METAL)
            box(st, st_uv, (x, wall + 8.6, (up_top + 7.0) / 2.0), (0.5, 0.5, up_top + 7.0), METAL)
        build_band("fachada", full, [(top_d, 0.0, CONCRETE), (top_d, top_z + 1.8, CONCRETE), (top_d + 0.6, top_z + 1.8, CONCRETE), (top_d + 0.6, 0.0, CONCRETE)], step=2.0)
        screens = [(-EX0 - top_d - 1.0, top_z + 3.0, 1), (EX0 + top_d + 1.0, top_z + 3.0, -1)]
    else:
        # súper estadio: anillo de palcos, bandeja alta entera, techo con anillo de luz, fachada de vidrio
        palco0, palco1 = top_z + 0.6, top_z + 4.0
        build_band("palcos", full, [(top_d + 0.2, top_z - 0.6, BLACK), (top_d + 0.2, palco0, GLASS), (top_d + 0.2, palco1, BLACK),
                                    (top_d + 7.0, palco1, DARK), (top_d + 7.0, top_z - 0.6, DARK)], step=2.0)
        up_d0, up_z0 = top_d + 1.0, palco1 + 0.8
        urows = 18
        build_band("bandeja_alta", full, tier_profile(up_d0, up_z0, urows, 0.8, 0.6, steps, bottom=palco1, front=WHITE), seats=(SEAT_BLACK, SEAT_GOLD), step=2.0)
        crowd_rows(full, up_d0, up_z0, urows, 0.8, 0.6, material=SEATED, density=0.9)
        up_top_d, up_top_z = up_d0 + urows * 0.8, up_z0 + urows * 0.6
        yl = NY + up_d0 - 0.12
        quad(st, st_uv, [(-11.0, yl, palco1 + 0.08), (11.0, yl, palco1 + 0.08), (11.0, yl, up_z0 - 0.08), (-11.0, yl, up_z0 - 0.08)], SIGN, UV01)
        build_band("techo", full, slab(-4.0, up_top_z + 6.5, up_top_d + 2.0, up_top_z + 8.0, 0.5, WHITE), step=2.0)
        build_band("anillo_luz", full, [(-4.2, up_top_z + 6.2, LAMP), (-4.2, up_top_z + 6.7, LAMP), (-3.4, up_top_z + 6.7, LAMP), (-3.4, up_top_z + 6.2, LAMP)], step=2.0)
        build_band("fachada", full, [(up_top_d + 1.0, 0.0, METAL), (up_top_d + 1.0, up_top_z + 8.0, METAL), (up_top_d + 1.6, up_top_z + 8.0, GLASS),
                                     (up_top_d + 1.6, 0.0, METAL)], step=2.0)     # el vidrio, del lado de afuera
        for at, length in full:                         # columnas blancas del techo, por fuera de la fachada
            n = max(1, int(round(length(0.0) / 12.0)))
            for i in range(n):
                x, y = at((i + 0.5) / n, up_top_d + 3.0)
                box(st, st_uv, (x, y, (up_top_z + 8.0) / 2.0), (0.8, 0.8, up_top_z + 8.0), WHITE)
        screens = [(-EX0 - 3.0, up_top_z - 6.0, 1), (EX0 + 3.0, up_top_z - 6.0, -1)]
    for x, z0, face in screens:
        w, h = (14.0, 7.0) if E == 9 else (20.0, 10.0)
        box(st, st_uv, (x - face * 0.4, 0.0, z0 + h / 2.0), (0.6, w + 0.6, h + 0.6), DARK)
        pts = [(x, -w / 2.0 * face, z0), (x, w / 2.0 * face, z0), (x, w / 2.0 * face, z0 + h), (x, -w / 2.0 * face, z0 + h)]
        quad(st, st_uv, pts, SCREEN, UV01)
        if E == 9:
            for y in (-w / 2.0, w / 2.0):
                box(st, st_uv, (x - face * 0.4, y, z0 / 2.0), (0.5, 0.5, z0), METAL)

# --- manga del túnel (6 en adelante) ---
if E >= 6:
    outer = [(1.9, 0.0), (1.9, 2.0), (1.3, 2.8), (-1.3, 2.8), (-1.9, 2.0), (-1.9, 0.0)]
    inner = [(-1.75, 0.0), (-1.75, 1.95), (-1.25, 2.65), (1.25, 2.65), (1.75, 1.95), (1.75, 0.0)]
    manga_profile = [(x, z, BLACK) for x, z in outer[:-1]] + [(outer[-1][0], 0.0, DARK)] + \
                    [(x, z, DARK) for x, z in inner[:-1]] + [(inner[-1][0], 0.0, GOLD)]
    manga_profile = [(-d, h, m) for d, h, m in manga_profile]
    manga = build_band("manga", [straight((0.0, NY), (0.0, MANGA_END), (-1, 0))], manga_profile, step=1.0)
    manga["gf_ase"] = "manga.ase"

# ===================================================================================================
# --- el barrio alrededor: vereda, calle y casas; más allá, manzanas de casas bajas y algún edificio ---
country, cu = new_bm()
plaza = SIDEWALK
frame(country, cu, (EXT_X, EXT_Y), (EXT_X + 6.0, EXT_Y + 6.0), plaza, 0.125)
frame(country, cu, (EXT_X + 6.0, EXT_Y + 6.0), (EXT_X + 16.0, EXT_Y + 16.0), STREET, 0.1)
frame(country, cu, (EXT_X + 16.0, EXT_Y + 16.0), (EXT_X + 19.0, EXT_Y + 19.0), SIDEWALK, 0.125)
frame(country, cu, (EXT_X + 19.0, EXT_Y + 19.0), (340.0, 340.0), DIRT if E <= 3 else LAWN, 0.05)


def tree(x, y, size):
    box(country, cu, (x, y, 1.5 * size), (0.4 * size, 0.4 * size, 3.0 * size), TRUNK)
    r, z0, z1 = 2.6 * size, 2.5 * size, 7.5 * size
    base = [(x - r, y - r, z0), (x + r, y - r, z0), (x + r, y + r, z0), (x - r, y + r, z0)]
    for i in range(4):
        quad(country, cu, [base[i], base[(i + 1) % 4], (x, y, z1)], TREE)
    quad(country, cu, base[::-1], TREE)


def house(x0, y0, x1, y1, h, k, front):
    """Casa: paredes con la fachada k (8 m por baldosa), techo de teja a dos aguas o azotea. front: lado de la calle."""
    for a, b in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
        w = math.dist(a, b) / 8.0
        quad(country, cu, [(*a, 0.0), (*b, 0.0), (*b, h), (*a, h)], HOUSES[k], [(0.0, 0.0), (w, 0.0), (w, h / 4.0), (0.0, h / 4.0)])
    if rng.random() < 0.5:
        quad(country, cu, [(x0, y0, h), (x1, y0, h), (x1, y1, h), (x0, y1, h)], ROOFTOP)
    else:
        if abs(x1 - x0) >= abs(y1 - y0):
            ym = (y0 + y1) / 2.0
            quad(country, cu, [(x0, y0, h), (x1, y0, h), (x1, ym, h + 2.0), (x0, ym, h + 2.0)], TILES)
            quad(country, cu, [(x1, y1, h), (x0, y1, h), (x0, ym, h + 2.0), (x1, ym, h + 2.0)], TILES)
            quad(country, cu, [(x0, y0, h), (x0, ym, h + 2.0), (x0, y1, h)], HOUSES[k], [(0, 0), (0.5, 0.5), (1, 0)])
            quad(country, cu, [(x1, y1, h), (x1, ym, h + 2.0), (x1, y0, h)], HOUSES[k], [(0, 0), (0.5, 0.5), (1, 0)])
        else:
            xm = (x0 + x1) / 2.0
            quad(country, cu, [(x1, y0, h), (x1, y1, h), (xm, y1, h + 2.0), (xm, y0, h + 2.0)], TILES)
            quad(country, cu, [(x0, y1, h), (x0, y0, h), (xm, y0, h + 2.0), (xm, y1, h + 2.0)], TILES)
            quad(country, cu, [(x1, y0, h), (xm, y0, h + 2.0), (x0, y0, h)], HOUSES[k], [(0, 0), (0.5, 0.5), (1, 0)])
            quad(country, cu, [(x0, y1, h), (xm, y1, h + 2.0), (x1, y1, h)], HOUSES[k], [(0, 0), (0.5, 0.5), (1, 0)])


# la fila de casas frente a la cancha, del otro lado de la calle
hx, hy = EXT_X + 19.0, EXT_Y + 19.0
for side in (-1, 1):
    x = -hx
    while x < hx - 8.0:
        w = rng.choice((8.0, 8.0, 10.0, 12.0))
        if side < 0 and -24.0 < x < 24.0 and rng.random() < 0.5:     # más huecos por donde entra la cámara de la intro
            x += w
            continue
        house(x, side * hy if side > 0 else -hy - 11.0, x + w - 0.4, side * hy + 11.0 if side > 0 else -hy, rng.choice((3.5, 4.0, 6.5, 7.0)), rng.randrange(6), side)
        x += w
for side in (-1, 1):
    y = -hy - 11.0
    while y < hy + 11.0 - 8.0:
        w = rng.choice((8.0, 10.0, 12.0))
        x0 = hx if side > 0 else -hx - 11.0
        house(x0, y, x0 + 11.0, y + w - 0.4, rng.choice((3.5, 4.0, 6.5, 7.0)), rng.randrange(6), side)
        y += w
# árboles en la vereda
for side in (-1, 1):
    for x in range(-int(EXT_X), int(EXT_X) + 1, 14):
        if side < 0 and -30 < x < 30:
            continue
        tree(x + rng.uniform(-2, 2), side * (EXT_Y + 17.5), rng.uniform(0.8, 1.1))
# manzanas más allá: casas bajas y algún edificio
for bx in range(-300, 301, 36):
    for by in range(-300, 301, 36):
        if abs(bx) < hx + 30 and abs(by) < hy + 30:
            continue
        if -40 < bx < 70 and by < -hy - 20 and rng.random() < 0.55:
            continue
        for k in range(rng.randint(2, 4)):
            x0 = bx - 14.0 + k * 8.0
            if rng.random() < 0.02 + 0.006 * E:        # el barrio crece con el estadio
                h = rng.uniform(12.0, 18.0 + 3.0 * E)
                f = rng.choice(FACADES)
                u = 0.0
                pts = [(x0, by - 12.0), (x0 + 7.6, by - 12.0), (x0 + 7.6, by + 4.0), (x0, by + 4.0)]
                for i in range(4):
                    a, b = pts[i], pts[(i + 1) % 4]
                    w = math.dist(a, b) / 12.0
                    quad(country, cu, [(*a, 0.0), (*b, 0.0), (*b, h), (*a, h)], f, [(u, 0.0), (u + w, 0.0), (u + w, h / 24.0), (u, h / 24.0)])
                    u += w
                quad(country, cu, [(x0, by - 12.0, h), (x0 + 7.6, by - 12.0, h), (x0 + 7.6, by + 4.0, h), (x0, by + 4.0, h)], ROOFTOP)
            else:
                house(x0, by - 12.0, x0 + 7.6, by + 4.0, rng.choice((3.5, 4.0, 6.5)), rng.randrange(6), 1)
        if rng.random() < 0.5:
            tree(bx + 12.0, by + 10.0, rng.uniform(0.8, 1.3))

to_object("alrededores", country)
to_object("estructura", st)
to_object("publico", crowd_bm)

ref, ref_uv = new_bm()
quad(ref, ref_uv, [(-GRASS[0], -GRASS[1], 0.0), (GRASS[0], -GRASS[1], 0.0), (GRASS[0], GRASS[1], 0.0), (-GRASS[0], GRASS[1], 0.0)], TRACK)
box(ref, ref_uv, (0.6, 21.5, 0.9), (0.5, 0.3, 1.8), GOLD)
box(ref, ref_uv, (-0.6, 21.5, 0.9), (0.5, 0.3, 1.8), BLACK)
to_object("referencia_cesped_jugadores", ref, skip=True)

# --- Exportar al juego ---
with open(os.path.join(DATA, "media", "objects", "stadiums", "test", "pitch.ase"), encoding="latin-1") as fh:
    pitch = fh.read()
pitch = re.sub(r"(\*MESH_VERTEX\s+\d+\s+)(\S+)\s+(\S+)\s+(\S+)",
               lambda m: "%s%.4f\t%.4f\t%s" % (m.group(1), float(m.group(2)) * PITCH_SCALE,
                                                 float(m.group(3)) * PITCH_SCALE, m.group(4)), pitch)
with open(os.path.join(OUT, "pitch.ase"), "w", encoding="latin-1", newline="\n") as fh:
    fh.write(pitch)
with open(os.path.join(OUT, NAME + ".object"), "w", newline="\n") as fh:
    fh.write("""<object>

	<geometry>
		<filename>pitch.ase</filename>
		<name>pitch</name>
		<position>0, 0, 0</position>
		<rotation>0, 0, 0, 0</rotation>
		<properties>
			<physicable>false</physicable>
			<movable>false</movable>
		</properties>
	</geometry>

	<geometry>
		<filename>%s.ase</filename>
		<name>%s</name>
		<position>0, 0, 0</position>
		<rotation>0, 0, 0, 0</rotation>
		<properties>
			<physicable>true</physicable>
			<physics_collision_type>box</physics_collision_type>
			<physics_collision_box_x>200</physics_collision_box_x>
			<physics_collision_box_y>100</physics_collision_box_y>
			<physics_collision_box_z>0.01</physics_collision_box_z>
			<movable>false</movable>
		</properties>
	</geometry>

</object>
""" % (NAME, NAME))
if os.path.exists(os.path.join(OUT, "manga.ase")) and E < 6:
    os.remove(os.path.join(OUT, "manga.ase"))
ase_export.export_all(os.path.join(OUT, NAME + ".ase"))

if RENDER:
    os.makedirs(RENDER, exist_ok=True)
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.display.shading.light = 'STUDIO'
    scene.display.shading.color_type = 'TEXTURE'
    scene.display.shading.show_shadows = True
    scene.display.shading.show_cavity = True
    scene.render.resolution_x, scene.render.resolution_y = 960, 540
    scene.view_settings.view_transform = 'Standard'
    scene.view_settings.exposure = 0.6
    world = bpy.data.worlds.new("cielo")
    world.color = (0.35, 0.5, 0.75)
    scene.world = world
    cam_data = bpy.data.cameras.new("cam")
    cam_data.clip_end = 1000.0
    cam = bpy.data.objects.new("cam", cam_data)
    cam["gf_skip"] = 1
    scene.collection.objects.link(cam)
    scene.camera = cam
    shots = {
        "aerea": ((30.0, -125.0, 60.0), (0.0, 12.0, 8.0), 50),
        "tv": ((0.0, -40.0, 17.0), (0.0, 10.0, 0.0), 55),
        "tunel": ((3.5, 11.0, 2.3), (0.0, 21.6, 1.4), 60),
    }
    for name, (eye, look, fov) in shots.items():
        cam.location = eye
        cam.rotation_euler = (Vector(look) - Vector(eye)).to_track_quat('-Z', 'Y').to_euler()
        cam_data.angle = math.radians(fov)
        scene.render.filepath = os.path.join(RENDER, "%02d_%s.png" % (E, name))
        bpy.ops.render.render(write_still=True)
print("Cancha etapa %d lista" % E)
