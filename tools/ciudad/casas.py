# Casas, edificios, comercios, canchas, estadio, plazas y todo lo que va en la vereda.
from base import *
import sqlite3
def iniciar(g): globals().update({k: v for k, v in g.items() if not k.startswith('__')}); indice(); TIPO.update({**{RUBRO[k]: 'comida' for k in COMIDA}, 'CASA DE DEPORTES': 'deportes', 'BARBERÍA': 'barberia', 'GIMNASIO': 'gimnasio', 'AUTOMOTORA': 'vehiculos'})
LUG, MINI = [], [] # lugares donde se puede entrar: tipo, x, y, hacia dónde mira la puerta, nombre
MUROS = [hexa(c) for c in 'f3efe4 f3efe4 efe6d2 e9dcc0 f6f4ef f6f4ef e8d3b0 dcc7a0 e3c9b4 d9e2e4 c9d6da dfe6d3 e6d9e0 d8a98a c98d6b e7c66f b9c4b0 cfd3d6 f0d9c8 a9bccb'.split()]
TECHOS = [hexa(c) for c in 'ffffff d9d5cc c9b3a6 b85f48 a9adb0 e8e4da'.split()]
OSC, ROJO = hexa('3a3d40'), hexa('a5503c')

SEG = {}
def indice():
    for v in VIAS:
        if v['auto'] and v['ver']:
            for i in range(1, len(v['p'])):
                a, b = v['p'][i - 1], v['p'][i]
                for gx in range(int(min(a[0], b[0]) // 50) - 1, int(max(a[0], b[0]) // 50) + 2):
                    for gy in range(int(min(a[1], b[1]) // 50) - 1, int(max(a[1], b[1]) // 50) + 2): SEG.setdefault((gx, gy), []).append((a, b, v))
def cercana(x, y, m=60): # calle más cercana: distancia, calle, punto, dirección
    r = None
    for a, b, v in SEG.get((x // 50, y // 50), []):
        dx, dy = b[0] - a[0], b[1] - a[1]; l = dx * dx + dy * dy
        if l < .01: continue
        t = min(1, max(0, ((x - a[0]) * dx + (y - a[1]) * dy) / l)); px, py = a[0] + dx * t, a[1] + dy * t; d = math.hypot(x - px, y - py)
        if d < m and (r is None or d < r[0]): r = (d, v, (px, py), (dx / math.sqrt(l), dy / math.sqrt(l)))
    return r
def triangular(q):
    v, _, f, _, _, of = delaunay_2d_cdt([Vector((x - q[0][0], y - q[0][1])) for x, y in q], [], [list(range(len(q)))], 1, 1e-3); return [(p.x + q[0][0], p.y + q[0][1]) for p in v], [t for t in f if len(t) == 3]
def techo(m, q, z, t):
    v, f = triangular(q); m.add(CEM, [(*p, z) for p in v], [(0, 0, 1)] * len(v), [((x - X0) / 4, -(y - Y0) / 4) for x, y in v], t, [i for k in f for i in k])
def vado(p): return (ocu.en(*p) & 3) and not ocu.en(*p) & 8
def es_frente(a, b): # ¿ese lado mira a una calle cercana?
    l = math.dist(a, b); nx, ny = (b[1] - a[1]) / l, -(b[0] - a[0]) / l; mx, my = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2
    for d in range(1, 22, 2):
        e = ocu.en(mx + nx * d, my + ny * d)
        if e & 8 and d > 2: return False
        if e & 3 and not e & 8: return True
    return False
def rotulo(m, a, b, t0, t1, z0, z1, k, mat=CAR, uv=None, sep=.06): # cartel pegado a la pared a-b
    l = math.dist(a, b); n = ((b[1] - a[1]) / l * sep, -(b[0] - a[0]) / l * sep); P = lambda t, z: (a[0] + (b[0] - a[0]) * t / l + n[0], a[1] + (b[1] - a[1]) * t / l + n[1], z)
    u0, v0, u1, v1 = uv or CEL(k); m.quad(mat, [P(t0, z0), P(t1, z0), P(t1, z1), P(t0, z1)], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], 0)
def balcon(m, a, b, t0, t1, z, t, sale=1.1):
    l = math.dist(a, b); d = ((b[0] - a[0]) / l, (b[1] - a[1]) / l); n = (d[1], -d[0]); P = lambda s, o, z: (a[0] + d[0] * s + n[0] * o, a[1] + d[1] * s + n[1] * o, z)
    c = [(t0, 0), (t0, sale), (t1, sale), (t1, 0)]
    for i in range(3): (s0, o0), (s1, o1) = c[i], c[i + 1]; m.liso([P(s0, o0, z - .15), P(s1, o1, z - .15), P(s1, o1, z), P(s0, o0, z)], BLANCO); m.celda([P(s0, o0, z), P(s1, o1, z), P(s1, o1, z + 1), P(s0, o0, z + 1)], 25, t, (0, 0, min(1, math.dist(c[i], c[i + 1]) / 3), 1), True)
    m.liso([P(*q, z) for q in ((t0, 0), (t0, sale), (t1, sale), (t1, 0))], GRIS); m.liso([P(*q, z - .15) for q in ((t0, 0), (t1, 0), (t1, sale), (t0, sale))], BLANCO)

def fachada(m, a, b, z0, pisos, elige, t, alto=3.0): # elige(módulo, de cuántos, piso) -> celda
    l = math.dist(a, b); n = max(1, round(l / 3)); P = lambda s, z: (a[0] + (b[0] - a[0]) * s, a[1] + (b[1] - a[1]) * s, z)
    for k in range(pisos):
        for j in range(n): m.celda([P(j / n, z0 + k * alto), P((j + 1) / n, z0 + k * alto), P((j + 1) / n, z0 + (k + 1) * alto), P(j / n, z0 + (k + 1) * alto)], elige(j, n, k), t)
    return n
def edificio(q, est, pisos, t, letra=(), nombre=None, tt=None):
    cx, cy = sum(p[0] for p in q) / len(q), sum(p[1] for p in q) / len(q); m = chunk(cx, cy)[0]; z = ALTO; top = z + pisos * 3 + .35; bal = R.choice([OSC, BLANCO, GRIS]); frentes = [i for i in range(len(q)) if math.dist(q[i], q[(i + 1) % len(q)]) > 2.4 and es_frente(q[i], q[(i + 1) % len(q)])]
    if not frentes: frentes = [max(range(len(q)), key=lambda i: math.dist(q[i], q[(i + 1) % len(q)]))]
    prin = max(frentes, key=lambda i: math.dist(q[i], q[(i + 1) % len(q)])); col = [R.random() for _ in range(64)]; col2 = [R.random() for _ in range(64)]
    for i in range(len(q)):
        a, b = q[i], q[(i + 1) % len(q)]; l = math.dist(a, b); fr = i in frentes; n = max(1, round(l / 3)); ent = n // 2 if i == prin else -1; loc = {min(n - 1, int(s / l * n)): e for j, s, e in letra if j == i}
        def elige(j, n, k):
            if l < 1.6: return 20 if est == 'piedra' else 0
            c, c2 = col[(j + i * 7) % 64], col2[(j * 3 + i) % 64]
            if k == 0 and fr and any(abs(j - x) <= 0 for x in loc): return (11, 14, 11)[int(c * 3)]
            if k == 0 and fr and any(abs(j - x) == 1 for x in loc): return 12
            if est == 'galpon': return (13 if j == ent else 19 if False else (4 if c < .25 and k == 0 else 30)) if fr and k == 0 else 30
            if est == 'oficina': return 15 if j == ent and k == 0 else 10 if fr or c < .5 else 8
            if est == 'piedra': return 23 if False else (18 if False else (21 if (c < .4 and k == 0) else 20))
            if est == 'colonial': return (23 if j == ent and k == 0 else 22) if fr and (j + k) % 1 == 0 and not (c < .15) else (0 if c < .6 else 7)
            if est == 'depto':
                if k == 0: return (15 if j == ent else (12 if c < .3 else 5 if c < .7 else 4)) if fr else (0 if c < .5 else 7)
                return (6 if c < .5 else 9 if c < .75 else 8) if fr else (9 if c < .4 else 8 if c < .6 else 7 if c < .8 else 0)
            if est == 'comercio':
                if k == 0: return ((11 if c < .35 else 12 if c < .75 else 13) if j != ent else 11) if fr else (0 if c < .8 else 7)
                return (5 if c < .4 else 9 if c < .7 else 1) if fr else (0 if c < .6 else 1)
            if est == 'ladrillo': return ((18 if j == ent else 17) if k == 0 else 17) if fr else (16 if c < .65 else 17)
            if k == 0 and fr: return 3 if j == ent else (4 if c < .22 and n > 2 else 2 if c < .55 else 1 if c < .8 else 5)
            return (1 if c < .5 else 5 if c < .7 else 6) if fr else (0 if c < .55 else 1 if c < .75 else 7)
        fachada(m, a, b, z, pisos, elige, t)
        d = ((b[0] - a[0]) / l, (b[1] - a[1]) / l); no = (d[1], -d[0]); e = .08 # cornisa y pretil
        A, B = (a[0] + no[0] * e, a[1] + no[1] * e), (b[0] + no[0] * e, b[1] + no[1] * e); m.liso([(*A, top - .35), (*B, top - .35), (*B, top), (*A, top)], BLANCO if est not in ('piedra', 'galpon') else GRIS); m.liso([(*A, top), (*B, top), (*b, top), (*a, top)], GRIS); m.liso([(*B, top - .35), (*A, top - .35), (*a, top - .35), (*b, top - .35)], GRIS); m.liso([(*b, top - .5), (*a, top - .5), (*a, top), (*b, top)], GRIS)
        if fr and est == 'depto' and l > 2.4:
            for k in range(1, pisos):
                for j in range(n):
                    if elige(j, n, k) == 6: balcon(m, a, b, j * l / n + .15, (j + 1) * l / n - .15, z + k * 3, bal)
        for j, s, txt in letra:
            if j == i: w = min(3.6, l * .9); s = min(max(s, w / 2 + .05), l - w / 2 - .05); rotulo(m, a, b, s - w / 2, s + w / 2, z + 2.5, z + 2.95, txt)
        if nombre and i == prin: w = min(9, l * .8); rotulo(m, a, b, l / 2 - w / 2, l / 2 + w / 2, z + min(pisos * 3 - .9, 5.2 if pisos > 1 else 2.35), z + min(pisos * 3 - .9, 5.2 if pisos > 1 else 2.35) + w / 8 * .9, nombre)
    techo(m, q, top - .42, tt or R.choice(TECHOS)); ocu.bits(q, 8); pared(q)
    if pisos > 1 and est in ('depto', 'casa', 'comercio'): pon('tanque', cx, cy, top - .4, R.random() * 6, 1, hexa('7f9fb5') if R.random() < .5 else BLANCO)
    if est == 'depto' and area(q) > 150: m.caja((cx - 2, cy - 2, top - .4, cx + 2, cy + 2, top + 2.2), t)

def catedral(q):
    x, y, a, l, w = caja_min(q); m = chunk(x, y)[0]; cr, bl = hexa('eadfc4'), hexa('f6f1e4'); c, s = math.cos(a), math.sin(a)
    if c < 0: a += math.pi; c, s = -c, -s # el frente da a la plaza, al este
    P = lambda u, v: (x + u * c - v * s, y + u * s + v * c); ocu.bits(q, 8); hw = w * .33
    def cuerpo(u0, u1, v0, v1, h, cel, t=cr, z=ALTO):
        p = [P(u0, v0), P(u1, v0), P(u1, v1), P(u0, v1)]
        for i in range(4): fachada(m, p[i], p[(i + 1) % 4], z, round(h / 3), cel, t)
        techo(m, p, z + round(h / 3) * 3, BLANCO); return p
    L = l / 2; pared(cuerpo(-L, L - 5, -hw, hw, 12, lambda j, n, k: 22 if k == 1 and j % 2 else 0)); pared(cuerpo(-L + 2, L - 7, -w / 2, w / 2, 6, lambda j, n, k: 22 if k == 0 and j % 2 else 0))
    pared(cuerpo(L - 5, L, -hw, hw, 12, lambda j, n, k: 23 if k == 0 and j == n // 2 else 22 if k == 1 else 0))
    for sg in (-1, 1):
        v = sg * (hw - 2.2); pared(cuerpo(L - 5.5, L + .4, v - 2.9, v + 2.9, 18, lambda j, n, k: 22 if k in (2, 4, 5) and j == n // 2 else 0)); [m.caja((L - 5.9, v - 3.3, z, L + .8, v + 3.3, z + .4), bl, a, True, (x, y)) for z in (12.1, 18.1)]
        o = P(L - 2.5, v); [m.tubo((*o, 18.5 + 3.2 * math.sin(i * .26)), (*o, 18.5 + 3.2 * math.sin(i * .26 + .26)), 2.7 * math.cos(i * .26), hexa('5b7f86'), 12, 2.7 * math.cos(i * .26 + .26), i == 5) for i in range(6)]; m.tubo((*o, 21.6), (*o, 24), .5, bl, 8, .1); m.tubo((*o, 24), (*o, 25.4), .05, OSC, 4); m.caja((-.4, -.04, 24.8, .4, .04, 24.9), OSC, a + 1.57, True, o)
    p = [P(L + .15, -hw + .2), P(L + .15, hw - .2)]; mz = 12 + ALTO; q0, q1 = p; ap = ((q0[0] + q1[0]) / 2, (q0[1] + q1[1]) / 2); m.tri([(*q0, mz), (*q1, mz), (*ap, mz + 3)], cr) # frontón
    for i in range(4): v = -hw + 5.6 + (2 * hw - 11.2) * i / 3; o = P(L + 1.3, v); m.tubo((*o, .3), (*o, 8.4), .42, bl, 10, .36)
    m.caja((L + .1, -hw + 4.6, 8.4, L + 2, hw - 4.6, 9.4), bl, a, True, (x, y)); [m.caja((L, -hw + 4 - i * .3, ALTO, L + 3.4 - i * .4, hw - 4 + i * .3, ALTO + .15 * (i + 1)), hexa('c9c2b2'), a, False, (x, y)) for i in range(3)]
    o = P(-L * .45, 0); r = hw * .72; m.tubo((*o, 12), (*o, 15.5), r, cr, 18, tapa=False); [m.tubo((*o, 15.5 + r * math.sin(i * .2618)), (*o, 15.5 + r * math.sin(i * .2618 + .2618)), r * math.cos(i * .2618), hexa('5b7f86'), 18, max(.02, r * math.cos(i * .2618 + .2618)), False) for i in range(6)]; m.tubo((*o, 15.5 + r), (*o, 18 + r), .8, bl, 8, .5); m.tubo((*o, 18 + r), (*o, 20 + r), .06, OSC, 4)
    LUG.append(('vista', *P(L + 6, 0), a, 'Catedral San Fernando'))

ATADO = {}
def edificios():
    PORT = {}
    for n in NODOS: # comercio dentro o pegado a un edificio del mapa: vidriera y cartel en la pared más cercana a la calle
        k = rubro(n['t'])
        if not k: continue
        for bid, t, q in EDIF:
            if not (min(p[0] for p in q) - 6 < n['p'][0] < max(p[0] for p in q) + 6 and min(p[1] for p in q) - 6 < n['p'][1] < max(p[1] for p in q) + 6): continue
            mejor = None
            for i in range(len(q)):
                a, b = q[i], q[(i + 1) % len(q)]; l = math.dist(a, b)
                if l < 2.5: continue
                s = min(l, max(0, ((n['p'][0] - a[0]) * (b[0] - a[0]) + (n['p'][1] - a[1]) * (b[1] - a[1])) / l)); p = (a[0] + (b[0] - a[0]) * s / l, a[1] + (b[1] - a[1]) * s / l); r = cercana(*p, 25); d = math.dist(p, n['p']) + (r[0] * 1.5 if r else 60)
                if mejor is None or d < mejor[0]: mejor = (d, i, s, a, b, l)
            if mejor and mejor[0] < 75 and not any(j == mejor[1] and abs(s - mejor[2]) < 3.7 for j, s, _ in PORT.get(bid, [])): PORT.setdefault(bid, []).append((mejor[1], mejor[2], k)); ATADO[n['id']] = 1; puerta(k, mejor[3], mejor[4], mejor[2])
            break
    for bid, t, q in EDIF:
        if not dentro(*q[0], 2) or area(q) < 9: continue
        nom, b, ar, dc = t.get('name', ''), t['building'], area(q), math.hypot(*q[0]); am = t.get('amenity') or t.get('shop') or ''; lv = t.get('building:levels'); lv = int(float(lv)) if lv and lv.replace('.', '').isdigit() else 0
        if 'Catedral' in nom: catedral(q); continue
        if 'Dragones' in nom: edificio(q, 'piedra', 2, 0, nombre='CUARTEL DE DRAGONES', tt=hexa('b9ab90')); continue
        if 'Torre del Vig' in nom: continue
        let = PORT.get(bid, []); k = rubro(t); tn = R.choice(MUROS); nombre = None
        if 'Torre' in nom or b == 'apartments' or (b == 'residential' and ar > 350): est, pi = 'depto', lv or (9 if 'Torre' in nom else R.randint(3, 5))
        elif 'Intendencia' in nom or am in ('hospital', 'university', 'courthouse', 'clinic', 'bank') or b == 'office': est, pi = ('oficina' if am != 'university' else 'ladrillo'), lv or (4 if am == 'hospital' else 2)
        elif b in ('warehouse', 'industrial', 'garages', 'hangar') or am in ('car_repair', 'trade', 'wholesale', 'tyres') or (ar > 900 and am in ('supermarket', 'mall', 'furniture', 'hardware', 'car', 'doityourself')): est, pi = 'galpon', max(2, lv)
        elif am == 'mall': est, pi = 'oficina', 3
        elif k or b in ('retail', 'commercial') or let: est, pi = 'comercio', lv or R.choice((1, 1, 2, 2, 3) if dc < 450 else (1, 1, 2))
        elif am in ('school', 'college', 'police', 'townhall', 'community_centre'): est, pi = R.choice(('ladrillo', 'casa')), lv or 2
        elif t.get('historic') or 'Museo' in nom: est, pi = 'colonial', lv or 1
        else: est, pi = (R.choice(('casa', 'casa', 'comercio', 'colonial')), lv or R.choice((1, 2, 2, 3))) if dc < 420 else (R.choice(('casa', 'casa', 'ladrillo')), lv or (1 if ar < 220 else 2))
        if k and not any(True for _ in let) and ar > 60: nombre = k
        if ar > 60 and nombre: # la puerta del lugar, en el lado que da a la calle
            i = max(range(len(q)), key=lambda i: math.dist(q[i], q[(i + 1) % len(q)]) * (3 if es_frente(q[i], q[(i + 1) % len(q)]) else 1)); a, c = q[i], q[(i + 1) % len(q)]; puerta(k, a, c, math.dist(a, c) / 2)
        if ar < 25: est, pi, let, nombre = 'ladrillo' if R.random() < .3 else 'casa', 1, [], None
        edificio(q, est, pi, tn if est != 'galpon' else R.choice((hexa('c9ced2'), hexa('8fa9bd'), hexa('d8d2c4'), hexa('a8b7a0'))), let, nombre)
    x, y = -295, -184; m = chunk(x, y)[0]; pi = hexa('cdbf9f') # Torre del Vigía
    for k in range(4):
        for i in range(10): a, b = [(x + 2.9 * math.cos(j * .6283), y + 2.9 * math.sin(j * .6283)) for j in (i, i + 1)]; m.celda([(*a, k * 2.8), (*b, k * 2.8), (*b, k * 2.8 + 2.8), (*a, k * 2.8 + 2.8)], 21 if (i, k) in ((8, 0), (3, 2), (8, 2)) else 20, 0, (.1, 0, .75, .93))
    m.tubo((x, y, 11.2), (x, y, 11.7), 3.2, pi, 12); [m.tubo((x, y, 11.7 + i * .5), (x, y, 12.2 + i * .5), 2.4 * math.cos(i * .5), pi, 12, 2.4 * math.cos(i * .5 + .5), i == 2) for i in range(3)]; pared(disco(x, y, 3)); LUG.append(('vista', x, y - 6, -1.57, 'Torre del Vigía'))
COMIDA = {'convenience', 'kiosk', 'bakery', 'supermarket', 'restaurant', 'fast_food', 'cafe', 'food', 'ice_cream', 'bar', 'pub', 'greengrocer'}
RUB = {}; cuenta = [0]
def rubro(t):
    k = t.get('shop') or t.get('amenity') or ('hotel' if t.get('tourism') in ('hotel', 'hostel') else 'museum' if t.get('tourism') == 'museum' else None) or t.get('leisure')
    if k not in RUBRO: return None
    if k in ('clothes', 'shoes') and hash_(t) % 5 == 0: k = 'sports'
    return RUBRO[k]
def hash_(t): return sum(ord(c) * (i + 1) for i, c in enumerate(t.get('name', 'x'))) # el mismo en cada corrida
TIPO = {}
def puerta(k, a, b, s):
    if k in TIPO: l = math.dist(a, b); n = ((b[1] - a[1]) / l, -(b[0] - a[0]) / l); LUG.append((TIPO[k], a[0] + (b[0] - a[0]) * s / l + n[0] * 1.2, a[1] + (b[1] - a[1]) * s / l + n[1] * 1.2, math.atan2(n[1], n[0]), k))

# ---------- un terreno sobre la calle: O = esquina izquierda del frente mirando desde la calle, T a lo largo, N hacia la calle
class Lote:
    def __init__(s, x, y, nx, ny, w): s.N = (nx, ny); s.T = (-ny, nx); s.w = w; s.O = (x - s.T[0] * w / 2, y - s.T[1] * w / 2)
    def p(s, u, d): return (s.O[0] + s.T[0] * u - s.N[0] * d, s.O[1] + s.T[1] * u - s.N[1] * d)
    def r(s, u0, d0, u1, d1): return [s.p(u0, d1), s.p(u1, d1), s.p(u1, d0), s.p(u0, d0)][::-1] if area([s.p(u0, d1), s.p(u1, d1), s.p(u1, d0), s.p(u0, d0)]) < 0 else [s.p(u0, d1), s.p(u1, d1), s.p(u1, d0), s.p(u0, d0)]
    def libre(s, hondo): return dentro(*s.p(s.w / 2, 0), 8) and not ocu.toca(s.r(.4, .5, s.w - .4, hondo), 1 | 2 | 4 | 8)
def lote(x, y, w, extra=0): # frente al punto: sobre la línea de edificación de la calle más cercana
    r = cercana(x, y, 45)
    if not r: return None
    d, v, p, t = r; n = (-t[1], t[0]); s = 1 if (x - p[0]) * n[0] + (y - p[1]) * n[1] > 0 else -1; n = (n[0] * s, n[1] * s); f = v['a'] / 2 + v['ver'] + .1 + extra; return Lote(p[0] + n[0] * f, p[1] + n[1] * f, -n[0], -n[1], w)
def caja_lote(m, L, u0, d0, u1, d1, z0, z1, t): q = L.r(u0, d0, u1, d1); [m.liso([(*q[i], z0), (*q[(i + 1) % 4], z0), (*q[(i + 1) % 4], z1), (*q[i], z1)], t) for i in range(4)]; m.liso([(*p, z1) for p in q], t)

def casa(L, w, fondo, retiro, pisos, zona, local=None, u0=0.0, dueno=False):
    m = chunk(*L.p(w / 2, fondo / 2))[0]; z = ALTO; t = hexa('5fa8d3') if dueno else R.choice(MUROS); lad = R.random() < .16 and not local and not dueno; q = L.r(u0, retiro, u0 + w, retiro + fondo); n = max(2, round(w / 3)); jp = R.randrange(n); garaje = n > 2 and R.random() < .5 and not local; jg = (jp + (1 if jp < n - 1 else -1)) if garaje else -1; c = [R.random() for _ in range(40)]; colon = zona == 0 and not local and R.random() < .3
    def frente(j, n, k):
        x = c[(j + 5 * k) % 40]
        if local and k == 0: return 11 if j == min(jp, n - 1) else 12 if x < .7 else 14
        if lad: return (18 if j == jp else 19 if j == jg else 17) if k == 0 else 17
        if colon: return 23 if j == jp and k == 0 else 22
        return (3 if j == jp else 4 if j == jg else (2 if x < .45 else 1 if x < .75 else 5)) if k == 0 else (6 if x < .35 else 1 if x < .75 else 5)
    lado = lambda j, n, k: (16 if c[(j * 3 + k + 9) % 40] < .7 else 17) if lad else (0 if c[(j * 3 + k + 9) % 40] < .62 else 1 if c[(j * 3 + k + 9) % 40] < .8 else 7)
    F = [L.p(u0, retiro), L.p(u0 + w, retiro), L.p(u0 + w, retiro + fondo), L.p(u0, retiro + fondo)]
    for i in range(4): fachada(m, F[i], F[(i + 1) % 4], z, pisos, frente if i == 0 else lado, t)
    top = z + pisos * 3; ti = 0 if local or zona == 0 else R.choice((0, 0, 1, 1, 2)); teja = 0 if R.random() < .75 else R.choice((hexa('b0b4b8'), hexa('8f6a5a')))
    A = lambda u, d, zz: (*L.p(u, d), zz)
    if ti == 0:
        e = .06
        for i in range(4):
            a, b = F[i], F[(i + 1) % 4]; l = math.dist(a, b); no = ((b[1] - a[1]) / l * e, -(b[0] - a[0]) / l * e); a2, b2 = (a[0] + no[0], a[1] + no[1]), (b[0] + no[0], b[1] + no[1]); m.liso([(*a2, top - .1), (*b2, top - .1), (*b2, top + .3), (*a2, top + .3)], BLANCO if not lad else GRIS); m.liso([(*a2, top + .3), (*b2, top + .3), (*b, top + .3), (*a, top + .3)], GRIS); m.liso([(*b, top - .1), (*a, top - .1), (*a, top + .3), (*b, top + .3)], GRIS)
        techo(m, F, top - .05, R.choice(TECHOS))
        if R.random() < .55: pon('tanque', *L.p(u0 + w * R.uniform(.2, .8), retiro + fondo * .7), top - .05, R.random() * 6, .9, R.choice((BLANCO, hexa('4f86a8'), GRIS)))
    else:
        o = .5; r0, r1, w0, w1 = retiro - o, retiro + fondo + o, u0 - o, u0 + w + o; h = (fondo / 2 + o) * .48; md = retiro + fondo / 2; zb = top - o * .48; g = 3.0
        if ti == 1: # dos aguas, cumbrera paralela a la calle
            lf = math.hypot(fondo / 2 + o, h); W2 = (w + 2 * o) / g; m.quad(TEJ, [A(w0, r0, zb), A(w1, r0, zb), A(w1, md, zb + h), A(w0, md, zb + h)], [(0, lf / g), (W2, lf / g), (W2, 0), (0, 0)], teja); m.quad(TEJ, [A(w1, r1, zb), A(w0, r1, zb), A(w0, md, zb + h), A(w1, md, zb + h)], [(0, lf / g), (W2, lf / g), (W2, 0), (0, 0)], teja)
            for u, s in ((u0, 1), (u0 + w, 0)): p = [A(u, retiro + fondo, top), A(u, retiro, top), A(u, md, top + fondo / 2 * .48)]; m.tri(p if s else [p[1], p[0], p[2]], hexa('8d4f3e') if lad else t)
        else: # cuatro aguas
            k = min(w, fondo) / 2 + o; h = k * .48; a, b = (w0 + k, r0 + k), (w1 - k, r1 - k); lf = math.hypot(k, h)
            if w >= fondo: e1, e2 = (w0 + k, md), (w1 - k, md); caras = [((w0, r0), (w1, r0), e2, e1), ((w1, r0), (w1, r1), e2, e2), ((w1, r1), (w0, r1), e1, e2), ((w0, r1), (w0, r0), e1, e1)]
            else: um = u0 + w / 2; e1, e2 = (um, r0 + k), (um, r1 - k); caras = [((w0, r0), (w1, r0), e1, e1), ((w1, r0), (w1, r1), e2, e1), ((w1, r1), (w0, r1), e2, e2), ((w0, r1), (w0, r0), e1, e2)]
            for a, b, c2, d in caras:
                l = math.dist(a, b); f = lambda p: ((p[0] - a[0]) * (b[0] - a[0]) + (p[1] - a[1]) * (b[1] - a[1])) / l / g; m.quad(TEJ, [A(*a, zb), A(*b, zb), A(*c2, zb + h), A(*d, zb + h)], [(0, lf / g), (l / g, lf / g), (f(c2), 0), (f(d), 0)], teja)
        m.liso([A(w0, r1, zb), A(w1, r1, zb), A(w1, r0, zb), A(w0, r0, zb)], BLANCO) # alero de abajo
        for a, b in (((w0, r0), (w1, r0)), ((w1, r0), (w1, r1)), ((w1, r1), (w0, r1)), ((w0, r1), (w0, r0))): m.liso([A(*a, zb - .12), A(*b, zb - .12), A(*b, zb + .02), A(*a, zb + .02)], BLANCO)
        if R.random() < .6: pon('chimenea', *L.p(u0 + w * R.uniform(.25, .75), md + fondo * .2), top + h * .35, math.atan2(L.T[1], L.T[0]), 1, t if not lad else ROJO)
    ocu.bits(q, 8); pared(q)
    if local: k = local; ww = min(4.4, w * .8); rotulo(m, F[0], F[1], w / 2 - ww / 2, w / 2 + ww / 2, z + 2.48, z + 2.48 + ww / 8, k); puerta(k, F[0], F[1], (min(jp, n - 1) + .5) * w / n)
    um = u0 + (jp + .5) * w / n; ug = u0 + (jg + .5) * w / n if garaje else None
    if retiro > 2: # jardín: senderos, muro o reja con portón, plantas
        for u, a in ((um, .7), (ug, 1.4)):
            if u is not None: caja_lote(m, L, u - a, 0, u + a, retiro, z - .02, z + .025, hexa('c7c0b2'))
        tipo = R.choice((0, 0, 1, 1, 2, 3)); tc = R.choice((BLANCO, t, GRIS)); cortes = sorted([(um - .75, um + .75)] + ([(ug - 1.5, ug + 1.5)] if ug is not None else [])); u = 0; tramos = []
        for a, b in cortes:
            if a > u + .2: tramos.append((u, a))
            u = max(u, b)
        if L.w > u + .2: tramos.append((u, L.w))
        for a, b in tramos if tipo < 3 else []:
            if tipo == 0: caja_lote(m, L, a, .05, b, .25, z, z + R.choice((.7, .9)), tc)
            elif tipo == 1:
                caja_lote(m, L, a, .05, b, .25, z, z + .4, tc); x = a
                while x < b - .05: y = min(b, x + 3); m.celda([A(x, .15, z + .4), A(y, .15, z + .4), A(y, .15, z + 1.5), A(x, .15, z + 1.5)], 25, OSC, (0, 0, (y - x) / 3, 1), True); x = y
            else:
                x = a
                while x < b - .05: y = min(b, x + 3); f = (0, 0, (y - x) / 3, .37); m.celda([A(x, .1, z), A(y, .1, z), A(y, .1, z + 1.1), A(x, .1, z + 1.1)], 29, 0, f); m.celda([A(y, .7, z), A(x, .7, z), A(x, .7, z + 1.1), A(y, .7, z + 1.1)], 29, 0, f); m.celda([A(x, .1, z + 1.1), A(y, .1, z + 1.1), A(y, .7, z + 1.1), A(x, .7, z + 1.1)], 29, 0, (0, .4, (y - x) / 3, .6)); x = y
            bajo(L.r(a, -.1, b, .55))
        if tipo == 1:
            for u, a, k in ((um, .75, 25), (ug, 1.5, 25)):
                if u is not None and R.random() < .6 and not dueno: m.celda([A(u - a, .15, z), A(u + a, .15, z), A(u + a, .15, z + 1.5), A(u - a, .15, z + 1.5)], k, OSC, (0, 0, a * 2 / 3, 1), True); bajo(L.r(u - a, -.1, u + a, .5))
        for _ in range(R.randrange(3)):
            u, d = R.uniform(1, L.w - 1), R.uniform(1, retiro - .8)
            if abs(u - um) > 1.3 and (ug is None or abs(u - ug) > 2): pon('arbusto', *L.p(u, d), ALTO, R.random() * 6, R.uniform(.7, 1.2))
        if R.random() < .3 and retiro > 3.5:
            u = R.uniform(1.5, L.w - 1.5)
            if abs(u - um) > 2 and (ug is None or abs(u - ug) > 2.6): pon(R.choice(('acacia', 'ceibo', 'palmera', 'cipres')), *L.p(u, retiro * .5), ALTO, R.random() * 6, R.uniform(.55, .8))
        if ug is not None and R.random() < .35 and retiro > 4.6: pon(R.choice(('hatchback', 'hatchback', 'suv')), *L.p(ug, 2.6), ALTO + .03, math.atan2(-L.N[1], -L.N[0]) - math.pi / 2, .97, R.choice(COCHES)); bajo(L.r(ug - .95, .5, ug + .95, 4.7))
    if not local and L.w > w + .5: # medianera a un costado
        for u in ((0, .15),) if u0 > .3 else ((L.w - .15, L.w),): caja_lote(m, L, u[0], retiro, u[1], retiro + fondo + 3, z, z + 1.9, R.choice((BLANCO, t, GRIS))); bajo(L.r(u[0] - .2, retiro, u[1] + .2, retiro + fondo + 3))
    if R.random() < .45 and zona:
        x, y = L.p(R.uniform(1, L.w - 1), retiro + fondo + R.uniform(3, 6))
        if ocu.en(x, y) == 0: pon(R.choice(('acacia', 'roble', 'ceibo', 'platano', 'palmera', 'pino')), x, y, ALTO, R.random() * 6, R.uniform(.55, .85))
    return um
COCHES = [hexa(c) for c in 'f2f2f0 f2f2f0 f2f2f0 c3c7ca c3c7ca 8d9296 2a2c30 2a2c30 a8281f 1f4e8a 5a6b52 7a1f28 d8c79a 34607a'.split()]

def comercios():
    puestos = 0
    for n in NODOS:
        k = rubro(n['t'])
        if not k or n['id'] in ATADO: continue
        for corr in (0, 4, -4, 8, -8, 13, -13):
            w = R.uniform(7, 9.5); L0 = lote(*n['p'], w)
            if not L0: break
            c = L0.p(w / 2 + corr, 0); L = Lote(*c, *L0.N, w)
            if L.libre(10): ocu.bits(L.r(0, .2, w, 12), 4); casa(L, w, 10 + R.random() * 3, 0, R.choice((1, 1, 2, 2, 3)) if math.hypot(*c) < 450 else R.choice((1, 1, 2)), 0, k); puestos += 1; break
    print('comercios propios', puestos, 'en edificios', len(ATADO), flush=True)

def relleno():
    n = 0
    for v in sorted((v for v in VIAS if v['auto'] and v['ver'] and not v['rot']), key=lambda v: ('secondary', 'tertiary', 'residential').index(v['h']) if v['h'] in ('secondary', 'tertiary', 'residential') else 3):
        for lado in (1, -1):
            for i in range(1, len(v['p'])):
                a, b = v['p'][i - 1], v['p'][i]; l = math.dist(a, b)
                if l < 6: continue
                d = ((b[0] - a[0]) / l, (b[1] - a[1]) / l); no = (-d[1] * lado, d[0] * lado); s = 1.0
                while s < l - 5:
                    x, y = a[0] + d[0] * s, a[1] + d[1] * s; dc = math.hypot(x + 20, y - 40); zona = 0 if dc < 330 else 1 if dc < 900 else 2
                    w = R.uniform(7.5, 11) if zona == 0 else R.uniform(9.5, 13.5) if zona == 1 else R.uniform(11, 16); w = min(w, max(7.5, l - s)); f = v['a'] / 2 + v['ver'] + .1; fo = R.uniform(9, 13) if zona == 0 else R.uniform(7.5, 11); re = 0 if zona == 0 else R.choice((0, 3, 3.5, 4.5, 5)) if zona == 1 else R.choice((3.5, 4.5, 5.5, 6))
                    L = Lote(x + d[0] * w / 2 + no[0] * f, y + d[1] * w / 2 + no[1] * f, -no[0], -no[1], w)
                    if not L.libre(re + fo + 1.5): s += 2; continue
                    ocu.bits(L.r(0, .2, w, re + fo + 2), 4); cw = w if re == 0 or zona == 0 else w - R.choice((0, 1.4, 2.6)); pis = R.choice((1, 1, 2, 2, 3)) if zona == 0 else R.choice((1, 1, 1, 2)) if zona == 1 else R.choice((1, 1, 1, 1, 2))
                    if zona < 2 and R.random() < (.10 if zona == 0 else .03) and w > 9: q = L.r(0, 0, w, 14 if L.libre(15) else fo); edificio(q, 'depto', R.randint(4, 7) if zona == 0 else R.randint(3, 4), R.choice(MUROS))
                    else: casa(L, cw, fo, re, pis, zona, u0=(w - cw) if R.random() < .5 else 0)
                    n += 1; s += w + (.05 if zona == 0 else R.uniform(0, 1.5))
    print('casas', n, flush=True)

def sedes(): # las 20 sedes, repartidas por las calles
    db = sqlite3.connect(AQUI + '/../../data/databases/default/database.sqlite'); eq = db.execute('select id, name, logo_url from teams where id <= 20 order by id').fetchall(); puestos = []; calles = [v for v in VIAS if v['auto'] and v['ver'] and v['h'] in ('residential', 'tertiary', 'secondary') and not v['rot']]
    obj = [(-180, 120)] + [(-720 + 385 * (k % 7) + 90 * (k // 7 % 2), [-520, -60, 420][k // 7]) for k in range(19)]
    for (i, nom, logo), (tx, ty) in zip(eq, obj):
        mejor = None
        for v in calles:
            for j in range(1, len(v['p'])):
                a, b = v['p'][j - 1], v['p'][j]; l = math.dist(a, b)
                if l < 20: continue
                for s in np.arange(9, l - 9, 6):
                    x, y = a[0] + (b[0] - a[0]) * s / l, a[1] + (b[1] - a[1]) * s / l; q = math.dist((x, y), (tx, ty))
                    if q > 420 or (mejor and q > mejor[0]) or not dentro(x, y, 130): continue
                    for lado in (1, -1):
                        no = (-(b[1] - a[1]) / l * lado, (b[0] - a[0]) / l * lado); f = v['a'] / 2 + v['ver'] + .1; L = Lote(x + no[0] * f, y + no[1] * f, -no[0], -no[1], 15)
                        if L.libre(17) and all(math.dist(L.p(7, 0), p) > 180 for p in puestos): mejor = (q, L)
        assert mejor, nom
        L = mejor[1]; puestos.append(L.p(7, 0)); ocu.bits(L.r(0, .2, 15, 17), 4); im = bpy.data.images.load(os.path.abspath(AQUI + '/../../data/databases/default/' + logo)); px = np.empty(len(im.pixels), 'f'); im.pixels.foreach_get(px); px = px.reshape(-1, 4); px = px[px[:, 3] > .8][:, :3]; sat = px.max(1) - px.min(1); f = px[sat > .3]; c = np.median(f, 0) if len(f) > 200 else np.array([.25, .27, .3]); col = tinte(*c)
        z = ALTO; F = [L.p(0, 4), L.p(15, 4), L.p(15, 16), L.p(0, 16)]; m = chunk(*L.p(7, 8))[0]
        fachada(m, F[0], F[1], z, 2, lambda j, n, k: (15 if j == 2 else 5) if k == 0 else (0 if j == 2 else 10), BLANCO); [fachada(m, F[q], F[(q + 1) % 4], z, 2, lambda j, n, k: 1 if j % 2 else 0, BLANCO) for q in (1, 2, 3)]
        for q in range(4): a, b = F[q], F[(q + 1) % 4]; l = math.dist(a, b); nn = ((b[1] - a[1]) / l * .07, -(b[0] - a[0]) / l * .07); a, b = (a[0] + nn[0], a[1] + nn[1]), (b[0] + nn[0], b[1] + nn[1]); m.liso([(*a, z + 6), (*b, z + 6), (*b, z + 6.7), (*a, z + 6.7)], col); m.liso([(*a, z + 2.9), (*b, z + 2.9), (*b, z + 3.12), (*a, z + 3.12)], col)
        techo(m, F, z + 6.1, GRIS); k = i - 1; uv = ((k % 4 + .01) / 4, (k // 4 + .01) / 5, (k % 4 + .99) / 4, (k // 4 + .99) / 5); rotulo(m, F[0], F[1], 7.5 - 2.3, 7.5 + 2.3, z + 3.1, z + 6.9, '', SED, uv, .16); caja_lote(m, L, 0, 0, 15, 4, z - .02, z + .03, hexa('cfc9bb'))
        for u in (1.2, 13.8): o = L.p(u, 1.2); m.tubo((*o, z), (*o, 8), .05, GRIS, 5); q = (o[0] + L.T[0] * 1.6, o[1] + L.T[1] * 1.6); p = [(*o, 6.9), (*q, 6.8), (*q, 7.8), (*o, 7.9)]; m.liso(p, col); m.liso([p[1], p[0], p[3], p[2]], col)
        [pon('maceta', *L.p(u, 3.2)) for u in (5.2, 9.8)]; q = L.r(0, 4, 15, 16); ocu.bits(q, 8); pared(q); LUG.append(('sede:%d' % i, *L.p(7.5, 2.6), math.atan2(L.N[1], L.N[0]), nom)); print('sede', nom, [round(v) for v in L.p(7, 0)], flush=True)

def hogar():
    for r in range(0, 200, 6):
        for a in range(0, 360, 20):
            L = lote(-480 + r * math.cos(a / 57.3), -330 + r * math.sin(a / 57.3), 12.5)
            if L and L.libre(16): ocu.bits(L.r(0, .2, 12.5, 16), 4); um = casa(L, 10, 9, 5, 1, 1, dueno=True); LUG.append(('casa', *L.p(um, 3.9), math.atan2(L.N[1], L.N[0]), 'Mi casa')); print('casa', L.p(6, 0), flush=True); return

def linea(m, x, y, a, u0, v0, u1, v1, w=.12, z=ALTO + .02, t=BLANCO):
    c, s = math.cos(a), math.sin(a); d = math.hypot(u1 - u0, v1 - v0); p, q = -(v1 - v0) / d * w / 2, (u1 - u0) / d * w / 2; m.liso([(x + u * c - v * s, y + u * s + v * c, z) for u, v in ((u0 - p, v0 - q), (u1 - p, v1 - q), (u1 + p, v1 + q), (u0 + p, v0 + q))], t)
def circulo(m, x, y, a, u, v, r, a0=0, a1=2 * math.pi, n=24):
    for i in range(n): p, q = a0 + (a1 - a0) * i / n, a0 + (a1 - a0) * (i + 1) / n; linea(m, x, y, a, u + r * math.cos(p), v + r * math.sin(p), u + r * math.cos(q), v + r * math.sin(q))
def futbol(x, y, a, l, w, sint=False): # a = dirección del largo
    c, s = math.cos(a), math.sin(a); m = chunk(x, y)[0]; T = lambda u, v: (x + u * c - v * s, y + u * s + v * c); n = max(4, round(l / 8))
    for i in range(n): POLI.append((P_CANCHA, PAS, (hexa('8fd07a') if i % 2 else hexa('b4e692')) if not sint else (hexa('5fc46a') if i % 2 else hexa('78d77c')), rect(*T(-l / 2 + (i + .5) * l / n, 0), a, l / n, w)))
    L, W2 = l / 2 - 1.5, w / 2 - 1.5; big = l > 80; ga, gd = (20.15, 16.5) if big else (w * .5, l * .13); [linea(m, x, y, a, *q) for q in ((-L, -W2, L, -W2), (-L, W2, L, W2), (-L, -W2, -L, W2), (L, -W2, L, W2), (0, -W2, 0, W2))]; circulo(m, x, y, a, 0, 0, 9.15 if big else l * .09); gw = 'arco' if l > 60 else 'arco_chico'
    for sg in (-1, 1):
        [linea(m, x, y, a, *q) for q in ((sg * L, -ga, sg * (L - gd), -ga), (sg * L, ga, sg * (L - gd), ga), (sg * (L - gd), -ga, sg * (L - gd), ga))]
        if big: [linea(m, x, y, a, *q) for q in ((sg * L, -9.16, sg * (L - 5.5), -9.16), (sg * L, 9.16, sg * (L - 5.5), 9.16), (sg * (L - 5.5), -9.16, sg * (L - 5.5), 9.16))]
        circulo(m, x, y, a, sg * (L - (11 if big else gd * .7)), 0, .15, n=6); o = T(sg * L, 0); pon(gw, *o, ALTO, a - math.pi / 2 * sg); g = 3.7 if l > 60 else 2; [choque.bits(rect(*T(sg * (L + .5), k), a, 1.4, .5), 2) for k in (-g, g)]; choque.bits(rect(*T(sg * (L + 1.6), 0), a, .5, g * 2), 2)
def alambrado(x, y, a, l, w, h=2.6, puertas=True):
    c, s = math.cos(a), math.sin(a); m = chunk(x, y)[0]; T = lambda u, v: (x + u * c - v * s, y + u * s + v * c)
    for p, q in (((-l / 2, -w / 2), (l / 2, -w / 2)), ((l / 2, -w / 2), (l / 2, w / 2)), ((l / 2, w / 2), (-l / 2, w / 2)), ((-l / 2, w / 2), (-l / 2, -w / 2))):
        d = math.dist(p, q); n = max(2, round(d / 3))
        for i in range(n):
            if puertas and i == n // 2: continue
            A, B = [T(p[0] + (q[0] - p[0]) * k / n, p[1] + (q[1] - p[1]) * k / n) for k in (i, i + 1)]
            if vado(A) and vado(B): continue
            m.celda([(*A, ALTO), (*B, ALTO), (*B, ALTO + h), (*A, ALTO + h)], 26, 0, dos=True); t = tira(A, B, .26); bajo(t)
FUT = []
def canchas():
    for i, t, q in CANCHAS:
        sp, nom = t.get('sport', ''), t.get('name', ''); x, y, a, l, w = caja_min(q)
        if not dentro(x, y, 60): continue
        if 'soccer' in sp or 'rugby' in sp or 'hockey' in sp or (l > 45 and not sp) or 'Fútbol 5' in nom:
            if i == 184793646: continue # la del estadio va con el estadio
            if ocu.toca(rect(x, y, a, l * .7, w * .7), 8): continue # techada
            l2, w2 = l * .94, w * .94; r = 1.5
            if l2 / w2 < 1.25: w2 = l2 / 1.45
            futbol(x, y, a, l2, w2, 'artificial' in t.get('surface', '')); alambrado(x, y, a, l2 + 2 * r, w2 + 2 * r); m = chunk(x, y)[0]; T = lambda u, v: (x + u * math.cos(a) - v * math.sin(a), y + u * math.sin(a) + v * math.cos(a))
            for u in (-.38, .38):
                for s in (-1, 1): pon('torre_luz', *T(u * l2, s * (w2 / 2 + 2.4)), ALTO, a + (0 if s < 0 else math.pi))
            [pon('banco', *T(u, -(w2 / 2 + .5)), ALTO, a + math.pi) for u in (-6, 6)]
            nm = nom or ('Cancha de barrio' if l2 < 80 else 'Cancha municipal'); FUT.append((x, y, a, l2, w2, nm)); LUG.append(('cancha', x, y, a, nm)); print('cancha', nm, round(x), round(y), round(l2), 'x', round(w2), flush=True)
        elif 'basketball' in sp or (not sp and l > 20):
            m = chunk(x, y)[0]; POLI.append((P_CANCHA, CEM, hexa('4f86b0'), rect(x, y, a, l, w))); L, W2 = min(14, l / 2 - 1), min(7.5, w / 2 - 1); [linea(m, x, y, a, *k, w=.08) for k in ((-L, -W2, L, -W2), (-L, W2, L, W2), (-L, -W2, -L, W2), (L, -W2, L, W2), (0, -W2, 0, W2))]; circulo(m, x, y, a, 0, 0, 1.8); [pon('aro', x + s * (L + .6) * math.cos(a), y + s * (L + .6) * math.sin(a), ALTO, a + math.pi / 2 * s) for s in (-1, 1)]; [circulo(m, x, y, a, s * (L - 1.5), 0, 6.2, math.pi / 2 if s > 0 else -math.pi / 2, math.pi * 1.5 if s > 0 else math.pi / 2) for s in (-1, 1)]
        else: POLI.append((P_CANCHA, CEM, hexa('b9b6ae') if 'skate' in sp else hexa('e8d49a'), q))
def estadio():
    q = next(q for i, _, q in CANCHAS if i == 184793646); x, y, a, l, w = caja_min(q); l, w = 105, 68; futbol(x, y, a, l, w); m = chunk(x, y)[0]; c, s = math.cos(a), math.sin(a); T = lambda u, v, z: (x + u * c - v * s, y + u * s + v * c, z); POLI.append((P_PLAZA - 1, CEM, 0, EST))
    HOR, SEC = hexa('b9b4a8'), [hexa('1f5fa8'), hexa('b3282d'), hexa('f2f2f0'), hexa('1f5fa8')]
    def tribuna(ux, uy, largo, filas, giro): # base a (ux, uy) de la cancha, sube hacia afuera
        g = a + giro; cg, sg = math.cos(g), math.sin(g); bx, by, _ = T(ux, uy, 0); P = lambda e, o, z: (bx + e * cg - o * sg, by + e * sg + o * cg, z); n = round(largo / 6)
        for f in range(filas): # e a lo largo, o hacia afuera; se mira desde la cancha
            z0, o = 1.0 + f * .45, f * .8
            for i in range(n):
                e0, e1 = -largo / 2 + i * largo / n + (.6 if i % 3 == 0 else 0), -largo / 2 + (i + 1) * largo / n; col = SEC[(i * 4 // n + (f // 9)) % 4]
                m.celda([P(e1, o, z0), P(e0, o, z0), P(e0, o, z0 + .45), P(e1, o, z0 + .45)][::-1][::-1] if False else [P(e0, o, z0), P(e1, o, z0), P(e1, o, z0 + .45), P(e0, o, z0 + .45)], 31, col, (0, .02, 1, .24))
            m.liso([P(-largo / 2, o, z0 + .45), P(largo / 2, o, z0 + .45), P(largo / 2, o + .8, z0 + .45), P(-largo / 2, o + .8, z0 + .45)], HOR)
        zt, ot = 1 + filas * .45, filas * .8; m.liso([P(-largo / 2, 0, 0), P(largo / 2, 0, 0), P(largo / 2, 0, 1), P(-largo / 2, 0, 1)], HOR); b0, b1 = P(largo / 2, ot, 0), P(-largo / 2, ot, 0); fachada(m, b0[:2], b1[:2], 0, max(1, round(zt / 3)), lambda j, n, k: 13 if k == 0 and j % 6 == 2 else 4 if False else 0, hexa('dfe6ee'), zt / max(1, round(zt / 3)))
        for e, sg2 in ((-largo / 2, 1), (largo / 2, -1)): p = [P(e, ot, 0), P(e, 0, 0), P(e, 0, 1), P(e, ot, zt)]; m.liso(p if sg2 > 0 else p[::-1], HOR)
        r = [P(-largo / 2, -.3, 0)[:2], P(largo / 2, -.3, 0)[:2], P(largo / 2, ot, 0)[:2], P(-largo / 2, ot, 0)[:2]]; pared(r); ocu.bits(r, 8); return P, ot, zt
    P, ot, zt = tribuna(0, 41, 100, 22, 0); [m.liso(q, hexa('e4e8ea')) for q in ([P(-52, 2, zt + 6.5), P(52, 2, zt + 6.5), P(52, ot + 1, zt + 5), P(-52, ot + 1, zt + 5)], [P(-52, ot + 1, zt + 4.9), P(52, ot + 1, zt + 4.9), P(52, 2, zt + 6.4), P(-52, 2, zt + 6.4)])]; [m.tubo(P(e, ot - .5, zt - .5), P(e, ot - .5, zt + 5.1), .18, GRIS, 6) for e in range(-50, 51, 20)]; b0, b1 = P(52, ot, 0), P(-52, ot, 0); rotulo(m, b0[:2], b1[:2], 38, 66, 6, 9.2, 'ESTADIO DOMINGO BURGUEÑO'); LUG.append(('estadio', *P(0, ot + 3, 0)[:2], a + math.pi / 2, 'Estadio Domingo Burgueño'))
    tribuna(0, -41, 100, 14, math.pi); tribuna(60, 0, 62, 12, -math.pi / 2); tribuna(-60, 0, 62, 12, math.pi / 2); alambrado(x, y, a, l + 5, w + 5, 1.5, False)
    for u in (-58, 58):
        for v in (-40, 40): X2, Y2, _ = T(u, v, 0); [m.tubo((X2, Y2, 0), (X2, Y2, 26), .45, GRIS, 8, .25), m.caja((-2.6, -.2, 25, 2.6, .2, 29), OSC, a + (0 if v < 0 else math.pi), True, (X2, Y2)), *[m.caja((-2.3 + i, .2, 25.4 + j * 1.2, -1.6 + i, .3, 26.2 + j * 1.2), hexa('fffbe0'), a + (0 if v < 0 else math.pi), True, (X2, Y2)) for i in range(5) for j in range(3)]]; pared(rect(X2, Y2, 0, 1, 1))

CR = {}
def lejos_cruce(x, y, d): return all(math.dist((x, y), o) > d for gx in (-1, 0, 1) for gy in (-1, 0, 1) for o in CR.get((x // 30 + gx, y // 30 + gy), []))
def calle():
    for o, br in CRUCE.values(): CR.setdefault((o[0] // 30, o[1] // 30), []).append(o)
    na = 0
    for v in VIAS:
        if not v['auto'] or v['h'] == 'service': continue
        hw = v['a'] / 2; arr = 0; s0 = R.uniform(0, 8); gran = v['h'] in ('secondary', 'tertiary') or v['a'] > 8; sp = R.choice(('platano', 'platano', 'platano', 'acacia', 'roble', 'ceibo'))
        for i in range(1, len(v['p'])):
            a, b = v['p'][i - 1], v['p'][i]; l = math.dist(a, b)
            if l < .5: continue
            d = ((b[0] - a[0]) / l, (b[1] - a[1]) / l); no = (-d[1], d[0]); g = math.atan2(d[1], d[0]); Q = lambda s, o: (a[0] + d[0] * s + no[0] * o, a[1] + d[1] * s + no[1] * o)
            s = (8 - arr % 8) % 8
            while s < l: # línea del medio
                x, y = Q(s, 0)
                if gran and lejos_cruce(x, y, hw + 5) and dentro(x, y): linea(chunk(x, y)[0], x, y, g, 0, 0, min(3.2, l - s), 0, .13, .02, BLANCO if v['uni'] else hexa('e8c24a'))
                s += 8
            for k in range(int((arr + s0) // 5.5), int((arr + s0 + l) // 5.5) + 1):
                s = k * 5.5 - arr - s0
                if not 0 <= s < l: continue
                for sd in (1, -1):
                    x, y = Q(s, sd * (hw + .75)); e = ocu.en(x, y)
                    if e & 2 and not e & 1 and lejos_cruce(x, y, 9):
                        if k % 7 == (0 if sd > 0 else 3): pon('farola' if gran or math.hypot(x, y) < 500 else 'poste', *Q(s, sd * (hw + .45)), ALTO, g + (math.pi if sd > 0 else 0)); bajo(disco(*Q(s, sd * (hw + .45)), .3, 6)); 
                        elif k % 2 == (sd > 0) and R.random() < (.62 if not gran else .4) and ocu.en(*Q(s, sd * (hw + 2.4))) & 8 == 0: pon(sp if R.random() < .8 else R.choice(('acacia', 'ceibo', 'roble', 'palmera')), x, y, ALTO, R.random() * 6, R.uniform(.45, .68) if sp == 'platano' else R.uniform(.7, 1) if sp in ('acacia', 'ceibo') else R.uniform(.35, .5)); bajo(disco(x, y, .3, 6))
                    x, y = Q(s, sd * (hw - 1.05))
                    if (v['h'] == 'residential' or math.hypot(x, y) < 700) and not v['rot'] and (sd < 0 or v['uni'] or v['a'] > 8.8) and R.random() < (.42 if math.hypot(x, y) < 450 else .2) and all(ocu.en(*Q(s + q, sd * (hw + .8))) & 1 == 0 for q in (-4, 0, 4)) and lejos_cruce(x, y, 13) and dentro(x, y, 5): # estacionados; en las angostas de doble mano, de un solo lado: si no, no pasan dos autos
                        pon(R.choice(('hatchback', 'hatchback', 'hatchback', 'suv', 'pickup')), x, y, 0, g + (-math.pi / 2 if sd < 0 or v['uni'] else math.pi / 2), .95, R.choice(COCHES)); bajo(rect(x, y, g, 4.4, 1.9)); na += 1
            arr += l
    print('autos estacionados', na, flush=True)
    for o, br in CRUCE.values():
        if not dentro(*o, 20): continue
        m = chunk(*o)[0]; imp = math.hypot(*o) < 520 or any(v['h'] in ('tertiary', 'secondary') for _, v in br); cs = [b for b in br if b[1]['ver']]
        for g, v in cs:
            if not imp or v['rot'] or len(cs) < 3: continue
            r = max(w['a'] / 2 / max(.5, abs(math.sin(h - g))) for h, w in br if abs(math.sin(h - g)) > .4) if any(abs(math.sin(h - g)) > .4 for h, w in br) else 0
            if not r: continue
            r += 3.2; n = int(v['a'] / .9); [linea(m, *o, g, r, -v['a'] / 2 + .45 + k * .9, r + 2.6, -v['a'] / 2 + .45 + k * .9, .45, .02) for k in range(n)]
        for k in range(len(br)): # poste con los nombres de las dos calles
            (g, va), (h, vb) = br[k], br[(k + 1) % len(br)]; an = (h - g) % (2 * math.pi)
            if not (.6 < an < 2.5 and va['nom'] and vb['nom'] and va['nom'] != vb['nom'] and va['ver'] and vb['ver']): continue
            s = math.sin(an); wa, wb = va['a'] / 2 + .7, vb['a'] / 2 + .7; x, y = o[0] + (wa * math.cos(h) + wb * math.cos(g)) / s, o[1] + (wa * math.sin(h) + wb * math.sin(g)) / s; e = (g + an / 2); x, y = x + math.cos(e) * 1.1, y + math.sin(e) * 1.1
            if ocu.en(x, y) & 1 or not ocu.en(x, y) & 2: continue
            pon('esquinero', x, y); bajo(disco(x, y, .3, 6))
            for q, nm, z in ((g, va['nom'], 2.72), (h, vb['nom'], 2.46)):
                if 'c:' + nm in CELDA: c, sn = math.cos(q), math.sin(q); A, B = (x + c * .08 - sn * .04, y + sn * .08 + c * .04), (x + c * 1.6 - sn * .04, y + sn * 1.6 + c * .04); rotulo(m, A, B, 0, 1.52, z, z + .2, 'c:' + nm, sep=.02); rotulo(m, B, A, 0, 1.52, z, z + .2, 'c:' + nm, sep=.02)
            break
    for n in NODOS:
        t = n['t']; h = t.get('highway'); r = cercana(*n['p'], 14)
        if t.get('amenity') == 'waste_disposal' and r: s = 1 if (n['p'][0] - r[2][0]) * -r[3][1] + (n['p'][1] - r[2][1]) * r[3][0] > 0 else -1; f = r[1]['a'] / 2 - .7; x, y = r[2][0] - r[3][1] * s * f, r[2][1] + r[3][0] * s * f; g = math.atan2(r[3][1], r[3][0]); pon('contenedor', x, y, 0, g); bajo(rect(x, y, g, 1.9, 1.3)); continue
        if h not in ('stop', 'give_way', 'traffic_signals', 'bus_stop') or not r: continue
        d, v, p, u = r; f = v['a'] / 2
        if h == 'bus_stop':
            s = 1 if (n['p'][0] - p[0]) * -u[1] + (n['p'][1] - p[1]) * u[0] > 0 else -1; no = (-u[1] * s, u[0] * s); x, y = p[0] + no[0] * (f + 1.55), p[1] + no[1] * (f + 1.55); g = math.atan2(no[1], no[0]) - math.pi / 2
            if ocu.en(x, y) & 8: continue
            pon('refugio', x, y, ALTO, g); bajo(rect(x + no[0] * .6, y + no[1] * .6, g, 3.6, .5)); q = (p[0] + no[0] * (f + .5) + u[0] * 2.6, p[1] + no[1] * (f + .5) + u[1] * 2.6); pon('parada_cartel', *q, ALTO, g + math.pi / 2); continue
        o = min(CR.get((p[0] // 30, p[1] // 30), []) + [c for gx in (-1, 0, 1) for gy in (-1, 0, 1) for c in CR.get((p[0] // 30 + gx, p[1] // 30 + gy), [])] or [None], key=lambda c: math.dist(c, p) if c else 1e9)
        if not o or math.dist(o, p) < 1.5 and h != 'traffic_signals': continue
        s = 1 if (o[0] - p[0]) * u[0] + (o[1] - p[1]) * u[1] >= 0 else -1; u = (u[0] * s, u[1] * s) # sentido de marcha, hacia el cruce
        if math.dist(o, p) < 6: p = (o[0] - u[0] * 8, o[1] - u[1] * 8)
        x, y = p[0] + u[1] * (f + .5), p[1] - u[0] * (f + .5)
        if ocu.en(x, y) & 1: continue
        pon({'stop': 'pare', 'give_way': 'ceda', 'traffic_signals': 'semaforo'}[h], x, y, ALTO, math.atan2(-u[1], -u[0])); bajo(disco(x, y, .3, 6))

def parques():
    verde = Raster(2)
    for _, _, q in CANCHAS: verde.bits([(sum(p[0] for p in q) / len(q) + (x - sum(p[0] for p in q) / len(q)) * 1.08, sum(p[1] for p in q) / len(q) + (y - sum(p[1] for p in q) / len(q)) * 1.08) for x, y in q], 1)
    verde.bits(EST, 1); na = 0
    for w, q in PARQUES:
        t = w['t']; ar = area(q); nom = t.get('name', ''); cx, cy = sum(p[0] for p in q) / len(q), sum(p[1] for p in q) / len(q); x0, y0, x1, y1 = min(p[0] for p in q), min(p[1] for p in q), max(p[0] for p in q), max(p[1] for p in q); r = Raster.mascara(ocu, q)
        if not r: continue
        def ok(x, y): j, i = int(y - Y0) - r[0].start, int(x - X0) - r[1].start; return 0 <= j < r[2].shape[0] and 0 <= i < r[2].shape[1] and r[2][j, i] and not ocu.en(x, y) & (1 | 2 | 8 | 16) and not verde.en(x, y)
        if w['id'] == 181384869: # Plaza San Fernando
            pon('monumento', cx, cy, ALTO, math.pi, 1.25); bajo(rect(cx, cy, 0, 5.6, 5.6)); pon('fuente', cx + 22, cy, ALTO); bajo(disco(cx + 22, cy, 3.2)); LUG.append(('vista', cx, cy - 6, -1.57, 'Plaza San Fernando'))
            for sx in (-1, 1): # canteros con pasto
                for sy in (-1, 1): POLI.append((P_PLAZA + .5, PAS, PASTO2, rect(cx + sx * 24, cy + sy * 24, 0, 26, 26))); [pon('palmera' if (i + j) % 2 else 'platano', cx + sx * 24 + i * 9, cy + sy * 24 + j * 9, ALTO, R.random() * 6, R.uniform(.7, .95)) for i in (-1, 0, 1) for j in (-1, 0, 1)]; [pon('banco', cx + sx * (8 + i * 8), cy + sy * 9.5, ALTO, 0 if sy < 0 else math.pi) for i in range(3)]; [pon('banco', cx + sx * 9.5, cy + sy * (14 + i * 8), ALTO, math.pi / 2 if sx > 0 else -math.pi / 2) for i in range(2)]
            for i in range(8): a = i * math.pi / 4 + .39; pon('farola', cx + 13 * math.cos(a), cy + 13 * math.sin(a), ALTO, a + math.pi / 2, .6)
            continue
        n = min(400, int(ar / (55 if t.get('natural') == 'wood' or t.get('landuse') == 'forest' else 170 if t.get('leisure') == 'park' else 420))); esp = ['pino', 'eucalipto', 'pino'] if t.get('natural') == 'wood' or t.get('landuse') == 'forest' else ['platano', 'pino', 'eucalipto', 'acacia', 'ceibo', 'palmera', 'roble', 'cipres']
        for _ in range(n):
            x, y = R.uniform(x0, x1), R.uniform(y0, y1)
            if ok(x, y): pon(R.choice(esp), x, y, ALTO, R.random() * 6, R.uniform(.6, 1.0)); bajo(disco(x, y, .35, 6)); na += 1
        if t.get('leisure') in ('park', 'playground'):
            for _ in range(min(14, int(ar / 350))):
                x, y = R.uniform(x0, x1), R.uniform(y0, y1)
                if ok(x, y): pon('banco', x, y, ALTO, R.random() * 6)
            for k in ('hamacas', 'tobogan') * (2 if ar > 2000 else 1):
                for _ in range(20):
                    x, y = R.uniform(x0, x1), R.uniform(y0, y1)
                    if ok(x, y) and ok(x + 2, y) and ok(x, y - 3): pon(k, x, y); bajo(rect(x, y, 0, 1, 1)); break
    print('árboles de parque', na, flush=True)
    for n in NODOS:
        t, (x, y) = n['t'], n['p']
        if ocu.en(x, y) & 9: continue
        if t.get('historic') == 'cannon': pon('canon', x, y, ALTO, 0)
        elif t.get('historic') in ('memorial', 'monument') or t.get('tourism') == 'artwork': pon('monumento', x, y, ALTO, R.random() * 6, .5); bajo(rect(x, y, 0, 2.2, 2.2))
        elif t.get('natural') == 'tree': pon('platano', x, y, ALTO, 0, .7)

def lugares():
    for k in sorted({l[0].split(':')[0] for l in LUG}): print('lugares', k, sum(l[0].split(':')[0] == k for l in LUG))
    malos = [l for l in LUG if choque.en(l[1], l[2]) & 6]
    for i, l in enumerate(LUG): # si la puerta quedó tapada, el punto libre más cercano
        if choque.en(l[1], l[2]) & 6 and l[0] != 'cancha':
            for r in np.arange(.5, 9, .5):
                p = next(((l[1] + r * math.cos(a), l[2] + r * math.sin(a)) for a in np.arange(0, 6.3, .3) if not choque.en(l[1] + r * math.cos(a), l[2] + r * math.sin(a)) & 6), None)
                if p: LUG[i] = (l[0], *p, *l[3:]); break
    with open(OUT + 'lugares.txt', 'w', encoding='utf8') as f:
        for l in LUG:
            if dentro(l[1], l[2], 20): ex = next(('|%.1f|%.1f' % (c[3], c[4]) for c in FUT if (c[0], c[1]) == (l[1], l[2])), ''); f.write('%s|%.2f|%.2f|%.3f|%s%s\n' % (*l, ex))
    print('puertas corridas', len(malos), flush=True)
