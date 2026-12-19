// Pases de habilidad (media/animations/pass/walk/taco.anim y rabona.anim): los pide la persona con Regate + Pase corto
// (RT + A / R2 + X). Compañero atrás: taco (specialvar1 61); si no: rabona (62). Si la anim no encaja con la pelota,
// sale el pase normal que sigue en la cola (HumanController).
// Taco: sale del pase corto caminando (000_short, patea la derecha). El pie derecho pasa por afuera de la pelota,
// se mete delante de ella y le pega con el talón hacia atrás. Rabona: la del tiro (rabona.js) como pase corto.
// Uso: node tools/creadores/cuerpo/pases.js   (después de rabona.js; escribe en data/ y out/)
const fs = require("fs");
const path = require("path");
const E = require("./esqueleto");
const IK = require("./ik");

const SRC = path.join(E.ROOT, "out", "media", "animations", "pass", "walk", "000_short.anim");
const TOUCH = 16;
const BALL = [-0.14, -0.92, 0.11]; // apenas delante de la cadera, del lado derecho (x+ es la izquierda, adelante es -y)

// tobillo derecho: adelante por afuera de la pelota, entra delante de ella, talonazo hacia atrás y vuelve a apoyar adelante
const PATH = [
  [4, null],
  [8, [-0.28, -0.72, 0.22]],
  [11, [-0.27, -1.0, 0.2]],
  [13, [-0.18, -1.14, 0.14]],
  [16, [BALL[0], BALL[1] - 0.16, 0.11]], // el talón queda 5 cm detrás del tobillo: toca la pelota por delante
  [18, [-0.13, -0.96, 0.15]],
  [21, [-0.14, -1.1, 0.12]],
  [25, [-0.12, -1.3, 0.092]],
  [28, null],
];
const FRAMES = [0, 4, 8, 11, 13, 16, 18, 21, 25, 28];

function buildTaco() {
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
      const hip = IK.fk(q, root).P[IK.ID.right_thigh];
      // rodilla adelantada y un poco afuera: la pierna pasa al costado de la pelota sin cruzarse con la otra
      const M = [(hip[0] + T[0]) / 2 - 0.04, (hip[1] + T[1]) / 2 - 0.14, (hip[2] + T[2]) / 2 + 0.04];
      const err = IK.solve(q, root, "rl", M, T);
      if (err > 0.08) console.warn(`  aviso taco: cuadro ${f} queda a ${err.toFixed(2)} m`);
    }
    out.player.push([f, root]);
    for (const j of E.JOINT_NAMES) out.joints[j].push([f, q[j]]);
  }
  const n = (x) => x.toFixed(6);
  const lines = [["player", ...out.player.flatMap(([f, p]) => [f, ...p.map(n)])].join(",")];
  for (const j of E.JOINT_NAMES) lines.push([j, ...out.joints[j].flatMap(([f, q]) => [f, ...q.map(n)])].join(","));
  lines.push(`extension,football,${TOUCH},${BALL.map(n).join(",")}`);
  lines.push("<balldirection>", "\t0.000000,1.000000,0.000000", "</balldirection>",
             "<outgoingballdirection_maxdeviation>", "\t0.3", "</outgoingballdirection_maxdeviation>",
             "<steps>", "\t1", "</steps>", "<touch_difficultyfactor>", "\t0.0", "</touch_difficultyfactor>",
             "<touch_maxpowerfactor>", "\t0.6", "</touch_maxpowerfactor>", "<type>", "\tshortpass", "</type>",
             "<specialvar1>", "\t61", "</specialvar1>", "");
  return { text: lines.join("\n"), anim: E.parseAnim(lines.join("\n")) };
}

// la rabona del tiro, como pase corto: la misma pierna y la misma pelota, con más margen de dirección
function buildRabona() {
  const shot = fs.readFileSync(path.join(E.ROOT, "data", "media", "animations", "shot", "walk", "rabona.anim"), "utf8");
  if (!/<type>\s*shot\s*<\/type>/.test(shot) || !/<specialvar1>\s*60\s*<\/specialvar1>/.test(shot)) throw new Error("rabona.anim cambió: revisar pases.js");
  return shot.replace(/<type>\s*shot\s*<\/type>/, "<type>\n\tshortpass\n</type>")
    .replace(/<specialvar1>\s*60\s*<\/specialvar1>/, "<specialvar1>\n\t62\n</specialvar1>")
    .replace("<steps>", "<outgoingballdirection_maxdeviation>\n\t0.3\n</outgoingballdirection_maxdeviation>\n<touch_maxpowerfactor>\n\t0.8\n</touch_maxpowerfactor>\n<steps>");
}

if (require.main === module) {
  const { text, anim } = buildTaco();
  // control: al tocar, el talón (5 cm detrás del tobillo) queda delante de la pelota y a su altura
  const p = E.forward(anim, TOUCH), ra = p.P[IK.ID.right_ankle], la = p.P[IK.ID.left_ankle];
  const heelGap = BALL[1] - (ra[1] + 0.05);
  console.log("tobillo der al tocar:", ra.map((x) => x.toFixed(2)).join(" "), "pelota:", BALL.join(" "), "talón-pelota:", heelGap.toFixed(2));
  console.log("separación de tobillos al tocar:", Math.hypot(...ra.map((x, i) => x - la[i])).toFixed(2), "m");
  if (Math.abs(heelGap - 0.11) > 0.06 || Math.abs(ra[0] - BALL[0]) > 0.08) throw new Error("el talón no llega a la pelota");
  const rabona = buildRabona();
  for (const d of ["data", "out"]) {
    const dir = path.join(E.ROOT, d, "media", "animations", "pass", "walk");
    fs.writeFileSync(path.join(dir, "taco.anim"), text);
    fs.writeFileSync(path.join(dir, "rabona.anim"), rabona);
  }
  console.log("ok taco y rabona de pase");
}
module.exports = { buildTaco, buildRabona };
