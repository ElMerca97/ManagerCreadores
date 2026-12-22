# Estadio La Torre, inspirado en el Centenario de Montevideo, para la cancha F8 de 60 x 40 m: un óvalo de una sola
# bandeja de hormigón con butacas celestes, los fondos curvos con las fosas celestes entre la cancha y la tribuna, y en
# el lateral de enfrente a la cámara de TV la tribuna principal de dos bandejas con los palcos vidriados y, detrás, la
# torre de homenaje con sus alas. Torres de luz en las cuatro esquinas, un parque alrededor y la ciudad más allá.
# No es de ningún club: cada fondo es de una hinchada (el local en el de x negativa) y el juego pinta sus trapos,
# banderas y público con los colores y el escudo de cada equipo (src/onthepitch/hinchada.cpp).
#
#   powershell -ExecutionPolicy Bypass -File tools/blender/texturas_torre.ps1
#   blender -b -P tools/blender/torre_gf.py [-- --render <carpeta>]
#
# Genera en data/media/objects/stadiums/torre/ torre.ase, torre.object, manga.ase y pitch.ase. El túnel y la manga
# están donde en los otros estadios (la intro sale por ahí). Coordenadas del juego: X a lo largo, Y a lo ancho, Z arriba.

import bpy, bmesh, math, os, random, re, sys
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
DATA = os.path.join(ROOT, "data")
REL = "media/objects/stadiums/torre"
OUT = os.path.join(DATA, *REL.split("/"))
sys.path.insert(0, HERE)
import ase_export
import texturas_hd

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
RENDER = argv[argv.index("--render") + 1] if "--render" in argv else None

PITCH_SCALE = 30.0 / 55.0
GRASS = (60.0 * PITCH_SCALE, 40.0 * PITCH_SCALE)
FX, FY = 26.0, 26.0           # medio largo de los laterales rectos y distancia de los laterales al centro
END_A = 20.0                  # cuánto sale cada fondo curvo más allá de FX (el frente llega a x = 46)
PODIUM = 1.6
BOWL = (0.0, PODIUM, 30, 0.8, 0.45)        # (empieza, altura del primer escalón, filas, fondo de fila, subida)
LOW_ROWS = 8                              # platea baja de la tribuna principal
UPPER = (0.0, 11.0, 16, 0.8, 0.6)         # bandeja alta de la principal, sobre los palcos
TUNNEL_HALF, TUNNEL_ROOF, TUNNEL_ROW = 2.4, 3.0, 4
MANGA_END = 22.6
CROWD_H = 1.0

os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)


def solid(name, hexcolor, kind=None):
    """Textura con detalle de ese color (texturas_hd.py): hormigón pintado, chapa, baldosas, pasto..."""
    return texturas_hd.make(name, hexcolor, OUT, REL, kind)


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


CELESTE = mat("celeste", solid("celeste", "4aa8dc"))
NAVY = mat("marino", solid("marino", "13233f"))
WHITE = mat("blanco", solid("blanco", "e9e9e9"))
FOSA = mat("fosa", solid("fosa", "2a8cc0", "water"), shine=0.4, strength=0.3)
CONCRETE = mat("hormigon", "media/textures/concrete/concrete.wall01a.jpg", "media/textures/concrete/concrete.wall01_normal.jpg",
               "media/textures/concrete/concrete.wall01_specular.jpg", shine=0.04, strength=0.06)
