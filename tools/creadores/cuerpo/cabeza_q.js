// Cabeza del jugador hecha con la de Quaternius (fuente/quaternius, CC0): piel, ojos y cejas sacados del modelo
// "Superhero Male" en su pose de reposo, llevados al marco del peinado (el del cuello: x izquierda del jugador,
// -y adelante, z arriba) con los ojos a la altura de los de antes. La usan cuerpo.js (la cabeza va en fullbody.ase,
// materiales 8 "qhead" y 9 "qeye") y pelo.js (peinados y barbas se arman sobre su forma; las cejas van con el pelo
// para tomar su color). El motor pone la textura de cada tono de piel y color de ojos y deforma ojos, nariz y labios
// (cara.cpp ShapeHead; los centros de cada parte salen de acá: node cabeza_q.js --centros).
// Uso: node tools/creadores/cuerpo/cabeza_q.js   (texturas qhead0N.png y qeye0N.png en data/ y out/)
const fs = require("fs");
const path = require("path");
const { execFileSync } = require("child_process");
const ase = require("./ase");
const E = require("./esqueleto");
const { load } = require("./gltf");

const SRC = path.join(__dirname, "fuente", "quaternius");
const EYE_Z = 0.172, MOUTH_Z = 0.097; // boca: la ranura del perfil del medio, ya en el marco del peinado
const CENTER = [0, -0.02, 0.145];
const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
const smooth = (e0, e1, x) => { const t = clamp((x - e0) / (e1 - e0), 0, 1); return t * t * (3 - 2 * t); };

// ---------- mallas en el marco del peinado ----------
let cache = null;
function meshes() {
  if (cache) return cache;
  const { g, acc, world, mul, xf } = load(path.join(SRC, "Superhero_Male_FullBody.gltf"));
  const skin = g.skins[0], inv = acc(skin.inverseBindMatrices), jm = skin.joints.map((j, k) => mul(world[j], inv[k]));
  const names = skin.joints.map((j) => g.nodes[j].name);
  const prim = (meshName) => {
    const p = g.meshes.find((m) => m.name === meshName).primitives[0];
    const P = acc(p.attributes.POSITION), J = acc(p.attributes.JOINTS_0), W = acc(p.attributes.WEIGHTS_0), idx = acc(p.indices);
    const pos = P.map((v, i) => {
      let r = [0, 0, 0];
      for (let k = 0; k < 4; k++) if (W[i][k] > 0) { const q = xf(jm[J[i][k]], v); r = r.map((c, t) => c + q[t] * W[i][k]); }
      return r;
    });
    const head = P.map((_, i) => [0, 1, 2, 3].reduce((s, k) => s + (["Head", "neck_01"].includes(names[J[i][k]]) ? W[i][k] : 0), 0));
    const f = [];
    for (let i = 0; i < idx.length; i += 3) f.push([idx[i], idx[i + 1], idx[i + 2]]);
    return { pos, head, f, uv: acc(p.attributes.TEXCOORD_0) };
  };
  const body = prim("Sphere.005_Retopology.004"), eyes = prim("Face.001"), brows = prim("Face");
  // glTF: y arriba, mira hacia +z, su izquierda es +x. Ojos a EYE_Z; el cuello, centrado como el de antes (y = 0.004)
  const eyeQ = eyes.pos.reduce((s, p) => s + p[1], 0) / eyes.pos.length;
  const band = body.pos.filter((p, i) => body.head[i] > 0.5 && p[1] > 1.54 && p[1] < 1.58);
  const neckZ = band.reduce((s, p) => s + p[2], 0) / band.length;
  const toHair = (p) => [p[0], -(p[2] - neckZ) + 0.004, p[1] - eyeQ + EYE_Z];
  const sub = (src, keep) => {
    const f = src.f.filter(keep), used = [...new Set(f.flat())], map = new Map(used.map((v, i) => [v, i]));
    return { v: used.map((i) => toHair(src.pos[i])), uv: used.map((i) => [src.uv[i][0], 1 - src.uv[i][1]]), f: f.map((t) => t.map((v) => map.get(v))) };
  };
  // la piel de la cabeza y el cuello (lo que mueven Head y neck_01): el borde de abajo queda dentro de la camiseta
  const head = sub(body, (t) => t.every((v) => body.head[v] > 0.5));
  const eye = sub(eyes, () => true);
  const brow = sub(brows, () => true);
  // cejas más finas: cada una se aprieta hacia su línea del medio (promedio de altura por franjas de 4 mm)
  const mid = new Map();
  brow.v.forEach((p) => { const k = Math.round(p[0] / 0.004), m = mid.get(k) || [0, 0]; mid.set(k, [m[0] + p[2], m[1] + 1]); });
  brow.v = brow.v.map((p) => { const m = mid.get(Math.round(p[0] / 0.004)), zc = m[0] / m[1]; return [p[0], p[1] + 0.0004, zc + (p[2] - zc) * 0.6]; });
  brow.uv = brow.uv.map(() => [0.5, 0.5]);
  cache = { head, eye, brow };
  return cache;
}

