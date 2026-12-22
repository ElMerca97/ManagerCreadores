# Estadio La Estación (sin dueño: cada hinchada tiene su fondo), al estilo del Campeón del Siglo, para la cancha F8 de 60 x 40 m: una sola bandeja
# muy amplia que rodea los dos fondos y el lateral de la cámara de TV con franjas verdes y negras y bloques de letras
# pintados en las butacas, y enfrente la tribuna principal de dos bandejas con los palcos vidriados entre ellas, techo,
# letrero y el escudo arriba; el túnel con su manga en el centro, en el mismo lugar que en la Bombonera (la intro lo
# usa). Alrededor campo, monte de eucaliptos y una ruta, como en Montevideo.
#
#   powershell -ExecutionPolicy Bypass -File tools/blender/texturas_ferro.ps1
#   blender -b -P tools/blender/siglo_gf.py [-- --render <carpeta>]
#
# Genera en data/media/objects/stadiums/siglo/ siglo.ase, siglo.object, manga.ase y pitch.ase. Medidas pensadas para
# las cámaras del partido: la de TV (y = -40, z = 17) ve la cancha por encima de la bandeja de su lado y la de los
# fondos (z = 8) no la atraviesa. Coordenadas del juego: X a lo largo, Y a lo ancho, Z arriba.

import bpy, bmesh, math, os, random, re, sys
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
DATA = os.path.join(ROOT, "data")
REL = "media/objects/stadiums/siglo"
OUT = os.path.join(DATA, *REL.split("/"))
sys.path.insert(0, HERE)
import ase_export
import texturas_hd

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
RENDER = argv[argv.index("--render") + 1] if "--render" in argv else None

PITCH_SCALE = 30.0 / 55.0
GRASS = (60.0 * PITCH_SCALE, 40.0 * PITCH_SCALE)
FRONT = (36.0, 26.0)
CORNER = 7.0
PODIUM = 1.6
BOWL = (0.0, PODIUM, 28, 0.8, 0.45)        # (empieza, altura del primer escalón, filas, fondo de fila, subida)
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


GREEN = mat("bordo", solid("bordo", "7a2230"))   # bordó y gris de estación de tren (sin los colores de ningún club)
BLACK = mat("gris", solid("gris", "4a4f57"))
WHITE = mat("blanco", solid("blanco", "e9e9e9"))
CONCRETE = mat("hormigon", "media/textures/concrete/concrete.wall01a.jpg", "media/textures/concrete/concrete.wall01_normal.jpg",
               "media/textures/concrete/concrete.wall01_specular.jpg", shine=0.04, strength=0.06)
DARK = mat("oscuro", solid("oscuro", "3a3d42"))
GLASS = mat("vidrio", solid("vidrio", "1a2c34"), selfillum=0.35, shine=0.3, strength=0.5)
LAMP = mat("foco", solid("foco", "fff6d6"), selfillum=1.0)
CROWD = mat("publico", texturas_hd.crowd("publico_estacion", "7a2230", OUT, REL), "media/textures/stadium/publico_hd_normal.png", shine=0.18, strength=0.02)
AD = mat("publicidad", "media/textures/stadium/ad_placeholder.jpg", shine=0.1, strength=0.2)
TRACK = mat("piso", "media/textures/stadium/greenish_floor.png")
PAVED = mat("explanada", solid("explanada", "8e8c86"))
FIELD = mat("campo", solid("campo", "5d7f3a"))
ROAD = mat("ruta", solid("ruta", "3b3c3e"))
ROOF = mat("techo", solid("techo", "4a4d52"))
TREE = mat("arbol", solid("arbol", "34552c"))
TRUNK = mat("tronco", solid("tronco", "6b5a48"))
TILE = mat("teja", solid("teja", "9c4f36"))
METAL = mat("metal", solid("metal", "9aa0a6"), shine=0.4, strength=0.3)
TRAPOS = [mat(n, REL + "/%s.png" % n) for n in ("trapo_creadores", "trapo_vamos")]
# la hinchada de cada equipo (el juego las pinta con sus colores y su escudo: src/onthepitch/hinchada.cpp)
HINCHADA = "media/objects/stadiums/hinchada"
TEAM = {k: mat(k, HINCHADA + "/%s.png" % k) for k in ("trapo_local", "trapo_visita", "bandera_local", "bandera_visita")}
CROWD_SIDE = [mat("publico_" + k, HINCHADA + "/publico_%s.png" % k, "media/textures/stadium/publico_hd_normal.png", shine=0.18, strength=0.02)
              for k in ("local", "visita")]
