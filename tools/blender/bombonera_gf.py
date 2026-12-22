# Estadio estilo Bombonera para el partido (cancha F8 de 60 x 40 m), a escala real: gradas muy empinadas en tres
# bandejas apiladas que forman una herradura (los dos fondos y el lateral de la cámara de TV, que solo tiene la
# bandeja baja para no tapar la cámara: es el lado abierto por donde entra la cámara en la presentación) y, enfrente,
# el lateral plano y casi vertical de los palcos, con el túnel y su manga en el centro. Azul y dorado, con trapos,
# banderas, letrero y escudo de Maldonado Creadores, y una ciudad alrededor con la playa al este.
#
#   powershell -File tools/blender/texturas_creadores.ps1   (trapos, banderas, carteles, fachadas)
#   blender -b -P tools/blender/bombonera_gf.py [-- --render <carpeta>]
#
# Genera en data/media/objects/stadiums/bombonera/ las texturas, bombonera.ase, bombonera.object y la cancha
# (pitch.ase del estadio viejo, achicada), y guarda tools/blender/bombonera_gf.blend para retocarlo a mano; después
# de editar el .blend se reexporta con ase_export.py. Coordenadas del juego: X a lo largo, Y a lo ancho, Z arriba.

import bpy, bmesh, math, os, random, re, sys
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
DATA = os.path.join(ROOT, "data")
REL = "media/objects/stadiums/bombonera"
OUT = os.path.join(DATA, *REL.split("/"))
sys.path.insert(0, HERE)
import ase_export
import texturas_hd

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
RENDER = argv[argv.index("--render") + 1] if "--render" in argv else None

PITCH_SCALE = 30.0 / 55.0           # la cancha del estadio viejo, como la achicaba match.cpp
GRASS = (60.0 * PITCH_SCALE, 40.0 * PITCH_SCALE)  # su césped llega a ±32.7 x ±21.8
FRONT = (36.0, 26.0)                # frente de las gradas
CORNER = 7.0
PODIUM = 1.6
# Bandejas: (distancia hacia fuera donde empieza, altura de su primer escalón, filas, fondo de fila, subida por fila).
TIERS = [
    (0.0, PODIUM, 14, 0.8, 0.45),
    (7.5, 11.0, 10, 0.75, 0.62),    # vuela sobre la de abajo: así son de «apiladas»
    (11.0, 20.0, 9, 0.7, 0.75),
]
TUNNEL_HALF = 2.4                   # el túnel atraviesa la platea baja de los palcos (y positiva) en x = 0
TUNNEL_ROOF = 3.0
TUNNEL_ROW = 4                      # primera fila que pasa por encima del túnel
MANGA_END = 22.6                    # la manga (techo inflable) llega hasta acá; en la intro arrancan en y = 23.6
LOW_ROWS_PALCOS = 8
PALCOS_DEPTH = 7.0
PALCOS_HEIGHT = 34.0
CROWD_H = 1.0                       # tiras de público: 1 m de alto, 10 personas cada 4 m (publico_hd.png, tools/creadores/grada.js)

os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)


# --- Texturas ---

def save_png(name, w, h, pixels):
    img = bpy.data.images.new(name, w, h, alpha=True)
    img.pixels = pixels
    img.filepath_raw = os.path.join(OUT, name + ".png")
    img.file_format = 'PNG'
    img.save()
    return REL + "/" + name + ".png"


def solid(name, hexcolor, kind=None):
    """Textura con detalle de ese color (texturas_hd.py): hormigón pintado, chapa, baldosas, pasto..."""
    return texturas_hd.make(name, hexcolor, OUT, REL, kind)


TEX = {
    "azul": solid("azul", "1b2f6b"),          # azul marino y dorado: la Bombonera con los colores de Maldonado
    "amarillo": solid("amarillo", "e9b43a"),
    "techo": solid("techo", "3d3f42"),
    "vereda": solid("vereda", "b9b5ab"),
    "arbol": solid("arbol", "3f6b35"),
    "arena": solid("arena", "dcc89a"),
    "mar": solid("mar", "2c5f8a"),
    "metal": solid("metal", "9aa0a6"),
    "oscuro": solid("oscuro", "3a3d42"),
    "vidrio": solid("vidrio", "1a2c44"),
    "foco": solid("foco", "fff6d6"),
    "publico": texturas_hd.crowd("crowd_boca", "23408f", OUT, REL),   # el público en alta, butacas azules
    "suelo": solid("suelo", "4b4f47"),
}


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