// centros de ojos, nariz y boca (para cara.cpp)
function centers() {
  const { head, eye } = meshes();
  const avg = (ps) => [0, 1, 2].map((k) => ps.reduce((s, p) => s + p[k], 0) / ps.length);
  const eyeL = avg(eye.v.filter((p) => p[0] > 0)), eyeR = avg(eye.v.filter((p) => p[0] < 0));
  const front = (z0, z1) => head.v.filter((p) => Math.abs(p[0]) < 0.004 && p[2] > z0 && p[2] < z1).sort((a, b) => a[1] - b[1])[0];
  return { eyeL, eyeR, noseTip: front(0.11, 0.15), mouth: front(MOUTH_Z - 0.012, MOUTH_Z + 0.012) };
}

// ---------- forma para peinados y barbas: radio por dirección desde CENTER (rayos contra la piel y los ojos) ----------
const NT = 360, NP = 180;
const dirOf = (theta, phi) => [Math.sin(theta) * Math.cos(phi), -Math.cos(theta) * Math.cos(phi), Math.sin(phi)];
let radius = null;
function radii() {
  if (radius) return radius;
  const { head, eye } = meshes();
  const tris = [...head.f.map((t) => t.map((i) => head.v[i])), ...eye.f.map((t) => t.map((i) => eye.v[i]))];
  const R = new Float32Array(NT * NP);
  for (let j = 0; j < NP; j++) for (let i = 0; i < NT; i++) {
    const d = dirOf(-Math.PI + (2 * Math.PI * (i + 0.5)) / NT, -Math.PI / 2 + (Math.PI * (j + 0.5)) / NP);
    let best = -1;
    for (const [a, b, c] of tris) { // Möller-Trumbore; vale el corte más lejano (la superficie de afuera)
      const e1 = ase.sub(b, a), e2 = ase.sub(c, a), p = ase.cross(d, e2), det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
      if (Math.abs(det) < 1e-12) continue;
      const s = ase.sub(CENTER, a), u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) / det;
      if (u < 0 || u > 1) continue;
      const q = ase.cross(s, e1), v = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) / det;
      if (v < 0 || u + v > 1) continue;
      const t = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) / det;
      if (t > best) best = t;
    }
    R[j * NT + i] = best > 0 ? best : NaN;
  }
  // abajo del cuello no hay malla: se usa el radio de la primera fila de arriba que tenga
  for (let j = 0; j < NP; j++) for (let i = 0; i < NT; i++) if (isNaN(R[j * NT + i])) {
    let k = j;
    while (k < NP - 1 && isNaN(R[k * NT + i])) k++;
    R[j * NT + i] = isNaN(R[k * NT + i]) ? 0.1 : R[k * NT + i];
  }
  radius = R;
  return R;
}
function lookup(theta, phi) {
  const R = radii();
  const x = ((theta + Math.PI) / (2 * Math.PI)) * NT - 0.5, y = clamp(((phi + Math.PI / 2) / Math.PI) * NP - 0.5, 0, NP - 1.001);
  const i0 = Math.floor(x), j0 = Math.floor(y), fx = x - i0, fy = y - j0;
  const at = (i, j) => R[j * NT + ((i % NT) + NT) % NT];
  return (at(i0, j0) * (1 - fx) + at(i0 + 1, j0) * fx) * (1 - fy) + (at(i0, j0 + 1) * (1 - fx) + at(i0 + 1, j0 + 1) * fx) * fy;
}
const angles = (d) => [Math.atan2(d[0], -d[1]), Math.asin(clamp(d[2], -1, 1))];
function sdf(p) { const d = ase.sub(p, CENTER), l = Math.hypot(...d) || 1e-9; return l - lookup(...angles(d.map((x) => x / l))); }
function surface(dir) { const r = lookup(...angles(ase.norm(dir))); return CENTER.map((c, k) => c + dir[k] * r); }

