// Cabeza nueva del jugador: cráneo, mandíbula, pómulos, cejas y cuencas como unión suave de formas (SDF), nariz y orejas
// aparte, la textura de la cara la pinta cara.js. Se arma en el marco del peinado
// (el del cuello: x izquierda del jugador, -y adelante, z arriba) y se pasa al del modelo con hairToMesh, así los peinados
// y las barbas, que cuelgan del cuello, calzan sobre ella.
const fs = require("fs");
const path = require("path");
const ase = require("./ase");
const E = require("./esqueleto");

// ---------- forma ----------
const len = (v) => Math.hypot(v[0], v[1], v[2]);
const smin = (a, b, k) => { const h = Math.max(k - Math.abs(a - b), 0) / k; return Math.min(a, b) - h * h * k * 0.25; };
const smax = (a, b, k) => -smin(-a, -b, k);
const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
function ellipsoid(p, c, r, n = 2) { // aproximación de distancia con signo; n > 2 lo vuelve más "cuadrado"
  const q = [(p[0] - c[0]) / r[0], (p[1] - c[1]) / r[1], (p[2] - c[2]) / r[2]];
  const l = n === 2 ? len(q) : (Math.abs(q[0]) ** n + Math.abs(q[1]) ** n + Math.abs(q[2]) ** n) ** (1 / n);
  return (l - 1) * Math.min(r[0], r[1], r[2]);
}

const CENTER = [0, -0.02, 0.145];
const EYE_Z = 0.172, EYE_X = 0.031, BROW_Z = 0.194, MOUTH_Z = 0.101, NOSE_TIP = [0, -0.142, 0.135];

function sdf(p) {
  const [x, y, z] = p;
  let d = ellipsoid(p, [0, 0.004, 0.176], [0.076, 0.097, 0.111], 2.35);                  // cráneo
  const jawW = 0.061 * (0.62 + 0.38 * clamp((z - 0.05) / 0.08, 0, 1));                    // mandíbula: se angosta hacia el mentón
  d = smin(d, ellipsoid(p, [0, -0.036, 0.116], [jawW, 0.084, 0.066]), 0.05);
  d = smin(d, ellipsoid(p, [0, -0.1, 0.072], [0.024, 0.022, 0.019]), 0.03);               // mentón
  for (const s of [-1, 1]) {
    d = smin(d, ellipsoid(p, [s * 0.047, -0.01, 0.085], [0.013, 0.022, 0.012]), 0.02);    // ángulo de la quijada, bajo la oreja
    d = smin(d, ellipsoid(p, [s * 0.049, -0.078, 0.156], [0.018, 0.02, 0.013]), 0.03);    // pómulos
  }
  d = smin(d, ellipsoid(p, [0, -0.088, BROW_Z + 0.002], [0.064, 0.03, 0.016]), 0.035);    // arco de las cejas
  const neck = Math.max(Math.hypot(x, y - 0.004) - 0.056, 0.004 - z, z - 0.13);          // cuello, hasta dentro del cuello de la camiseta
  d = smin(d, neck, 0.018); // poca mezcla: con más, la mandíbula se fundía con el cuello (papada)
  for (const s of [-1, 1]) d = smax(d, -ellipsoid(p, [s * EYE_X, -0.124, EYE_Z], [0.019, 0.016, 0.011]), 0.016); // cuencas
  return d;
}

// rayo desde el centro hasta la superficie (el centro queda adentro y la forma es "estrellada" respecto de él)
function surface(dir) {
  let a = 0.02, b = 0.22;
  for (let i = 0; i < 26; i++) { const m = (a + b) / 2; if (sdf(CENTER.map((c, k) => c + dir[k] * m)) < 0) a = m; else b = m; }
  return CENTER.map((c, k) => c + dir[k] * a);
}

