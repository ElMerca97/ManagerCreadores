# Genera Maldonado a escala 1:1 desde mapa.json (OpenStreetMap): ciudad.bin, choques, minimapa, calles y lugares.
#   blender -b -P ciudad.py -- <carpeta de MiJuego (modelos libres)> <salida> [laminas]
import sys, bpy
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from base import *
import modelos as Mo
from mathutils.geometry import delaunay_2d_cdt
from mathutils import Vector
arg = sys.argv[sys.argv.index('--') + 1:]; MJ, OUT = arg[0], arg[1] + '/'
D = json.load(open(AQUI + '/mapa.json', encoding='utf8'))
WAYS = [dict(id=w['id'], t=w['t'], n=w.get('n'), p=[xy(p) for p in w['p']]) for w in D['ways']]
NODOS = [dict(t=n['t'], id=n['id'], p=xy(n['p'])) for n in D['nodes']]
dentro = lambda x, y, m=0: X0 + m < x < X0 + W - m and Y0 + m < y < Y0 + H - m
WAYS = [w for w in WAYS if any(dentro(*p, -60) for p in w['p'])]; NODOS = [n for n in NODOS if dentro(*n['p'], 5)]

# ---------- carteles: nombres de calles (256 x 32) y rótulos (408 x 52) en una lámina de 2048
RUBRO = {'clothes': 'MODA Y ROPA', 'hairdresser': 'BARBERÍA', 'car_repair': 'TALLER MECÁNICO', 'bakery': 'PANADERÍA', 'convenience': 'ALMACÉN', 'trade': 'BARRACA', 'yes': 'COMERCIO', 'hardware': 'FERRETERÍA', 'supermarket': 'SUPERMERCADO', 'food': 'ROTISERÍA', 'kiosk': 'KIOSCO 24 H',
    'butcher': 'CARNICERÍA', 'stationery': 'PAPELERÍA', 'furniture': 'MUEBLERÍA', 'car': 'AUTOMOTORA', 'car_parts': 'REPUESTOS', 'motorcycle': 'MOTOS', 'electronics': 'ELECTRÓNICA', 'shoes': 'ZAPATERÍA', 'optician': 'ÓPTICA', 'pet': 'MASCOTAS', 'mobile_phone': 'CELULARES', 'laundry': 'LAVADERO',
    'garden_centre': 'VIVERO', 'computer': 'COMPUTACIÓN', 'jewelry': 'JOYERÍA', 'books': 'LIBRERÍA', 'toys': 'JUGUETERÍA', 'greengrocer': 'FRUTAS Y VERDURAS', 'tyres': 'GOMERÍA', 'variety_store': 'BAZAR', 'gift': 'REGALOS', 'bicycle': 'BICICLETERÍA', 'florist': 'FLORERÍA', 'outdoor': 'CASA DE DEPORTES', 'sports': 'CASA DE DEPORTES',
    'restaurant': 'RESTAURANTE', 'pharmacy': 'FARMACIA', 'fast_food': 'CHIVITERÍA', 'bar': 'BAR', 'pub': 'BAR', 'cafe': 'CAFETERÍA', 'ice_cream': 'HELADERÍA', 'bureau_de_change': 'CAMBIO', 'bank': 'BANCO', 'veterinary': 'VETERINARIA', 'dentist': 'DENTISTA', 'fuel': 'ESTACIÓN DE SERVICIO', 'car_wash': 'LAVADERO DE AUTOS',
    'post_office': 'CORREO', 'theatre': 'TEATRO', 'clinic': 'POLICLÍNICA', 'hospital': 'HOSPITAL', 'school': 'ESCUELA', 'kindergarten': 'JARDÍN DE INFANTES', 'police': 'POLICÍA', 'townhall': 'INTENDENCIA', 'courthouse': 'JUZGADO', 'university': 'UNIVERSIDAD', 'college': 'INSTITUTO', 'place_of_worship': 'IGLESIA', 'hotel': 'HOTEL', 'museum': 'MUSEO', 'mall': 'SHOPPING',
    'community_centre': 'CENTRO COMUNAL', 'fitness_centre': 'GIMNASIO', 'sports_centre': 'CLUB DEPORTIVO', 'fire_station': 'BOMBEROS'}
