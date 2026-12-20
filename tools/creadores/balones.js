// Pelotas y uniformes de árbitro para elegir antes del partido (opciones del partido).
//
// Pelotas: la textura se pinta sobre la esfera de verdad. Se recorre cada triángulo de balls/generic.ase en el
// espacio de la textura (u, v) y a cada píxel le toca el punto 3D que interpolaría el juego; el diseño es una
// función de esa dirección (paneles del icosaedro truncado, gajos, espirales...), así no se estira en los polos.
// Escribe balls/ball_N.png, generic_N.ase (la misma malla con su textura) y generic_N.object, más una vista
// previa en media/menu/balones/ball_N.png. N = 1..10 (0 es la pelota original).
//
// Árbitros: referee_kit.png (verde) recoloreado: la camiseta a un color y pantalón y medias a otro, con su sombra.
// Escribe players/textures/referee_kit_N.png, N = 1..4.
//
// Uso: node tools/creadores/balones.js   (escribe en data/ y out/)
const fs = require("fs"), path = require("path"), PNG = require("./cuerpo/png");
const ROOT = path.resolve(__dirname, "../..");
const OUTS = ["data", "out"].map(d => path.join(ROOT, d));
const BALLS = "media/objects/balls";

// ---------- vectores ----------
const norm = v => { const l = Math.hypot(v[0], v[1], v[2]) || 1; return [v[0] / l, v[1] / l, v[2] / l]; };
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const mix = (a, b, t) => [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t];
const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
const smooth = (e0, e1, x) => { const t = clamp((x - e0) / (e1 - e0), 0, 1); return t * t * (3 - 2 * t); };

// centros de los paneles del icosaedro truncado: 12 pentágonos (vértices del icosaedro) y 20 hexágonos (caras)
const PHI = (1 + Math.sqrt(5)) / 2;
const ICO = [];
for (const a of [-1, 1]) for (const b of [-PHI, PHI]) ICO.push(norm([0, a, b]), norm([a, b, 0]), norm([b, 0, a]));
const ICO_FACES = [];
for (let i = 0; i < 12; i++) for (let j = i + 1; j < 12; j++) for (let k = j + 1; k < 12; k++) {
  const e = 1 / Math.sqrt(1 + PHI * PHI) * 2 + 1e-3; // largo de la arista (radio 1)
  const d = (p, q) => Math.hypot(p[0] - q[0], p[1] - q[1], p[2] - q[2]);
  if (d(ICO[i], ICO[j]) < e && d(ICO[j], ICO[k]) < e && d(ICO[i], ICO[k]) < e) ICO_FACES.push(norm([ICO[i][0] + ICO[j][0] + ICO[k][0], ICO[i][1] + ICO[j][1] + ICO[k][1], ICO[i][2] + ICO[j][2] + ICO[k][2]]));
}
if (ICO.length !== 12 || ICO_FACES.length !== 20) throw new Error("icosaedro mal armado: " + ICO.length + " " + ICO_FACES.length);
const PANELS = ICO.map(c => ({ c, pent: true })).concat(ICO_FACES.map(c => ({ c, pent: false })));
// los dos paneles más cercanos: cuál es y qué tan cerca está de la costura (0 = sobre la costura)
function panel(p, list = PANELS) {
  let b1 = -2, b2 = -2, i1 = 0;
  for (let i = 0; i < list.length; i++) { const d = dot(p, list[i].c); if (d > b1) { b2 = b1; b1 = d; i1 = i; } else if (d > b2) b2 = d; }
  return { i: i1, pent: list[i1].pent, seam: Math.acos(clamp(b2, -1, 1)) - Math.acos(clamp(b1, -1, 1)) };
}
// costura: línea gris clara de ~1,4 grados
const seamed = (col, seam, line = [70, 70, 75], w = 0.024) => mix(line, col, smooth(w * 0.5, w, seam));

// puntos repartidos para las facetas del diseño Diamante (espiral de Fibonacci, fija)
const FIB = [];
for (let i = 0; i < 60; i++) { const y = 1 - (i + 0.5) / 30, r = Math.sqrt(Math.max(0, 1 - y * y)), t = i * Math.PI * (3 - Math.sqrt(5)); FIB.push({ c: [r * Math.cos(t), r * Math.sin(t), y], pent: false }); }

