// Manos con dedos para el cuerpo del jugador: reemplaza el bloque que hacía de puño al final de cada antebrazo
// (anillos 0-5 y 36-41 de arm_left/arm_right) por palma, cuatro dedos un poco doblados y pulgar. Todo pesa 100 % en el
// codo (la mano sigue al antebrazo: el esqueleto no tiene muñeca) y usa el material de piel, que toma el tono del jugador.
const ase = require("./ase");
const { sub, cross, norm } = ase;
const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
const mul = (a, s) => [a[0] * s, a[1] * s, a[2] * s];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const center = (ps) => mul(ps.reduce(add, [0, 0, 0]), 1 / ps.length);
const rotAround = (v, axis, ang) => { // Rodrigues
  const k = norm(axis), c = Math.cos(ang), s = Math.sin(ang);
  return add(add(mul(v, c), mul(cross(k, v), s)), mul(k, dot(k, v) * (1 - c)));
};

const WRIST = [6, 7, 8, 9, 10, 11], ELBOW_RING = [12, 13, 14, 15, 16, 17], BLOB = [0, 1, 2, 3, 4, 5, 36, 37, 38, 39, 40, 41];

// caja que se curva: anillos de 4 vértices a lo largo de una línea quebrada, punta cerrada
function tube(mesh, points, widths, thick, side, up) {
  const start = mesh.v.length;
  points.forEach((p, i) => {
    const d = norm(sub(points[Math.min(i + 1, points.length - 1)], points[Math.max(i - 1, 0)]));
    const s = norm(sub(side, mul(d, dot(side, d)))), u = norm(cross(d, s)), w = widths[i] / 2, t = thick[i] / 2;
    const uu = dot(u, up) < 0 ? mul(u, -1) : u;
    for (const [a, b] of [[1, 1], [-1, 1], [-1, -1], [1, -1]]) mesh.v.push(add(p, add(mul(s, a * w), mul(uu, b * t * (a * b > 0 ? 1 : 0.85)))));
  });
  const n = points.length;
  for (let i = 0; i < n - 1; i++) for (let k = 0; k < 4; k++) {
    const a = start + i * 4 + k, b = start + i * 4 + ((k + 1) % 4), c = a + 4, d = b + 4;
    const mid = mul(add(points[i], points[i + 1]), 0.5);
    mesh.f.push([a, c, b], [b, c, d]); mesh.fc.push(mid, mid);
  }
  const tip = mesh.v.length;
  mesh.v.push(add(points[n - 1], mul(norm(sub(points[n - 1], points[n - 2])), Math.min(widths[n - 1], thick[n - 1]) * 0.45)));
  for (let k = 0; k < 4; k++) { mesh.f.push([start + (n - 1) * 4 + k, tip, start + (n - 1) * 4 + ((k + 1) % 4)]); mesh.fc.push(points[n - 1]); }
  const base = mesh.v.length; // tapa de atrás (queda dentro de la palma, pero así la malla es cerrada)
  mesh.v.push(points[0]);
  const inside = add(points[0], mul(norm(sub(points[1], points[0])), 0.01));
  for (let k = 0; k < 4; k++) { mesh.f.push([start + ((k + 1) % 4), base, start + k]); mesh.fc.push(inside); }
}

// un dedo: tres falanges que se doblan hacia la palma (girar d sobre d x N lo lleva hacia N)
function finger(mesh, base, dir, palmN, side, len, width, curl) {
  const pts = [base];
  let d = dir, p = base;
  const segs = [0.45, 0.32, 0.23];
  segs.forEach((f, i) => {
    d = norm(rotAround(d, cross(d, palmN), curl[i]));
    p = add(p, mul(d, len * f));
    pts.push(p);
  });
  const widths = [width, width * 0.95, width * 0.88, width * 0.8], thick = widths.map((w) => w * 0.85);
  tube(mesh, pts, widths, thick, side, palmN);
}

