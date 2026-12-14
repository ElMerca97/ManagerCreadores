// Camisetas hechas a partir de diseños (tools/creadores/fotos/<club>_diseno_N.png: frente a la izquierda,
// espalda a la derecha, fondo blanco). Reemplaza al pegado de kit_disenos.ps1, que ponía el torso de la foto
// en un rectángulo: el cuello dibujado caía en el pecho y los hombros salían de estirar el borde de arriba.
//
// El atlas de la camiseta del juego (1024 px) es una camiseta desplegada: el frente en x 0-512 y la espalda en
// x 512-1024, vista como en la foto (frente: el lado derecho del jugador a la izquierda; espalda: su izquierdo a
// la izquierda). Arriba (y≈7) está la línea de los hombros de puño a puño, con el cuello en el medio; el puño es
// la columna del borde (x≈6), las axilas están en y≈176 y el bajo en y≈410. Los puntos salen de fullbody.ase.
// La foto se deforma con una malla de celdas (bilineales) cuyos vértices son esos mismos puntos reconocidos en
// la foto: hombro, cuello, puño, axila y bajo. Pantalón y medias van lisos del color de la camiseta (Maldonado trae
// su pantalón de diseño: maldonado_short.js).
//
// Uso: node tools/creadores/kit_disenos.js [--debug carpeta]   (escribe en data/ y out/)
const fs = require("fs"), path = require("path"), PNG = require("./cuerpo/png");
const ROOT = path.resolve(__dirname, "../..");
const TEAMS = "databases/default/images_teams";
const FOTOS = path.join(__dirname, "fotos");

// neck: borde del cuello del frente (lado izquierdo: esquina, intermedio, punta), medido a mano sobre la foto
// base: pantalón y medias; trim: banda de las medias; bg: luz mínima del fondo blanco de la foto
// (la camiseta blanca de Garra llega a 236, su fondo no baja de 248)
const DESIGNS = [
  { club: "maldonado_creadores", file: "maldonado", n: 1, base: [22, 27, 48], trim: [240, 224, 196], bg: 236, neck: [[378, 35], [400, 88], [463, 120]] },
  { club: "maldonado_creadores", file: "maldonado", n: 2, base: [22, 27, 48], trim: [236, 232, 220], bg: 236, neck: [[382, 67], [399, 89], [446, 125]] },
  { club: "garra_futbol", n: 1, base: [190, 10, 25], trim: [240, 238, 242], bg: 236, neck: [[377, 62], [398, 91], [456, 138]] },
  { club: "garra_futbol", n: 2, base: [232, 232, 236], trim: [3, 125, 36], bg: 248, neck: [[385, 68], [404, 86], [457, 107]] },
  { club: "club_moda", n: 1, base: [18, 18, 18], trim: [253, 85, 148], bg: 236, neck: [[381, 52], [402, 83], [462, 128]] },
  { club: "club_moda", n: 2, base: [14, 13, 16], trim: [250, 60, 135], bg: 236, neck: [[383, 65], [404, 87], [458, 150]] },
  { club: "ferrocarril", n: 1, base: [5, 75, 28], trim: [245, 245, 245], bg: 236, neck: [[408, 80], [422, 95], [463, 137]] },
  { club: "los_ninos", n: 1, base: [22, 30, 70], trim: [205, 165, 80], bg: 236, neck: [[560, 50], [605, 130], [670, 185]] },
  { club: "los_ninos", n: 2, base: [22, 30, 70], trim: [240, 190, 40], bg: 236, neck: [[440, 70], [475, 150], [582, 240]] },
  { club: "ferrocarril", n: 2, base: [25, 25, 25], trim: [90, 230, 40], bg: 236, neck: [[398, 75], [415, 95], [468, 150]] },
];

// puntos del atlas (fullbody.ase, objeto "body"): lado izquierdo de cada panel; el derecho es el espejo
const ATLAS = {
  front: { tip: [6, 7], cuff: [6, 143], shoulder: [116, 7], neck: [[218, 7], [228, 26], [256, 44]], armpit: [111, 176], hem: [111, 411], hemC: 420, mid: 256 },
  back: { tip: [517, 7], cuff: [517, 144], shoulder: [628, 7], neck: [[731, 7], [753, 13], [768, 14]], armpit: [623, 176], hem: [623, 410], hemC: 404, mid: 768 },
};

// ---------- foto: silueta y puntos ----------
function background(img, light) {
  const { w, h, data } = img, bg = new Uint8Array(w * h), q = [];
  const isLight = (i) => Math.min(data[i * 4], data[i * 4 + 1], data[i * 4 + 2]) >= light;
  for (let x = 0; x < w; x++) q.push(x, (h - 1) * w + x);
  for (let y = 0; y < h; y++) q.push(y * w, y * w + w - 1);
  while (q.length) {
    const i = q.pop();
    if (bg[i] || !isLight(i)) continue;
    bg[i] = 1;
    const x = i % w;
    if (x > 0) q.push(i - 1);
    if (x < w - 1) q.push(i + 1);
    if (i >= w) q.push(i - w);
    if (i < w * (h - 1)) q.push(i + w);
  }
  return bg;
}