CONCRETE_TEX = "media/textures/concrete/concrete.wall01a.jpg"
BLUE = mat("azul", TEX["azul"])
YELLOW = mat("amarillo", TEX["amarillo"])
CONCRETE = mat("hormigon", CONCRETE_TEX, "media/textures/concrete/concrete.wall01_normal.jpg",
               "media/textures/concrete/concrete.wall01_specular.jpg", shine=0.04, strength=0.06)
DARK = mat("oscuro", TEX["oscuro"])
GLASS = mat("vidrio", TEX["vidrio"], selfillum=0.35, shine=0.3, strength=0.5)
LAMP = mat("foco", TEX["foco"], selfillum=1.0)
CROWD = mat("publico", TEX["publico"], "media/textures/stadium/publico_hd_normal.png", shine=0.18, strength=0.02)
AD = mat("publicidad", "media/textures/stadium/ad_placeholder.jpg", shine=0.1, strength=0.2)
TRACK = mat("piso", "media/textures/stadium/greenish_floor.png")
GROUND = mat("suelo", TEX["suelo"])
EXT = mat("exterior", REL + "/exterior.png")   # tools/blender/texturas_uruguay.ps1
# De texturas_creadores.ps1:
TRAPOS = [mat(n, REL + "/%s.png" % n) for n in ("trapo_escudo", "trapo_maldonado", "trapo_creadores", "trapo_vamos")]
FLAG = mat("bandera", REL + "/bandera.png")
# la hinchada de cada equipo en su fondo (el juego las pinta con sus colores y su escudo: src/onthepitch/hinchada.cpp)
HINCHADA = "media/objects/stadiums/hinchada"
TEAM = {k: mat(k, HINCHADA + "/%s.png" % k) for k in ("trapo_local", "trapo_visita", "bandera_local", "bandera_visita")}
CROWD_SIDE = [mat("publico_" + k, HINCHADA + "/publico_%s.png" % k, "media/textures/stadium/publico_hd_normal.png", shine=0.18, strength=0.02)
              for k in ("local", "visita")]
SIGN = mat("letrero", REL + "/letrero.png", selfillum=0.15)
CREST = mat("escudo", REL + "/escudo.png", selfillum=0.15)
FACADES = [mat(n, REL + "/%s.png" % n) for n in ("fachada_blanca", "fachada_beige", "fachada_gris", "fachada_vidrio")]
ROOF = mat("techo", TEX["techo"])
SIDEWALK = mat("vereda", TEX["vereda"])
TREE = mat("arbol", TEX["arbol"])
SAND = mat("arena", TEX["arena"])
SEA = mat("mar", TEX["mar"], shine=0.6, strength=0.6)
METAL = mat("metal", TEX["metal"], shine=0.4, strength=0.3)
MATS = [BLUE, YELLOW, CONCRETE, DARK, EXT, GLASS, LAMP, CROWD, AD, TRACK, GROUND, *TRAPOS, FLAG, *TEAM.values(), *CROWD_SIDE, SIGN, CREST, *FACADES,
        ROOF, SIDEWALK, TREE, SAND, SEA, METAL]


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
    """Proyección plana según la normal de la cara."""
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
    """Caja cerrada con las caras hacia afuera (centro y tamaño en x, y, z)."""
    (cx, cy, cz), (sx, sy, sz) = center, [s / 2.0 for s in size]
    v = [(cx + dx * sx, cy + dy * sy, cz + dz * sz) for dz in (-1, 1) for dy in (-1, 1) for dx in (-1, 1)]
    for idx in ((0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)):
        quad(bm, uvl, [v[i] for i in idx], material)


