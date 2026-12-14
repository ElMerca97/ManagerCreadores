// Cara "escaneada" de un jugador a partir de fotos: una de frente y dos de perfil (tools/creadores/fotos/jugadores/
// <jugador>_frente.jpg, _perfil_der.jpg —se ve su lado izquierdo— y _perfil_izq.jpg —su lado derecho—).
//
// Escribe en media/objects/players/caras3d/ (data/ y out/):
//  - <jugador>.png: la textura de la cabeza de Quaternius (misma distribución que qhead0N.png) con las fotos proyectadas
//    sobre la cabeza ya deformada: la de frente donde la piel mira adelante, cada perfil en su costado, mezcladas según
//    hacia dónde mira cada punto. Lo que ninguna foto ve (nuca, arriba, cuello bajo la camiseta) queda del qhead de su
//    tono. Antes se les saca a las fotos la luz de la pieza (dividiendo por la piel muy desenfocada) y se las lleva al
//    tono de piel del cuerpo (skin0N), así la unión con el cuello y los brazos no se nota.
//  - <jugador>.txt: piel, peinado, color de pelo y de ojos que el juego le fija (el editor no los deja cambiar) y la
//    forma: una línea "v x y z nx ny nz" por vértice de la cabeza (posición original y nueva, en el marco del peinado).
//    El juego toma la del vértice más cercano (cara.cpp Cara::ShapeScan); los ojos no se mueven.
//
// La forma es un esculpido a mano según las fotos (ancho de mandíbula y cachetes, mentón con barba), no una medición
// 3D: los parámetros de cada jugador van en JUGADORES, con los puntos de referencia marcados en cada foto (píxeles).
// Uso: node tools/creadores/cuerpo/escaneo.js [jugador]
const fs = require("fs");
const path = require("path");
const { execFileSync } = require("child_process");
const Q = require("./cabeza_q");
const E = require("./esqueleto");

const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
const smooth = (e0, e1, x) => { const t = clamp((x - e0) / (e1 - e0), 0, 1); return t * t * (3 - 2 * t); };
const SKINS = [[228, 185, 163], [183, 151, 132], [144, 115, 96], [102, 74, 55]]; // como cabeza_q.js
const FOTOS = path.join(__dirname, "..", "fotos", "jugadores");

// Puntos en el marco del peinado (x izquierda del jugador, -y adelante, z arriba): centros de los ojos, ranura de la
// boca (y adelante del labio), conducto de la oreja. Cada foto marca los mismos en píxeles.
const C = Q.centers();
const REF = {
  eyeR: [-C.eyeL[0], C.eyeL[2]], eyeL: [C.eyeL[0], C.eyeL[2]], mouth: [0, C.mouth[2]],
  iris: [-(C.eyeL[1] - 0.012), C.eyeL[2]], lips: [-C.mouth[1], C.mouth[2]], ear: [0.0, 0.137], // perfiles: (-y, z)
};

const JUGADORES = {
  guillermo_mercadal: {
    nombre: ["Guillermo", "Mercadal"], peinado: "colita", pelo: "black", ojos: 0, // ojos: marrón oscuro
    frente: { eyeR: [743, 1097], eyeL: [1022, 1090], mouth: [885, 1397] },
    der: { iris: [1000, 1112], lips: [1140, 1365], ear: [640, 1290] },   // perfil: se ve su lado izquierdo
    izq: { iris: [835, 1087], lips: [680, 1340], ear: [1240, 1240] },    // perfil: se ve su lado derecho
    forma: { mandibula: 0.24, cachetes: 0.09, menton: 0.005, papada: 0.01 }, // cara ancha: mandíbula ~2x la distancia entre ojos (foto de frente)
  },
};

// ---------- forma ----------
function deform(h, f) {
  let [x, y, z] = h;
  const front = smooth(0.0, -0.06, y);                                     // 0 atrás de las orejas, 1 en la cara
  const jaw = smooth(0.03, 0.06, z) * smooth(0.125, 0.09, z);
  x *= 1 + f.mandibula * jaw * front;
  const cheek = smooth(0.09, 0.115, z) * smooth(0.16, 0.135, z) * smooth(0.035, 0.06, Math.abs(x));
  x *= 1 + f.cachetes * cheek * front;
  const chin = Math.exp(-((x / 0.03) ** 2 + ((z - 0.06) / 0.025) ** 2)) * smooth(-0.08, -0.11, y);
  y -= f.menton * chin; z -= f.menton * 0.8 * chin;                        // el mentón con la barba, más largo
  const under = Math.exp(-((x / 0.04) ** 2 + ((z - 0.045) / 0.02) ** 2)) * smooth(-0.03, -0.07, y) * smooth(-0.115, -0.09, y);
  y -= f.papada * under; z -= f.papada * 0.5 * under;                      // papada
  return [x, y, z];
}

