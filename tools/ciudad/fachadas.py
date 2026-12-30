# Lámina de fachadas de la ciudad: 8 x 4 módulos de 3 x 3 m modelados y con la sombra horneada (512 px cada uno).
# El alfa guarda qué se pinta: 0.5 = lo tiñe el color de cada casa (simple.frag), 1 = queda como está, 0 = agujero (rejas, redes).
#   blender -b -P fachadas.py -- <carpeta de texturas de Poly Haven> <salida.png> [px por módulo] [muestras]
import bpy, sys, math, os, random
import numpy as np
a = sys.argv[sys.argv.index('--') + 1:]
TEX, OUT, PX, SPP = a[0], a[1], int(a[2]) if len(a) > 2 else 512, int(a[3]) if len(a) > 3 else 48
bpy.ops.wm.read_factory_settings(use_empty=True)
S = bpy.context.scene
R = random.Random(7)
MASK = {}

def mat(name, color=(.8, .8, .8), tex=None, scale=1.0, mask=1.0, rough=.7, metal=0, gray=False, var=0.0, stone=False):
    if name in bpy.data.materials: return bpy.data.materials[name]
    m = bpy.data.materials.new(name); m.use_nodes = True; MASK[name] = mask
    n, l = m.node_tree.nodes, m.node_tree.links
    b = n['Principled BSDF']; b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal
    geo = n.new('ShaderNodeNewGeometry'); out = None
    if tex:
        t = n.new('ShaderNodeTexImage'); t.image = bpy.data.images.load(os.path.join(TEX, tex + '_color.jpg'), check_existing=True)
        mp = n.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value = (1 / scale,) * 3
        l.new(geo.outputs['Position'], mp.inputs[0]); l.new(mp.outputs[0], t.inputs[0]); out = t.outputs[0]
        px = np.empty(len(t.image.pixels), 'f'); t.image.pixels.foreach_get(px); mean = px.reshape(-1, 4)[:, :3].mean(0); mean = np.where(mean < .04045, mean / 12.92, ((mean + .055) / 1.055) ** 2.4)
        if gray:
            bw = n.new('ShaderNodeRGBToBW'); l.new(out, bw.inputs[0]); mu = n.new('ShaderNodeMath'); mu.operation = 'MULTIPLY'; mu.inputs[1].default_value = 1 / float(mean @ [.21, .72, .07])
            l.new(bw.outputs[0], mu.inputs[0]); mx = n.new('ShaderNodeMixRGB'); mx.blend_type = 'MULTIPLY'; mx.inputs[0].default_value = 1; mx.inputs[1].default_value = (*color, 1); l.new(mu.outputs[0], mx.inputs[2]); out = mx.outputs[0]
    if stone:
        v = n.new('ShaderNodeTexVoronoi'); v.inputs['Scale'].default_value = 3.2; l.new(geo.outputs['Position'], v.inputs['Vector'])
        e = n.new('ShaderNodeTexVoronoi'); e.feature = 'DISTANCE_TO_EDGE'; e.inputs['Scale'].default_value = 3.2; l.new(geo.outputs['Position'], e.inputs['Vector'])
        r1 = n.new('ShaderNodeValToRGB'); r1.color_ramp.elements[0].color = (.30, .25, .19, 1); r1.color_ramp.elements[1].color = (.62, .55, .45, 1); sp = n.new('ShaderNodeSeparateColor'); l.new(v.outputs['Color'], sp.inputs[0]); l.new(sp.outputs[0], r1.inputs[0])
        r2 = n.new('ShaderNodeValToRGB'); r2.color_ramp.elements[0].color = (.55, .5, .43, 1); r2.color_ramp.elements[1].position = .06; l.new(e.outputs[0], r2.inputs[0])
        mx = n.new('ShaderNodeMixRGB'); r2.color_ramp.elements[0].color = (0, 0, 0, 1); l.new(r2.outputs[0], mx.inputs[0]); mx.inputs[1].default_value = (.6, .56, .48, 1); l.new(r1.outputs[0], mx.inputs[2]); out = mx.outputs[0]
    if var: # vidrio: manchas grandes, como un reflejo del cielo
        no = n.new('ShaderNodeTexNoise'); no.inputs['Scale'].default_value = .9; mp = n.new('ShaderNodeMapping'); mp.inputs['Rotation'].default_value = (0, 0, .6); mp.inputs['Scale'].default_value = (1, .35, 1); l.new(geo.outputs['Position'], mp.inputs[0]); l.new(mp.outputs[0], no.inputs['Vector'])
        r = n.new('ShaderNodeValToRGB'); r.color_ramp.elements[0].position = .42; r.color_ramp.elements[1].position = .62; r.color_ramp.elements[0].color = (*color, 1); r.color_ramp.elements[1].color = (*[min(1, c + var) for c in color], 1); l.new(no.outputs[0], r.inputs[0]); out = r.outputs[0]
    if out: l.new(out, b.inputs['Base Color'])
    else: b.inputs['Base Color'].default_value = (*color, 1)
    return m

