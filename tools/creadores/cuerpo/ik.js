// Pose por posiciones: manos, codos, rodillas y tobillos van a puntos dados (relativos a la cadera, con el jugador
// mirando a -y y +x a su izquierda); hombro/muslo (3 giros) y codo/rodilla (bisagra en x) se buscan por descenso.
const E = require("./esqueleto");
const ase = require("./ase");

const BODY = ase.read(require("path").join(E.ROOT, "data", "media", "objects", "players", "models", "fullbody.ase")).objects;
const lowest = (n) => BODY.find((o) => o.name === n).v.reduce((a, b) => (b[2] < a[2] ? b : a));
// punta de la mano en la pose base (arm_left es el brazo derecho del jugador)
const HAND = { 6: lowest("arm_left"), 4: lowest("arm_right") };
const ID = Object.fromEntries(E.JOINT_NAMES.map((n, i) => [n, i]));

// cinemática directa sobre un mapa de cuaterniones locales
function fk(q, root) {
  const R = [], P = [];
  E.SKELETON.forEach((j, i) => {
    const l = q[j.name] || [0, 0, 0, 1];
    if (j.parent < 0) { R[i] = l; P[i] = ase.sub(root, [-j.pos[0], -j.pos[1], -j.pos[2]]); }
    else { const o = E.qrot(R[j.parent], j.pos); R[i] = E.qmul(R[j.parent], l); P[i] = [P[j.parent][0] + o[0], P[j.parent][1] + o[1], P[j.parent][2] + o[2]]; }
  });
  return { R, P };
}
const handPos = (p, id) => { const v = E.qrot(E.qmul(p.R[id], E.qinv(E.BASE.R[id])), ase.sub(HAND[id], E.BASE.P[id])); return v.map((x, k) => x + p.P[id][k]); };
const rotvec = (r) => { const a = Math.hypot(...r); return a < 1e-9 ? [0, 0, 0, 1] : E.qaxis((a * 180) / Math.PI, r); };
const d2 = (a, b) => (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2;

// limbs: [raíz, bisagra, punto final (fn), objetivo medio, objetivo final, rango bisagra]
const LIMBS = {
  r: ["right_shoulder", "right_elbow", (p) => handPos(p, 6), -1],
  l: ["left_shoulder", "left_elbow", (p) => handPos(p, 4), -1],
  rl: ["right_thigh", "right_knee", (p) => p.P[ID.right_ankle], 1],
  ll: ["left_thigh", "left_knee", (p) => p.P[ID.left_ankle], 1],
};

// q: cuaterniones locales (se modifican); M/T: objetivos medio y final en coordenadas del mundo (null = libre)
function solve(q, root, limb, M, T) {
  const [a, b, endFn, sign] = LIMBS[limb];
  const base = q[a], x = [0, 0, 0, 0];
  const apply = (x) => { q[a] = E.qnorm(E.qmul(base, rotvec(x.slice(0, 3)))); q[b] = E.qaxis(x[3], [1, 0, 0]); };
  const cost = (x) => {
    apply(x);
    const p = fk(q, root);
    return (M ? d2(p.P[ID[b]], M) * 0.5 : 0) + (T ? d2(endFn(p), T) : 0) + (x[3] * sign < 0 ? (x[3] / 50) ** 2 : 0) + (Math.abs(x[3]) > 150 ? ((Math.abs(x[3]) - 150) / 50) ** 2 : 0);
  };
  // arranca con la bisagra a medio doblar: desde recta el gradiente del ángulo es nulo
  x[3] = sign * 30;
  let best = cost(x), step = [0.4, 0.4, 0.4, 30];
  for (let it = 0; it < 160; it++) {
    for (let k = 0; k < 4; k++) for (const s of [1, -1]) {
      const y = x.slice(); y[k] += s * step[k];
      const c = cost(y);
      if (c < best) { best = c; x[k] = y[k]; }
    }
    step = step.map((s) => s * 0.94);
  }
  apply(x);
  return Math.sqrt(best);
}

module.exports = { fk, solve, handPos, ID };