# --- Recorridos: cada tramo da, para t en [0, 1] y una distancia d hacia fuera, el punto (x, y). ---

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
wall_y = fy + LOW_ROWS_PALCOS * TIERS[0][3] + 0.4      # frente del edificio de palcos
FONDO_L = straight((-fx, wall_y), (-fx, -fy + c), (-1, 0))
ESQ_L = arc((-fx + c, -fy + c), math.pi, 1.5 * math.pi)
TV = straight((-fx + c, -fy), (fx - c, -fy), (0, -1))
ESQ_R = arc((fx - c, -fy + c), 1.5 * math.pi, 2.0 * math.pi)
FONDO_R = straight((fx, -fy + c), (fx, wall_y), (1, 0))
PALCOS_R = straight((fx, fy), (T, fy), (0, 1))
TUNNEL = straight((T, fy), (-T, fy), (0, 1))
PALCOS_L = straight((-T, fy), (-fx, fy), (0, 1))


def tier_profile(start, height, rows, depth, rise, bottom=None):
    """Contorno cerrado de la bandeja: [(d, h, material del lado que empieza ahí)]."""
    if bottom is None:
        bottom = height - 1.3 if start > 0 else 0.0
    pts = [(start, max(bottom, height - 1.3), YELLOW)]  # baranda/frente de la bandeja, amarilla
    d, h = start, height
    for _ in range(rows):
        pts.append((d, h, CONCRETE))       # pisada
        d += depth
        pts.append((d, h, BLUE))           # contrahuella azul
        h += rise
    pts.append((d, h, DARK))               # muro trasero
    pts.append((d + 0.4, h + 1.8, EXT))    # fachada de afuera (pilares y aberturas)
    pts.append((d + 0.4, bottom, DARK))    # parte de abajo (vuelo, techo del túnel) o suelo
    return pts


def build_band(name, path, profile, step=1.2):
    """Extruye el contorno a lo largo de los tramos y tapa los extremos (malla cerrada)."""
    bm, uvl = new_bm()
    rings, along = [], []
    s = 0.0
    for at, length in path:
        n = max(1, int(round(length(0.0) / step)))
        for i in range(n + 1):
            if rings and i == 0:
                continue  # el primer punto de un tramo es el último del anterior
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
            f.material_index = MATS.index(profile[j][2])
            for l, uv in zip(f.loops, ((along[r], prof[j]), (along[r], prof[j + 1]),
                                       (along[r + 1], prof[j + 1]), (along[r + 1], prof[j]))):
                l[uvl].uv = uv
    # Con el contorno en sentido horario (d hacia fuera, h arriba) las caras quedan hacia afuera; la tapa del
    # principio mira hacia atrás del recorrido, así que va al revés.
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


crowd_bm, crowd_uv = new_bm()


ROWS = random.Random(1940)        # el comienzo de cada fila de público


def crowd_rows(path, start, height, rows, depth, rise, first=0, spacing=3.0, material=CROWD):
    """Una tira de público por fila, mirando a la cancha."""
    for r in range(first, rows):
        d = start + r * depth + depth * 0.6
        z = height + r * rise + 0.15
        u = ROWS.random()                 # cada fila empieza en otro punto de la grada: no se repite con la de atrás
        for at, length in path:
            n = max(1, int(round(length(d) / spacing)))
            for i in range(n):
                p0, p1 = at(i / n, d), at((i + 1) / n, d)
                out = Vector(at(i / n, d + 1.0)) - Vector(p0)
                seg = Vector(p1) - Vector(p0)
                u1 = u + seg.length / 7.0             # publico_hd (tools/creadores/grada.js): 22 personas cada 7 m
                pts = [(*p0, z), (*p1, z), (*p1, z + CROWD_H), (*p0, z + CROWD_H)]
                uvs = [(u, 0.0), (u1, 0.0), (u1, 1.0), (u, 1.0)]
                if seg.y * out.x - seg.x * out.y > 0:  # la normal (seg x arriba) tiene que mirar a la cancha
                    pts.reverse()                 # mira a la cancha; la U al revés para que no se vea espejado
                    uvs = [(-u, 1.0), (-u1, 1.0), (-u1, 0.0), (-u, 0.0)]
                quad(crowd_bm, crowd_uv, pts, material, uvs)
                u = u1