REV = mat('revoque', (.78, .78, .78), 'painted_plaster_wall', 2, .5, .9, gray=True)
ZOC = mat('zocalo', (.42, .42, .42), 'concrete_floor_02', 2, .5, .9, gray=True)
MOL = mat('moldura', (.9, .9, .9), 'painted_plaster_wall', 2, .5, .9, gray=True)
BLA = mat('blanco', (.8, .8, .8)); ALU = mat('aluminio', (.55, .56, .57), rough=.4); NEG = mat('hierro', (.03, .03, .035)); PER = mat('persiana', (.74, .72, .66))
VID = mat('vidrio', (.035, .05, .065), var=.12); VCL = mat('vidrio2', (.07, .12, .16), var=.25); CUR = mat('cortina', (.5, .47, .42)); INT = mat('interior', (.02, .018, .016))
MAD = mat('madera', (.30, .15, .07), 'wood_floor', 1.6, gray=True); LAD = mat('ladrillo', tex='red_brick_03', scale=1.5); PIE = mat('piedra', stone=True)
HOR = mat('hormigon', (.5, .5, .48), 'concrete_floor_02', 3, gray=True); PIS = mat('pisoclaro', (.6, .58, .55)); VIT = mat('luzvitrina', (.75, .62, .42)); VER = mat('verde', (.05, .13, .03)); VE2 = mat('verde2', (.09, .2, .05)); TIN = mat('tinta', (.85, .85, .85), mask=.5); TIO = mat('tintaosc', (.5, .5, .5), mask=.5)

for i, c in enumerate([(.5, .06, .05), (.05, .15, .42), (.7, .55, .1), (.1, .35, .15), (.65, .65, .65), (.5, .25, .1), (.1, .1, .12)]): mat('merc%d' % i, c)
B = {} # material -> cajas
OX = OY = 0
def box(x0, y0, x1, y1, z0, z1, m):
    if x1 - x0 > y1 - y0: z1 -= .003 # dos piezas del mismo alto cruzadas: sin parpadeo en las esquinas
    B.setdefault(m.name, []).append((OX + x0, OY + y0, z0, OX + x1, OY + y1, z1))
def muro(huecos, m=REV, e=.22):
    xs = sorted({0, 3, *[v for h in huecos for v in (h[0], h[2])]}); ys = sorted({0, 3, *[v for h in huecos for v in (h[1], h[3])]})
    for i in range(len(xs) - 1):
        for j in range(len(ys) - 1):
            cx, cy = (xs[i] + xs[i + 1]) / 2, (ys[j] + ys[j + 1]) / 2
            if not any(h[0] < cx < h[2] and h[1] < cy < h[3] for h in huecos): box(xs[i], ys[j], xs[i + 1], ys[j + 1], -e, 0, m)
def zocalo(huecos=(), m=ZOC):
    xs = sorted({0, 3, *[v for h in huecos for v in (h[0], h[2])]})
    for i in range(len(xs) - 1):
        if not any(h[0] < (xs[i] + xs[i + 1]) / 2 < h[2] for h in huecos): box(xs[i], 0, xs[i + 1], .32, 0, .025, m)
def marco(x0, y0, x1, y1, m, w=.05, z=(-.16, -.08), v=1, h=0):
    box(x0, y0, x0 + w, y1, *z, m); box(x1 - w, y0, x1, y1, *z, m); box(x0, y0, x1, y0 + w, *z, m); box(x0, y1 - w, x1, y1, *z, m)
    for i in range(1, v + 1): c = x0 + (x1 - x0) * i / (v + 1); box(c - w / 2, y0, c + w / 2, y1, *z, m)
    for i in range(1, h + 1): c = y0 + (y1 - y0) * i / (h + 1); box(x0, c - w / 2, x1, c + w / 2, *z, m)