// ---------- los 10 diseños (dirección unitaria -> color) ----------
const WHITE = [242, 242, 238], BLACK = [22, 22, 26];
const DESIGNS = [
  { name: "Clásica", f: p => { const q = panel(p); return seamed(q.pent ? BLACK : WHITE, q.seam); } },
  { name: "Invierno", f: p => { const q = panel(p); return seamed(q.pent ? [20, 24, 60] : [255, 132, 20], q.seam, [120, 60, 10]); } },
  { name: "Hélice", f: p => { // dos bandas en espiral, roja y azul, sobre blanco
    const lon = Math.atan2(p[1], p[0]), lat = Math.asin(clamp(p[2], -1, 1));
    const s = Math.sin(lon * 2 + lat * 4);
    return s > 0.55 ? [210, 30, 40] : s < -0.55 ? [25, 70, 190] : Math.abs(s) > 0.45 ? [30, 30, 35] : WHITE; } },
  { name: "Creadores", f: p => { const q = panel(p); return seamed(q.pent ? [230, 180, 60] : [24, 34, 74], q.seam, [240, 205, 110], 0.04); } },
  { name: "Celeste", f: p => { // olas celestes alrededor
    const lon = Math.atan2(p[1], p[0]), w = p[2] * 5 + Math.sin(lon * 3) * 0.6;
    const t = (w % 2 + 2) % 2;
    return t < 0.55 ? [95, 175, 235] : t < 0.7 ? [30, 60, 140] : WHITE; } },
  { name: "Fuego", f: p => { // llamas: de rojo abajo a amarillo arriba, con lenguas
    const lon = Math.atan2(p[1], p[0]), h = p[2] + 0.25 * Math.sin(lon * 5 + p[2] * 3) + 0.12 * Math.sin(lon * 11);
    const t = clamp((h + 1) / 2, 0, 1);
    return t < 0.35 ? [150, 15, 10] : t < 0.6 ? [235, 70, 15] : t < 0.8 ? [255, 170, 20] : [255, 235, 120]; } },
  { name: "Noche", f: p => { // negra con tres círculos máximos de neón
    const axes = [norm([1, 0.2, 0.1]), norm([0.1, 1, -0.3]), norm([-0.2, 0.3, 1])], cols = [[60, 255, 140], [40, 220, 255], [255, 60, 200]];
    let c = [18, 18, 24];
    axes.forEach((a, i) => { const d = Math.abs(dot(p, a)); c = mix(cols[i], c, smooth(0.035, 0.07, d)); });
    return c; } },
  { name: "Retro", f: p => { // cuero marrón de tiras (como las de antes): 3 tiras por cara del cubo, cruzadas
    const a = [Math.abs(p[0]), Math.abs(p[1]), Math.abs(p[2])];
    const k = a[0] > a[1] && a[0] > a[2] ? 0 : a[1] > a[2] ? 1 : 2, m = a[k];
    const u = p[(k + 1) % 3] / m, v = p[(k + 2) % 3] / m; // -1..1 en la cara
    const s = (k % 2 === 0 ? u : v) * 1.5 + 1.5, edge = Math.min(Math.abs(s - 1), Math.abs(s - 2), 1 - Math.max(Math.abs(u), Math.abs(v)));
    const tone = [[140, 82, 40], [128, 72, 34], [150, 90, 46]][Math.min(2, Math.floor(s))];
    return mix([60, 32, 16], tone, smooth(0.02, 0.05, edge)); } },
  { name: "Playa", f: p => { // seis gajos de colores con los polos blancos
    if (Math.abs(p[2]) > 0.93) return WHITE;
    const lon = (Math.atan2(p[1], p[0]) + Math.PI) / (2 * Math.PI), cols = [[230, 40, 50], [255, 150, 30], [250, 220, 40], [60, 190, 80], [40, 120, 220], [150, 70, 200]];
    const g = lon * 6, edge = Math.abs(g - Math.round(g));
    return mix(WHITE, cols[Math.floor(g) % 6], smooth(0.02, 0.05, edge)); } },
  { name: "Diamante", f: p => { // facetas de hielo como la Copa Diamante
    const q = panel(p, FIB), sh = 0.75 + 0.25 * Math.sin(q.i * 2.7);
    return seamed([150 * sh + 60, 215 * sh + 30, 245], q.seam, [245, 255, 255], 0.03); } },
];