// ---------- fotos ----------
function readPhoto(file) {
  const [w, h] = execFileSync("ffprobe", ["-v", "error", "-show_entries", "stream=width,height", "-of", "csv=p=0", file]).toString().trim().split(",").map(Number);
  const raw = execFileSync("ffmpeg", ["-loglevel", "error", "-i", file, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], { maxBuffer: 1 << 28 });
  return { w, h, d: Float32Array.from(raw) };
}
// afín de (a, b) del marco a píxeles a partir de tres pares de puntos
function affine(src, dst) {
  const [[a0, b0], [a1, b1], [a2, b2]] = src, det = (a1 - a0) * (b2 - b0) - (a2 - a0) * (b1 - b0);
  const solve = (k) => {
    const v0 = dst[0][k], v1 = dst[1][k], v2 = dst[2][k];
    const p = ((v1 - v0) * (b2 - b0) - (v2 - v0) * (b1 - b0)) / det, q = ((a1 - a0) * (v2 - v0) - (a2 - a0) * (v1 - v0)) / det;
    return [p, q, v0 - p * a0 - q * b0];
  };
  const X = solve(0), Y = solve(1);
  return (a, b) => [X[0] * a + X[1] * b + X[2], Y[0] * a + Y[1] * b + Y[2]];
}
// saca la luz de la pieza: cada canal dividido por la piel desenfocada (solo piel cerca de la cara: convolución normalizada)
function delight(img, center, radius, target) {
  const { w, h, d } = img, R = Math.round(radius / 3);
  const skin = new Float32Array(w * h), acc = [0, 1, 2].map(() => new Float32Array(w * h));
  for (let i = 0; i < w * h; i++) {
    const r = d[i * 3], g = d[i * 3 + 1], b = d[i * 3 + 2], x = i % w, y = (i - x) / w;
    const near = Math.hypot((x - center[0]) / radius, (y - center[1]) / (radius * 1.3)) < 1;
    const s = near && r > g && g > b && r - b > 25 && 0.3 * r + 0.59 * g + 0.11 * b > 70 ? 1 : 0;
    skin[i] = s;
    for (let k = 0; k < 3; k++) acc[k][i] = d[i * 3 + k] * s;
  }
  const box = (f) => { // tres pasadas de caja (casi gaussiano), separable
    let a = f, t = new Float32Array(w * h);
    for (let pass = 0; pass < 3; pass++) {
      for (let y = 0; y < h; y++) { let s = 0; for (let x = -R; x <= R; x++) s += a[y * w + clamp(x, 0, w - 1)]; for (let x = 0; x < w; x++) { t[y * w + x] = s / (2 * R + 1); s += a[y * w + clamp(x + R + 1, 0, w - 1)] - a[y * w + clamp(x - R, 0, w - 1)]; } }
      const o = new Float32Array(w * h);
      for (let x = 0; x < w; x++) { let s = 0; for (let y = -R; y <= R; y++) s += t[clamp(y, 0, h - 1) * w + x]; for (let y = 0; y < h; y++) { o[y * w + x] = s / (2 * R + 1); s += t[clamp(y + R + 1, 0, h - 1) * w + x] - t[clamp(y - R, 0, h - 1) * w + x]; } }
      a = o;
    }
    return a;
  };
  const m = box(skin), low = acc.map(box);
  const out = new Float32Array(d.length);
  for (let i = 0; i < w * h; i++) {
    const wgt = m[i];
    for (let k = 0; k < 3; k++) {
      const base = wgt > 0.02 ? low[k][i] / wgt : target[k];
      out[i * 3 + k] = d[i * 3 + k] * Math.pow(target[k] / Math.max(base, 8), 0.75);
    }
  }
  return { w, h, d: out };
}
function sample(img, x, y) {
  if (x < 0 || y < 0 || x > img.w - 2 || y > img.h - 2) return null;
  const x0 = Math.floor(x), y0 = Math.floor(y), fx = x - x0, fy = y - y0, c = [0, 0, 0];
  for (const [dx, dy, wt] of [[0, 0, (1 - fx) * (1 - fy)], [1, 0, fx * (1 - fy)], [0, 1, (1 - fx) * fy], [1, 1, fx * fy]])
    for (let k = 0; k < 3; k++) c[k] += img.d[((y0 + dy) * img.w + x0 + dx) * 3 + k] * wt;
  return c;
}