// el fondo toma el color de la tela más cercana: así un punto de la malla que cae apenas afuera no trae blanco
function fillBackground(img, bg) {
  const { w, h, data } = img, out = new Uint8Array(data), seen = new Uint8Array(w * h);
  let front = [];
  for (let i = 0; i < w * h; i++) if (!bg[i]) { seen[i] = 1; front.push(i); }
  while (front.length) {
    const next = [];
    for (const i of front) {
      const x = i % w;
      for (const j of [x > 0 ? i - 1 : -1, x < w - 1 ? i + 1 : -1, i - w, i + w]) {
        if (j < 0 || j >= w * h || seen[j]) continue;
        seen[j] = 1;
        for (let k = 0; k < 3; k++) out[j * 4 + k] = out[i * 4 + k];
        next.push(j);
      }
    }
    front = next;
  }
  return { w, h, ch: 4, data: out };
}

// puntos de una mitad de la foto (x0..x1): frente o espalda. neck: el borde del cuello del frente, lado
// izquierdo [esquina, intermedio, punta de abajo] (se mide a mano: el interior y la tira se confunden de color)
function landmarks(img, bg, x0, x1, neckFront) {
  const { w } = img, H = img.h;
  const L = [], R = [], T = {}, B = {};
  for (let y = 0; y < H; y++) {
    L[y] = R[y] = -1;
    for (let x = x0; x < x1; x++) if (!bg[y * w + x]) { if (L[y] < 0) L[y] = x; R[y] = x; }
  }
  for (let x = x0; x < x1; x++) {
    T[x] = B[x] = -1;
    for (let y = 0; y < H; y++) if (!bg[y * w + x]) { if (T[x] < 0) T[x] = y; B[x] = y; }
  }
  const rows = [...Array(H).keys()].filter((y) => L[y] >= 0), y1 = rows[rows.length - 1];
  // el punto de 'pts' más lejos de la recta a-b (la esquina de un contorno)
  const corner = (pts, a, b) => {
    const dx = b[0] - a[0], dy = b[1] - a[1], n = Math.hypot(dx, dy);
    let best = pts[0], d = -1;
    for (const p of pts) { const e = Math.abs((p[0] - a[0]) * dy - (p[1] - a[1]) * dx) / n; if (e > d) { d = e; best = p; } }
    return best;
  };
  // un lado (s = -1 izquierda, +1 derecha): punta del puño, axila y la esquina de abajo del puño
  const side = (s) => {
    const ext = (y) => (s < 0 ? L[y] : R[y]), outer = (a, b) => (s < 0 ? a < b : a > b);
    let best = null;
    for (const y of rows) if (best === null || outer(ext(y), ext(best))) best = y;
    let last = best; // la punta: el medio de la racha más afuera
    while (L[last + 1] >= 0 && ext(last + 1) === ext(best)) last++;
    const cuffTop = [ext(best), Math.round((best + last) / 2)];
    // la axila: donde el contorno, ya lejos de la punta, baja casi vertical (el costado del torso)
    let ya = last + 1;
    while (ya < y1 - 20 && !(Math.abs(ext(ya) - cuffTop[0]) > 80 && Math.abs(ext(ya + 15) - ext(ya)) <= 4)) ya++;
    const armpit = [ext(ya), ya], under = [];
    for (let y = cuffTop[1]; y < ya; y++) under.push([ext(y), y]);
    return { cuffTop, armpit, cuffBottom: corner(under, cuffTop, armpit) };
  };
  const left = side(-1), right = side(1);
  const torso = rows.filter((y) => y > left.armpit[1] + 20 && y < y1 - 60);
  const cx = Math.round(torso.map((y) => (L[y] + R[y]) / 2).sort((a, b) => a - b)[torso.length >> 1]);
  // esquinas de arriba del cuello por fuera: desde el centro mientras el borde de arriba no baje
  const collar = (s) => { let x = cx; while (T[x + s] >= 0 && T[x + s] <= T[x] + 1) x += s; return x; };
  const mirror = (p) => [2 * cx - p[0], p[1]];
  let neck;
  if (neckFront) neck = { left: neckFront, right: neckFront.map(mirror) };
  else {
    // de espalda el borde del cuello es el de arriba de la tira
    const at = (f, xs) => { const x = Math.round(xs + f * (cx - xs)); return [x, T[x]]; };
    const bl = collar(-1), br = collar(1);
    neck = { left: [[bl, T[bl]], at(0.6, bl), [cx, T[cx]]], right: [[br, T[br]], at(0.6, br), [cx, T[cx]]] };
  }
  // hombro: la esquina del borde de arriba entre la punta del puño y el cuello
  const shoulder = (P, s) => {
    const xc = s < 0 ? collar(-1) : collar(1), pts = [];
    for (let x = P.cuffTop[0]; x !== xc; x -= s) if (T[x] >= 0) pts.push([x, T[x]]);
    return corner(pts, P.cuffTop, [xc, T[xc]]);
  };
  left.shoulder = shoulder(left, -1);
  right.shoulder = shoulder(right, 1);
  return { left, right, neck, cx, B, y1 };
}