def vidrio(x0, y0, x1, y1, m=VID, cort=True, z=-.13):
    box(x0, y0, x1, y1, z - .02, z, m)
    if cort:
        w = (x1 - x0) * R.uniform(.18, .3)
        for k in range(8):
            for s in (0, 1): c = (x0 + w * k / 8) if s == 0 else (x1 - w * (k + 1) / 8); box(c, y0, c + w / 8 * .75, y1, z, z + .012 + .008 * (k % 2), CUR)
def persiana(x0, y0, x1, y1, m=PER, p=.055, z=-.07):
    y = y0
    while y < y1 - .001: box(x0, y, x1, min(y1, y + p * .86), z, z + .02, m); box(x0, y, x1, y1, z - .01, z + .004, m) if y == y0 else None; y += p
def antepecho(x0, x1, y, m=MOL): box(x0 - .08, y - .08, x1 + .08, y, 0, .09, m)
def rejas(x0, y0, x1, y1, z=.05, p=.12, m=NEG):
    x = x0
    while x <= x1 + .001: box(x - .009, y0, x + .009, y1, z, z + .018, m); x += p
    for y in (y0, (y0 + y1) / 2, y1): box(x0, y - .013, x1, y + .013, z, z + .02, m)
def puerta(x0, x1, h, m=MAD, n=2):
    box(x0, 0, x1, h, -.14, -.08, m); w = x1 - x0
    for i in range(n):
        for j in range(3): box(x0 + w * (i + .14) / n, .15 + j * h / 3.2, x0 + w * (i + .86) / n, .15 + (j + .8) * h / 3.2, -.08, -.055, m)
    box(x1 - .13, 1.0, x1 - .08, 1.12, -.06, -.01, ALU)

def ventana(x0, y0, x1, y1, m=REV, reja=False, per=0.0, fr=BLA, v=1, extra=()):
    h = [(x0, y0, x1, y1), *extra]; muro(h, m); marco(x0, y0, x1, y1, fr, v=v); vidrio(x0, y0, x1, y1); antepecho(x0, x1, y0, MOL if m is REV else HOR)
    if per: persiana(x0, y1 - (y1 - y0) * per, x1, y1)
    if reja: rejas(x0 + .03, y0 + .03, x1 - .03, y1 - .03)
def m0(): muro([]); zocalo()
def m1(): ventana(.75, 1, 2.25, 2.25, per=.45); zocalo()
def m2(): ventana(.8, 1, 2.2, 2.3, reja=True); zocalo()
def m3():
    h = [(1.0, 0, 2.0, 2.15)]; muro(h); puerta(1.0, 2.0, 2.15); box(.92, 0, 1.0, 2.23, 0, .03, MOL); box(2.0, 0, 2.08, 2.23, 0, .03, MOL); box(.92, 2.15, 2.08, 2.23, 0, .03, MOL); zocalo([(.92, 0, 2.08, 1)]); box(2.25, 1.75, 2.37, 2.0, 0, .1, NEG); box(.8, 2.4, 2.2, 2.48, 0, .45, MOL)
def m4():
    muro([(.25, 0, 2.75, 2.35)]); box(.25, 0, 2.75, 2.35, -.16, -.12, PER)
    for i in range(5): box(.27, i * .47 + .015, 2.73, i * .47 + .455, -.12, -.09, PER); [box(.4 + k * .59, i * .47 + .09, .85 + k * .59, i * .47 + .38, -.09, -.078, PER) for k in range(4)]
    box(1.4, .5, 1.6, .56, -.08, -.03, NEG)
def m5(): ventana(.35, .95, 2.65, 2.3, fr=ALU, v=2); zocalo()
def m6():
    muro([(.6, 0, 2.4, 2.2)]); marco(.6, 0, 2.4, 2.2, ALU); vidrio(.6, 0, 2.4, 2.2); persiana(.6, 1.75, 2.4, 2.2)
def m7(): ventana(1.15, 1.55, 1.85, 2.2, fr=ALU, v=0); zocalo()
def m8():
    ventana(.5, .9, 2.0, 2.25, fr=ALU, per=.3); box(2.2, .9, 2.85, 1.35, 0, .28, BLA); box(2.3, .95, 2.62, 1.3, .28, .285, NEG)
