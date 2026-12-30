# Base del generador: mapa en metros, rasters, mallas por cuadra y modelos sueltos (faroles, autos, árboles...).
import json, math, os, struct, random
import numpy as np
AQUI = os.path.dirname(os.path.abspath(__file__))
LON0, LAT0, KX, KY = -54.9582, -34.9087655, 91303.0, 110950.0 # origen: centro de la plaza San Fernando
C, X0, Y0, NX, NY = 120, -960, -1080, 26, 17 # cuadras de 120 m
W, H = NX * C, NY * C
ASF, VER, PAS, CEM, TEJ, FAC, CAR, ARB, AUT, SED = range(10) # materiales, en el orden de src/ciudad/ciudad.cpp
TILE = {ASF: 6.0, VER: 4.0, PAS: 5.0, CEM: 4.0, TEJ: 3.0}
UVS = [512, 512, 512, 512, 512, 16384, 16384, 16384, 16384, 16384]
R = random.Random(1757) # año de la fundación de Maldonado
ALTO = .15 # la vereda sobre el asfalto

def xy(p): return ((p[0] - LON0) * KX, (p[1] - LAT0) * KY)
def tinte(r, g, b): # 565; 0 = sin teñir, 1 = lo pone cada copia
    v = (min(31, max(0, round(r * 31))) << 11) | (min(63, max(0, round(g * 63))) << 5) | min(31, max(0, round(b * 31)))
    return max(2, v)
def hexa(s): return tinte(*[int(s[i:i + 2], 16) / 255 for i in (0, 2, 4)])
BLANCO, GRIS, NEGRO = hexa('f4f3ee'), hexa('8c8f92'), hexa('26282b')

# ---------- mallas
class Malla:
    def __init__(s): s.m = {}
    def add(s, mat, V, N, UV, T, I):
        d = s.m.setdefault(mat, [[], [], [], [], [], 0]); d[0].extend(V); d[1].extend(N); d[2].extend(UV); d[3].extend([T] * len(V) if isinstance(T, int) else T); d[4].extend(i + d[5] for i in I); d[5] += len(V)
    def quad(s, mat, p, uv, t=0, n=None): # p en sentido antihorario visto de afuera
        if n is None:
            a, b = [p[1][i] - p[0][i] for i in range(3)], [p[3][i] - p[0][i] for i in range(3)]; n = (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]); l = math.sqrt(sum(v * v for v in n)) or 1; n = tuple(v / l for v in n)
        s.add(mat, p, [n] * 4, uv, t, (0, 1, 2, 0, 2, 3))
    def celda(s, p, k, t=0, a=(0, 0, 1, 1), dos=False): # celda k de la lámina de fachadas; a = trozo (x0, y0 desde abajo, x1, y1)
        e = .004; cx, cy = k % 8, k // 8; f = lambda u, v: ((cx + min(1 - e, max(e, u))) / 8, (cy + 1 - min(1 - e, max(e, v))) / 4)
        uv = [f(a[0], a[1]), f(a[2], a[1]), f(a[2], a[3]), f(a[0], a[3])]; s.quad(FAC, p, uv, t)
        if dos: s.quad(FAC, [p[1], p[0], p[3], p[2]], [uv[1], uv[0], uv[3], uv[2]], t)
    def liso(s, p, t): s.celda(p, 24, t, (.4, .4, .6, .6))
    def tri(s, p, t):
        q = [*p, p[2]]; s.celda(q, 24, t, (.4, .4, .6, .6))
    def caja(s, c, t, ang=0.0, abajo=False, o=(0, 0)): # c = x0, y0, z0, x1, y1, z1; girada ang alrededor de o
        ca, sa = math.cos(ang), math.sin(ang); P = lambda x, y, z: (o[0] + x * ca - y * sa, o[1] + x * sa + y * ca, z); x0, y0, z0, x1, y1, z1 = c
        s.liso([P(x0, y0, z0), P(x1, y0, z0), P(x1, y0, z1), P(x0, y0, z1)], t); s.liso([P(x1, y0, z0), P(x1, y1, z0), P(x1, y1, z1), P(x1, y0, z1)], t)
        s.liso([P(x1, y1, z0), P(x0, y1, z0), P(x0, y1, z1), P(x1, y1, z1)], t); s.liso([P(x0, y1, z0), P(x0, y0, z0), P(x0, y0, z1), P(x0, y1, z1)], t); s.liso([P(x0, y0, z1), P(x1, y0, z1), P(x1, y1, z1), P(x0, y1, z1)], t)
        if abajo: s.liso([P(x0, y1, z0), P(x1, y1, z0), P(x1, y0, z0), P(x0, y0, z0)], t)
    def tubo(s, a, b, r, t, n=6, r2=None, tapa=True): # cilindro o cono de a hasta b
        a, b = np.array(a, float), np.array(b, float); d = b - a; d /= np.linalg.norm(d); u = np.cross(d, (0, 0, 1) if abs(d[2]) < .9 else (1, 0, 0)); u /= np.linalg.norm(u); v = np.cross(d, u); r2 = r if r2 is None else r2
        V, N, I = [], [], []; e = ((.5) / 8, (3.5) / 4)
        for i in range(n):
            q = 2 * math.pi * i / n; w = u * math.cos(q) + v * math.sin(q); V += [tuple(a + w * r), tuple(b + w * r2)]; N += [tuple(w)] * 2; j = (i + 1) % n; I += [2 * i, 2 * j, 2 * j + 1, 2 * i, 2 * j + 1, 2 * i + 1]
        if tapa: k = len(V); V += [tuple(b + (u * math.cos(2 * math.pi * i / n) + v * math.sin(2 * math.pi * i / n)) * r2) for i in range(n)]; N += [tuple(d)] * n; [I.extend((k, k + i, k + i + 1)) for i in range(1, n - 1)]
        s.add(FAC, V, N, [e] * len(V), t, I)
    def piso(s, mat, p, z, t=0, uv=None): # cuadrilátero horizontal con la textura en coordenadas del mundo
        q = [(*v[:2], z) for v in p]; g = TILE.get(mat, 1); s.quad(mat, q, uv or [((x - X0) / g, -(y - Y0) / g) for x, y, _ in q], t, (0, 0, 1))