DARK = mat("oscuro", solid("oscuro", "3a3d42"))
GLASS = mat("vidrio", solid("vidrio", "1a2c34"), selfillum=0.35, shine=0.3, strength=0.5)
LAMP = mat("foco", solid("foco", "fff6d6"), selfillum=1.0)
CROWD = mat("publico", texturas_hd.crowd("publico_torre", "4aa8dc", OUT, REL), "media/textures/stadium/publico_hd_normal.png", shine=0.18, strength=0.02)
AD = mat("publicidad", "media/textures/stadium/ad_placeholder.jpg", shine=0.1, strength=0.2)
TRACK = mat("piso", "media/textures/stadium/greenish_floor.png")
PAVED = mat("explanada", solid("explanada", "8e8c86"))
PARK = mat("parque", solid("parque", "4f7a3a"))
ROAD = mat("calle", solid("calle", "3b3c3e"))
ROOF = mat("techo", solid("techo", "4a4d52"))
TREE = mat("arbol", solid("arbol", "3d6b33"))
TRUNK = mat("tronco", solid("tronco", "6b5a48"))
METAL = mat("metal", solid("metal", "9aa0a6"), shine=0.4, strength=0.3)
TOWER = mat("torre", REL + "/torre.png", shine=0.05, strength=0.05)
FLAG = mat("bandera", REL + "/bandera.png")
SIGN = mat("letrero", REL + "/letrero.png", selfillum=0.15)
TRAPOS = [mat(n, REL + "/%s.png" % n) for n in ("trapo_creadores", "trapo_torre")]
FACADES = [mat(n, REL + "/%s.png" % n) for n in ("fachada_blanca", "fachada_beige", "fachada_gris", "fachada_vidrio")]
HINCHADA = "media/objects/stadiums/hinchada"
TEAM = {k: mat(k, HINCHADA + "/%s.png" % k) for k in ("trapo_local", "trapo_visita", "bandera_local", "bandera_visita")}
CROWD_SIDE = [mat("publico_" + k, HINCHADA + "/publico_%s.png" % k, "media/textures/stadium/publico_hd_normal.png", shine=0.18, strength=0.02)
              for k in ("local", "visita")]
EXT = mat("exterior", REL + "/exterior.png")   # tools/blender/texturas_uruguay.ps1
MATS = [CELESTE, NAVY, WHITE, FOSA, CONCRETE, DARK, EXT, GLASS, LAMP, CROWD, AD, TRACK, PAVED, PARK, ROAD, ROOF, TREE, TRUNK,
        METAL, TOWER, FLAG, SIGN, *TRAPOS, *FACADES, *TEAM.values(), *CROWD_SIDE]
SEAT = mat("butaca_celeste", solid("butaca_celeste", "4aa8dc", "seat"), shine=0.25, strength=0.15)
MATS.append(SEAT)
STRIPES = [SEAT] * 5 + [CONCRETE]
AISLE = 10                                # cada 10 tramos de 1.2 m, un pasillo de escalera      # butacas celestes y cada seis filas el pasillo de hormigón
UV01 = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]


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


def box(bm, uvl, center, size, material):
    (cx, cy, cz), (sx, sy, sz) = center, [s / 2.0 for s in size]
    v = [(cx + dx * sx, cy + dy * sy, cz + dz * sz) for dz in (-1, 1) for dy in (-1, 1) for dx in (-1, 1)]
    for idx in ((0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)):
        quad(bm, uvl, [v[i] for i in idx], material)


def straight(a, b, normal):
    def at(t, d):
        return (a[0] + (b[0] - a[0]) * t + normal[0] * d, a[1] + (b[1] - a[1]) * t + normal[1] * d)
    return at, lambda d: math.dist(a, b)


def ellipse(center, a, b, th0, th1):
    """Cuarto de óvalo (semiejes a y b, de th0 a th1); d lo agranda hacia afuera."""
    def at(t, d):
        th = th0 + (th1 - th0) * t
        return (center[0] + math.cos(th) * (a + d), center[1] + math.sin(th) * (b + d))

    def length(d):
        pts = [at(i / 24.0, d) for i in range(25)]
        return sum(math.dist(pts[i], pts[i + 1]) for i in range(24))
    return at, length


T = TUNNEL_HALF
wall_y = FY + LOW_ROWS * BOWL[3] + 0.4     # frente de los palcos
HALF_PI = math.pi / 2.0
FONDO_L = [ellipse((-FX, 0.0), END_A, wall_y, HALF_PI, math.pi), ellipse((-FX, 0.0), END_A, FY, math.pi, 3 * HALF_PI)]
TV = straight((-FX, -FY), (FX, -FY), (0, -1))
FONDO_R = [ellipse((FX, 0.0), END_A, FY, 3 * HALF_PI, 2 * math.pi), ellipse((FX, 0.0), END_A, wall_y, 0.0, HALF_PI)]
PALCOS_R = straight((FX, FY), (T, FY), (0, 1))
TUNNEL = straight((T, FY), (-T, FY), (0, 1))
PALCOS_L = straight((-T, FY), (-FX, FY), (0, 1))
MAIN_UP = straight((FX, wall_y), (-FX, wall_y), (0, 1))