// ---------- al modelo ----------
function buildHead(oldHead) {
  const color = ase.vertexColors(oldHead)[0]; // 100 % cuello, como la cabeza de antes
  const { head, eye } = meshes();
  const objects = [[head, "head", 8], [eye, "head_eyes", 9]].map(([m, name, mtl]) => ({
    name, v: m.v.map(E.hairToMesh), f: m.f, uv: m.uv, fuv: m.f.map((t) => t.slice()), col: [color], fcol: m.f.map(() => [0, 0, 0]), mtl,
  }));
  return { objects };
}
// materiales 8 "qhead" y 9 "qeye": copias del 6 ("skin"); el motor les pone la textura del tono de piel y del color de ojos
function addFaceMaterial(text) {
  if (text.includes('*MATERIAL_NAME "qhead"')) return text;
  const start = text.indexOf("\t*MATERIAL 6 {"), end = text.indexOf("\t*MATERIAL 7 {");
  const skin = text.slice(start, end).replace(/\s+$/, "");
  const copy = (n, name, tex) => skin.replace("*MATERIAL 6 {", `*MATERIAL ${n} {`).replace('"skin"', `"${name}"`).replace("textures/skin.jpg", tex);
  const listEnd = text.indexOf("\n}", text.indexOf("*MATERIAL_LIST {"));
  return text.slice(0, listEnd).replace("*MATERIAL_COUNT 8", "*MATERIAL_COUNT 10") + "\n" + copy(8, "qhead", "textures/qhead.png") + "\n" + copy(9, "qeye", "textures/qeye.png") + text.slice(listEnd);
}
// cejas en el marco del peinado (pelo.js las suma a cada peinado)
function brows() { const { brow } = meshes(); return { v: brow.v, f: brow.f, uv: brow.uv }; }