SIGN = mat("letrero", REL + "/letrero.png", selfillum=0.15)
FACADE = mat("fachada", REL + "/fachada.png")
WORDS = {n: mat(n, REL + "/%s.png" % n) for n in ("letras_estacion", "letras_creadores")}
EXT = mat("exterior", REL + "/exterior.png")   # tools/blender/texturas_uruguay.ps1
MATS = [GREEN, BLACK, WHITE, CONCRETE, DARK, EXT, GLASS, LAMP, CROWD, AD, TRACK, PAVED, FIELD, ROAD, ROOF, TREE, TRUNK, TILE,
        METAL, *TRAPOS, *TEAM.values(), *CROWD_SIDE, SIGN, FACADE, *WORDS.values()]
SEATS = [mat("butaca_" + n, solid("butaca_" + n, c, "seat"), shine=0.25, strength=0.15) for n, c in (("bordo", "7a2230"), ("gris", "4a4f57"))]
MATS += SEATS
AISLE = 10                                # cada 10 tramos de 1.2 m, un pasillo de escalera
STRIPES = [SEATS[0]] * 3 + [SEATS[1]] * 2       # franjas de butacas, de adelante hacia atrás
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


def arc(center, start_angle, end_angle):
    def at(t, d):
        ang = start_angle + (end_angle - start_angle) * t
        return (center[0] + math.cos(ang) * (CORNER + d), center[1] + math.sin(ang) * (CORNER + d))
    return at, lambda d: abs(end_angle - start_angle) * (CORNER + d)


fx, fy = FRONT
c = CORNER
T = TUNNEL_HALF
wall_y = fy + LOW_ROWS * BOWL[3] + 0.4     # frente de los palcos
FONDO_L = straight((-fx, wall_y), (-fx, -fy + c), (-1, 0))
ESQ_L = arc((-fx + c, -fy + c), math.pi, 1.5 * math.pi)
TV = straight((-fx + c, -fy), (fx - c, -fy), (0, -1))
ESQ_R = arc((fx - c, -fy + c), 1.5 * math.pi, 2.0 * math.pi)
FONDO_R = straight((fx, -fy + c), (fx, wall_y), (1, 0))
PALCOS_R = straight((fx, fy), (T, fy), (0, 1))
TUNNEL = straight((T, fy), (-T, fy), (0, 1))
PALCOS_L = straight((-T, fy), (-fx, fy), (0, 1))
MAIN_UP = straight((fx, wall_y), (-fx, wall_y), (0, 1))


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
    pts.append((d, h, DARK))
    pts.append((d + 0.4, h + 1.8, EXT))    # fachada de afuera (pilares y aberturas)
    pts.append((d + 0.4, bottom, DARK))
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
            if m in SEATS and r % AISLE == AISLE // 2:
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
EMPTY = []   # rectángulos (x0, y0, x1, y1) sin público: ahí se ven las letras pintadas