def m9():
    muro([(.3, .9, 1.3, 2.2), (1.7, .9, 2.7, 2.2)])
    for x in (.3, 1.7): marco(x, .9, x + 1, 2.2, BLA); vidrio(x, .9, x + 1, 2.2); antepecho(x, x + 1, .9)
    persiana(1.7, 1.5, 2.7, 2.2)
def m10():
    box(0, 0, 3, 3, -.2, -.1, VCL)
    for i in range(4): box(i - .03, 0, i + .03, 3, -.1, .02, ALU)
    for y in (0, .75, 2.97): box(0, y, 3, y + .05, -.1, .0, ALU)
    box(0, 0, 3, .75, -.1, -.085, HOR)
def vitrina(x0, x1, y0=.35, y1=2.45):
    box(x0, y0, x1, y1, -.9, -.88, INT); box(x0, y0, x1, y0 + .06, -.88, -.12, PIS); marco(x0, y0, x1, y1, ALU, z=(-.12, -.03), v=0)
    for i in range(int((x1 - x0) / .32)):
        x = x0 + .12 + i * .32; h = R.uniform(.25, .9); c = mat('merc%d' % R.randrange(7)); box(x, y0 + .06, x + .2, y0 + .06 + h, -.7, -.45, c)
    for k in range(3): box(x0 + .1 + k * (x1 - x0 - .3) / 2, y1 - .1, x0 + .25 + k * (x1 - x0 - .3) / 2, y1 - .05, -.6, -.4, VIT)
    box(x0 + .15, 1.35, x1 - .15, 1.39, -.86, -.7, PIS); [box(x0 + .2 + k * .24, 1.39, x0 + .36 + k * .24, 1.39 + R.uniform(.15, .4), -.85, -.72, mat('merc%d' % (k % 7))) for k in range(int((x1 - x0 - .4) / .24))]
def cartel(): box(0, 2.6, 3, 3, 0, .03, MOL)
def m11(): muro([(.15, .35, 1.55, 2.45), (1.75, 0, 2.8, 2.45)]); vitrina(.15, 1.55); marco(1.75, 0, 2.8, 2.45, ALU, v=0, w=.07); box(1.75, 0, 2.8, 2.45, -.9, -.88, INT); box(1.75, 0, 2.8, .04, -.88, -.12, PIS); box(1.9, 1.0, 1.95, 1.4, -.08, 0, ALU); box(2.0, 2.2, 2.5, 2.25, -.5, -.3, VIT); cartel()
def m12(): muro([(.15, .35, 2.85, 2.45)]); vitrina(.15, 2.85); cartel()
def m13(): muro([(.15, 0, 2.85, 2.5)]); persiana(.15, 0, 2.85, 2.5, ALU, .1); box(1.3, .02, 1.7, .1, -.05, 0, NEG); cartel()
def m14():
    muro([(.2, .8, 1.7, 2.3), (1.95, 0, 2.8, 2.3)]); vitrina(.2, 1.7, .8, 2.3); box(1.95, 0, 2.8, 2.3, -.14, -.1, VID); marco(1.95, 0, 2.8, 2.3, MAD, v=0, w=.09); box(1.95, 0, 2.8, .7, -.1, -.07, MAD)
    for i in range(12): box(i * .25, 2.35, i * .25 + .25, 2.75, 0, .55, TIN if i % 2 else BLA)
def m15():
    muro([(.35, 0, 2.65, 2.5)]); box(.35, 0, 2.65, 2.5, -.2, -.18, VCL); marco(.35, 0, 2.65, 2.5, ALU, v=2, z=(-.18, -.1)); box(1.05, 1, 1.1, 1.5, -.1, -.04, NEG); box(1.9, 1, 1.95, 1.5, -.1, -.04, NEG); box(.1, 2.62, 2.9, 2.75, 0, .6, HOR); box(0, 0, .35, 2.5, 0, .02, HOR); box(2.65, 0, 3, 2.5, 0, .02, HOR)