def bytes_malla(d, mat, ox=0.0, oy=0.0): # 16 bytes por vértice: posición en cm, normal, uv y tinte
    V, N, U, T, I, n = d; V = np.array(V, 'f8'); V[:, 0] -= ox; V[:, 1] -= oy; U = np.array(U, 'f8')
    if mat in TILE and mat != TEJ and (ox or oy): g = TILE[mat]; U -= [round((ox - X0) / g), -round((oy - Y0) / g)] # el dibujo se repite: se corre a la cuadra para que entre en 16 bits
    a = np.zeros(n, dtype=[('p', '<i2', 3), ('n', 'i1', 3), ('x', 'i1'), ('u', '<i2', 2), ('t', '<u2')]); lim = 32767
    a['p'] = np.clip(np.round(V * 100), -lim, lim); a['n'] = np.round(np.array(N) * 127); a['u'] = np.clip(np.round(U * UVS[mat]), -lim, lim); a['t'] = T
    u, inv = np.unique(a, return_inverse=True); return u.tobytes(), len(u), inv.reshape(-1)[np.array(I)].astype('<u2' if len(u) < 65536 else '<u4').tobytes(), len(I), len(u) >= 65536

# ---------- rasters
class Raster:
    def __init__(s, paso): s.k = 1 / paso; s.a = np.zeros((int(H * s.k), int(W * s.k)), np.uint8)
    def mascara(s, p):
        p = np.array(p, float); x, y = (p[:, 0] - X0) * s.k, (p[:, 1] - Y0) * s.k; h, w = s.a.shape
        x0, x1, y0, y1 = max(0, int(x.min())), min(w, int(x.max()) + 1), max(0, int(y.min())), min(h, int(y.max()) + 1)
        if x0 >= x1 or y0 >= y1: return None
        gx, gy = np.arange(x0, x1) + .5, np.arange(y0, y1) + .5; m = np.zeros((y1 - y0, x1 - x0), bool)
        for i in range(len(x)):
            xa, ya, xb, yb = x[i - 1], y[i - 1], x[i], y[i]
            if ya == yb: continue
            f = (gy >= min(ya, yb)) & (gy < max(ya, yb))
            if f.any(): m[f] ^= gx[None, :] < (xa + (gy[f] - ya) * (xb - xa) / (yb - ya))[:, None]
        return slice(y0, y1), slice(x0, x1), m
    def pone(s, p, v, cond=None):
        r = s.mascara(p)
        if r: b = s.a[r[0], r[1]]; m = r[2] if cond is None else r[2] & cond(b); b[m] = v
    def bits(s, p, v):
        r = s.mascara(p)
        if r: b = s.a[r[0], r[1]]; b[r[2]] |= v
    def toca(s, p, mk=255):
        r = s.mascara(p); return r is None or bool((s.a[r[0], r[1]][r[2]] & mk).any())
    def en(s, x, y):
        i, j = int((y - Y0) * s.k), int((x - X0) * s.k); return int(s.a[i, j]) if 0 <= i < s.a.shape[0] and 0 <= j < s.a.shape[1] else 255