# --- Gradas de la herradura ---
HORSESHOE = [FONDO_L, ESQ_L, TV, ESQ_R, FONDO_R]
build_band("bandeja_1", HORSESHOE, tier_profile(*TIERS[0]))
crowd_rows([FONDO_L], *TIERS[0], material=CROWD_SIDE[0])   # el local en el fondo de x negativa, la visita enfrente
crowd_rows([ESQ_L, TV, ESQ_R], *TIERS[0])
crowd_rows([FONDO_R], *TIERS[0], material=CROWD_SIDE[1])
# Las altas cubren cada fondo y su esquina (el lateral de TV queda bajo para que la cámara vea la cancha).
for i, tier in enumerate(TIERS[1:], start=2):
    for side, path in (("izq", [FONDO_L, ESQ_L]), ("der", [ESQ_R, FONDO_R])):
        build_band("bandeja_%d_%s" % (i, side), path, tier_profile(*tier))
        crowd_rows(path, *tier, material=CROWD_SIDE[0 if side == "izq" else 1])

# --- Lateral de los palcos (+Y): una platea baja (cortada por el túnel) y encima el edificio casi vertical. ---
start, height, rows, depth, rise = TIERS[0]
for side, path in (("der", PALCOS_R), ("izq", PALCOS_L)):
    build_band("platea_palcos_" + side, [path], tier_profile(start, height, LOW_ROWS_PALCOS, depth, rise))
    crowd_rows([path], start, height, LOW_ROWS_PALCOS, depth, rise)
# Encima del túnel: las filas que pasan por arriba del techo.
over = tier_profile(start + TUNNEL_ROW * depth, height + TUNNEL_ROW * rise, LOW_ROWS_PALCOS - TUNNEL_ROW, depth, rise,
                    bottom=TUNNEL_ROOF)
build_band("platea_tunel", [TUNNEL], over)
crowd_rows([TUNNEL], start, height, LOW_ROWS_PALCOS, depth, rise, first=TUNNEL_ROW)

st, st_uv = new_bm()
half_w = fx + TIERS[-1][0] + TIERS[-1][2] * TIERS[-1][3] + 0.4   # cubre también las esquinas hasta los fondos
box(st, st_uv, (0.0, wall_y + PALCOS_DEPTH / 2.0, PALCOS_HEIGHT / 2.0), (2 * half_w, PALCOS_DEPTH, PALCOS_HEIGHT), DARK)
base_h = height + LOW_ROWS_PALCOS * rise + 1.8
floors = 7
floor_h = (PALCOS_HEIGHT - base_h - 3.0) / floors
for f in range(floors):
    z0 = base_h + f * floor_h
    box(st, st_uv, (0.0, wall_y - 0.05, z0 + 0.35), (2 * half_w, 0.3, 0.7), YELLOW if f % 2 == 0 else BLUE)
    box(st, st_uv, (0.0, wall_y - 0.02, z0 + 0.7 + (floor_h - 0.7) / 2.0), (2 * half_w - 2.0, 0.1, floor_h - 0.9), GLASS)
    for i in range(-int(half_w / 2.0), int(half_w / 2.0) + 1):
        box(st, st_uv, (i * 2.0, wall_y - 0.1, z0 + 0.7 + (floor_h - 0.7) / 2.0), (0.18, 0.25, floor_h - 0.9), CONCRETE)
box(st, st_uv, (0.0, wall_y + PALCOS_DEPTH / 2.0, PALCOS_HEIGHT + 0.6), (2 * half_w + 0.4, PALCOS_DEPTH + 0.4, 1.2), YELLOW)

# --- Focos: postes sobre el borde de la bandeja alta y sobre los palcos. ---
top_start, top_h, top_rows, top_depth, top_rise = TIERS[-1]
top_d = top_start + top_rows * top_depth + 0.2
top_z = top_h + top_rows * top_rise + 1.8
for at, length in (FONDO_L, FONDO_R):
    for t in (0.2, 0.5, 0.8):
        x, y = at(t, top_d)
        box(st, st_uv, (x, y, top_z + 4.0), (0.4, 0.4, 8.0), CONCRETE)
        box(st, st_uv, (x, y, top_z + 8.5), (3.0, 3.0, 1.6), LAMP)
for i in range(-3, 4):
    box(st, st_uv, (i * 10.0, wall_y + 1.0, PALCOS_HEIGHT + 2.2), (4.0, 1.2, 1.6), LAMP)