def painted(path, t0, t1, r0, r1, tier, material):
    """Bloque pintado sobre la pendiente de las butacas (filas r0 a r1), legible desde la cancha."""
    at, _length = path
    start, height, _rows, depth, rise = tier
    d0, d1 = start + r0 * depth, start + r1 * depth
    z = lambda d: height + (d - start) * rise / depth + 0.06   # el plano de las narices de los escalones, apenas arriba
    out = Vector(at(t0, d0 + 1.0)) - Vector(at(t0, d0))
    right = Vector((out.y, -out.x))                          # a la derecha de quien mira la tribuna desde la cancha
    if (Vector(at(t1, d0)) - Vector(at(t0, d0))).dot(right) < 0:
        t0, t1 = t1, t0
    pts = [(*at(t0, d0), z(d0)), (*at(t1, d0), z(d0)), (*at(t1, d1), z(d1)), (*at(t0, d1), z(d1))]
    quad(st, st_uv, pts, material, UV01)
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    EMPTY.append((min(xs) - 0.5, min(ys) - 0.5, max(xs) + 0.5, max(ys) + 0.5))


crowd_bm, crowd_uv = new_bm()
rng = random.Random(1931)


def crowd_rows(path, start, height, rows, depth, rise, first=0, spacing=3.0, density=0.8, material=CROWD):
    """Una tira de público por fila, mirando a la cancha; con huecos, y sin tapar las letras."""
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
                mx, my = (p0[0] + p1[0]) / 2.0, (p0[1] + p1[1]) / 2.0
                if rng.random() > density or any(x0 < mx < x1 and y0 < my < y1 for x0, y0, x1, y1 in EMPTY):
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


# --- La bandeja grande: fondos, esquinas y el lateral de TV ---
BOWL_PATH = [FONDO_L, ESQ_L, TV, ESQ_R, FONDO_R]
build_band("bandeja", BOWL_PATH, tier_profile(*BOWL))

# --- Tribuna principal (+Y): platea baja cortada por el túnel, palcos vidriados, bandeja alta y techo ---
start, height, rows, depth, rise = BOWL
for side, path in (("der", PALCOS_R), ("izq", PALCOS_L)):
    build_band("platea_" + side, [path], tier_profile(start, height, LOW_ROWS, depth, rise))
over = tier_profile(start + TUNNEL_ROW * depth, height + TUNNEL_ROW * rise, LOW_ROWS - TUNNEL_ROW, depth, rise,
                    bottom=TUNNEL_ROOF)
build_band("platea_tunel", [TUNNEL], over)
build_band("bandeja_alta", [MAIN_UP], tier_profile(*UPPER, bottom=UPPER[1] - 0.4, front=WHITE))

palco_z0 = height + LOW_ROWS * rise + 1.8          # arriba del muro de la platea baja
palco_z1 = UPPER[1] - 0.4                          # abajo de la bandeja alta
back_y = wall_y + UPPER[2] * UPPER[3] + 1.4        # fachada trasera
ROOF_Z = 25.0
box(st, st_uv, (0.0, (wall_y + 0.3 + back_y) / 2.0, palco_z1 / 2.0), (2 * fx, back_y - wall_y - 0.3, palco_z1), DARK)
box(st, st_uv, (0.0, wall_y + 0.15, (palco_z0 + palco_z1) / 2.0), (2 * fx, 0.1, palco_z1 - palco_z0), GLASS)
for i in range(-12, 13):
    box(st, st_uv, (i * 3.0, wall_y + 0.05, (palco_z0 + palco_z1) / 2.0), (0.25, 0.3, palco_z1 - palco_z0), WHITE)
box(st, st_uv, (0.0, wall_y + 0.05, palco_z0 + 0.15), (2 * fx, 0.35, 0.3), BLACK)
box(st, st_uv, (0.0, back_y + 0.5, ROOF_Z / 2.0), (2 * fx + 1.0, 1.0, ROOF_Z), FACADE)
for sx in (-1, 1):
    box(st, st_uv, (sx * (fx + 0.25), (wall_y + back_y + 1.0) / 2.0, ROOF_Z / 2.0), (0.5, back_y + 1.0 - wall_y, ROOF_Z), FACADE)