def rect(cx, cy, ang, w, h): # centro, dirección del ancho
    c, s = math.cos(ang), math.sin(ang); return [(cx + x * c - y * s, cy + x * s + y * c) for x, y in ((-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2))]
def area(p): return sum(p[i - 1][0] * p[i][1] - p[i][0] * p[i - 1][1] for i in range(len(p))) / 2
def limpio(p): # sin el punto repetido, sin puntos en línea y antihorario
    p = p[:-1] if math.dist(p[0], p[-1]) < .01 else p[:]; q = []
    for i in range(len(p)):
        a, b, c = p[i - 1], p[i], p[(i + 1) % len(p)]
        if math.dist(a, b) < .05: continue
        if abs((b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0])) > .02 * math.dist(a, b) * max(.01, math.dist(b, c)): q.append(b)
    return q if area(q) > 0 else q[::-1]
def disco(x, y, r, n=10): return [(x + r * math.cos(2 * math.pi * i / n), y + r * math.sin(2 * math.pi * i / n)) for i in range(n)]
def caja_min(p): # rectángulo que mejor lo encierra: cx, cy, ang (del lado largo), largo, ancho
    q = np.array(p); mejor = None
    for i in range(len(p)):
        d = q[i] - q[i - 1]; a = math.atan2(d[1], d[0]); c, s = math.cos(a), math.sin(a); r = q @ np.array([[c, -s], [s, c]]); lo, hi = r.min(0), r.max(0); w = hi - lo
        if mejor is None or w[0] * w[1] < mejor[0]: m = (lo + hi) / 2; mejor = (w[0] * w[1], m[0] * c - m[1] * s, m[0] * s + m[1] * c, a, w[0], w[1])
    _, x, y, a, w, h = mejor; return (x, y, a, w, h) if w >= h else (x, y, a + math.pi / 2, h, w)

def glb(f): # primitivas de un .glb: nodo, material, atributos y triángulos
    b = open(f, 'rb').read(); l = struct.unpack_from('<I', b, 12)[0]; j = json.loads(b[20:20 + l]); o = 28 + l; T = {5126: '<f4', 5121: 'u1', 5123: '<u2', 5125: '<u4'}; Q = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}
    def ac(i): a = j['accessors'][i]; v = j['bufferViews'][a['bufferView']]; return np.frombuffer(b, T[a['componentType']], a['count'] * Q[a['type']], o + v.get('byteOffset', 0) + a.get('byteOffset', 0)).reshape(a['count'], -1)
    for n in j['nodes']:
        if 'mesh' in n:
            for p in j['meshes'][n['mesh']]['primitives']: yield n['name'], j['materials'][p['material']]['name'] if 'material' in p else '', {k: ac(v) for k, v in p['attributes'].items()}, ac(p['indices']).reshape(-1), n.get('translation', [0, 0, 0])