// ---------- proyección: u por ángulo alrededor (más resolución adelante), v por altura angular ----------
const EXP = 1.3, COLS = 28, RINGS = 24;
const thetaOf = (s) => Math.PI * Math.sign(s) * Math.abs(s) ** EXP;
const dirOf = (theta, phi) => [Math.sin(theta) * Math.cos(phi), -Math.cos(theta) * Math.cos(phi), Math.sin(phi)];
function project(p) {
  const d = ase.norm(ase.sub(p, CENTER));
  const theta = Math.atan2(d[0], -d[1]), phi = Math.asin(clamp(d[2], -1, 1));
  const s = Math.sign(theta) * (Math.abs(theta) / Math.PI) ** (1 / EXP);
  return [(s + 1) / 2, (phi + Math.PI / 2) / Math.PI];
}
const unproject = (u, v) => surface(dirOf(thetaOf(u * 2 - 1), v * Math.PI - Math.PI / 2));

// ---------- mallas en el marco del peinado ----------
function grid() {
  const m = { v: [], f: [], uv: [] };
  for (let j = 0; j <= RINGS; j++) for (let i = 0; i <= COLS; i++) {
    const u = i / COLS, v = j / RINGS;
    m.v.push(unproject(u, v)); m.uv.push([u, v]);
  }
  const id = (i, j) => j * (COLS + 1) + i;
  for (let j = 0; j < RINGS; j++) for (let i = 0; i < COLS; i++) {
    const a = id(i, j), b = id(i + 1, j), c = id(i, j + 1), d = id(i + 1, j + 1);
    if (j > 0) m.f.push([a, b, d]);
    if (j < RINGS - 1) m.f.push([a, d, c]);
  }
  return m;
}

function nose() {
  // puntos de la nariz; los de la base quedan hundidos en la cara para que no haya huecos
  const inside = (p, depth) => { const s = surface(ase.norm(ase.sub(p, CENTER))); const n = ase.norm(ase.sub(s, CENTER)); return s.map((c, k) => c - n[k] * depth); };
  const P = {
    bridge: inside([0, -0.12, EYE_Z + 0.004], 0.003),
    ridge: [0, -0.131, 0.155],
    tip: NOSE_TIP,
    under: [0, -0.133, 0.126],
    base: inside([0, -0.12, 0.123], 0.004),
  };
  for (const s of [-1, 1]) {
    const k = s < 0 ? "R" : "L";
    P["side" + k] = inside([s * 0.01, -0.12, 0.16], 0.002);
    P["cheek" + k] = inside([s * 0.015, -0.12, 0.132], 0.003);
    P["wing" + k] = [s * 0.0145, -0.127, 0.128];
    P["mid" + k] = [s * 0.008, -0.136, 0.141];
  }
  const names = Object.keys(P), idx = Object.fromEntries(names.map((n, i) => [n, i]));
  const tri = [
    ["bridge", "sideL", "ridge"], ["bridge", "ridge", "sideR"],
    ["ridge", "sideL", "midL"], ["ridge", "midR", "sideR"], ["ridge", "midL", "tip"], ["ridge", "tip", "midR"],
    ["sideL", "cheekL", "midL"], ["sideR", "midR", "cheekR"], ["midL", "cheekL", "wingL"], ["midR", "wingR", "cheekR"],
    ["midL", "wingL", "tip"], ["midR", "tip", "wingR"],
    ["tip", "wingL", "under"], ["tip", "under", "wingR"], ["under", "wingL", "base"], ["under", "base", "wingR"],
    ["wingL", "cheekL", "base"], ["wingR", "base", "cheekR"],
  ];
  const m = { v: names.map((n) => P[n]), f: tri.map((t) => t.map((n) => idx[n])) };
  orientOut(m, [0, -0.115, 0.14]);
  m.uv = m.v.map(project);
  return m;
}