def m16(): muro([], LAD)
def m17(): ventana(.75, 1, 2.25, 2.25, LAD, per=.4)
def m18(): muro([(1, 0, 2, 2.15)], LAD); puerta(1, 2, 2.15); box(.9, 2.15, 2.1, 2.3, -.02, .04, HOR)
def m19(): muro([(.25, 0, 2.75, 2.35)], LAD); box(.25, 0, 2.75, 2.35, -.18, -.15, NEG); [box(.25 + k * .25, 0, .25 + k * .25 + .235, 2.35, -.14, -.1, MAD) for k in range(10)]; box(.2, 2.35, 2.8, 2.5, -.02, .03, HOR)
def m20(): muro([], PIE)
def m21(): ventana(1, .9, 2, 2.3, PIE, reja=True, fr=MAD); box(.85, 2.3, 2.15, 2.5, -.02, .05, HOR)
def m22():
    ventana(.95, .7, 2.05, 2.45, fr=MAD); [box(x, .7, x + .16, 2.5, 0, .06, MOL) for x in (.79, 2.05)]; box(.7, 2.5, 2.3, 2.62, 0, .12, MOL); box(.62, 2.62, 2.38, 2.68, 0, .18, MOL); rejas(.98, .73, 2.02, 1.4); zocalo(); box(0, 2.88, 3, 3, 0, .1, MOL)
def m23():
    muro([(.9, 0, 2.1, 2.55)]); puerta(.9, 2.1, 2.1); box(.9, 2.1, 2.1, 2.55, -.14, -.12, VID); marco(.9, 2.1, 2.1, 2.55, MAD, v=3); [box(x, 0, x + .18, 2.6, 0, .07, MOL) for x in (.72, 2.1)]; box(.6, 2.6, 2.4, 2.74, 0, .14, MOL); zocalo([(.7, 0, 2.3, 1)]); box(0, 2.88, 3, 3, 0, .1, MOL)
def m24(): box(-0, 0, 3, 3, -.1, 0, TIN)
def m25(): # baranda
    for i in range(25): box(i * .125 - .02, 0, i * .125 + .02, 2.9, 0, .03, TIN)
    box(0, 2.72, 3, 3, 0, .06, TIN); box(0, .12, 3, .35, 0, .05, TIN)
def rombos(p, w, m, z=.02):
    import math as M
    n = int(3 / p)
    for i in range(-n, n + 1): B.setdefault('_rombo' + m.name, []).append((OX, OY, i * p, w, 1, m.name)); B['_rombo' + m.name].append((OX, OY, i * p, w, -1, m.name))
def m26(): rombos(.3, .02, ALU); box(0, 2.94, 3, 3, 0, .05, ALU); box(0, 0, .05, 3, 0, .05, ALU); box(2.95, 0, 3, 3, 0, .05, ALU)
def m27(): [box(i * .25 - .012, 0, i * .25 + .012, 3, 0, .02, BLA) for i in range(13)]; [box(0, i * .25 - .012, 3, i * .25 + .012, 0, .02, BLA) for i in range(13)]
def m28():
    for i in range(15): box(i * .2 + .01, 0, i * .2 + .19, 2.85 + .1 * (i % 2), -.05, 0, MAD)
    box(0, .5, 3, .7, 0, .04, MAD); box(0, 2.2, 3, 2.4, 0, .04, MAD)
def m29():
    box(0, 0, 3, 3, -.3, -.2, VER)
    for i in range(2600): x, y, s = R.uniform(0, 2.95), R.uniform(0, 2.95), R.uniform(.03, .07); z = R.uniform(-.2, 0); box(x, y, x + s, y + s * .7, z, z + .01, VE2 if R.random() < .55 else VER)
def m30(): box(0, 0, 3, 3, -.1, -.04, TIO); [box(i * .2, 0, i * .2 + .1, 3, -.04, 0, TIN) for i in range(15)]
def m31(): # butacas vistas de frente: 6 por fila
    box(0, 0, 3, 3, -.5, -.4, HOR)
    for j in range(4):
        for i in range(6): x, y = i * .5 + .05, j * .75; box(x, y + .22, x + .4, y + .6, -.3, -.22, TIN); box(x, y + .16, x + .4, y + .24, -.3, -.02, TIN)
        box(0, j * .75, 3, j * .75 + .08, -.4, -.05, HOR)