// ---------- la malla de la pelota ----------
const aseSrc = fs.readFileSync(path.join(ROOT, "out", BALLS, "generic.ase"), "utf8");
const grab = (re) => [...aseSrc.matchAll(re)].map(m => m.slice(1).map(Number));
const verts = grab(/\*MESH_VERTEX\s+(\d+)\s+(\S+)\s+(\S+)\s+(\S+)/g).map(r => [r[1], r[2], r[3]]);
const faces = grab(/\*MESH_FACE\s+(\d+):\s+A:\s+(\d+)\s+B:\s+(\d+)\s+C:\s+(\d+)/g).map(r => [r[1], r[2], r[3]]);
const tverts = grab(/\*MESH_TVERT\s+(\d+)\s+(\S+)\s+(\S+)\s+(\S+)/g).map(r => [r[1], r[2]]);
const tfaces = grab(/\*MESH_TFACE\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)/g).map(r => [r[1], r[2], r[3]]);
if (verts.length !== 102 || faces.length !== 200 || tverts.length !== 128 || tfaces.length !== 200) throw new Error("generic.ase inesperado");

// dirección 3D de cada píxel de la textura (fila 0 = v 1, el polo de arriba)
const T = 512, dir = new Array(T * T).fill(null);
faces.forEach((f, n) => {
  const tf = tfaces[n], uv = tf.map(i => [tverts[i][0] * T, (1 - tverts[i][1]) * T]), P = f.map(i => verts[i]);
  const minX = Math.floor(Math.min(...uv.map(q => q[0]))), maxX = Math.ceil(Math.max(...uv.map(q => q[0])));
  const minY = Math.floor(Math.min(...uv.map(q => q[1]))), maxY = Math.ceil(Math.max(...uv.map(q => q[1])));
  const [a, b, c] = uv, den = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1]);
  if (Math.abs(den) < 1e-9) return;
  for (let y = Math.max(0, minY - 1); y <= Math.min(T - 1, maxY + 1); y++) for (let x = Math.max(0, minX - 1); x <= Math.min(T - 1, maxX + 1); x++) {
    const px = x + 0.5, py = y + 0.5;
    const l1 = ((b[1] - c[1]) * (px - c[0]) + (c[0] - b[0]) * (py - c[1])) / den, l2 = ((c[1] - a[1]) * (px - c[0]) + (a[0] - c[0]) * (py - c[1])) / den, l3 = 1 - l1 - l2;
    if (l1 < -0.02 || l2 < -0.02 || l3 < -0.02) continue; // un poco de margen: sin rendijas en las costuras
    dir[y * T + x] = norm([P[0][0] * l1 + P[1][0] * l2 + P[2][0] * l3, P[0][1] * l1 + P[1][1] * l2 + P[2][1] * l3, P[0][2] * l1 + P[1][2] * l2 + P[2][2] * l3]);
  }
});
// lo que no cae en ningún triángulo toma el vecino más cercano de su fila (no se ve, pero el filtrado lo mezcla)
let holes = 0;
for (let y = 0; y < T; y++) for (let x = 0; x < T; x++) if (!dir[y * T + x]) {
  holes++;
  for (let r = 1; r < T; r++) { const l = dir[y * T + Math.max(0, x - r)], rr = dir[y * T + Math.min(T - 1, x + r)]; if (l || rr) { dir[y * T + x] = l || rr; break; } }
  if (!dir[y * T + x]) dir[y * T + x] = [0, 0, y < T / 2 ? 1 : -1];
}

function writeAll(rel, img) { for (const o of OUTS) { fs.mkdirSync(path.dirname(path.join(o, rel)), { recursive: true }); PNG.write(path.join(o, rel), img); } }
function writeText(rel, text) { for (const o of OUTS) fs.writeFileSync(path.join(o, rel), text); }