box(st, st_uv, (0.0, (wall_y + 1.0 + back_y + 1.0) / 2.0, ROOF_Z + 0.25), (2 * fx + 1.0, back_y - wall_y, 0.5), ROOF)
box(st, st_uv, (0.0, wall_y + 1.0, ROOF_Z - 0.6), (2 * fx + 1.0, 0.4, 3.2), BLACK)          # frente del techo
box(st, st_uv, (0.0, wall_y + 2.2, ROOF_Z - 2.35), (2 * fx - 4.0, 0.8, 0.3), LAMP)          # focos bajo el techo
quad(st, st_uv, [(-24.0, wall_y + 0.78, ROOF_Z - 2.1), (24.0, wall_y + 0.78, ROOF_Z - 2.1), (24.0, wall_y + 0.78, ROOF_Z + 0.9),
                 (-24.0, wall_y + 0.78, ROOF_Z + 0.9)], SIGN, UV01)
box(st, st_uv, (0.0, back_y - 3.0, ROOF_Z + 2.0), (8.0, 4.0, 3.5), DARK)                    # cabina de TV arriba

# --- Letras y escudo pintados en las butacas ---
painted(MAIN_UP, 0.1, 0.9, 2, 14, UPPER, WORDS["letras_estacion"])
painted(TV, 0.25, 0.75, 6, 22, BOWL, WORDS["letras_creadores"])   # los fondos quedan para las dos hinchadas

# --- Público (después de las letras, para dejarles el hueco) ---
crowd_rows([FONDO_L], *BOWL, material=CROWD_SIDE[0])   # el local en el fondo de x negativa, la visita enfrente
crowd_rows([ESQ_L, TV, ESQ_R], *BOWL)
crowd_rows([FONDO_R], *BOWL, material=CROWD_SIDE[1])
for path in (PALCOS_R, PALCOS_L):
    crowd_rows([path], start, height, LOW_ROWS, depth, rise)
crowd_rows([TUNNEL], start, height, LOW_ROWS, depth, rise, first=TUNNEL_ROW)
crowd_rows([MAIN_UP], *UPPER)

# --- Torres de iluminación en las esquinas y sobre el borde de la bandeja ---
top_d = BOWL[2] * BOWL[3] + 0.2
top_z = BOWL[1] + BOWL[2] * BOWL[4] + 1.8
for at, length in (ESQ_L, ESQ_R):
    x, y = at(0.5, top_d + 1.0)
    box(st, st_uv, (x, y, top_z + 9.0), (0.8, 0.8, 18.0), METAL)
    box(st, st_uv, (x, y, top_z + 18.5), (5.0, 5.0, 2.0), LAMP)
for x in (-fx - 24.0, fx + 24.0):
    box(st, st_uv, (x, wall_y + 2.0, top_z + 9.0), (0.8, 0.8, 18.0), METAL)
    box(st, st_uv, (x, wall_y + 2.0, top_z + 18.5), (5.0, 5.0, 2.0), LAMP)

# --- Túnel y manga (mismas medidas que en la Bombonera: la intro sale por ahí) ---
tunnel_back = wall_y - 0.15
roof_front = TUNNEL_ROW * BOWL[3]
box(st, st_uv, (0.0, fy + roof_front / 2.0, TUNNEL_ROOF + 0.2), (2 * T, roof_front, 0.4), CONCRETE)
box(st, st_uv, (0.0, fy - 0.1, TUNNEL_ROOF + 0.2), (2 * T, 0.2, 0.6), GREEN)
box(st, st_uv, (0.0, tunnel_back, TUNNEL_ROOF / 2.0), (2 * T, 0.3, TUNNEL_ROOF), DARK)
box(st, st_uv, (0.0, (fy + tunnel_back) / 2.0, 0.01), (2 * T, tunnel_back - fy, 0.02), DARK)
for x in (-0.9, 0.9):
    box(st, st_uv, (x, (fy + roof_front + tunnel_back) / 2.0, TUNNEL_ROOF - 0.04), (0.25, tunnel_back - fy - roof_front - 0.6, 0.06), LAMP)
    box(st, st_uv, (x, fy + roof_front / 2.0, TUNNEL_ROOF - 0.04), (0.25, roof_front - 0.6, 0.06), LAMP)