for k in range(32):
    OX, OY = (k % 8) * 3, (3 - k // 8) * 3
    globals()['m%d' % k]()
for name, cajas in B.items():
    vs, fs = [], []
    if name.startswith('_rombo'):
        for ox, oy, d, w, s, mn in cajas: # tiras en diagonal recortadas al módulo
            for t in range(30):
                t0, t1 = t * .1, t * .1 + .1; y0, y1 = (t0 + d, t1 + d) if s > 0 else (3 - t0 - d, 3 - t1 - d)
                if min(y0, y1) < 0 or max(y0, y1) > 3: continue
                i = len(vs); vs += [(ox + t0, oy + y0 - w, .02), (ox + t1, oy + y1 - w, .02), (ox + t1, oy + y1 + w, .02), (ox + t0, oy + y0 + w, .02)]; fs.append((i, i + 1, i + 2, i + 3))
        name = cajas[0][5]
    else:
        for x0, y0, z0, x1, y1, z1 in cajas:
            i = len(vs); vs += [(x, y, z) for z in (z0, z1) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
            fs += [(i + 4, i + 5, i + 6, i + 7), (i, i + 1, i + 5, i + 4), (i + 1, i + 2, i + 6, i + 5), (i + 2, i + 3, i + 7, i + 6), (i + 3, i, i + 4, i + 7)]
    me = bpy.data.meshes.new(name); me.from_pydata(vs, [], fs); me.materials.append(bpy.data.materials[name]); S.collection.objects.link(bpy.data.objects.new(name, me))

cam = bpy.data.cameras.new('c'); cam.type = 'ORTHO'; cam.ortho_scale = 24; co = bpy.data.objects.new('c', cam); co.location = (12, 6, 10); S.collection.objects.link(co); S.camera = co
sun = bpy.data.lights.new('s', 'SUN'); sun.energy = 1.45; sun.angle = .3; so = bpy.data.objects.new('s', sun); so.rotation_euler = (-.75, -.35, 0); S.collection.objects.link(so)
W = bpy.data.worlds.new('w'); W.use_nodes = True; W.node_tree.nodes['Background'].inputs[0].default_value = (.9, .95, 1, 1); W.node_tree.nodes['Background'].inputs[1].default_value = .5; S.world = W
S.render.engine = 'CYCLES'; S.cycles.samples = SPP; S.cycles.use_denoising = True; S.cycles.max_bounces = 4; S.render.threads_mode = 'FIXED'; S.render.threads = 3
S.view_settings.view_transform = 'Standard'; S.render.resolution_x, S.render.resolution_y = PX * 8, PX * 4; S.render.image_settings.file_format = 'PNG'; S.render.film_transparent = True; S.render.image_settings.color_mode = 'RGBA'
S.render.filepath = OUT; bpy.ops.render.render(write_still=True)
# segunda pasada: la máscara
for m in bpy.data.materials:
    n, l = m.node_tree.nodes, m.node_tree.links; n.clear(); e = n.new('ShaderNodeEmission'); v = MASK[m.name]; e.inputs[0].default_value = (v, v, v, 1); o = n.new('ShaderNodeOutputMaterial'); l.new(e.outputs[0], o.inputs[0])
W.node_tree.nodes['Background'].inputs[1].default_value = 0; sun.energy = 0; S.cycles.samples = 4; S.cycles.use_denoising = False; S.view_settings.view_transform = 'Raw'
S.render.filepath = OUT[:-4] + '_mask.png'; bpy.ops.render.render(write_still=True)
def leer(f): i = bpy.data.images.load(f); i.colorspace_settings.name = 'Non-Color'; p = np.empty(len(i.pixels), 'f'); i.pixels.foreach_get(p); return i, p.reshape(-1, 4)
i, c = leer(OUT); j, k = leer(OUT[:-4] + '_mask.png')
c[:, 3] = np.where(k[:, 3] < .35, 0, np.where(k[:, 0] < .75, .5, 1))
col = c.reshape(PX * 4, PX * 8, 4); f = col[..., 3] == 0 # en los agujeros, el color del borde: las rejas no hacen halo negro
if f.any():
    med = col[~f][:, :3].mean(0)
    for r in range(4):
        for q in range(8): t = col[r * PX:(r + 1) * PX, q * PX:(q + 1) * PX]; g = t[..., 3] == 0; t[g, :3] = t[~g][:, :3].mean(0) if g.any() and (~g).any() else med
i.alpha_mode = 'STRAIGHT'; o = bpy.data.images.new('o', PX * 8, PX * 4, alpha=True); o.colorspace_settings.name = 'Non-Color'; o.alpha_mode = 'STRAIGHT'; o.pixels.foreach_set(col.reshape(-1)); o.filepath_raw = OUT; o.file_format = 'PNG'; o.save()
os.remove(OUT[:-4] + '_mask.png'); print('LISTO')