def tier_profile(start, height, rows, depth, rise, bottom=None, front=CONCRETE):
    """Contorno cerrado de la bandeja: [(d, h, material del lado que empieza ahí)], butacas en franjas."""
    if bottom is None:
        bottom = height - 1.3 if start > 0 else 0.0
    pts = [(start, max(bottom, height - 1.3), front)]
    d, h = start, height
    for r in range(rows):
        m = STRIPES[r % len(STRIPES)]
        pts.append((d, h, m))
        d += depth
        pts.append((d, h, m))
        h += rise
    pts.append((d, h, CONCRETE))
    pts.append((d + 0.4, h + 1.4, EXT))    # fachada de afuera (pilares y aberturas)
    pts.append((d + 0.4, bottom, CONCRETE))
    return pts


def build_band(name, path, profile, step=1.2):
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
            if m in (SEAT,) and r % AISLE == AISLE // 2:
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
rng = random.Random(1930)


def crowd_rows(path, start, height, rows, depth, rise, first=0, spacing=3.0, density=0.8, material=CROWD):
    """Una tira de público por fila, mirando a la cancha, con huecos."""
    for r in range(first, rows):
        d = start + r * depth + depth * 0.6
        z = height + r * rise + 0.15
        u = rng.random()                  # cada fila empieza en otro punto de la grada: no se repite con la de atrás
        for at, length in path:
            n = max(1, int(round(length(d) / spacing)))
            for i in range(n):
                p0, p1 = at(i / n, d), at((i + 1) / n, d)
                seg = Vector(p1) - Vector(p0)
                u1 = u + seg.length / 7.0             # publico_hd (tools/creadores/grada.js): 22 personas cada 7 m
                if rng.random() > density:
                    u = u1
                    continue
                out = Vector(at(i / n, d + 1.0)) - Vector(p0)
                pts = [(*p0, z), (*p1, z), (*p1, z + CROWD_H), (*p0, z + CROWD_H)]
                uvs = [(u, 0.0), (u1, 0.0), (u1, 1.0), (u, 1.0)]
                if seg.y * out.x - seg.x * out.y > 0:
                    pts.reverse()                 # mira a la cancha; la U al revés para que no se vea espejado
                    uvs = [(-u, 1.0), (-u1, 1.0), (-u1, 0.0), (-u, 0.0)]
                quad(crowd_bm, crowd_uv, pts, material, uvs)
                u = u1


# --- El óvalo: los dos fondos curvos y el lateral de TV, una sola bandeja ---
BOWL_PATH = [*FONDO_L, TV, *FONDO_R]
build_band("bandeja", BOWL_PATH, tier_profile(*BOWL))
crowd_rows(FONDO_L, *BOWL, material=CROWD_SIDE[0])   # cada fondo, con su hinchada
crowd_rows([TV], *BOWL)
crowd_rows(FONDO_R, *BOWL, material=CROWD_SIDE[1])

# --- Tribuna principal (+Y): platea baja cortada por el túnel, palcos vidriados y bandeja alta, sin techo ---
start, height, rows, depth, rise = BOWL
for side, path in (("der", PALCOS_R), ("izq", PALCOS_L)):
    build_band("platea_" + side, [path], tier_profile(start, height, LOW_ROWS, depth, rise))
    crowd_rows([path], start, height, LOW_ROWS, depth, rise)
over = tier_profile(start + TUNNEL_ROW * depth, height + TUNNEL_ROW * rise, LOW_ROWS - TUNNEL_ROW, depth, rise,
                    bottom=TUNNEL_ROOF)
build_band("platea_tunel", [TUNNEL], over)
crowd_rows([TUNNEL], start, height, LOW_ROWS, depth, rise, first=TUNNEL_ROW)
build_band("bandeja_alta", [MAIN_UP], tier_profile(*UPPER, bottom=UPPER[1] - 0.4, front=WHITE))
crowd_rows([MAIN_UP], *UPPER)