# --- Túnel: la platea de los palcos se corta en |x| < T (sus tapas son las paredes); techo, luces, fondo y manga. ---
back_y = wall_y - 0.15                       # termina contra el edificio de palcos
roof_front = TUNNEL_ROW * TIERS[0][3]
box(st, st_uv, (0.0, fy + roof_front / 2.0, TUNNEL_ROOF + 0.2), (2 * T, roof_front, 0.4), CONCRETE)
box(st, st_uv, (0.0, fy - 0.1, TUNNEL_ROOF + 0.2), (2 * T, 0.2, 0.6), YELLOW)
box(st, st_uv, (0.0, back_y, TUNNEL_ROOF / 2.0), (2 * T, 0.3, TUNNEL_ROOF), DARK)
box(st, st_uv, (0.0, (fy + back_y) / 2.0, 0.01), (2 * T, back_y - fy, 0.02), DARK)
for x in (-0.9, 0.9):
    box(st, st_uv, (x, (fy + roof_front + back_y) / 2.0, TUNNEL_ROOF - 0.04), (0.25, back_y - fy - roof_front - 0.6, 0.06), LAMP)
    box(st, st_uv, (x, fy + roof_front / 2.0, TUNNEL_ROOF - 0.04), (0.25, roof_front - 0.6, 0.06), LAMP)
# Manga: arco de lona azul (adentro oscuro) desde la boca del túnel hacia la cancha.
outer = [(1.9, 0.0), (1.9, 2.0), (1.3, 2.8), (-1.3, 2.8), (-1.9, 2.0), (-1.9, 0.0)]
inner = [(-1.75, 0.0), (-1.75, 1.95), (-1.25, 2.65), (1.25, 2.65), (1.75, 1.95), (1.75, 0.0)]
manga_profile = [(x, z, BLUE) for x, z in outer[:-1]] + [(outer[-1][0], 0.0, DARK)] + \
                [(x, z, DARK) for x, z in inner[:-1]] + [(inner[-1][0], 0.0, YELLOW)]
manga_profile = [(-d, h, m) for d, h, m in manga_profile]  # espejado queda en sentido horario, como las gradas
# Va aparte (manga.ase): la intro la muestra y la repliega hacia el túnel cuando salen los equipos.
manga = build_band("manga", [straight((0.0, fy), (0.0, MANGA_END), (-1, 0))], manga_profile, step=1.0)
manga["gf_ase"] = "manga.ase"

# --- Carteles de publicidad (uno por objeto: el juego les sortea un aviso a cada uno) ---
ad_n = 0


def ad_row(a, b, y_or_x, along_x, pieces):
    global ad_n
    for i in range(pieces):
        s0 = a + (b - a) * i / pieces
        s1 = a + (b - a) * (i + 1) / pieces
        bm, uvl = new_bm()
        p = (lambda s, o: (s, y_or_x + o)) if along_x else (lambda s, o: (y_or_x + o, s))
        uvs = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]
        for a0, a1 in ((s0, s1), (s1, s0)):  # una cara para cada lado, el aviso se lee bien de los dos
            quad(bm, uvl, [(*p(a0, 0.0), 0.0), (*p(a1, 0.0), 0.0), (*p(a1, 0.0), 1.0), (*p(a0, 0.0), 1.0)], AD, uvs)
        to_object("cartel_%02d" % ad_n, bm)
        ad_n += 1


AD_Y, AD_X = 23.2, 34.0
ad_row(-33.0, 33.0, -AD_Y, True, 4)
ad_row(-33.0, -2.6, AD_Y, True, 2)   # el hueco es la salida de la manga
ad_row(2.6, 33.0, AD_Y, True, 2)
ad_row(-22.0, 22.0, -AD_X, False, 3)
ad_row(-22.0, 22.0, AD_X, False, 3)

# --- Maldonado Creadores: trapos en las barandas, banderas, letrero y escudo de los palcos ---