function ear(side) {
  // oreja: aro de 12 puntos parado al costado (un poco inclinado hacia atrás), su copia hundida en la cabeza y la concha
  const m = { v: [], f: [] };
  const c = [side * 0.078, 0.012, 0.152], tilt = 0.25, n = 12;
  for (const [out, scale] of [[0.014, 1], [-0.004, 0.85]]) for (let k = 0; k < n; k++) {
    const a = (k / n) * Math.PI * 2, dy = Math.cos(a) * 0.017 * scale, dz = Math.sin(a) * 0.029 * scale;
    const back = dz > 0 ? 0.004 : 0; // la parte de arriba se abre un poco
    m.v.push([c[0] + side * (out + back * (out > 0 ? 1 : 0)), c[1] + dy * Math.cos(tilt) + dz * Math.sin(tilt), c[2] + dz * Math.cos(tilt) - dy * Math.sin(tilt)]);
  }
  const concha = m.v.length;
  m.v.push([c[0] + side * 0.006, c[1] + 0.002, c[2] - 0.002]);
  for (let k = 0; k < n; k++) {
    const a = k, b = (k + 1) % n;
    m.f.push([a, a + n, b], [b, a + n, b + n]); // borde
    m.f.push([a, b, concha]);                    // cara de afuera, hundida hacia el centro
  }
  orientOut(m, [side * 0.06, 0.012, 0.152]);
  m.uv = m.v.map(project);
  return m;
}

function orientOut(m, inner) {
  m.f.forEach((t) => {
    const nrm = ase.cross(ase.sub(m.v[t[1]], m.v[t[0]]), ase.sub(m.v[t[2]], m.v[t[0]]));
    const cen = [0, 1, 2].map((k) => (m.v[t[0]][k] + m.v[t[1]][k] + m.v[t[2]][k]) / 3);
    if (nrm[0] * (cen[0] - inner[0]) + nrm[1] * (cen[1] - inner[1]) + nrm[2] * (cen[2] - inner[2]) < 0) t.reverse();
  });
}

// cabeza en el marco del peinado (para peinados y barbas)
function headParts() { return { grid: grid(), nose: nose(), earL: ear(1), earR: ear(-1) }; }

// ---------- al modelo ----------
function buildHead(oldHead) {
  const color = ase.vertexColors(oldHead)[0]; // 100 % cuello
  const parts = headParts();
  const objects = Object.entries(parts).map(([name, m]) => ({
    name: name === "grid" ? "head" : "head_" + name,
    v: m.v.map(E.hairToMesh), f: m.f, uv: m.uv, fuv: m.f.map((t) => t.slice()),
    col: [color], fcol: m.f.map(() => [0, 0, 0]), mtl: name === "nose" ? 9 : 8, // la nariz aparte: el motor la deforma (cara.cpp)
  }));
  return { objects, parts };
}

// materiales 8 "face" y 9 "nose": copias del 6 ("skin") con la textura de la cara; el motor pone la de cada jugador
// (cara.cpp) y encuentra la nariz por su textura "nose.png" para deformarla
function addFaceMaterial(text) {
  if (text.includes('*MATERIAL_NAME "face"')) return text;
  const start = text.indexOf("\t*MATERIAL 6 {"), end = text.indexOf("\t*MATERIAL 7 {");
  const skin = text.slice(start, end).replace(/\s+$/, "");
  const copy = (n, name, tex) => skin.replace("*MATERIAL 6 {", `*MATERIAL ${n} {`).replace('"skin"', `"${name}"`).replace("textures/skin.jpg", tex);
  const listEnd = text.indexOf("\n}", text.indexOf("*MATERIAL_LIST {"));
  return text.slice(0, listEnd).replace("*MATERIAL_COUNT 8", "*MATERIAL_COUNT 10") + "\n" + copy(8, "face", "textures/face.png") + "\n" + copy(9, "nose", "textures/nose.png") + text.slice(listEnd);
}

module.exports = { buildHead, addFaceMaterial, headParts, project, unproject, surface, sdf, CENTER, EYE_Z, MOUTH_Z };
