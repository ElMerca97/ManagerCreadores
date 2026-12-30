# Modelos sueltos que se repiten por la ciudad. Los árboles y los autos salen de modelos libres (CREDITOS.txt); el resto se arma acá.
from base import *
LIB, NOMBRE = [], {} # [malla cerca, malla lejos]
def nuevo(n, cerca, lejos=None): NOMBRE[n] = len(LIB); LIB.append((cerca, lejos)); return cerca
def M(): return Malla()

# --- árboles: lámina de 4 x 4 (512 px): 12 capas de hojas y cortezas y las fotos de lejos de a dos por celda
ARBOL = {'pino': ('pino_maritimo', 0), 'eucalipto': ('eucalipto', 1), 'acacia': ('acacia', 2), 'ceibo': ('ceibo', 4), 'palmera': ('palmera', 5), 'cipres': ('cipres', 7), 'platano': ('lenga', 8), 'roble': ('roble_pellin', 11)}
CAPA = {k: i for i, k in enumerate((0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 12, 13))}
ALTURA = {}
def arboles(mj):
    F = {n: (a, i) for n, _, a, i, _ in glb(mj + '/modelos/flora.glb')}
    for q, (n, (g, foto)) in enumerate(ARBOL.items()):
        A, I = F[g]; P, N, U, L, K = A['POSITION'], A['NORMAL'], A['TEXCOORD_0'], A['TEXCOORD_1'], A['COLOR_0'] / 65535 * 2; m = M(); I = I.reshape(-1, 3)
        V = np.stack([P[:, 0], -P[:, 2], P[:, 1]], 1); Nz = np.stack([N[:, 0], -N[:, 2], N[:, 1]], 1); ALTURA[n] = float(V[:, 2].max()); v, nn, uu, tt, ii = [], [], [], [], []
        for t in I:
            c = CAPA[round(float(L[t[0], 0]))]; u = U[t].astype(float); u -= np.floor(u.min(0) + 1e-4); e = np.maximum(1, u.max(0)); u = np.clip(u / e, .01, .99); cx, cy = c % 4, c // 4
            for k in range(3):
                w = t[k]; ii.append(len(v)); v.append(tuple(V[w])); nn.append(tuple(Nz[w])); uu.append(((cx + u[k][0]) / 4, (cy + u[k][1]) / 4)); q3 = np.clip(K[w][:3] * .62, 0, 1); tt.append(tinte(*q3)) # el color puede pasar de 1: se guarda a escala
        m.add(ARB, v, nn, uu, tt, ii)
        lado = max(V[:, i].max() - V[:, i].min() for i in range(3)) * 1.02; f = M(); cx, cy = q % 8, 3; u0, u1, v0, v1 = (cx + .02) / 8, (cx + .98) / 8, .752, .999
        for a in (0, math.pi / 2):
            x, y = math.cos(a) * lado / 2, math.sin(a) * lado / 2; p = [(-x, -y, 0), (x, y, 0), (x, y, lado), (-x, -y, lado)]; uv = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
            f.quad(ARB, p, uv, tinte(.62, .62, .62), (0, 0, 1)); f.quad(ARB, [p[1], p[0], p[3], p[2]], [uv[1], uv[0], uv[3], uv[2]], tinte(.62, .62, .62), (0, 0, 1))
        nuevo(n, m, f)
def recortar(c): # la hoja de arce viene sin transparencia: el fondo son píxeles repetidos en fila o en columna, la hoja no
    fondo = c[..., 3] < .5
    for eje in (0, 1):
        ig = np.abs(np.diff(c[..., :3], axis=eje)).max(2) < .006; ig = ig if eje else ig.T; r = np.zeros((512, 512), bool)
        t = ig[:, :-3] & ig[:, 1:-2] & ig[:, 2:-1] & ig[:, 3:]
        for k in range(5): r[:, k:k + t.shape[1]] |= t
        fondo |= r if eje else r.T
    h = np.pad((~fondo).astype('f'), 3); h = sum(np.roll(h, (dy, dx), (0, 1)) for dy in range(-3, 4) for dx in range(-3, 4))[3:-3, 3:-3] / 49
    c = c.copy(); c[..., 3] = np.clip((h - .42) * 6, 0, 1); return c