function build(slug) {
  const J = JUGADORES[slug];
  if (!J) throw new Error("no hay datos de " + slug);
  const { head } = Q.meshes();
  const V = head.v.map((p) => deform(p, J.forma));
  // normales de vértice de la cabeza deformada
  const N = V.map(() => [0, 0, 0]);
  for (const [a, b, c] of head.f) {
    const u = [0, 1, 2].map((k) => V[b][k] - V[a][k]), v = [0, 1, 2].map((k) => V[c][k] - V[a][k]);
    const n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
    for (const i of [a, b, c]) for (let k = 0; k < 3; k++) N[i][k] += n[k];
  }
  // los vértices repetidos en las costuras de las UV suman juntos: si no, cada lado mezcla las fotos distinto y se ve el corte
  const byPos = new Map();
  V.forEach((p, i) => { const k = p.map((c) => Math.round(c * 1e4)).join(","); if (!byPos.has(k)) byPos.set(k, []); byPos.get(k).push(i); });
  for (const ids of byPos.values()) if (ids.length > 1) {
    const sum = [0, 1, 2].map((k) => ids.reduce((t, i) => t + N[i][k], 0));
    for (const i of ids) N[i] = sum.slice();
  }
  N.forEach((n) => { const l = Math.hypot(...n) || 1; for (let k = 0; k < 3; k++) n[k] /= l; });
  // la normal tiene que apuntar afuera: la punta de la nariz mira adelante
  const nose = V.reduce((bi, p, i) => (p[1] < V[bi][1] ? i : bi), 0);
  const flip = N[nose][1] > 0 ? -1 : 1;

  // fotos, alineadas y sin la luz de la pieza; el tono: el de la piel de la cara de frente, el más cercano de SKINS
  const raw = { frente: readPhoto(path.join(FOTOS, slug + "_frente.jpg")), der: readPhoto(path.join(FOTOS, slug + "_perfil_der.jpg")), izq: readPhoto(path.join(FOTOS, slug + "_perfil_izq.jpg")) };
  const fr = J.frente, eyeDist = Math.hypot(fr.eyeL[0] - fr.eyeR[0], fr.eyeL[1] - fr.eyeR[1]);
  const cheek = sample(raw.frente, fr.eyeR[0] + eyeDist * 0.15, fr.eyeR[1] + eyeDist * 0.55);
  const lum = (c) => 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2];
  const skin = SKINS.reduce((bi, s, i) => (Math.abs(lum(s) - lum(cheek)) < Math.abs(lum(SKINS[bi]) - lum(cheek)) ? i : bi), 0);
  const tone = SKINS[skin];
  const faceCenter = (p) => [(p.iris || p.eyeR)[0] * 0.5 + (p.ear || p.eyeL)[0] * 0.5, ((p.iris || p.eyeR)[1] + (p.lips || p.mouth)[1]) / 2];
  const photos = {
    frente: delight(raw.frente, [(fr.eyeR[0] + fr.eyeL[0]) / 2, (fr.eyeR[1] + fr.mouth[1]) / 2], eyeDist * 1.4, tone),
    der: delight(raw.der, faceCenter(J.der), Math.abs(J.der.iris[0] - J.der.ear[0]) * 0.9, tone),
    izq: delight(raw.izq, faceCenter(J.izq), Math.abs(J.izq.iris[0] - J.izq.ear[0]) * 0.9, tone),
  };
  const toFront = affine([REF.eyeR, REF.eyeL, REF.mouth], [fr.eyeR, fr.eyeL, fr.mouth]);
  const toDer = affine([REF.iris, REF.lips, REF.ear], [J.der.iris, J.der.lips, J.der.ear]);
  const toIzq = affine([[-REF.iris[0], REF.iris[1]], [-REF.lips[0], REF.lips[1]], [-REF.ear[0], REF.ear[1]]], [J.izq.iris, J.izq.lips, J.izq.ear]);
  // izq: la cara mira a la izquierda de la foto; con (-(-y)) = y el adelante crece hacia la izquierda

  // textura: el qhead del tono de base y encima, por cada triángulo en el espacio UV, las fotos
  const S = 1024;
  const base = execFileSync("ffmpeg", ["-loglevel", "error", "-i", path.join(E.ROOT, "data", "media", "objects", "players", "textures", `qhead0${skin + 1}.png`),
    "-vf", `scale=${S}:${S}`, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], { maxBuffer: 1 << 26 });
  const out = Float32Array.from(base), done = new Uint8Array(S * S);
  for (const [a, b, c] of head.f) {
    const uv = [a, b, c].map((i) => [head.uv[i][0] * S, (1 - head.uv[i][1]) * S]); // cabeza_q da la v del ASE (hacia arriba)
    const x0 = Math.max(0, Math.floor(Math.min(...uv.map((p) => p[0])))), x1 = Math.min(S - 1, Math.ceil(Math.max(...uv.map((p) => p[0]))));
    const y0 = Math.max(0, Math.floor(Math.min(...uv.map((p) => p[1])))), y1 = Math.min(S - 1, Math.ceil(Math.max(...uv.map((p) => p[1]))));
    const den = (uv[1][1] - uv[2][1]) * (uv[0][0] - uv[2][0]) + (uv[2][0] - uv[1][0]) * (uv[0][1] - uv[2][1]);
    if (Math.abs(den) < 1e-9) continue;
    for (let py = y0; py <= y1; py++) for (let px = x0; px <= x1; px++) {
      const X = px + 0.5, Y = py + 0.5;
      const l0 = ((uv[1][1] - uv[2][1]) * (X - uv[2][0]) + (uv[2][0] - uv[1][0]) * (Y - uv[2][1])) / den;
      const l1 = ((uv[2][1] - uv[0][1]) * (X - uv[2][0]) + (uv[0][0] - uv[2][0]) * (Y - uv[2][1])) / den, l2 = 1 - l0 - l1;
      if (l0 < -0.01 || l1 < -0.01 || l2 < -0.01) continue;
      const p = [0, 1, 2].map((k) => V[a][k] * l0 + V[b][k] * l1 + V[c][k] * l2);
      const n = [0, 1, 2].map((k) => (N[a][k] * l0 + N[b][k] * l1 + N[c][k] * l2) * flip);
      const ws = [
        ["frente", smooth(0.2, 0.75, -n[1]) ** 2, toFront(p[0], p[2])],
        ["der", smooth(0.15, 0.7, n[0]) ** 2, toDer(-p[1], p[2])],
        ["izq", smooth(0.15, 0.7, -n[0]) ** 2, toIzq(p[1], p[2])],
      ];
      let sum = 0, col = [0, 0, 0];
      for (const [k, w, xy] of ws) {
        if (w <= 0.001) continue;
        const s = sample(photos[k], xy[0], xy[1]), o = s && sample(raw[k], xy[0], xy[1]);
        if (!s || o[2] > o[0] + 15) continue;                                // el fondo azul de la tele, no la cabeza
        if (Math.abs(p[0]) > 0.04 && 0.3 * o[0] + 0.59 * o[1] + 0.11 * o[2] < 55) continue; // sombra fuera del contorno (la barba va al medio)
        sum += w;
        for (let t = 0; t < 3; t++) col[t] += s[t] * w;
      }
      if (sum <= 0) continue;
      const neck = smooth(0.0, 0.035, p[2]), cover = Math.min(1, sum * 3) * neck; // el cuello bajo la camiseta, del qhead
      const i = (py * S + px) * 3;
      for (let t = 0; t < 3; t++) out[i + t] = out[i + t] * (1 - cover) + (col[t] / sum) * cover;
      done[py * S + px] = 1;
    }
  }
  // unos píxeles de margen alrededor de cada isla, para los mipmaps
  for (let pass = 0; pass < 4; pass++) {
    const next = done.slice();
    for (let y = 1; y < S - 1; y++) for (let x = 1; x < S - 1; x++) {
      if (done[y * S + x]) continue;
      const nb = [[1, 0], [-1, 0], [0, 1], [0, -1]].map(([dx, dy]) => (y + dy) * S + x + dx).filter((j) => done[j]);
      if (!nb.length) continue;
      for (let t = 0; t < 3; t++) out[(y * S + x) * 3 + t] = nb.reduce((s, j) => s + out[j * 3 + t], 0) / nb.length;
      next[y * S + x] = 1;
    }
    done.set(next);
  }

  const lines = [`# cara escaneada de ${J.nombre.join(" ")}: tools/creadores/cuerpo/escaneo.js`, `piel ${skin + 1}`, `peinado ${J.peinado}`, `pelo ${J.pelo}`, `ojos ${J.ojos}`];
  head.v.forEach((p, i) => { if (Math.hypot(...p.map((c, k) => c - V[i][k])) > 1e-5) lines.push("v " + [...p, ...V[i]].map((c) => c.toFixed(5)).join(" ")); });
  for (const dir of ["data", "out"]) {
    const d = path.join(E.ROOT, dir, "media", "objects", "players", "caras3d");
    fs.mkdirSync(d, { recursive: true });
    execFileSync("ffmpeg", ["-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", `${S}x${S}`, "-i", "-", path.join(d, slug + ".png")],
      { input: Buffer.from(Uint8Array.from(out, (v) => clamp(Math.round(v), 0, 255))) });
    fs.writeFileSync(path.join(d, slug + ".txt"), lines.join("\n") + "\n");
  }
  console.log(`${slug}: piel ${skin + 1}, ${lines.length - 5} vértices movidos, textura ${S}x${S}`);
}

module.exports = { deform, JUGADORES };
if (require.main === module) for (const slug of process.argv.slice(2).length ? process.argv.slice(2) : Object.keys(JUGADORES)) build(slug);