palco_z0 = height + LOW_ROWS * rise + 1.8
palco_z1 = UPPER[1] - 0.4
back_y = wall_y + UPPER[2] * UPPER[3] + 1.4
BACK_Z = 26.0
box(st, st_uv, (0.0, (wall_y + 0.3 + back_y) / 2.0, palco_z1 / 2.0), (2 * FX, back_y - wall_y - 0.3, palco_z1), DARK)
box(st, st_uv, (0.0, wall_y + 0.15, (palco_z0 + palco_z1) / 2.0), (2 * FX, 0.1, palco_z1 - palco_z0), GLASS)
for i in range(-8, 9):
    box(st, st_uv, (i * 3.0, wall_y + 0.05, (palco_z0 + palco_z1) / 2.0), (0.25, 0.3, palco_z1 - palco_z0), WHITE)
box(st, st_uv, (0.0, wall_y + 0.05, palco_z0 + 0.15), (2 * FX, 0.35, 0.3), NAVY)
box(st, st_uv, (0.0, back_y + 0.5, BACK_Z / 2.0), (2 * FX + 1.0, 1.0, BACK_Z), CONCRETE)        # muro de atrás
for sx in (-1, 1):
    box(st, st_uv, (sx * (FX + 0.25), (wall_y + back_y + 1.0) / 2.0, BACK_Z / 2.0 - 1.5), (0.5, back_y + 1.0 - wall_y, BACK_Z - 3.0), CONCRETE)
quad(st, st_uv, [(-20.0, back_y - 0.02, 22.9), (20.0, back_y - 0.02, 22.9), (20.0, back_y - 0.02, 25.4),
                 (-20.0, back_y - 0.02, 25.4)], SIGN, UV01)

# --- La torre de homenaje detrás de la principal, con sus alas a la altura del muro y la bandera arriba ---
TOWER_Y, TOWER_H = back_y + 5.0, 60.0
box(st, st_uv, (0.0, TOWER_Y, TOWER_H / 2.0), (7.0, 5.0, TOWER_H), TOWER)
box(st, st_uv, (0.0, TOWER_Y, TOWER_H + 0.4), (8.0, 6.0, 0.8), CONCRETE)
for sx in (-1, 1):
    box(st, st_uv, (sx * 9.0, TOWER_Y - 1.0, BACK_Z + 0.6), (11.0, 5.0, 0.6), CONCRETE)       # las alas
box(st, st_uv, (0.0, TOWER_Y, TOWER_H + 5.0), (0.15, 0.15, 9.0), METAL)
for (xa, xb), k in (((0.0, 4.0), 0), ((4.0, 0.0), 1)):
    quad(st, st_uv, [(xa, TOWER_Y + 0.03 * k, TOWER_H + 7.0), (xb, TOWER_Y + 0.03 * k, TOWER_H + 7.0),
                     (xb, TOWER_Y + 0.03 * k, TOWER_H + 9.0), (xa, TOWER_Y + 0.03 * k, TOWER_H + 9.0)], FLAG, UV01)
for z in (20.0, 40.0):
    box(st, st_uv, (0.0, TOWER_Y, z), (7.6, 5.6, 0.5), CONCRETE)                                 # anillos

bowl_top_d = BOWL[2] * BOWL[3]
bowl_top_z = BOWL[1] + BOWL[2] * BOWL[4]

# --- Torres de luz en las cuatro esquinas ---
for sx in (-1, 1):
    for sy in (-1, 1):
        x, y = sx * 64.0, sy * 46.0
        box(st, st_uv, (x, y, 22.0), (1.0, 1.0, 44.0), METAL)
        box(st, st_uv, (x - sx * 0.8, y - sy * 0.8, 45.0), (6.0, 6.0, 3.0), LAMP)