// arm: malla de arm_left o arm_right; medial: hacia dónde queda el cuerpo (palma mirando al muslo)
function buildHand(arm, medial) {
  const cols = ase.vertexColors(arm);
  const wristC = center(WRIST.map((i) => arm.v[i])), elbowC = center(ELBOW_RING.map((i) => arm.v[i]));
  const D = norm(sub(wristC, elbowC));                         // a lo largo del antebrazo, hacia los dedos
  const N = norm(sub(medial, mul(D, dot(medial, D))));          // normal de la palma (hacia el cuerpo)
  let T = norm(cross(D, N));                                    // ancho de la mano; el pulgar va adelante (-y)
  if (T[1] > 0) T = mul(T, -1);
  const handColor = cols[WRIST[0]];

  // antebrazo sin el puño: se sacan los vértices del bloque y se tapa la muñeca
  const keep = arm.v.map((_, i) => !BLOB.includes(i));
  const remap = [], out = { name: arm.name, v: [], f: [], uv: [], fuv: [], col: [], fcol: [], mtl: arm.mtl };
  arm.v.forEach((p, i) => { if (keep[i]) { remap[i] = out.v.length; out.v.push(p); } });
  const vcols = arm.v.map((_, i) => cols[i]).filter((_, i) => keep[i]);
  const uvOf = []; // uv por vértice (el brazo es de un solo tono: alcanza con uno)
  arm.f.forEach((t, fi) => t.forEach((v, k) => { if (arm.fuv[fi]) uvOf[v] = arm.uv[arm.fuv[fi][k]]; }));
  const uvs = arm.v.map((_, i) => uvOf[i] || [0.5, 0.5]).filter((_, i) => keep[i]);
  arm.f.forEach((t) => { if (t.every((v) => keep[v])) out.f.push(t.map((v) => remap[v])); });
  const capC = out.v.length;
  out.v.push(add(wristC, mul(D, 0.004)));
  vcols.push(handColor); uvs.push([0.5, 0.5]);
  for (let k = 0; k < 6; k++) out.f.push([remap[WRIST[k]], remap[WRIST[(k + 1) % 6]], capC]);
  // si la tapa quedó al revés (normal hacia adentro del brazo), se dan vuelta sus caras
  const cf = out.f[out.f.length - 1], cn = cross(sub(out.v[cf[1]], out.v[cf[0]]), sub(out.v[cf[2]], out.v[cf[0]]));
  if (dot(cn, D) < 0) for (let k = 0; k < 6; k++) out.f[out.f.length - 1 - k].reverse();

  // mano: palma (dos anillos de 8) + dedos + pulgar, en una malla aparte que después se suma
  const hand = { v: [], f: [], fc: [] };
  const palmLen = 0.072, wristW = 0.046, knuckleW = 0.07, wristT = 0.03, knuckleT = 0.022;
  const ring = (c, w, t) => [[1, 0.3], [0.6, 1], [-0.6, 1], [-1, 0.3], [-1, -0.3], [-0.6, -1], [0.6, -1], [1, -0.3]].map(([a, b]) => add(c, add(mul(T, (a * w) / 2), mul(N, (b * t) / 2))));
  const p0 = add(wristC, mul(D, -0.02)), p1 = add(wristC, mul(D, palmLen * 0.55)), p2 = add(add(wristC, mul(D, palmLen)), mul(N, 0.002));
  const rings = [ring(p0, wristW * 0.95, wristT), ring(p1, knuckleW * 0.97, wristT * 0.9), ring(p2, knuckleW, knuckleT)];
  rings.forEach((r) => hand.v.push(...r));
  for (let i = 0; i < rings.length - 1; i++) for (let k = 0; k < 8; k++) {
    const a = i * 8 + k, b = i * 8 + ((k + 1) % 8);
    const mid = i === 0 ? mul(add(p0, p1), 0.5) : mul(add(p1, p2), 0.5);
    hand.f.push([a, b, a + 8], [b, b + 8, a + 8]); hand.fc.push(mid, mid);
  }
  for (const [ri, c] of [[0, p0], [rings.length - 1, add(p2, mul(D, 0.006))]]) {
    const ci = hand.v.length;
    hand.v.push(c);
    for (let k = 0; k < 8; k++) { hand.f.push([ri * 8 + k, ri * 8 + ((k + 1) % 8), ci]); hand.fc.push(p1); }
  }
  // dedos: índice (lado del pulgar) a meñique; relajados, un poco doblados hacia la palma
  const fingers = [[0.024, 0.07, 0.0165], [0.008, 0.078, 0.0175], [-0.008, 0.073, 0.0165], [-0.023, 0.058, 0.0145]];
  fingers.forEach(([off, len, w], i) => {
    const base = add(add(add(wristC, mul(D, palmLen - 0.01)), mul(T, off)), mul(N, 0.002));
    const spread = norm(add(D, mul(T, off * 1.2)));
    finger(hand, base, spread, N, T, len, w, [0.32 + i * 0.04, 0.38 + i * 0.04, 0.3]);
  });
  // pulgar: sale del costado de la palma hacia adelante y apenas hacia la palma
  const tb = add(add(add(wristC, mul(D, 0.02)), mul(T, 0.02)), mul(N, 0.008));
  finger(hand, tb, norm(add(add(mul(D, 0.8), mul(T, 0.3)), mul(N, 0.45))), N, T, 0.058, 0.0175, [0.05, 0.2, 0.2]);

  // cada cara mira hacia afuera de su tubo (el motor no dibuja la cara de atrás)
  hand.f.forEach((t, i) => {
    const n = cross(sub(hand.v[t[1]], hand.v[t[0]]), sub(hand.v[t[2]], hand.v[t[0]]));
    if (dot(n, sub(center(t.map((v) => hand.v[v])), hand.fc[i])) < 0) t.reverse();
  });
  const off = out.v.length;
  hand.v.forEach((p) => { out.v.push(p); vcols.push(handColor); uvs.push([0.5, 0.5]); });
  hand.f.forEach((t) => out.f.push(t.map((v) => v + off)));

  // uv y color: uno por vértice
  out.uv = uvs; out.fuv = out.f.map((t) => t.slice());
  const colKey = new Map();
  out.col = []; out.fcol = out.f.map((t) => t.map((v) => {
    const k = vcols[v].join(",");
    if (!colKey.has(k)) { colKey.set(k, out.col.length); out.col.push(vcols[v]); }
    return colKey.get(k);
  }));
  return out;
}

module.exports = { buildHand };