outer = [(1.9, 0.0), (1.9, 2.0), (1.3, 2.8), (-1.3, 2.8), (-1.9, 2.0), (-1.9, 0.0)]
inner = [(-1.75, 0.0), (-1.75, 1.95), (-1.25, 2.65), (1.25, 2.65), (1.75, 1.95), (1.75, 0.0)]
manga_profile = [(x, z, GREEN) for x, z in outer[:-1]] + [(outer[-1][0], 0.0, DARK)] + \
                [(x, z, DARK) for x, z in inner[:-1]] + [(inner[-1][0], 0.0, WHITE)]
manga_profile = [(-d, h, m) for d, h, m in manga_profile]
manga = build_band("manga", [straight((0.0, fy), (0.0, MANGA_END), (-1, 0))], manga_profile, step=1.0)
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

# --- Trapos en la baranda de la bandeja y banderas sobre el techo ---


def hang(path, t, d, z_top, w, h, material):
    at, length = path
    dt = (w / 2.0) / length(d)
    p0, p1 = at(t - dt, d), at(t + dt, d)
    out = Vector(at(t, d + 1.0)) - Vector(at(t, d))
    seg = Vector(p1) - Vector(p0)
    if seg.y * out.x - seg.x * out.y > 0:
        p0, p1 = p1, p0
    quad(st, st_uv, [(*p0, z_top - h), (*p1, z_top - h), (*p1, z_top), (*p0, z_top)], material, UV01)


# cada fondo con los trapos de su hinchada; en los laterales, de los dos y de la liga
for path, side in ((FONDO_L, "local"), (FONDO_R, "visita")):
    for t in (0.12, 0.37, 0.62, 0.87):
        hang(path, t, -0.08, PODIUM - 0.05, 4.0, 1.4, TEAM["trapo_" + side])
trapo = 0
SIDE_TRAPOS = [TEAM["trapo_local"], TRAPOS[0], TEAM["trapo_visita"], TRAPOS[1]]
for path, ts in ((TV, [0.08 + i * 0.12 for i in range(8)]), (PALCOS_R, (0.2, 0.5, 0.8)), (PALCOS_L, (0.2, 0.5, 0.8))):
    for t in ts:
        trapo += 1
        hang(path, t, -0.08, PODIUM - 0.05, 4.0, 1.4, SIDE_TRAPOS[trapo % len(SIDE_TRAPOS)])
for i in range(3):
    trapo += 1
    hang(MAIN_UP, 0.2 + i * 0.3, -0.08, UPPER[1] - 0.05, 6.0, 2.0, SIDE_TRAPOS[trapo % len(SIDE_TRAPOS)])


def flag(x, y, z):
    box(st, st_uv, (x, y, z + 3.5), (0.15, 0.15, 7.0), METAL)
    material = TEAM["bandera_local" if x < 0 else "bandera_visita"]   # del lado de cada hinchada
    for (a, b), k in ((((x, y), (x + 3.0, y)), 0), (((x + 3.0, y), (x, y)), 1)):
        a, b = (a[0], a[1] + 0.03 * k), (b[0], b[1] + 0.03 * k)
        quad(st, st_uv, [(*a, z + 5.5), (*b, z + 5.5), (*b, z + 7.0), (*a, z + 7.0)], material, UV01)


for x in (-30.0, -20.0, 17.0, 27.0):
    flag(x, back_y - 1.0, ROOF_Z + 0.5)

# --- Alrededores: explanada, campo, monte de eucaliptos al oeste, ruta al este y unas casas ---
country, cu = new_bm()


def frame(bm, uvl, inner, outer, material, scale):
    (ix, iy), (ox, oy) = inner, outer
    for x0, y0, x1, y1 in ((-ox, -oy, ox, -iy), (-ox, iy, ox, oy), (-ox, -iy, -ix, iy), (ix, -iy, ox, iy)):
        quad(bm, uvl, [(x0, y0, 0.0), (x1, y0, 0.0), (x1, y1, 0.0), (x0, y1, 0.0)], material, scale=scale)