# --- Túnel y manga (mismas medidas que en los otros estadios: la intro sale por ahí) ---
tunnel_back = wall_y - 0.15
roof_front = TUNNEL_ROW * BOWL[3]
box(st, st_uv, (0.0, FY + roof_front / 2.0, TUNNEL_ROOF + 0.2), (2 * T, roof_front, 0.4), CONCRETE)
box(st, st_uv, (0.0, FY - 0.1, TUNNEL_ROOF + 0.2), (2 * T, 0.2, 0.6), CELESTE)
box(st, st_uv, (0.0, tunnel_back, TUNNEL_ROOF / 2.0), (2 * T, 0.3, TUNNEL_ROOF), DARK)
box(st, st_uv, (0.0, (FY + tunnel_back) / 2.0, 0.01), (2 * T, tunnel_back - FY, 0.02), DARK)
for x in (-0.9, 0.9):
    box(st, st_uv, (x, (FY + roof_front + tunnel_back) / 2.0, TUNNEL_ROOF - 0.04), (0.25, tunnel_back - FY - roof_front - 0.6, 0.06), LAMP)
    box(st, st_uv, (x, FY + roof_front / 2.0, TUNNEL_ROOF - 0.04), (0.25, roof_front - 0.6, 0.06), LAMP)
outer = [(1.9, 0.0), (1.9, 2.0), (1.3, 2.8), (-1.3, 2.8), (-1.9, 2.0), (-1.9, 0.0)]
inner = [(-1.75, 0.0), (-1.75, 1.95), (-1.25, 2.65), (1.25, 2.65), (1.75, 1.95), (1.75, 0.0)]
manga_profile = [(x, z, CELESTE) for x, z in outer[:-1]] + [(outer[-1][0], 0.0, DARK)] + \
                [(x, z, DARK) for x, z in inner[:-1]] + [(inner[-1][0], 0.0, WHITE)]
manga_profile = [(-d, h, m) for d, h, m in manga_profile]
manga = build_band("manga", [straight((0.0, FY), (0.0, MANGA_END), (-1, 0))], manga_profile, step=1.0)
manga["gf_ase"] = "manga.ase"

# --- Carteles de publicidad (uno por objeto: el juego les sortea un aviso) ---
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


AD_Y, AD_X = 23.2, 34.0
ad_row(-33.0, 33.0, -AD_Y, True, 4)
ad_row(-33.0, -2.6, AD_Y, True, 2)
ad_row(2.6, 33.0, AD_Y, True, 2)
ad_row(-22.0, 22.0, -AD_X, False, 3)
ad_row(-22.0, 22.0, AD_X, False, 3)

# --- Trapos en la baranda: cada fondo con los de su hinchada; en los laterales, de las dos y de la liga ---


def hang(path, t, d, z_top, w, h, material):
    at, length = path
    dt = (w / 2.0) / length(d)
    p0, p1 = at(t - dt, d), at(t + dt, d)
    out = Vector(at(t, d + 1.0)) - Vector(at(t, d))
    seg = Vector(p1) - Vector(p0)
    if seg.y * out.x - seg.x * out.y > 0:
        p0, p1 = p1, p0
    quad(st, st_uv, [(*p0, z_top - h), (*p1, z_top - h), (*p1, z_top), (*p0, z_top)], material, UV01)


for paths, side in ((FONDO_L, "local"), (FONDO_R, "visita")):
    for path in paths:
        for t in (0.3, 0.7):
            hang(path, t, -0.08, PODIUM - 0.05, 4.0, 1.4, TEAM["trapo_" + side])
SIDE_TRAPOS = [TEAM["trapo_local"], TRAPOS[0], TEAM["trapo_visita"], TRAPOS[1]]
trapo = 0
for path, ts in ((TV, [0.08 + i * 0.12 for i in range(8)]), (PALCOS_R, (0.25, 0.75)), (PALCOS_L, (0.25, 0.75))):
    for t in ts:
        hang(path, t, -0.08, PODIUM - 0.05, 4.0, 1.4, SIDE_TRAPOS[trapo % len(SIDE_TRAPOS)])
        trapo += 1
for i in range(3):
    hang(MAIN_UP, 0.2 + i * 0.3, -0.08, UPPER[1] - 0.05, 6.0, 2.0, SIDE_TRAPOS[(trapo + i) % len(SIDE_TRAPOS)])

# --- Banderas de cada hinchada arriba de su fondo ---