def hang(bm, uvl, path, t, d, z_top, w, h, material):
    """Cartel plano colgado del recorrido (centro en t, a distancia d hacia fuera), mirando a la cancha."""
    at, length = path
    dt = (w / 2.0) / length(d)
    p0, p1 = at(t - dt, d), at(t + dt, d)
    out = Vector(at(t, d + 1.0)) - Vector(at(t, d))
    seg = Vector(p1) - Vector(p0)
    if seg.y * out.x - seg.x * out.y > 0:  # así la normal mira a la cancha y el texto se lee de izquierda a derecha
        p0, p1 = p1, p0
    quad(bm, uvl, [(*p0, z_top - h), (*p1, z_top - h), (*p1, z_top), (*p0, z_top)], material,
         [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)])


trapo = 0


def next_trapo():
    global trapo
    trapo += 1
    return TRAPOS[trapo % len(TRAPOS)]


for path, side in ((FONDO_L, "local"), (FONDO_R, "visita")):                       # cada fondo, con su hinchada
    for start_d, tier_h in ((TIERS[1][0], TIERS[1][1]), (TIERS[2][0], TIERS[2][1])):  # frentes de las bandejas altas
        for t in (0.2, 0.4, 0.6, 0.8):
            hang(st, st_uv, path, t, start_d - 0.08, tier_h - 0.05, 6.0, 3.0, TEAM["trapo_" + side])
    for t in (0.25, 0.5, 0.75):                                                       # baranda de la bandeja baja
        hang(st, st_uv, path, t, -0.08, PODIUM - 0.05, 4.0, 1.4, TEAM["trapo_" + side])
for t in [0.08 + i * 0.12 for i in range(8)]:
    hang(st, st_uv, TV, t, -0.08, PODIUM - 0.05, 4.0, 1.4, next_trapo())
for path in (PALCOS_R, PALCOS_L):
    for t in (0.2, 0.5, 0.8):
        hang(st, st_uv, path, t, -0.08, PODIUM - 0.05, 4.0, 1.4, next_trapo())

UV01 = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]


def flag(bm, uvl, x, y, z, along_x, material=None):
    """Mástil de 7 m con la bandera del club (3 x 1.5 m), de las dos caras."""
    box(bm, uvl, (x, y, z + 3.5), (0.15, 0.15, 7.0), METAL)
    p0, p1 = ((x, y), (x + 3.0, y)) if along_x else ((x, y), (x, y + 3.0))
    off = (0.0, 0.03) if along_x else (0.03, 0.0)  # la cara de atrás, apenas corrida para que no se pisen
    for (a, b), k in (((p0, p1), 0), ((p1, p0), 1)):
        a, b = (a[0] + off[0] * k, a[1] + off[1] * k), (b[0] + off[0] * k, b[1] + off[1] * k)
        quad(bm, uvl, [(*a, z + 5.5), (*b, z + 5.5), (*b, z + 7.0), (*a, z + 7.0)], material or FLAG, UV01)


for x in (-52.0, -44.0, 41.0, 49.0):
    flag(st, st_uv, x, wall_y + 1.5, PALCOS_HEIGHT + 1.2, True)
for (at, length), side in ((FONDO_L, "local"), (FONDO_R, "visita")):
    for t in (0.35, 0.65):
        x, y = at(t, top_d)
        flag(st, st_uv, x, y, top_z, False, TEAM["bandera_" + side])
# Letrero arriba de los palcos (entre el último piso y la corona) y el escudo parado sobre la corona.
quad(st, st_uv, [(-24.0, wall_y - 0.2, 31.0), (24.0, wall_y - 0.2, 31.0), (24.0, wall_y - 0.2, 34.0),
                 (-24.0, wall_y - 0.2, 34.0)], SIGN, UV01)
for xa, xb, cy in ((-5.0, 5.0, wall_y + 1.0), (5.0, -5.0, wall_y + 1.05)):  # de frente a la cancha y, atrás, a la ciudad
    quad(st, st_uv, [(xa, cy, PALCOS_HEIGHT + 1.2), (xb, cy, PALCOS_HEIGHT + 1.2),
                     (xb, cy, PALCOS_HEIGHT + 11.2), (xa, cy, PALCOS_HEIGHT + 11.2)], CREST, UV01)