// ---------- texturas ----------
// tonos de piel: el promedio de la cara igual al color plano del cuerpo (skin0N.png), así no se nota la unión
const SKINS = [[228, 185, 163], [183, 151, 132], [144, 115, 96], [102, 74, 55]];
// colores de ojos, como COLORES del editor: marrón oscuro, marrón, avellana, verde, azul, celeste, gris, negro (null: el original)
const IRIS = [[62, 36, 18], null, [128, 96, 46], [78, 118, 58], [58, 98, 168], [112, 162, 204], [122, 132, 138], [32, 22, 18]];
function readRGB(file, size) {
  const raw = execFileSync("ffmpeg", ["-loglevel", "error", "-i", file, "-vf", `scale=${size}:${size}`, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], { maxBuffer: 1 << 28 });
  return { w: size, h: size, data: raw };
}
function writePNG(file, img) {
  execFileSync("ffmpeg", ["-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", `${img.w}x${img.h}`, "-i", "-", file], { input: Buffer.from(img.data) });
}
function textures(dirs) {
  const S = 1024, base = readRGB(path.join(SRC, "T_Superhero_Male_Ligh.png"), S), d = base.data;
  // sin la sombra de barba pintada (la parte de abajo de la cara, más oscura y algo azulada): se lleva la luz de esa
  // zona, suavizada, a la de las mejillas y el color hacia el de la piel; los labios (bien rojos) no se tocan
  const k = S / 2048, cheek = [175, 122, 83], L = (r, g, b) => 0.3 * r + 0.59 * g + 0.11 * b, Lc = L(...cheek);
  const lum = new Float32Array(S * S);
  for (let i = 0; i < S * S; i++) lum[i] = L(d[i * 3], d[i * 3 + 1], d[i * 3 + 2]);
  const integ = new Float64Array((S + 1) * (S + 1)); // imagen integral para el promedio de una caja
  for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) integ[(y + 1) * (S + 1) + x + 1] = lum[y * S + x] + integ[y * (S + 1) + x + 1] + integ[(y + 1) * (S + 1) + x] - integ[y * (S + 1) + x];
  const box = (x, y, r) => {
    const x0 = Math.max(0, x - r), y0 = Math.max(0, y - r), x1 = Math.min(S, x + r + 1), y1 = Math.min(S, y + r + 1);
    return (integ[y1 * (S + 1) + x1] - integ[y0 * (S + 1) + x1] - integ[y1 * (S + 1) + x0] + integ[y0 * (S + 1) + x0]) / ((x1 - x0) * (y1 - y0));
  };
  for (let y = Math.round(430 * k); y < Math.round(780 * k); y++) for (let x = Math.round(60 * k); x < Math.round(700 * k); x++) {
    const i = (y * S + x) * 3, r = d[i], g = d[i + 1], b = d[i + 2];
    const edge = smooth(430 * k, 490 * k, y) * smooth(780 * k, 720 * k, y) * smooth(700 * k, 630 * k, x) * smooth(60 * k, 120 * k, x);
    const a = edge * smooth(0.53, 0.64, g / Math.max(r, 1)); // labios y punta de la nariz: verde muy bajo frente al rojo
    if (a <= 0) continue;
    const gain = 1 + (clamp(Lc / Math.max(box(x, y, Math.round(14 * k)), 1), 1, 1.35) - 1) * a;
    const l = L(r, g, b) * gain;
    for (let ch = 0; ch < 3; ch++) d[i + ch] = clamp(Math.round(d[i + ch] * gain + (cheek[ch] * l / Lc - d[i + ch] * gain) * 0.6 * a), 0, 255);
  }
  // promedio de la frente (solo piel) para llevar la cara a cada tono
  let m = [0, 0, 0], n = 0;
  for (let y = Math.round(175 * k); y < Math.round(285 * k); y++) for (let x = Math.round(190 * k); x < Math.round(570 * k); x++) { const i = (y * S + x) * 3; for (let ch = 0; ch < 3; ch++) m[ch] += d[i + ch]; n++; }
  m = m.map((v) => v / n);
  const eyes = readRGB(path.join(SRC, "T_Eye_Brown.png"), 256);
  for (const dir of dirs) {
    SKINS.forEach((t, s) => {
      const out = Buffer.alloc(d.length);
      for (let i = 0; i < d.length; i += 3) for (let ch = 0; ch < 3; ch++) out[i + ch] = clamp(Math.round(d[i + ch] * t[ch] / m[ch]), 0, 255);
      writePNG(path.join(dir, `qhead0${s + 1}.png`), { w: S, h: S, data: out });
      if (s === 0) writePNG(path.join(dir, "qhead.png"), { w: S, h: S, data: out });
    });
    IRIS.forEach((t, c) => {
      const out = Buffer.from(eyes.data);
      if (t) for (let y = 0; y < 256; y++) for (let x = 0; x < 256; x++) {
        const i = (y * 256 + x) * 3, r = out[i], g = out[i + 1], b = out[i + 2];
        const ring = smooth(31, 26, Math.hypot(x - 127, y - 126)); // el iris (el blanco y la piel de alrededor quedan)
        const sat = smooth(0.25, 0.45, (Math.max(r, g, b) - Math.min(r, g, b)) / Math.max(r, 1)), a = ring * sat;
        const lum = (0.3 * r + 0.59 * g + 0.11 * b) / 70; // 70: luminancia media del iris marrón
        for (let ch = 0; ch < 3; ch++) out[i + ch] = clamp(Math.round(out[i + ch] + (t[ch] * lum - out[i + ch]) * a), 0, 255);
      }
      writePNG(path.join(dir, `qeye0${c + 1}.png`), { w: 256, h: 256, data: out });
      if (c === 1) writePNG(path.join(dir, "qeye.png"), { w: 256, h: 256, data: out });
    });
  }
}

module.exports = { buildHead, addFaceMaterial, brows, centers, sdf, surface, meshes, CENTER, EYE_Z, MOUTH_Z };

if (require.main === module) {
  if (process.argv.includes("--centros")) {
    const c = centers(), f = (p) => p.map((x) => x.toFixed(4)).join(", ");
    for (const [k, p] of Object.entries(c)) console.log(k.padEnd(8), "pelo:", f(p), " modelo:", f(E.hairToMesh(p)));
  } else {
    const dirs = ["data", "out"].map((d) => path.join(E.ROOT, d, "media", "objects", "players", "textures"));
    textures(dirs);
    console.log("ok texturas qhead01-04, qeye01-08 en", dirs.join(" y "));
  }
}