def flag(x, y, z, material, along):
    box(st, st_uv, (x, y, z + 3.5), (0.15, 0.15, 7.0), METAL)
    (ax, ay) = along
    for (a, b), k in ((((x, y), (x + ax * 3.0, y + ay * 3.0)), 0), (((x + ax * 3.0, y + ay * 3.0), (x, y)), 1)):
        a, b = (a[0] + ay * 0.03 * k, a[1] + ax * 0.03 * k), (b[0] + ay * 0.03 * k, b[1] + ax * 0.03 * k)
        quad(st, st_uv, [(*a, z + 5.5), (*b, z + 5.5), (*b, z + 7.0), (*a, z + 7.0)], material, UV01)


for paths, side in ((FONDO_L, "local"), (FONDO_R, "visita")):
    for at, length in paths:
        for t in (0.25, 0.75):
            x, y = at(t, bowl_top_d + 0.2)
            out = Vector(at(t, bowl_top_d + 1.2)) - Vector((x, y))
            flag(x, y, bowl_top_z + 1.4, TEAM["bandera_" + side], (-out.y, out.x))

# --- Alrededores: explanada, el parque con árboles, calles y la ciudad ---
country, cu = new_bm()


def frame(bm, uvl, inner, outer, material, scale):
    (ix, iy), (ox, oy) = inner, outer
    for x0, y0, x1, y1 in ((-ox, -oy, ox, -iy), (-ox, iy, ox, oy), (-ox, -iy, -ix, iy), (ix, -iy, ox, iy)):
        quad(bm, uvl, [(x0, y0, 0.0), (x1, y0, 0.0), (x1, y1, 0.0), (x0, y1, 0.0)], material, scale=scale)


frame(st, st_uv, GRASS, (48.0, 34.0), TRACK, 0.25)
# las fosas celestes entre la cancha y cada fondo curvo
for paths, sx in ((FONDO_L, -1), (FONDO_R, 1)):
    pts = []
    for at, length in paths:
        pts += [at(i / 24.0, 0.0) for i in range(25)]
    pts = [p for p in pts if abs(p[1]) <= AD_X - 12.0]
    pts.sort(key=lambda p: p[1])
    x_in = sx * (AD_X + 0.4)
    for p, q in zip(pts, pts[1:]):
        ring = [(x_in, p[1], 0.02), (p[0], p[1], 0.02), (q[0], q[1], 0.02), (x_in, q[1], 0.02)]
        if sx < 0:
            ring.reverse()                          # mirando hacia arriba
        quad(st, st_uv, ring, FOSA)
frame(country, cu, (48.0, 34.0), (95.0, 80.0), PAVED, 0.125)
frame(country, cu, (95.0, 80.0), (330.0, 330.0), PARK, 0.05)
for o in (150.0, -150.0):                           # avenidas alrededor del parque
    quad(country, cu, [(-330.0, o - 7.0, 0.03), (330.0, o - 7.0, 0.03), (330.0, o + 7.0, 0.03), (-330.0, o + 7.0, 0.03)], ROAD)
    quad(country, cu, [(o - 7.0, -330.0, 0.03), (o + 7.0, -330.0, 0.03), (o + 7.0, 330.0, 0.03), (o - 7.0, 330.0, 0.03)], ROAD)


def tree(x, y, size):
    box(country, cu, (x, y, 1.5 * size), (0.4 * size, 0.4 * size, 3.0 * size), TRUNK)
    r, z0, z1 = 3.0 * size, 2.5 * size, 8.5 * size   # copas anchas de parque
    base = [(x - r, y - r, z0), (x + r, y - r, z0), (x + r, y + r, z0), (x - r, y + r, z0)]
    for i in range(4):
        quad(country, cu, [base[i], base[(i + 1) % 4], (x, y, z1)], TREE)
    quad(country, cu, base[::-1], TREE)


placed = 0
while placed < 300:
    x, y = rng.uniform(-140.0, 140.0), rng.uniform(-140.0, 140.0)
    if abs(x) < 100.0 and abs(y) < 85.0:
        continue
    if -60.0 < x < 60.0 and y < -85.0 and rng.random() < 0.7:   # menos árboles por donde entra la cámara de la intro
        continue
    tree(x, y, rng.uniform(0.9, 1.4))
    placed += 1