# --- Ciudad: manzanas de 46 m con calles de 14 m, casas bajas y algunas torres hacia la playa (al este, x > 200).
# Por el lado abierto (y negativa, cerca de x = 0) no hay torres: por ahí entra la cámara. ---
rng = random.Random(7)
city, city_uv = new_bm()


def building(x0, y0, x1, y1, h, facade):
    """Edificio: fachadas con ventanas (la textura son 12 m x 24 m) y techo plano."""
    u = 0.0
    for a, b in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
        w = math.dist(a, b) / 12.0
        quad(city, city_uv, [(*a, 0.0), (*b, 0.0), (*b, h), (*a, h)], facade, [(u, 0.0), (u + w, 0.0), (u + w, h / 24.0), (u, h / 24.0)])
        u += w
    quad(city, city_uv, [(x0, y0, h), (x1, y0, h), (x1, y1, h), (x0, y1, h)], ROOF)


def tree(x, y, size=1.0):
    box(city, city_uv, (x, y, 0.9 * size), (0.3 * size, 0.3 * size, 1.8 * size), DARK)
    r, z0, z1 = 1.6 * size, 1.4 * size, 6.0 * size
    base = [(x - r, y - r, z0), (x + r, y - r, z0), (x + r, y + r, z0), (x - r, y + r, z0)]
    for i in range(4):
        quad(city, city_uv, [base[i], base[(i + 1) % 4], (x, y, z1)], TREE)
    quad(city, city_uv, base[::-1], TREE)


STEP, BLOCK, BEACH = 60.0, 46.0, 200.0
for gx in range(-5, 5):
    for gy in range(-5, 5):
        cx, cy = (gx + 0.5) * STEP, (gy + 0.5) * STEP
        if (abs(cx) < 95 and abs(cy) < 80) or cx + BLOCK / 2 > BEACH:
            continue  # el estadio con su explanada, y la playa
        hb = BLOCK / 2.0
        box(city, city_uv, (cx, cy, 0.075), (BLOCK, BLOCK, 0.15), SIDEWALK)
        if rng.random() < 0.12:  # plaza
            quad(city, city_uv, [(cx - hb + 2, cy - hb + 2, 0.16), (cx + hb - 2, cy - hb + 2, 0.16),
                                 (cx + hb - 2, cy + hb - 2, 0.16), (cx - hb + 2, cy + hb - 2, 0.16)], TRACK, scale=0.25)
            for _ in range(14):
                tree(cx + rng.uniform(-hb + 4, hb - 4), cy + rng.uniform(-hb + 4, hb - 4), rng.uniform(0.8, 1.3))
            continue
        approach = abs(cx) < 100 and cy < 0
        nx = rng.choice((2, 3))
        for i in range(nx):
            for j in range(2):
                x0 = cx - hb + 1.5 + i * (BLOCK - 3.0) / nx
                y0 = cy - hb + 1.5 + j * (BLOCK - 3.0) / 2
                x1, y1 = x0 + (BLOCK - 3.0) / nx - 1.0, y0 + (BLOCK - 3.0) / 2 - 1.0
                r = rng.random()
                if r < 0.6:
                    h = 3.0 * rng.randint(2, 4)
                elif r < 0.88 or approach:
                    h = 3.0 * rng.randint(5, 9)
                else:
                    h = 3.0 * rng.randint(12, 24 if cx > 100 else 16)
                if approach:
                    h = min(h, 15.0)
                building(x0, y0, x1, y1, h, FACADES[3] if h > 30 else rng.choice(FACADES[:3]))
# Árboles en la explanada, alrededor del estadio.
for x in range(-60, 61, 12):
    tree(float(x), -62.0)
    tree(float(x), 62.0)
for y in range(-50, 51, 12):
    tree(-78.0, float(y))
    tree(78.0, float(y))
# Playa y mar.
quad(city, city_uv, [(BEACH, -320.0, 0.03), (BEACH + 25, -320.0, 0.03), (BEACH + 25, 320.0, 0.03), (BEACH, 320.0, 0.03)], SAND, scale=0.1)
quad(city, city_uv, [(BEACH + 25, -320.0, 0.02), (320.0, -320.0, 0.02), (320.0, 320.0, 0.02), (BEACH + 25, 320.0, 0.02)], SEA, scale=0.05)
to_object("ciudad", city)