def lamina_arboles(mj, out):
    import bpy
    def leer(f): i = bpy.data.images.load(f); i.colorspace_settings.name = 'Non-Color'; i.alpha_mode = 'STRAIGHT'; a = np.empty(len(i.pixels), 'f'); i.pixels.foreach_get(a); return a.reshape(i.size[1], i.size[0], 4)[::-1]
    fl, le = leer(mj + '/texturas/flora.png'), leer(mj + '/texturas/flora_lejos.png'); o = np.zeros((2048, 2048, 4), 'f')
    for k, i in CAPA.items(): o[i // 4 * 512:i // 4 * 512 + 512, i % 4 * 512:i % 4 * 512 + 512] = fl[k // 5 * 512:k // 5 * 512 + 512, k % 5 * 512:k % 5 * 512 + 512]
    o[:512, 1536:] = recortar(o[:512, 1536:])
    for q, (g, k) in enumerate(ARBOL.values()): c = le[k // 5 * 512:k // 5 * 512 + 512, k % 5 * 512:k % 5 * 512 + 512]; o[1536:, q * 256:q * 256 + 256] = (c[:, ::2] + c[:, 1::2]) / 2
    guardar(o, out)
def guardar(o, f): # o de arriba hacia abajo
    import bpy
    i = bpy.data.images.new('o', o.shape[1], o.shape[0], alpha=True); i.colorspace_settings.name = 'Non-Color'; i.alpha_mode = 'STRAIGHT'; i.pixels.foreach_set(np.ascontiguousarray(o[::-1], 'f').reshape(-1)); i.filepath_raw = f; i.file_format = 'PNG'; i.save()

# --- autos: lámina de 4 x 2 (512 px); la carrocería es blanca y se tiñe
AUTO = {'hatchback': (0, 4), 'suv': (1, 5), 'pickup': (2, 6), 'omnibus': (3, 5)}
def autos(mj):
    for n, (c0, c1) in AUTO.items():
        m = M()
        for nodo, mat, A, I, t in glb(f'{mj}/modelos/{n}.glb'):
            P = A['POSITION'] + np.array(t, 'f'); N = A['NORMAL']; c = c1 if 'heel' in mat else c0; U = np.clip(A['TEXCOORD_0'], .002, .998)
            m.add(AUT, [tuple(v) for v in np.stack([P[:, 0], -P[:, 2], P[:, 1]], 1)], [tuple(v) for v in np.stack([N[:, 0], -N[:, 2], N[:, 1]], 1)], [((c % 4 + u) / 4, (c // 4 + v) / 2) for u, v in U], 1, [int(i) for i in I])
        nuevo(n, m, de_lejos(m))
def de_lejos(m, g=.32): # junta los vértices de cada cubo de 32 cm que miran para el mismo lado: a más de 100 m se ve igual
    s = M()
    for mat, (V, N, U, T, I, _) in m.m.items():
        cual, V2, N2, U2, T2 = {}, [], [], [], []
        def v(i):
            e = max(range(3), key=lambda k: abs(N[i][k])); c = (*(round(x / g) for x in V[i]), e, N[i][e] > 0)
            if c not in cual: cual[c] = len(V2); V2.append(V[i]); N2.append(N[i]); U2.append(U[i]); T2.append(T[i])
            return cual[c]
        tri = {}
        for k in range(0, len(I), 3):
            t = tuple(v(i) for i in I[k:k + 3])
            if len({tuple(V2[i]) for i in t}) == 3: tri[tuple(sorted(t))] = t
        s.add(mat, V2, N2, U2, T2, [i for t in tri.values() for i in t])
    return s
def lamina_autos(mj, out):
    import bpy
    def leer(f): i = bpy.data.images.load(f'{mj}/texturas/{f}'); i.colorspace_settings.name = 'Non-Color'; i.alpha_mode = 'STRAIGHT'; i.scale(512, 512); a = np.empty(512 * 512 * 4, 'f'); i.pixels.foreach_get(a); return a.reshape(512, 512, 4)[::-1]
    o = np.ones((1024, 2048, 4), 'f')
    for k, f in enumerate(('hatchback.png', 'suv.png', 'pickup.jpg', 'omnibus.png', 'ruedas.png', 'suv_ruedas.png', 'pickup_ruedas.jpg')):
        a = leer(f); rgb = a[..., :3]; sat = rgb.max(2) - rgb.min(2); lum = rgb.mean(2); vid = a[..., 3] < .9; al = np.where((sat < .12) & (lum > .3) & (k < 4), .5, 1)
        if k < 4: rgb = np.where(vid[..., None], np.array([.09, .12, .14]) + rgb * .12, rgb); al = np.where(vid, 1, al)
        o[k // 4 * 512:k // 4 * 512 + 512, k % 4 * 512:k % 4 * 512 + 512] = np.dstack([rgb, al])
    guardar(o, out)

def varios():
    G, GO, HOR, MAD, VE = hexa('9aa0a3'), hexa('4a5055'), hexa('b9b4a8'), hexa('8a5a34'), hexa('2f6b3a')
    m = nuevo('farola', M()); m.tubo((0, 0, 0), (0, 0, .35), .14, GO); m.tubo((0, 0, .3), (0, 0, 7.6), .085, G, 6, .05); m.tubo((0, 0, 7.5), (0, 1.7, 7.95), .04, G, 5); m.caja((-.14, 1.4, 7.9, .14, 2.1, 8.02), GO, abajo=True); LIB[-1] = (m, m)
    m = nuevo('poste', M()); m.tubo((0, 0, 0), (0, 0, 8.6), .15, HOR, 6, .1); m.caja((-.9, -.05, 8.0, .9, .05, 8.12), MAD); [m.tubo((x, 0, 8.1), (x, 0, 8.28), .04, BLANCO, 5) for x in (-.8, 0, .8)]
    m = nuevo('semaforo', M()); m.tubo((0, 0, 0), (0, 0, 5.4), .08, GO); m.tubo((0, 0, 5.3), (0, 3.6, 5.5), .05, GO, 5)
    for y, z in ((3.3, 5.0), (0, 2.6)):
        m.caja((-.2, y - .17, z - .5, .1, y + .17, z + .5), NEGRO, abajo=True)
        for i, c in enumerate(('3fdc6a', '5a4a10', '5a1512')): m.tubo((.1, y, z - .31 + i * .31), (.13, y, z - .31 + i * .31), .1, hexa(c), 8)
    def chapa(m, k, w, z, x=.03): u0, v0, u1, v1 = CEL(k); m.quad(CAR, [(x, -w / 2, z - w / 2), (x, w / 2, z - w / 2), (x, w / 2, z + w / 2), (x, -w / 2, z + w / 2)], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], 0); m.liso([(x - .01, w / 2, z - w / 2), (x - .01, -w / 2, z - w / 2), (x - .01, -w / 2, z + w / 2), (x - .01, w / 2, z + w / 2)], G)
    for n in ('pare', 'ceda', 'parada_cartel'): m = nuevo(n, M()); m.tubo((0, 0, 0), (0, 0, 2.6), .03, G, 5); chapa(m, n, .66, 2.35, .04)
    m = nuevo('refugio', M()); m.caja((-1.8, -.7, 2.35, 1.8, .7, 2.45), hexa('2d5f8a'), abajo=True); [m.tubo((x, .6, 0), (x, .6, 2.35), .04, G, 5) for x in (-1.7, 0, 1.7)]; m.celda([(1.7, .62, .3), (-1.7, .62, .3), (-1.7, .62, 2.2), (1.7, .62, 2.2)], 10, dos=True); m.caja((-1.4, .15, .42, 1.4, .5, .48), MAD, abajo=True)
    m = nuevo('banco', M()); [m.caja((x, -.2, 0, x + .08, .25, .42), GO) for x in (-.75, .67)]; [m.caja((-.9, y, .42, .9, y + .1, .46), MAD, abajo=True) for y in (-.22, -.08, .06)]; [m.caja((-.9, .24, z, .9, .27, z + .1), MAD) for z in (.55, .72)]
    m = nuevo('contenedor', M()); m.caja((-.85, -.55, .15, .85, .55, 1.15), VE, abajo=True); m.caja((-.9, -.6, 1.15, .9, .6, 1.32), hexa('255530')); [m.caja((x, y, 0, x + .1, y + .1, .15), NEGRO) for x in (-.75, .65) for y in (-.45, .35)]
    m = nuevo('papelera', M()); m.tubo((0, 0, 0), (0, 0, 1), .03, GO, 5); m.tubo((.2, 0, .45), (.2, 0, .95), .17, hexa('2f7f4f'), 7)
    m = nuevo('tanque', M()); m.tubo((0, 0, .5), (0, 0, 1.5), .5, 1, 9, .47); [m.caja((x, y, 0, x + .08, y + .08, .5), GRIS) for x in (-.4, .32) for y in (-.4, .32)]
    m = nuevo('chimenea', M()); m.caja((-.3, -.3, 0, .3, .3, 1.3), 1); m.caja((-.38, -.38, 1.3, .38, .38, 1.42), 1); LIB[-1] = (m, m)
    def arco(n, w, h, f):
        m = nuevo(n, M()); [m.tubo((x, 0, 0), (x, 0, h), .06, BLANCO, 6) for x in (-w / 2, w / 2)]; m.tubo((-w / 2, 0, h), (w / 2, 0, h), .06, BLANCO, 6); q = 3 / w
        def red(p, a): m.celda(p, 27, 0, (0, 0, *a), True)
        k = max(1, round(w / 3.7)); [red([(-w / 2 + w * i / k, f, 0), (-w / 2 + w * (i + 1) / k, f, 0), (-w / 2 + w * (i + 1) / k, f * .45, h), (-w / 2 + w * i / k, f * .45, h)], (1, .8)) for i in range(k)]; [red([(-w / 2 + w * i / k, 0, h), (-w / 2 + w * (i + 1) / k, 0, h), (-w / 2 + w * (i + 1) / k, f * .45, h), (-w / 2 + w * i / k, f * .45, h)], (1, .3)) for i in range(k)]
        for x in (-w / 2, w / 2): red([(x, 0, 0), (x, f, 0), (x, f * .45, h), (x, 0, h)], (.6, .8))
    arco('arco', 7.32, 2.44, 2.0); arco('arco_chico', 4.0, 2.0, 1.2)
    m = nuevo('aro', M()); m.tubo((0, 0, 0), (0, 0, 3.3), .09, GO); m.tubo((0, 0, 3.2), (0, 1.1, 3.4), .06, GO, 5); m.caja((-.9, 1.1, 2.9, .9, 1.15, 3.95), BLANCO, abajo=True); [m.tubo((.23 * math.cos(a), 1.42 + .23 * math.sin(a), 3.05), (.23 * math.cos(a + .79), 1.42 + .23 * math.sin(a + .79), 3.05), .015, hexa('e2571e'), 4, tapa=False) for a in np.arange(0, 6.28, .785)]
    m = nuevo('torre_luz', M()); m.tubo((0, 0, 0), (0, 0, 15), .2, G, 7, .1); m.caja((-1.5, -.1, 14.6, 1.5, .1, 16.2), GO, abajo=True); [m.caja((-1.35 + i * .7, .1, 14.75 + j * .7, -.8 + i * .7, .2, 15.3 + j * .7), hexa('fffbe0'), abajo=True) for i in range(4) for j in range(2)]; LIB[-1] = (m, m)
    m = nuevo('hamacas', M()); [m.tubo((x, s * 1.1, 0), (x, 0, 2.3), .04, hexa('d23b2e'), 5) for x in (-1.8, 1.8) for s in (-1, 1)]; m.tubo((-1.8, 0, 2.3), (1.8, 0, 2.3), .04, hexa('d23b2e'), 5)
    for x in (-.8, .8): [m.tubo((x + s * .2, 0, .5), (x + s * .2, 0, 2.3), .01, GRIS, 4) for s in (-1, 1)]; m.caja((x - .24, -.12, .46, x + .24, .12, .5), NEGRO, abajo=True)
    m = nuevo('tobogan', M()); m.caja((-.4, -.4, 1.5, .4, .4, 1.55), hexa('2b6cb0'), abajo=True); [m.tubo((x, y, 0), (x, y, 2.3), .035, hexa('f0b429'), 5) for x in (-.4, .4) for y in (-.4, .4)]; m.liso([(-.3, -.4, 1.5), (-.3, -3, .2), (.3, -3, .2), (.3, -.4, 1.5)], hexa('d8dde0')); [m.caja((-.4, .4 + i * .13, 1.25 - i * .28, .4, .46 + i * .13, 1.3 - i * .28), hexa('f0b429')) for i in range(5)]
    m = nuevo('fuente', M()); m.tubo((0, 0, 0), (0, 0, .5), 3, HOR, 20, tapa=False); m.tubo((0, 0, .0), (0, 0, .4), 2.8, hexa('5f97a8'), 20); m.tubo((0, 0, 0), (0, 0, 1.7), .3, HOR, 8); m.tubo((0, 0, 1.5), (0, 0, 1.75), .5, HOR, 14, 1.3); m.tubo((0, 0, 1.7), (0, 0, 2.4), .15, HOR, 8)
    m = nuevo('monumento', M()); m.caja((-2.2, -2.2, 0, 2.2, 2.2, .3), HOR); m.caja((-1.7, -1.7, .3, 1.7, 1.7, .6), HOR); m.caja((-.9, -.9, .6, .9, .9, 3.4), hexa('cfc8b8')); BR = hexa('4d5a4c'); m.tubo((0, 0, 3.4), (0, 0, 4.7), .34, BR, 8, .3); m.tubo((0, 0, 4.7), (0, 0, 5.4), .38, BR, 8, .24); m.tubo((0, 0, 5.4), (0, 0, 5.8), .15, BR, 8, .15); m.tubo((-.3, 0, 5.2), (-.6, .3, 4.5), .09, BR, 6); m.tubo((.3, 0, 5.2), (.75, .4, 5.5), .09, BR, 6); LIB[-1] = (m, m)
    m = nuevo('canon', M()); m.tubo((0, -.9, .65), (0, .9, .85), .16, NEGRO, 8, .11); [m.tubo((x, -.3, .35), (x + .08, -.3, .35), .35, MAD, 10) for x in (-.4, .32)]
    m = nuevo('arbusto', M())
    for i in range(3): a = i * math.pi / 3; x, y = math.cos(a) * .7, math.sin(a) * .7; m.celda([(-x, -y, 0), (x, y, 0), (x, y, 1.1), (-x, -y, 1.1)], 29, 0, (0, 0, .5, .4), True)
    m = nuevo('maceta', M()); m.tubo((0, 0, 0), (0, 0, .5), .35, HOR, 8, .45); m.tubo((0, 0, .4), (0, 0, .95), .4, VE, 7, .12)
    m = nuevo('esquinero', M()); m.tubo((0, 0, 0), (0, 0, 3.0), .035, GO, 5)
    m = nuevo('monopatin', M()); m.caja((-.09, -.42, .12, .09, .36, .17), NEGRO, abajo=True); m.tubo((0, .36, .15), (0, .5, .13), .035, hexa('e2571e'), 6); m.tubo((0, .5, .13), (0, .4, 1.06), .024, G, 6); m.tubo((-.25, .4, 1.06), (.25, .4, 1.06), .018, NEGRO, 6); [m.tubo((-.028, y, .12), (.028, y, .12), .12, NEGRO, 12) for y in (-.5, .5)]; [m.tubo((x, y, .12), (x + .004, y, .12), .06, hexa('e2571e'), 8) for y in (-.5, .5) for x in (-.032, .028)]; m.caja((-.05, -.62, .2, .05, -.38, .23), hexa('e2571e'), abajo=True)
CEL = None
