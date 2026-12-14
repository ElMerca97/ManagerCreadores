# La puerta de entrada de la cancha (por donde entran los hinchas en la presentación) y la bandera que llevan en la mano.
# El juego las pone en la calle de cualquier estadio (src/onthepitch/intro.cpp); el cartel y las banderas usan las
# texturas de la hinchada, que el juego pinta con los colores, el escudo y el nombre de cada club.
#
#   blender -b -P tools/blender/entrada_gf.py
#
# Genera en data/media/objects/stadiums/hinchada/: entrada.ase (origen en el medio del umbral, el frente mira a -Y,
# hacia la calle) y bandera_mano_local.ase / bandera_mano_visita.ase (origen en la mano, la tela en el plano x = 0).

import bpy, bmesh, os, sys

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


BRICK = mat("ladrillo", "media/objects/stadiums/barrio/ladrillo.jpg")
METAL = mat("metal", "media/objects/stadiums/barrio/metal.jpg", 0.4, 0.3)
DARK = mat("oscuro", "media/objects/stadiums/barrio/oscuro.jpg")
SIGN = mat("trapo_local", "media/objects/stadiums/hinchada/trapo_local.png")
FLAG = {s: mat("bandera_" + s, "media/objects/stadiums/hinchada/bandera_%s.png" % s) for s in ("local", "visita")}
MATS = [BRICK, METAL, DARK, SIGN, FLAG["local"], FLAG["visita"]]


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


# --- la puerta: dos pilares de ladrillo, el dintel con el cartel del club, el portón de rejas abierto hacia adentro,
# un zaguán oscuro y una bandera de cada club arriba de los pilares ---
g, gu = new_bm()
W, H, D = 2.6, 3.6, 3.0                      # medio ancho del paso, alto del paso, fondo del zaguán
for sx in (-1, 1):
    box(g, gu, (sx * (W + 0.6), 0.6, 2.6), (1.2, 1.2, 5.2), BRICK)                   # pilar
    box(g, gu, (sx * (W + 0.6), 0.6, 5.32), (1.45, 1.45, 0.24), DARK)               # remate
    box(g, gu, (sx * (W + 0.15), 0.6 + D / 2.0, H / 2.0), (0.3, D, H), DARK)         # pared del zaguán
    hx = sx * (W - 0.1)                                                               # hoja del portón, abierta
    for i in range(9):
        box(g, gu, (hx, 1.3 + i * 0.25, 1.4), (0.05, 0.05, 2.8), METAL)
    for z in (0.15, 1.4, 2.75):
        box(g, gu, (hx, 2.3, z), (0.06, 2.1, 0.06), METAL)
    box(g, gu, (sx * (W + 0.6), 0.6, 6.3), (0.07, 0.07, 2.0), METAL)               # mástil
box(g, gu, (0.0, 0.35, H + 0.85), (2 * W, 0.7, 1.7), BRICK)                        # dintel
quad(g, gu, [(-1.6, -0.02, H + 0.05), (1.6, -0.02, H + 0.05), (1.6, -0.02, H + 1.65), (-1.6, -0.02, H + 1.65)], SIGN, UV01)
box(g, gu, (0.0, 0.6 + D / 2.0, H + 0.15), (2 * W, D, 0.3), DARK)                  # techo del zaguán
box(g, gu, (0.0, 0.6 + D + 0.15, H / 2.0), (2 * W, 0.3, H), DARK)                  # fondo
box(g, gu, (0.0, 0.6 + D / 2.0, 0.01), (2 * W, D + 1.2, 0.02), DARK)               # piso
cloth_y(g, gu, -(W + 0.6) - 1.7, -(W + 0.6), 0.6, 6.25, 7.25, FLAG["local"])        # banderas hacia afuera
cloth_y(g, gu, W + 0.6, W + 0.6 + 1.7, 0.6, 6.25, 7.25, FLAG["visita"])
to_object("entrada", g)
ase_export.export(os.path.join(OUT, "entrada.ase"))

# --- la bandera de mano: el palo desde la mano y la tela arriba ---
for side in ("local", "visita"):
    for o in list(bpy.context.scene.objects):
        bpy.data.objects.remove(o)
    f, fu = new_bm()
    box(f, fu, (0.0, 0.0, 0.85), (0.035, 0.035, 2.2), METAL)
    cloth_x(f, fu, 0.0, 0.02, 1.3, 1.15, 1.95, FLAG[side])
    to_object("bandera_mano_" + side, f)
    ase_export.export(os.path.join(OUT, "bandera_mano_%s.ase" % side))
print("entrada y banderas listas")