frame(st, st_uv, GRASS, (40.0, 30.0), TRACK, 0.25)
frame(country, cu, (40.0, 30.0), (80.0, 70.0), PAVED, 0.125)
frame(country, cu, (80.0, 70.0), (320.0, 320.0), FIELD, 0.05)


def tree(x, y, size):
    box(country, cu, (x, y, 1.5 * size), (0.4 * size, 0.4 * size, 3.0 * size), TRUNK)
    r, z0, z1 = 2.2 * size, 2.5 * size, 11.0 * size   # eucaliptos: altos y angostos
    base = [(x - r, y - r, z0), (x + r, y - r, z0), (x + r, y + r, z0), (x - r, y + r, z0)]
    for i in range(4):
        quad(country, cu, [base[i], base[(i + 1) % 4], (x, y, z1)], TREE)
    quad(country, cu, base[::-1], TREE)


for _ in range(320):
    tree(rng.uniform(-300.0, -95.0), rng.uniform(-260.0, 260.0), rng.uniform(0.9, 1.4))
for x in range(-70, 71, 10):                        # cortina de árboles detrás de la principal
    tree(float(x), 85.0, 1.0)
for x0 in (130.0, 146.0):                           # ruta de doble vía con la línea punteada
    quad(country, cu, [(x0, -320.0, 0.03), (x0 + 11.0, -320.0, 0.03), (x0 + 11.0, 320.0, 0.03), (x0, 320.0, 0.03)], ROAD)
    for y in range(-316, 320, 12):
        quad(country, cu, [(x0 + 5.35, y, 0.05), (x0 + 5.65, y, 0.05), (x0 + 5.65, y + 5.0, 0.05), (x0 + 5.35, y + 5.0, 0.05)], WHITE)
for i in range(7):                                  # casas bajas al noroeste
    hx, hy = -150.0 + i * 16.0 + rng.uniform(-3, 3), 120.0 + rng.uniform(-10, 10)
    box(country, cu, (hx, hy, 1.6), (9.0, 7.0, 3.2), WHITE)
    box(country, cu, (hx, hy, 3.5), (9.6, 7.6, 0.6), TILE)
to_object("alrededores", country)
to_object("estructura", st)
to_object("publico", crowd_bm)

ref, ref_uv = new_bm()
quad(ref, ref_uv, [(-GRASS[0], -GRASS[1], 0.0), (GRASS[0], -GRASS[1], 0.0), (GRASS[0], GRASS[1], 0.0), (-GRASS[0], GRASS[1], 0.0)], TRACK)
box(ref, ref_uv, (0.6, 21.5, 0.9), (0.5, 0.3, 1.8), GREEN)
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
with open(os.path.join(OUT, "siglo.object"), "w", newline="\n") as fh:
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
		<filename>siglo.ase</filename>
		<name>siglo</name>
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
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "siglo_gf.blend"))
ase_export.export_all(os.path.join(OUT, "siglo.ase"))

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
        "arriba": ((0.0, -20.0, 170.0), (0.0, 0.0, 0.0), 60),
        "tv": ((0.0, -40.0, 17.0), (0.0, 0.0, 0.0), 45),
        "tv_lado": ((22.0, -40.0, 17.0), (30.0, 0.0, 0.0), 45),
        "tunel": ((3.5, 11.0, 2.3), (0.0, 21.6, 1.4), 50),
        "fondo": ((-45.0, 0.0, 8.0), (-24.0, 0.0, 0.0), 60),      # la cámara de los fondos, en su punto más alejado
        "fondo_der": ((20.0, 5.0, 1.7), (45.0, 0.0, 12.0), 70),
    }
    for name, (eye, look, fov) in shots.items():
        cam.location = eye
        cam.rotation_euler = (Vector(look) - Vector(eye)).to_track_quat('-Z', 'Y').to_euler()
        cam_data.angle = math.radians(fov)
        scene.render.filepath = os.path.join(RENDER, name + ".png")
        bpy.ops.render.render(write_still=True)
print("Siglo listo")