DESIGNS.forEach((d, k) => {
  const n = k + 1, tex = { w: T, h: T, ch: 3, data: new Uint8Array(T * T * 3) };
  for (let i = 0; i < T * T; i++) { const c = d.f(dir[i]); tex.data.set(c.map(v => clamp(Math.round(v), 0, 255)), i * 3); }
  writeAll(`${BALLS}/ball_${n}.png`, tex);
  writeText(`${BALLS}/generic_${n}.ase`, aseSrc.replace('*BITMAP "media/objects/balls/ball.jpg"', `*BITMAP "media/objects/balls/ball_${n}.png"`));
  writeText(`${BALLS}/generic_${n}.object`, fs.readFileSync(path.join(ROOT, "out", BALLS, "generic.object"), "utf8").replace("generic.ase", `generic_${n}.ase`));
  // vista previa: la pelota vista de frente con luz arriba a la izquierda
  const S = 128, pv = { w: S, h: S, ch: 4, data: new Uint8Array(S * S * 4) }, L = norm([-0.5, 0.6, 0.65]);
  for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) {
    const sx = (x + 0.5) / S * 2 - 1, sy = 1 - (y + 0.5) / S * 2, r2 = sx * sx + sy * sy;
    if (r2 > 1) continue;
    const z = Math.sqrt(1 - r2), nrm = [sx, sy, z];
    const p = norm([dot(nrm, [0.94, 0, -0.34]), dot(nrm, [0.3, 0.45, 0.84]), dot(nrm, [0.16, -0.89, 0.42])]); // un poco girada: se ven los paneles
    const c = d.f(p), light = 0.45 + 0.55 * Math.max(0, dot(nrm, L)), spec = Math.pow(Math.max(0, dot(nrm, norm([L[0], L[1], L[2] + 1]))), 30) * 70;
    const a = clamp((1 - Math.sqrt(r2)) * S * 0.5, 0, 1); // borde suave
    pv.data.set([...c.map(v => clamp(Math.round(v * light + spec), 0, 255)), Math.round(a * 255)], (y * S + x) * 4);
  }
  writeAll(`media/menu/balones/ball_${n}.png`, pv);
});

// ---------- árbitros ----------
const REF = [
  { name: "Negro", shirt: [30, 30, 34], shorts: [14, 14, 16] },
  { name: "Amarillo", shirt: [228, 236, 40], shorts: [20, 20, 24] },
  { name: "Rojo", shirt: [196, 28, 36], shorts: [20, 20, 24] },
  { name: "Celeste", shirt: [96, 172, 228], shorts: [22, 32, 74] },
];
const ref = PNG.read(path.join(ROOT, "out/media/objects/players/textures/referee_kit.png"));
const lum = (r, g, b) => 0.3 * r + 0.59 * g + 0.11 * b;
const SHIRT_L = lum(41, 139, 29), SHORTS_L = lum(43, 86, 36); // el verde de la camiseta y el oscuro del pantalón
let shirtPx = 0, shortPx = 0;
REF.forEach((r, k) => {
  const out = { w: ref.w, h: ref.h, ch: ref.ch, data: Uint8Array.from(ref.data) };
  for (let i = 0; i < ref.w * ref.h; i++) {
    const o = i * ref.ch, R = ref.data[o], G = ref.data[o + 1], B = ref.data[o + 2];
    if (G < 40 || G < R * 1.2 || G < B * 1.2) continue; // negro de fondo y bordes: queda igual
    const l = lum(R, G, B), isShirt = Math.abs(l - SHIRT_L) < Math.abs(l - SHORTS_L);
    const base = isShirt ? r.shirt : r.shorts, k2 = l / (isShirt ? SHIRT_L : SHORTS_L);
    if (k === 0) isShirt ? shirtPx++ : shortPx++;
    out.data[o] = clamp(Math.round(base[0] * k2), 0, 255); out.data[o + 1] = clamp(Math.round(base[1] * k2), 0, 255); out.data[o + 2] = clamp(Math.round(base[2] * k2), 0, 255);
  }
  writeAll(`media/objects/players/textures/referee_kit_${k + 1}.png`, out);
});

// autocontrol: la malla cubre casi toda la textura y el recoloreo tocó camiseta y pantalón
if (holes > T * T * 0.25) throw new Error("la malla cubre poco la textura: " + holes);
if (shirtPx < 50000 || shortPx < 20000) throw new Error("recoloreo raro: " + shirtPx + " " + shortPx);
console.log("ok pelotas " + DESIGNS.length + " (" + DESIGNS.map(d => d.name).join(", ") + "), árbitros " + REF.length + ", huecos " + holes);
module.exports = { DESIGNS: DESIGNS.map(d => d.name), REFEREES: REF.map(r => r.name) };