def building(x0, y0, x1, y1, h, facade):
    """Edificio: fachadas con ventanas (la textura son 12 m x 24 m) y techo plano."""
    u = 0.0
    for a, b in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
        w = math.dist(a, b) / 12.0
        quad(country, cu, [(*a, 0.0), (*b, 0.0), (*b, h), (*a, h)], facade, [(u, 0.0), (u + w, 0.0), (u + w, h / 24.0), (u, h / 24.0)])
        u += w
    quad(country, cu, [(x0, y0, h), (x1, y0, h), (x1, y1, h), (x0, y1, h)], ROOF)


for bx in range(-310, 311, 44):                     # la ciudad más allá de las avenidas
    for by in range(-310, 311, 44):
        if abs(bx) < 165 and abs(by) < 165:
            continue
        h = rng.choice((9.0, 12.0, 15.0, 21.0, 30.0, 45.0)) if rng.random() < 0.8 else rng.uniform(50.0, 75.0)
        building(bx - 15.0, by - 15.0, bx + 15.0, by + 15.0, h, rng.choice(FACADES))
to_object("alrededores", country)
to_object("estructura", st)
to_object("publico", crowd_bm)

ref, ref_uv = new_bm()
quad(ref, ref_uv, [(-GRASS[0], -GRASS[1], 0.0), (GRASS[0], -GRASS[1], 0.0), (GRASS[0], GRASS[1], 0.0), (-GRASS[0], GRASS[1], 0.0)], TRACK)
box(ref, ref_uv, (0.6, 21.5, 0.9), (0.5, 0.3, 1.8), CELESTE)
box(ref, ref_uv, (-0.6, 21.5, 0.9), (0.5, 0.3, 1.8), NAVY)
to_object("referencia_cesped_jugadores", ref, skip=True)

# --- Exportar al juego ---
with open(os.path.join(DATA, "media", "objects", "stadiums", "test", "pitch.ase"), encoding="latin-1") as fh:
    pitch = fh.read()
pitch = re.sub(r"(\*MESH_VERTEX\s+\d+\s+)(\S+)\s+(\S+)\s+(\S+)",
               lambda m: "%s%.4f\t%.4f\t%s" % (m.group(1), float(m.group(2)) * PITCH_SCALE,
                                                 float(m.group(3)) * PITCH_SCALE, m.group(4)), pitch)
with open(os.path.join(OUT, "pitch.ase"), "w", encoding="latin-1", newline="\n") as fh:
    fh.write(pitch)
with open(os.path.join(OUT, "torre.object"), "w", newline="\n") as fh:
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
		<filename>torre.ase</filename>
		<name>torre</name>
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
""")
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "torre_gf.blend"))
ase_export.export_all(os.path.join(OUT, "torre.ase"))

if RENDER:
    os.makedirs(RENDER, exist_ok=True)
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.display.shading.light = 'STUDIO'
    scene.display.shading.color_type = 'TEXTURE'
    scene.display.shading.show_shadows = True
    scene.display.shading.show_cavity = True
    scene.render.resolution_x, scene.render.resolution_y = 1280, 720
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
        "aerea": ((30.0, -125.0, 60.0), (0.0, 12.0, 15.0), 50),   # donde arranca la intro
        "arriba": ((0.0, -20.0, 190.0), (0.0, 0.0, 0.0), 60),
        "tv": ((0.0, -40.0, 17.0), (0.0, 0.0, 0.0), 45),
        "tunel": ((3.5, 11.0, 2.3), (0.0, 21.6, 1.4), 50),
        "fondo": ((-45.0, 0.0, 8.0), (-24.0, 0.0, 0.0), 60),
        "torre": ((0.0, -10.0, 10.0), (0.0, 60.0, 35.0), 55),
    }
    for name, (eye, look, fov) in shots.items():
        cam.location = eye
        cam.rotation_euler = (Vector(look) - Vector(eye)).to_track_quat('-Z', 'Y').to_euler()
        cam_data.angle = math.radians(fov)
        scene.render.filepath = os.path.join(RENDER, name + ".png")
        bpy.ops.render.render(write_still=True)
print("La Torre lista")
