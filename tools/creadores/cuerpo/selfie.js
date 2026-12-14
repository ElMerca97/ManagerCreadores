// Festejo selfie del hat-trick (onthepitch/goalcard.cpp, Selfie): dos animaciones que arrancan paradas (el goleador ya
// llegó al banco y frenó): el DT levanta el teléfono con la derecha y abraza con la izquierda; el goleador, a su
// izquierda, lo abraza con la derecha y hace la V con la izquierda. specialvar2 20 (jugador) y 21 (DT): fuera del
// sorteo de festejos (PlayerData::celebrationCount usa 10..19).
// Uso: node tools/creadores/cuerpo/selfie.js   (escribe en data/ y out/)
const fs = require("fs");
const path = require("path");
const E = require("./esqueleto");
const { poseQuats, X, Z } = require("./festejos");

function feet() { // como festejos.js: tobillos donde está parado
  const leg = (s) => {
    const a = [s * 0.222, 0.044, 0.092 - 0.92];
    const d = Math.hypot(...a.map((x, i) => x - [s * 0.087, 0, -0.01][i]));
    const h = Math.sqrt(Math.max(0, 0.42 ** 2 - (d / 2) ** 2));
    return [[s * 0.16, -0.03 - h, (a[2] - 0.01) / 2], a];
  };
  return { rl: leg(-1), ll: leg(1) };
}

function build(keys, specialvar2) {
  const anim = { player: [], joints: {} };
  for (const j of E.JOINT_NAMES) anim.joints[j] = [];
  for (const [frame, pose] of keys) {
    const q = poseQuats(pose);
    anim.player.push([frame, [0, 0, -0.04]]); // en el lugar: entra y sale parado
    for (const j of E.JOINT_NAMES) anim.joints[j].push([frame, q[j]]);
  }
  const n = (x) => x.toFixed(6);
  const lines = [["player", ...anim.player.flatMap(([f, p]) => [f, ...p.map(n)])].join(",")];
  for (const j of E.JOINT_NAMES) lines.push([j, ...anim.joints[j].flatMap(([f, q]) => [f, ...q.map(n)])].join(","));
  lines.push("<specialvar1>", "\t1", "</specialvar1>", "<specialvar2>", "\t" + specialvar2, "</specialvar2>", "<type>", "\tspecial", "</type>", "");
  return lines.join("\n");
}

const rest = Object.assign({}, feet());
// DT: teléfono arriba adelante a su derecha (-x), mirando la pantalla; la izquierda por el hombro del goleador
const phone = [[-0.3, -0.28, 0.62], [-0.34, -0.55, 0.78]];
const hugL = [[0.28, 0.0, 0.52], [0.42, 0.04, 0.62]];
const dt = (lean) => Object.assign({}, feet(), { r: phone, l: hugL, neck: [[-12, X], [12, Z]], middle: [[lean, Z]] });
// goleador: la derecha por el hombro del DT, la izquierda con la V al lado de la cara, mirando el teléfono
const hugR = [[-0.28, 0.0, 0.52], [-0.42, 0.04, 0.62]];
const peace = [[0.26, -0.12, 0.46], [0.2, -0.18, 0.78]];
const jug = (tilt) => Object.assign({}, feet(), { r: hugR, l: peace, neck: [[-10, X], [tilt, Z]], middle: [[4, Z]] });

const SELFIES = [
  { file: "selfie_jugador", var2: 20, keys: [[0, rest], [45, jug(18)], [200, jug(22)], [360, jug(18)], [410, rest]] },
  { file: "selfie_dt", var2: 21, keys: [[0, rest], [45, dt(-4)], [200, dt(-6)], [360, dt(-4)], [410, rest]] },
];

const dirs = ["data", "out"].map((d) => path.join(E.ROOT, d, "media", "animations", "celebration", "creadores"));
for (const s of SELFIES) {
  console.log(s.file);
  const text = build(s.keys, s.var2);
  for (const d of dirs) fs.writeFileSync(path.join(d, s.file + ".anim"), text);
}
console.log("ok");