EXTRA = ['ESTADIO DOMINGO BURGUEÑO', 'MI CASA', 'CAMPUS MUNICIPAL', 'CANCHA DE BARRIO', 'CATEDRAL', 'TORRE DEL VIGÍA', 'CUARTEL DE DRAGONES']
ROT = sorted(set(RUBRO.values())) + EXTRA
CALLES = sorted({w['t']['name'] for w in WAYS if w['t'].get('highway') and w['t'].get('name') and any(dentro(*p) for p in w['p'])})
CELDA = {}
for i, n in enumerate(ROT): CELDA[n] = (i % 5 * 408, i // 5 * 52, 408, 52)
Y1 = -(-len(ROT) // 5) * 52
for i, n in enumerate(('pare', 'ceda', 'parada_cartel')): CELDA[n] = (i * 128, Y1, 128, 128)
Y2 = Y1 + 128
for i, n in enumerate(CALLES): CELDA['c:' + n] = (i % 8 * 256, Y2 + i // 8 * 32, 256, 32)
assert Y2 + -(-len(CALLES) // 8) * 32 <= 2048, len(CALLES)
json.dump(CELDA, open(AQUI + '/carteles.json', 'w', encoding='utf8'), ensure_ascii=False)
def CEL(k): x, y, w, h = CELDA[k]; return ((x + 1.5) / 2048, (y + 1.5) / 2048, (x + w - 1.5) / 2048, (y + h - 1.5) / 2048)
Mo.CEL = CEL; Mo.arboles(MJ); Mo.autos(MJ); Mo.varios()
if 'laminas' in arg: Mo.lamina_arboles(MJ, OUT + 'arboles.png'); Mo.lamina_autos(MJ, OUT + 'autos.png')

# ---------- cuadras
CHU = {}
def chunk(x, y): return CHU.setdefault((min(NX - 1, max(0, int((x - X0) // C))), min(NY - 1, max(0, int((y - Y0) // C)))), (Malla(), []))
def pon(n, x, y, z=ALTO, ang=0.0, esc=1.0, t=0): chunk(x, y)[1].append((Mo.NOMBRE[n], x, y, z, ang, esc, t))
choque = Raster(.5) # 1 asfalto, 2 bajo (no se pasa), 4 pared
ocu = Raster(1) # 1 calle, 2 vereda, 4 predio reservado, 8 edificio, 16 senda
def bajo(p): choque.bits(p, 2)
def pared(p): choque.bits(p, 4)

# ---------- calles
ANCHO = {'primary': 10, 'secondary': 9.5, 'tertiary': 9, 'residential': 7.6, 'unclassified': 7.5, 'living_street': 6, 'secondary_link': 5.5, 'tertiary_link': 5.5, 'primary_link': 5.5, 'service': 5, 'pedestrian': 6, 'footway': 1.8, 'cycleway': 2.4, 'path': 1.4, 'steps': 2, 'track': 3}
POLI = [] # (prioridad, material, tinte, polígono)
P_ASF, P_VER, P_CANCHA, P_SENDA, P_PLAZA, P_PASTO, P_CEM = 9, 8, 7, 6, 5, 3, 2
VIAS, grado = [], {}
for w in WAYS:
    h = w['t'].get('highway')
    if h not in ANCHO or w['t'].get('area') == 'yes' or w['t'].get('tunnel') == 'building_passage': continue
    a = ANCHO[h]; auto = a >= 5 and h != 'pedestrian'
    if h in ('secondary', 'tertiary') and w['t'].get('oneway') == 'yes': a = 7.4
    if h == 'service' and w['t'].get('service') in ('driveway', 'alley'): a = 3.6
    v = dict(id=w['id'], h=h, a=a, ver=2.6 if auto and h != 'service' else 0, nom=w['t'].get('name', ''), uni=w['t'].get('oneway') == 'yes' or w['t'].get('junction') == 'roundabout', rot=w['t'].get('junction') == 'roundabout', p=w['p'], n=w['n'], auto=auto)
    VIAS.append(v)
    if auto:
        for i, n in enumerate(v['n']): grado.setdefault(n, []).append((v, i))
def tira(a, b, w):
    d = math.dist(a, b)
    if d < .01: return None
    nx, ny = -(b[1] - a[1]) / d * w, (b[0] - a[0]) / d * w; return [(a[0] - nx, a[1] - ny), (b[0] - nx, b[1] - ny), (b[0] + nx, b[1] + ny), (a[0] + nx, a[1] + ny)]
TIERRA = hexa('b8a88a')
for v in VIAS:
    w = v['a'] / 2; pts = v['p']
    pr, m, t = (P_ASF, ASF, 0) if v['auto'] else (P_SENDA, CEM, hexa('e6dfcf') if v['h'] != 'path' else hexa('c9b48c'))
    for i in range(1, len(pts)):
        for ww, p2, m2, t2 in ((w, pr, m, t), *([(w + v['ver'], P_VER, VER, 0)] if v['ver'] else [])):
            q = tira(pts[i - 1], pts[i], ww)
            if q: POLI.append((p2, m2, t2, q))
    for i, p in enumerate(pts):
        if 0 < i < len(pts) - 1:
            a = math.atan2(p[1] - pts[i - 1][1], p[0] - pts[i - 1][0]) - math.atan2(pts[i + 1][1] - p[1], pts[i + 1][0] - p[0])
            if abs(math.sin(a / 2)) < .03 and len(grado.get(v['n'][i], [])) < 2: continue
        POLI.append((pr, m, t, disco(*p, w, 12)))
        if v['ver']: POLI.append((P_VER, VER, 0, disco(*p, w + v['ver'], 12)))
# esquinas: cordón redondeado y datos de cada cruce
CRUCE = {}
for n, l in grado.items():
    br = []
    for v, i in l:
        for j in (i - 1, i + 1):
            if 0 <= j < len(v['p']) and math.dist(v['p'][i], v['p'][j]) > .5: br.append((math.atan2(v['p'][j][1] - v['p'][i][1], v['p'][j][0] - v['p'][i][0]), v))
    if len(br) < 3: continue
    br.sort(key=lambda b: b[0]); o = l[0][0]['p'][l[0][1]]; CRUCE[n] = (o, br)
    for k in range(len(br)):
        (a, va), (b, vb) = br[k], br[(k + 1) % len(br)]; g = (b - a) % (2 * math.pi)
        if not .5 < g < 2.6: continue
        wa, wb = va['a'] / 2, vb['a'] / 2; s = math.sin(g); P = (o[0] + (wa * math.cos(b) + wb * math.cos(a)) / s, o[1] + (wa * math.sin(b) + wb * math.sin(a)) / s); r = 4.5 if va['ver'] and vb['ver'] else 3
        A, B = (P[0] + r * math.cos(a), P[1] + r * math.sin(a)), (P[0] + r * math.cos(b), P[1] + r * math.sin(b))
        cur = [((1 - t) ** 2 * A[0] + 2 * t * (1 - t) * P[0] + t * t * B[0], (1 - t) ** 2 * A[1] + 2 * t * (1 - t) * P[1] + t * t * B[1]) for t in (0, .25, .5, .75, 1)]; POLI.append((P_ASF, ASF, 0, limpio([P, *cur])))

# ---------- terrenos: plazas, parques, agua, estacionamientos, canchas
PASTO, PASTO2, SECO = hexa('ffffff'), hexa('d8f0b8'), hexa('fff0c8')
CANCHAS, EDIF, PARQUES = [], [], []
for w in WAYS:
    t, p = w['t'], w['p']; cerrado = w['p'][0] == w['p'][-1] and len(p) > 3
    if t.get('waterway') and not t.get('tunnel'):
        for i in range(1, len(p)):
            q = tira(p[i - 1], p[i], 1.6)
            if q: POLI.append((P_PASTO + 1, CEM, hexa('4d6a63'), q)); ocu.bits(tira(p[i - 1], p[i], 3), 4)
    if t.get('barrier') in ('wall', 'fence') and not cerrado: pass
    if not cerrado: continue
    q = limpio(p)
    if len(q) < 3: continue
    if t.get('building') and t['building'] != 'no' and t.get('leisure') != 'stadium': EDIF.append((w['id'], t, q)); continue
    l = t.get('leisure')
    if l == 'stadium': EST = q; ocu.bits(q, 4); continue
    if l == 'pitch': CANCHAS.append((w['id'], t, q)); ocu.bits(q, 4); continue
    if t.get('amenity') == 'parking': POLI.append((P_ASF, ASF, 0, q)); ocu.bits(q, 1); continue
    if w['id'] == 181384869 or t.get('highway') == 'pedestrian' or t.get('name') == 'Plaza Torre del Vigia': POLI.append((P_PLAZA, VER, 0, q)); ocu.bits(q, 4); PARQUES.append((w, q)); continue
    if l in ('park', 'dog_park', 'playground', 'garden') or t.get('landuse') in ('grass', 'recreation_ground', 'forest', 'village_green', 'cemetery') or t.get('natural') in ('wood', 'grassland', 'scrub'):
        POLI.append((P_PASTO, PAS, PASTO2 if l == 'park' else PASTO, q)); ocu.bits(q, 4); PARQUES.append((w, q))
    if t.get('natural') == 'water': POLI.append((P_PASTO + 1, CEM, hexa('4f7f8c'), q)); ocu.bits(q, 4); bajo(q)
    if t.get('landuse') == 'greenhouse_horticulture' or t.get('amenity') in ('school', 'university', 'college', 'hospital'): ocu.bits(q, 4)
for _, _, _, q in [z for z in POLI if z[0] == P_ASF]: ocu.bits(q, 1); choque.bits(q, 1)
for _, _, _, q in [z for z in POLI if z[0] == P_VER]: ocu.bits(q, 2)
for _, _, _, q in [z for z in POLI if z[0] == P_SENDA]: ocu.bits(q, 16)
POLI.append((P_CEM, CEM, 0, disco(-20, 40, 430, 40))) # el centro no tiene pasto entre las casas
from casas import *
import casas; casas.iniciar(globals())
casas.edificios(); casas.canchas(); casas.estadio(); casas.comercios(); casas.sedes(); casas.hogar(); casas.relleno(); casas.calle(); casas.parques(); casas.lugares()

# ---------- piso: cada cuadra se triangula con todos los polígonos juntos y cada triángulo se queda con el de más prioridad
import time; print('piso', len(POLI), 's', round(time.process_time()), flush=True)
def dentro_de(q, X, Y): # par-impar, para muchos puntos a la vez
    r = np.zeros(len(X), bool)
    for (xa, ya), (xb, yb) in zip([q[-1], *q[:-1]], q):
        if ya != yb: r ^= ((ya > Y) != (yb > Y)) & (X < xa + (Y - ya) * (xb - xa) / (yb - ya))
    return r
cajas = [(min(p[0] for p in z[3]), min(p[1] for p in z[3]), max(p[0] for p in z[3]), max(p[1] for p in z[3])) for z in POLI]; tris = 0
for cj in range(NY):
    print('fila', cj, 's', round(time.process_time(), 1), flush=True)
    for ci in range(NX):
        ox, oy = X0 + ci * C, Y0 + cj * C; l = [i for i, b in enumerate(cajas) if b[2] > ox and b[0] < ox + C and b[3] > oy and b[1] < oy + C]
        V, F = [Vector(v) for v in ((0, 0), (C, 0), (C, C), (0, C))], [[0, 1, 2, 3]]
        for i in l: k = len(V); q = POLI[i][3]; V += [Vector((x - ox, y - oy)) for x, y in q]; F.append(list(range(k, k + len(q))))
        v, _, f, _, _, _ = delaunay_2d_cdt(V, [], F, 0, 1e-3); m = chunk(ox + 1, oy + 1)[0]; borde = {}; grupos = {}
        f = [t for t in f if len(t) == 3]; X, Y = (np.array([sum(v[i][e] for i in t) / 3 for t in f]) for e in (0, 1)); de = np.full(len(f), -1)
        for i in sorted(l, key=lambda i: (POLI[i][0], i)): de[dentro_de([(x - ox, y - oy) for x, y in POLI[i][3]], X, Y)] = i # por el centro del triángulo: la lista de caras de origen que da Blender viene mal en algunas cuadras
        for t, x, y, g in zip(f, X, Y, de):
            if not (0 < x < C and 0 < y < C): continue
            mat, tin = (POLI[g][1], POLI[g][2]) if g >= 0 else (PAS, SECO)
            alto = 0 if mat == ASF else ALTO; grupos.setdefault((mat, tin), []).append(t)
            for k in range(3): borde[(t[k], t[(k + 1) % 3])] = alto
        for (mat, tin), ts in grupos.items():
            us = sorted({i for t in ts for i in t}); ix = {i: k for k, i in enumerate(us)}; g = TILE[mat]; z = 0 if mat == ASF else ALTO; tris += len(ts)
            m.add(mat, [(v[i].x + ox, v[i].y + oy, z) for i in us], [(0, 0, 1)] * len(us), [((v[i].x + ox - X0) / g, -(v[i].y + oy - Y0) / g) for i in us], tin, [ix[i] for t in ts for i in t])
        for (a, b), z in borde.items(): # cordón
            if z == 0 and borde.get((b, a), 0) > 0:
                p, q = v[b], v[a]; p, q = (p.x + ox, p.y + oy), (q.x + ox, q.y + oy); m.liso([(*p, 0), (*q, 0), (*q, ALTO), (*p, ALTO)], hexa('b9b6ae'))
print('triángulos de piso', tris, flush=True)

# ---------- archivo
def bloque(m, ox, oy):
    o = [struct.pack('<B', len(m.m))]
    for mat, d in sorted(m.m.items()): v, nv, i, ni, g = bytes_malla(d, mat, ox, oy); o.append(struct.pack('<BBII', mat, g, nv, ni) + v + i); S[mat] = S.get(mat, 0) + ni // 3
    return b''.join(o)
S = {}
with open(OUT + 'ciudad.bin', 'wb') as f:
    f.write(struct.pack('<4sIffiiii', b'CDAD', 1, X0, Y0, C, NX, NY, len(Mo.LIB)))
    for (ce, le), nom in zip(Mo.LIB, Mo.NOMBRE):
        f.write(nom.encode().ljust(16, b'\0') + struct.pack('<BB', le is not None, le is ce) + bloque(ce, 0, 0))
        if le is not None and le is not ce: f.write(bloque(le, 0, 0))
    pos = f.tell(); f.write(bytes(8 * NX * NY)); tabla = []
    for j in range(NY):
        for i in range(NX):
            m, cop = CHU.get((i, j), (Malla(), [])); ox, oy = X0 + i * C, Y0 + j * C; tabla.append(f.tell())
            b = bloque(m, ox, oy) + struct.pack('<I', len(cop)) + b''.join(struct.pack('<BBhhhHH', n, min(255, max(1, round(e * 100))), round((x - ox) * 100), round((y - oy) * 100), round(z * 100), round(a % (2 * math.pi) / (2 * math.pi) * 65535), t) for n, x, y, z, a, e, t in cop); f.write(b); tabla.append(len(b))
    f.seek(pos); f.write(struct.pack('<%dI' % len(tabla), *tabla))
a = choque.a; q = np.where(a & 4, 3, np.where(a & 2, 2, np.where(a & 1, 1, 0))).astype(np.uint8).reshape(-1, 4); (q[:, 0] | q[:, 1] << 2 | q[:, 2] << 4 | q[:, 3] << 6).tofile(OUT + 'choques.bin')
with open(OUT + 'calles.txt', 'w', encoding='utf8') as f:
    for v in VIAS:
        if v['auto'] and (v['h'] != 'service' or v['nom']): f.write('%s|%d|%d|%.1f|%s\n' % (v['nom'], v['uni'], v['h'] == 'service', v['a'], ' '.join('%d,%.1f,%.1f' % (n, *p) for n, p in zip(v['n'], v['p']))))
# minimapa: 1 px = 1.5 m
from casas import MINI
mapa = np.zeros((*ocu.a.shape, 3), 'f') + [.80, .85, .72]; o = ocu.a; d = np.hypot(*np.meshgrid(np.arange(W) + X0 + 20, np.arange(H) + Y0 - 40)); mapa[d < 430] = [.87, .85, .80]
r = Raster(1)
for w, q in PARQUES: r.bits(q, 1)
for _, _, q in CANCHAS: r.bits(q, 2)
mapa[(r.a & 1) > 0] = [.62, .80, .52]; mapa[(r.a & 2) > 0] = [.36, .66, .36]; mapa[(o & 16) > 0] = [.90, .87, .78]; mapa[(o & 2) > 0] = [.90, .89, .86]; mapa[(o & 8) > 0] = [.70, .66, .62]; mapa[(o & 1) > 0] = [1, 1, 1]
for v in VIAS:
    if v['h'] == 'secondary':
        for i in range(1, len(v['p'])):
            q = tira(v['p'][i - 1], v['p'][i], v['a'] / 2)
            z = q and ocu.mascara(q)
            if z: mapa[z[0], z[1]][z[2]] = [.98, .85, .45]
h2, w2 = int(H / 1.5), int(W / 1.5); yy, xx = np.minimum((np.arange(h2) * 1.5).astype(int), H - 1), np.minimum((np.arange(w2) * 1.5).astype(int), W - 1); Q = (mapa[yy][:, xx] + mapa[np.minimum(yy + 1, H - 1)][:, xx] + mapa[yy][:, np.minimum(xx + 1, W - 1)]) / 3
Mo.guardar(np.dstack([Q, np.ones((h2, w2))])[::-1], OUT + 'mapa.png')
print('CIUDAD', {k: v for k, v in sorted(S.items())}, 'tamaño', round(os.path.getsize(OUT + 'ciudad.bin') / 1e6, 1), 'MB; copias', sum(len(c[1]) for c in CHU.values()), flush=True)
