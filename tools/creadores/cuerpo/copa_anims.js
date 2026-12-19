// Ceremonia de la final de la Liga (onthepitch/ceremony.cpp): animaciones especiales que arrancan parado (las de gol
// arrancan corriendo y el motor no las elige quieto). specialvar1 1 como los festejos:
//   30 levantar_copa: agarra la copa a la altura del pecho y la sube sobre la cabeza, la sostiene y salta un poco
//   31 festejo_copa: saltos con los brazos arriba (los compañeros, alrededor del capitán)
// Uso: node tools/creadores/cuerpo/copa_anims.js   (escribe en data/ y out/ media/animations/celebration/creadores/)
const fs = require("fs");
const path = require("path");
const E = require("./esqueleto");
const F = require("./festejos");
const { P, both, feet, LOOK_UP, X } = F;

const HOLD = both([[-0.26, -0.04, 0.92], [-0.11, -0.06, 1.22]]);  // las dos manos juntas sobre la cabeza
const CHEST = both([[-0.24, -0.18, 0.34], [-0.1, -0.34, 0.5]]);   // la copa contra el pecho
const ARMS_UP = both([[-0.24, -0.02, 0.9], [-0.32, -0.05, 1.25]]);

function build(keys, specialvar2) {
  const anim = { player: [], joints: {} };
  for (const j of E.JOINT_NAMES) anim.joints[j] = [];
  for (const [frame, pose, z] of keys) {
    const zz = z === undefined ? -0.04 : z, q = F.poseQuats(pose, zz);
    anim.player.push([frame, [0, 0, zz]]);
    for (const j of E.JOINT_NAMES) anim.joints[j].push([frame, q[j]]);
  }
  const n = (x) => x.toFixed(6);
  const lines = [["player", ...anim.player.flatMap(([f, p]) => [f, ...p.map(n)])].join(",")];
  for (const j of E.JOINT_NAMES) lines.push([j, ...anim.joints[j].flatMap(([f, q]) => [f, ...q.map(n)])].join(","));
  lines.push("<specialvar1>", "\t1", "</specialvar1>", "<specialvar2>", "\t" + specialvar2, "</specialvar2>", "<type>", "\tspecial", "</type>", "");
  return lines.join("\n");
}

const lift = [[0, P(feet())], [35, P(feet(-0.12, 0, 0, 1.2), CHEST, { middle: [[12, X]] }), -0.12], [80, P(feet(), HOLD, LOOK_UP)]];
for (let i = 0; i < 8; i++) lift.push([110 + i * 40, P(feet(i % 2 ? -0.1 : -0.04, 0, 0, 1.15), HOLD, LOOK_UP), i % 2 ? -0.1 : -0.04]);
lift.push([110 + 8 * 40 + 20, P(feet(), HOLD, LOOK_UP)]);

const jump = [[0, P(feet())], [20, P(feet(-0.16, 0, 0, 1.2), both([[-0.3, -0.1, 0.4], [-0.35, -0.2, 0.62]])), -0.16]];
for (let i = 0; i < 5; i++) {
  jump.push([45 + i * 50, P(feet(0.12, 0, 0, 1.0), ARMS_UP, LOOK_UP), 0.12]);   // en el aire
  jump.push([70 + i * 50, P(feet(-0.14, 0, 0, 1.2), ARMS_UP), -0.14]);          // cae flexionando
}
jump.push([45 + 5 * 50 + 20, P(feet())]);

const dirs = ["data", "out"].map((d) => path.join(E.ROOT, d, "media", "animations", "celebration", "creadores"));
for (const [file, keys, sv2] of [["levantar_copa", lift, 30], ["festejo_copa", jump, 31]]) {
  const text = build(keys, sv2);
  for (const d of dirs) if (fs.existsSync(d)) fs.writeFileSync(path.join(d, file + ".anim"), text);
  console.log(file, keys.length, "poses");
}
