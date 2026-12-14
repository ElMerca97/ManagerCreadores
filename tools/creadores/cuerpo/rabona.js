// Rabona (media/animations/shot/walk/rabona.anim): sale del tiro corto caminando (010_short, patea la izquierda con la
// derecha de apoyo; el motor la espeja para la derecha). La pelota pasa al otro lado del pie de apoyo y la pierna que
// patea cruza por detrás de la de apoyo para pegarle. Lleva specialvar1 = 60: sólo la pide la persona con
// Habilidad + Correr + Tiro (HumanController); si no encaja con la pelota, sale el tiro normal.
// Uso: node tools/creadores/cuerpo/rabona.js   (escribe en data/ y out/)
const fs = require("fs");
const path = require("path");
const E = require("./esqueleto");
const IK = require("./ik");

const SRC = path.join(E.ROOT, "out", "media", "animations", "shot", "walk", "010_short.anim");
const TOUCH = 15;
const BALL = [-0.36, -0.95, 0.11]; // a la derecha del pie de apoyo (x+ es la izquierda del jugador, adelante es -y)

// camino del tobillo izquierdo: atrás y arriba, cruza por detrás del tobillo derecho, le pega y sigue hacia la derecha
const PATH = [
  [8, null], // del original (atrás, armando)
  [11, [-0.04, -0.5, 0.3]],
  [13, [-0.2, -0.7, 0.2]],
  [15, [BALL[0] + 0.06, BALL[1] + 0.06, 0.12]],
  [17, [-0.42, -1.12, 0.24]],
  [19, [-0.4, -1.3, 0.36]],
  [23, [-0.22, -1.55, 0.36]],
  [29, null], // vuelve al original (paso adelante)
];
const FRAMES = [0, 4, 8, 11, 13, 15, 17, 19, 23, 29, 37, 46, 56];

function build() {
  const src = E.loadAnim(SRC);
  const vl = (a, b, t) => a.map((x, i) => x * (1 - t) + b[i] * t);
  const out = { player: [], joints: {} };
  for (const j of E.JOINT_NAMES) out.joints[j] = [];
  for (const f of FRAMES) {
    const root = E.sampleKeys(src.player, f, vl);
    const q = {};
    for (const j of E.JOINT_NAMES) q[j] = E.sampleKeys(src.joints[j] || [], f, E.qlerp) || [0, 0, 0, 1];
    const target = PATH.find((p) => p[0] === f && p[1]);
    if (target) {
      const T = target[1];
      const now = IK.fk(q, root);
      const hip = now.P[IK.ID.left_thigh];
      // rodilla: a mitad de camino, adelantada y hacia afuera para que la pierna pase por detrás sin cruzarse con la otra
      const M = [(hip[0] + T[0]) / 2 - 0.06, (hip[1] + T[1]) / 2 - 0.16, (hip[2] + T[2]) / 2 + 0.05];
      const err = IK.solve(q, root, "ll", M, T);
      if (err > 0.08) console.warn(`  aviso: cuadro ${f} queda a ${err.toFixed(2)} m`);
    }
    out.player.push([f, root]);
    for (const j of E.JOINT_NAMES) out.joints[j].push([f, q[j]]);
  }
  const n = (x) => x.toFixed(6);
  const lines = [["player", ...out.player.flatMap(([f, p]) => [f, ...p.map(n)])].join(",")];
  for (const j of E.JOINT_NAMES) lines.push([j, ...out.joints[j].flatMap(([f, q]) => [f, ...q.map(n)])].join(","));
  lines.push(`extension,football,${TOUCH},${BALL.map(n).join(",")}`);
  const tail = src.tail.split(/\r?\n/).filter((l) => l && !l.startsWith("extension"));
  lines.push(...tail, "<specialvar1>", "\t60", "</specialvar1>", "");
  return { text: lines.join("\n"), anim: E.parseAnim(lines.join("\n")) };
}

if (require.main === module) {
  const { text, anim } = build();
  // control: el pie que patea llega a la pelota y no atraviesa la pierna de apoyo
  const p = E.forward(anim, TOUCH), la = p.P[IK.ID.left_ankle];
  console.log("tobillo al tocar:", la.map((x) => x.toFixed(2)).join(" "), "pelota:", BALL.join(" "));
  for (const f of [11, 13]) {
    const q = E.forward(anim, f), a = q.P[IK.ID.left_ankle], r = q.P[IK.ID.right_ankle], rk = q.P[IK.ID.right_knee];
    console.log(`cuadro ${f}: izq-der tobillos ${Math.hypot(...a.map((x, i) => x - r[i])).toFixed(2)} m, izq tobillo vs rodilla der ${Math.hypot(...a.map((x, i) => x - rk[i])).toFixed(2)} m, izq detrás (y) ${(a[1] - r[1]).toFixed(2)}`);
  }
  for (const d of ["data", "out"]) fs.writeFileSync(path.join(E.ROOT, d, "media", "animations", "shot", "walk", "rabona.anim"), text);
  console.log("ok rabona");
}
module.exports = { build };