# --- Suelo: pista alrededor del césped (sin pisarlo) y, afuera, explanada de hormigón. ---


def frame(bm, uvl, inner, outer, material, scale):
    (ix, iy), (ox, oy) = inner, outer
    for x0, y0, x1, y1 in ((-ox, -oy, ox, -iy), (-ox, iy, ox, oy), (-ox, -iy, -ix, iy), (ix, -iy, ox, iy)):
        quad(bm, uvl, [(x0, y0, 0.0), (x1, y0, 0.0), (x1, y1, 0.0), (x0, y1, 0.0)], material, scale=scale)


frame(st, st_uv, GRASS, (40.0, 30.0), TRACK, 0.25)
frame(st, st_uv, (40.0, 30.0), (320.0, 320.0), GROUND, 0.125)
to_object("estructura", st)
to_object("publico", crowd_bm)

# --- Referencias solo para Blender: césped y un jugador de 1.80 m junto a la manga. ---
ref, ref_uv = new_bm()
quad(ref, ref_uv, [(-GRASS[0], -GRASS[1], 0.0), (GRASS[0], -GRASS[1], 0.0), (GRASS[0], GRASS[1], 0.0), (-GRASS[0], GRASS[1], 0.0)], TRACK)
box(ref, ref_uv, (0.6, 21.5, 0.9), (0.5, 0.3, 1.8), YELLOW)
box(ref, ref_uv, (-0.6, 21.5, 0.9), (0.5, 0.3, 1.8), BLUE)
to_object("referencia_cesped_jugadores", ref, skip=True)

# --- Exportar al juego ---
with open(os.path.join(DATA, "media", "objects", "stadiums", "test", "pitch.ase"), encoding="latin-1") as fh:
    pitch = fh.read()
pitch = re.sub(r"(\*MESH_VERTEX\s+\d+\s+)(\S+)\s+(\S+)\s+(\S+)",
               lambda m: "%s%.4f\t%.4f\t%s" % (m.group(1), float(m.group(2)) * PITCH_SCALE,
                                                 float(m.group(3)) * PITCH_SCALE, m.group(4)), pitch)
with open(os.path.join(OUT, "pitch.ase"), "w", encoding="latin-1", newline="\n") as fh:
    fh.write(pitch)
with open(os.path.join(OUT, "bombonera.object"), "w", newline="\n") as fh:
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
		<filename>bombonera.ase</filename>
		<name>bombonera</name>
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
blend = os.path.join(HERE, "bombonera_gf.blend")
bpy.ops.wm.save_as_mainfile(filepath=blend)
ase_export.export_all(os.path.join(OUT, "bombonera.ase"))


# --- Capturas de control ---
if RENDER:
    os.makedirs(RENDER, exist_ok=True)
    scene = bpy.context.scene
    try:
        scene.render.engine = 'BLENDER_WORKBENCH'
        scene.display.shading.light = 'STUDIO'
        scene.display.shading.color_type = 'TEXTURE'
        scene.display.shading.show_shadows = True
        scene.display.shading.show_cavity = True
    except TypeError:
        scene.render.engine = 'BLENDER_EEVEE'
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
        "ciudad": ((-160.0, -260.0, 110.0), (20.0, 0.0, 0.0), 55),
        "aerea": ((30.0, -125.0, 60.0), (0.0, 12.0, 15.0), 50),   # donde arranca la intro
        "tv": ((0.0, -40.0, 17.0), (0.0, 0.0, 0.0), 45),
        "tunel": ((3.5, 11.0, 2.3), (0.0, 21.6, 1.4), 50),
        "palcos": ((-10.0, -15.0, 1.7), (0.0, 30.0, 15.0), 70),
        "fondo": ((20.0, 5.0, 1.7), (-45.0, 0.0, 15.0), 70),
    }
    for name, (eye, look, fov) in shots.items():
        cam.location = eye
        cam.rotation_euler = (Vector(look) - Vector(eye)).to_track_quat('-Z', 'Y').to_euler()
        cam_data.angle = math.radians(fov)
        scene.render.filepath = os.path.join(RENDER, name + ".png")
        bpy.ops.render.render(write_still=True)
print("Bombonera lista: %s" % blend)
