// Caminata de los hinchas que llegan a la cancha (onthepitch/intro.cpp; el pedido está en refereecontroller.cpp): el motor
// no trae caminata (su anim más lenta es un trote a 3.5 m/s). Dos ciclos de dos pasos a ~0.85 m/s que empiezan y
// terminan en la misma fase, así se encadena consigo misma. specialvar1 70 (special/caminar.anim).
// Uso: node tools/creadores/cuerpo/caminar.js   (escribe en data/ y out/)
const fs = require("fs");
const path = require("path");
const E = require("./esqueleto");
const { poseQuats, X, Z } = require("./festejos");

const T = 106, CYCLES = 2, KEYS = 16, SPEED = 0.85, D = 0.6; // cuadros (10 ms) por ciclo, m/s, fracción con el pie apoyado
const REACH = (SPEED * (T / 100) * D) / 2; // cuánto adelante apoya el talón / atrás despega

// tobillo de una pierna (s: -1 derecha, 1 izquierda) en la fase ph (0 = apoya adelante), desde la cadera; z del cuerpo
function leg(ph, s, z) {
  let y, lift = 0;
  if (ph < D) y = -REACH + (2 * REACH * ph) / D; // apoyado: queda atrás mientras el cuerpo avanza
  else {
    const u = (ph - D) / (1 - D), e = (1 - Math.cos(Math.PI * u)) / 2;
    y = REACH - 2 * REACH * e;
    lift = 0.09 * Math.sin(Math.PI * u);
  }
  const a = [s * 0.11, y, 0.092 - (0.96 + z) + lift], hip = [s * 0.087, 0, -0.01];
  const v = a.map((x, i) => x - hip[i]), d = Math.hypot(...v), h = Math.sqrt(Math.max(0, 0.42 ** 2 - (d / 2) ** 2));
  const n = [0, v[2] / d, -v[1] / d]; // perpendicular hacia adelante en el plano y-z: la rodilla va adelante
  return [hip.map((x, i) => (x + a[i]) / 2 + n[i] * h), a];
}

// brazo (s: -1 derecho, 1 izquierdo) balanceándose contra la pierna del mismo lado
function arm(p, s) {
  const sw = Math.cos(2 * Math.PI * (p + (s < 0 ? 0 : 0.5))); // 1 = atrás
  const yh = -0.06 + 0.15 * sw;
  return [[s * 0.235, 0.013 + 0.05 * sw, 0.31], [s * 0.215, yh, -0.03 + 0.05 * Math.max(0, -sw)]];
}

const anim = { player: [], joints: {} };
for (const j of E.JOINT_NAMES) anim.joints[j] = [];
for (let k = 0; k <= KEYS * CYCLES; k++) {
  const frame = Math.round((k * T) / KEYS), p = (k % KEYS) / KEYS;
  const z = -0.055 - 0.022 * Math.cos(4 * Math.PI * (p - 0.05)); // más bajo con los dos pies apoyados
  const pose = { rl: leg(p, -1, z), ll: leg((p + 0.5) % 1, 1, z), r: arm(p, -1), l: arm(p, 1),
    middle: [[5 * Math.cos(2 * Math.PI * p), Z]], body: [[-3, X]] };
  const q = poseQuats(pose, z);
  anim.player.push([frame, [0, (-SPEED * frame) / 100, z]]);
  for (const j of E.JOINT_NAMES) anim.joints[j].push([frame, q[j]]);
}
const n = (x) => x.toFixed(6);
const lines = [["player", ...anim.player.flatMap(([f, p]) => [f, ...p.map(n)])].join(",")];
for (const j of E.JOINT_NAMES) lines.push([j, ...anim.joints[j].flatMap(([f, q]) => [f, ...q.map(n)])].join(","));
lines.push("<specialvar1>", "\t70", "</specialvar1>", "<type>", "\tspecial", "</type>", "");
for (const d of ["data", "out"]) fs.writeFileSync(path.join(E.ROOT, d, "media", "animations", "special", "caminar.anim"), lines.join("\n"));
console.log("ok caminar.anim", T * CYCLES, "cuadros,", SPEED, "m/s");