// ---------- malla de celdas ----------
// celdas [atlas quad, foto quad] de un panel
function cells(a, p) {
  const out = [];
  const mirror = (pt) => [2 * a.mid - pt[0], pt[1]];
  for (const s of [-1, 1]) {
    const A = (pt) => (s < 0 ? pt : mirror(pt)), P = s < 0 ? p.left : p.right, neck = s < 0 ? p.neck.left : p.neck.right;
    out.push([[A(a.shoulder), A(a.tip), A(a.cuff), A(a.armpit)], [P.shoulder, P.cuffTop, P.cuffBottom, P.armpit]]);
    const topA = [a.shoulder, ...a.neck].map(A), topP = [P.shoulder, ...neck];
    const fa = (x) => Math.abs(x - A(a.armpit)[0]) / Math.abs(a.mid - a.armpit[0]); // 0 en la axila, 1 en el centro
    const armA = topA.map((t) => [t[0], a.armpit[1]]);
    armA[0] = A(a.armpit);
    const hemA = topA.map((t, i) => [i ? t[0] : A(a.hem)[0], Math.round(a.hem[1] + (a.hemC - a.hem[1]) * (i ? fa(t[0]) : 0))]);
    const xs = topA.map((t, i) => (i ? Math.round(P.armpit[0] + fa(t[0]) * (p.cx - P.armpit[0])) : P.armpit[0]));
    const armP = xs.map((x) => [x, P.armpit[1]]);
    const hemP = xs.map((x) => [x, p.B[x] - 3]);
    for (let i = 0; i < topA.length - 1; i++) {
      out.push([[topA[i], topA[i + 1], armA[i + 1], armA[i]], [topP[i], topP[i + 1], armP[i + 1], armP[i]]]);
      out.push([[armA[i], armA[i + 1], hemA[i + 1], hemA[i]], [armP[i], armP[i + 1], hemP[i + 1], hemP[i]]]);
    }
  }
  return out;
}

const bil = (q, s, t) => [0, 1].map((k) => (1 - s) * (1 - t) * q[0][k] + s * (1 - t) * q[1][k] + s * t * q[2][k] + (1 - s) * t * q[3][k]);
// (s, t) del punto dentro del cuadrilátero, por Newton; null si queda afuera
function inverse(q, x, y) {
  let s = 0.5, t = 0.5;
  for (let it = 0; it < 12; it++) {
    const [px, py] = bil(q, s, t), ex = px - x, ey = py - y;
    const dsx = (1 - t) * (q[1][0] - q[0][0]) + t * (q[2][0] - q[3][0]), dsy = (1 - t) * (q[1][1] - q[0][1]) + t * (q[2][1] - q[3][1]);
    const dtx = (1 - s) * (q[3][0] - q[0][0]) + s * (q[2][0] - q[1][0]), dty = (1 - s) * (q[3][1] - q[0][1]) + s * (q[2][1] - q[1][1]);
    const det = dsx * dty - dsy * dtx;
    if (Math.abs(det) < 1e-9) return null;
    s -= (ex * dty - ey * dtx) / det;
    t -= (dsx * ey - dsy * ex) / det;
  }
  const e = 0.002;
  return s >= -e && s <= 1 + e && t >= -e && t <= 1 + e ? [s, t] : null;
}

function sample(img, x, y) {
  const { w, h, data } = img;
  x = Math.min(Math.max(x, 0), w - 1.001); y = Math.min(Math.max(y, 0), h - 1.001);
  const x0 = Math.floor(x), y0 = Math.floor(y), fx = x - x0, fy = y - y0, out = [0, 0, 0];
  for (const [dx, dy, wt] of [[0, 0, (1 - fx) * (1 - fy)], [1, 0, fx * (1 - fy)], [0, 1, (1 - fx) * fy], [1, 1, fx * fy]]) {
    const i = ((y0 + dy) * w + x0 + dx) * 4;
    for (let k = 0; k < 3; k++) out[k] += data[i + k] * wt;
  }
  return out;
}

function make(design, mask, debugDir) {
  const photo = PNG.read(path.join(FOTOS, `${design.file || design.club}_diseno_${design.n}.png`));
  const bg = background(photo, design.bg), filled = fillBackground(photo, bg);
  const half = photo.w >> 1;
  const pf = landmarks(photo, bg, 0, half, design.neck), pb = landmarks(photo, bg, half, photo.w, null);
  const all = [...cells(ATLAS.front, pf), ...cells(ATLAS.back, pb)];
  const S = 1024, out = new Uint8Array(S * S * 4), done = new Uint8Array(S * S);
  for (let i = 0; i < S * S; i++) for (let k = 0; k < 3; k++) out[i * 4 + k] = design.base[k];
  for (let y = 585; y < 615; y++) for (let x = 0; x < 560; x++) for (let k = 0; k < 3; k++) out[(y * S + x) * 4 + k] = design.trim[k]; // medias
  for (const [qa, qp] of all) {
    const xs = qa.map((p) => p[0]), ys = qa.map((p) => p[1]);
    for (let y = Math.max(0, Math.floor(Math.min(...ys))); y <= Math.min(S - 1, Math.ceil(Math.max(...ys))); y++)
      for (let x = Math.max(0, Math.floor(Math.min(...xs))); x <= Math.min(S - 1, Math.ceil(Math.max(...xs))); x++) {
        if (done[y * S + x]) continue;
        const st = inverse(qa, x + 0.5, y + 0.5);
        if (!st) continue;
        const [px, py] = bil(qp, st[0], st[1]), c = sample(filled, px, py);
        for (let k = 0; k < 3; k++) out[(y * S + x) * 4 + k] = Math.round(c[k]);
        done[y * S + x] = 1;
      }
  }
  // lo de la camiseta que no cae en ninguna celda (bordes de pocos píxeles): el color vecino
  let front = [];
  for (let i = 0; i < S * S; i++) if (done[i]) front.push(i);
  for (let pass = 0; pass < 24 && front.length; pass++) {
    const next = [];
    for (const i of front) {
      const x = i % S;
      for (const j of [x > 0 ? i - 1 : -1, x < S - 1 ? i + 1 : -1, i - S, i + S]) {
        if (j < 0 || j >= S * S || done[j] || (j / S | 0) >= 425) continue;
        done[j] = 1;
        for (let k = 0; k < 3; k++) out[j * 4 + k] = out[i * 4 + k];
        next.push(j);
      }
    }
    front = next;
  }
  for (let i = 0; i < S * S; i++) out[i * 4 + 3] = mask.data[i * 4 + 3]; // alfa del kit original del juego
  if (debugDir) {
    const dbg = { w: photo.w, h: photo.h, ch: 4, data: new Uint8Array(photo.data) };
    const dot = (p, c) => { for (let dy = -4; dy <= 4; dy++) for (let dx = -4; dx <= 4; dx++) { const i = ((p[1] + dy) * photo.w + p[0] + dx) * 4; if (i >= 0 && i < dbg.data.length) dbg.data.set(c, i); } };
    const line = (a, b) => { for (let k = 0; k <= 200; k++) { const x = Math.round(a[0] + (b[0] - a[0]) * k / 200), y = Math.round(a[1] + (b[1] - a[1]) * k / 200); const i = (y * photo.w + x) * 4; if (i >= 0 && i < dbg.data.length) dbg.data.set([0, 200, 255, 255], i); } };
    for (const [, qp] of all) for (let k = 0; k < 4; k++) { line(qp[k], qp[(k + 1) % 4]); dot(qp[k], [255, 0, 0, 255]); }
    PNG.write(path.join(debugDir, `${design.club}_${design.n}_puntos.png`), dbg);
  }
  return { w: S, h: S, ch: 4, data: out };
}

if (require.main === module) {
  const di = process.argv.indexOf("--debug"), debugDir = di > 0 ? process.argv[di + 1] : null;
  const mask = PNG.read(path.join(ROOT, "data", TEAMS, "eredivisie/afcajax_kit_01.png"));
  if (mask.w !== 1024) throw new Error("la máscara no es de 1024 px");
  for (const d of DESIGNS) {
    const kit = make(d, mask, debugDir);
    if (d.club === "maldonado_creadores") require("./maldonado_short").paint(kit, d.n); // su pantalón de diseño
    for (const base of ["data", "out"]) {
      const dir = path.join(ROOT, base, TEAMS, "creadores", d.club);
      if (fs.existsSync(dir)) PNG.write(path.join(dir, `${d.club}_kit_0${d.n}.png`), kit);
    }
    console.log("camiseta", d.club, d.n);
  }
}

module.exports = { make, landmarks, ATLAS, DESIGNS };
