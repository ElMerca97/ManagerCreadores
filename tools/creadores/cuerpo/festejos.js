// Festejos nuevos de gol (media/animations/celebration/creadores/*.anim). Cada uno arranca con la carrera que frena del
// festejo de GF (así el motor lo puede elegir viniendo a sprint) y sigue con poses armadas acá como giros sobre la pose
// parada: { articulación: [[grados, eje], ...] } en ejes locales de la articulación.
// Uso: node tools/creadores/cuerpo/festejos.js   (escribe en data/ y out/)
const fs = require("fs");
const path = require("path");
const E = require("./esqueleto");
const IK = require("./ik");
const ase = require("./ase");

const ANIMS = path.join(E.DATA, "animations");
const RUN = E.loadAnim(path.join(ANIMS, "celebration", "happy_extreme", "000_decel_decel.anim"));
const STAND = E.loadAnim(path.join(ANIMS, "movement", "idle", "000_idlelevel1.anim"));
const RUN_END = 50; // cuadro en que la carrera de GF ya frenó

const stand = (j) => E.sampleKeys(STAND.joints[j] || [], 0, E.qlerp) || [0, 0, 0, 1];
const X = [1, 0, 0], Y = [0, 1, 0], Z = [0, 0, 1];
const STAND_FK = IK.fk(Object.fromEntries(E.JOINT_NAMES.map((j) => [j, stand(j)])), [0, 0, -0.04]);

// pose: { joint: [[deg, axis], ...] (giros locales), turn: grados (giro de todo el cuerpo sobre z),
//         r/l/rl/ll: [codo o rodilla, mano o tobillo] (puntos desde la cadera; null = libre) } -> cuaterniones locales
function poseQuats(pose, z = -0.04) {
  const out = {};
  for (const j of E.JOINT_NAMES) {
    let q = stand(j);
    for (const [deg, axis] of pose[j] || []) q = E.qnorm(E.qmul(q, E.qaxis(deg, axis)));
    out[j] = q;
  }
  if (pose.turn) out.body = E.qnorm(E.qmul(E.qaxis(pose.turn, Z), out.body));
  // piernas: puntos desde la cadera (con el giro del cuerpo); brazos: desde el pecho, siguen al torso si se inclina
  const root = [0, 0, z], now = IK.fk(out, root);
  const hip = now.P[0], yaw = E.qaxis(pose.turn || 0, Z);
  const chest = E.qmul(now.R[1], E.qinv(STAND_FK.R[1])), chest0 = STAND_FK.P[1].map((x, i) => x - STAND_FK.P[0][i]);
  const world = (limb, p) => {
    if (!p) return null;
    const v = limb.length > 1 ? E.qrot(yaw, p) : E.qrot(chest, ase.sub(p, chest0));
    const o = limb.length > 1 ? hip : now.P[1];
    return [v[0] + o[0], v[1] + o[1], v[2] + o[2]];
  };
  for (const limb of ["r", "l", "rl", "ll"]) if (pose[limb]) {
    const err = IK.solve(out, root, limb, world(limb, pose[limb][0]), world(limb, pose[limb][1]));
    if (err > 0.06) console.warn("  aviso: " + limb + " queda a " + err.toFixed(2) + " m del objetivo");
  }
  return out;
}

// def: { keys: [[frame, pose, [dx, dy, z]], ...] }: dx/dy desde donde terminó la carrera, z = altura del cuerpo (parado -0.04)
function buildAnim(def, specialvar2) {
  const anim = { player: [], joints: {} };
  const runPos = E.sampleKeys(RUN.player, RUN_END, (a, b, t) => a.map((x, i) => x * (1 - t) + b[i] * t));
  for (const k of RUN.player) if (k[0] < RUN_END) anim.player.push(k);
  for (const j of E.JOINT_NAMES) anim.joints[j] = (RUN.joints[j] || []).filter((k) => k[0] < RUN_END);
  for (const [frame, pose, move] of def.keys) {
    const f = RUN_END + frame, m = move || [0, 0, -0.04], q = poseQuats(pose, m[2] === undefined ? -0.04 : m[2]);
    anim.player.push([f, [runPos[0] + m[0], runPos[1] + m[1], m[2] === undefined ? -0.04 : m[2]]]);
    for (const j of E.JOINT_NAMES) anim.joints[j].push([f, q[j]]);
  }
  const n = (x) => x.toFixed(6);
  const lines = [["player", ...anim.player.flatMap(([f, p]) => [f, ...p.map(n)])].join(",")];
  for (const j of E.JOINT_NAMES) lines.push([j, ...anim.joints[j].flatMap(([f, q]) => [f, ...q.map(n)])].join(","));
  lines.push("<specialvar1>", "\t1", "</specialvar1>", "<specialvar2>", "\t" + specialvar2, "</specialvar2>", "<type>", "\tspecial", "</type>", "");
  return lines.join("\n");
}

// ---------- poses ----------
// pies plantados: tobillos donde están parado (o corridos dx/dy si la cadera se mueve), rodillas hacia adelante
function feet(z = -0.04, dx = 0, dy = 0, spread = 1) {
  const leg = (s) => {
    const a = [s * 0.222 * spread - dx, 0.044 - dy, 0.092 - (0.96 + z)];
    const d = Math.hypot(...a.map((x, i) => x - [s * 0.087, 0, -0.01][i]));
    const h = Math.sqrt(Math.max(0, 0.42 ** 2 - (d / 2) ** 2));
    return [[s * 0.16 * spread - dx / 2, -0.03 - h - dy / 2, (a[2] - 0.01) / 2], a];
  };
  return { rl: leg(-1), ll: leg(1) };
}
const arms = (r, l) => ({ r, l });
// brazo derecho -> izquierdo (espejo en x)
const mx = (p) => p && p.map((v) => v && [-v[0], v[1], v[2]]);
const both = (r) => ({ r, l: mx(r) });
const P = (...parts) => Object.assign({}, ...parts);
const kneel = (z = -0.47) => ({
  rl: [[-0.11, -0.04, -0.42], [-0.12, 0.42, 0.092 - (0.96 + z) + 0.03]],
  ll: [[0.11, -0.04, -0.42], [0.12, 0.42, 0.092 - (0.96 + z) + 0.03]],
});
const UP = [[-0.24, -0.02, 0.9], [-0.3, -0.05, 1.25]];
const CROSS_R = [[-0.22, -0.1, 0.33], [0.13, -0.2, 0.46]], CROSS_L = [[0.22, -0.1, 0.33], [-0.13, -0.22, 0.5]];
const LOOK_UP = { neck: [[-25, X]] };

const FESTEJOS = [
  { file: "siuuu", name: "Siuuu", keys: [
    [20, P(both([[-0.25, 0.1, 0.35], [-0.27, 0.25, 0.05]]), feet(-0.17), { middle: [[15, X]] }), [0, 0, -0.17]],
    [38, P(both([[-0.4, -0.05, 0.55], [-0.6, -0.1, 0.65]]), { turn: 90, rl: [[-0.1, -0.15, -0.38], [-0.12, 0.05, -0.8]], ll: [[0.1, -0.1, -0.4], [0.12, 0.08, -0.8]] }), [0, 0, 0.3]],
    [55, P(both([[-0.45, 0, 0.5], [-0.75, -0.05, 0.5]]), { turn: 180 }), [0, 0, 0.32]],
    [72, P(both([[-0.42, 0.02, 0.38], [-0.66, -0.02, 0.12]]), feet(-0.2, 0, 0, 1.6), { turn: 180, middle: [[-12, X]], ...LOOK_UP }), [0, 0, -0.2]],
    [180, P(both([[-0.42, 0.02, 0.4], [-0.68, -0.02, 0.15]]), feet(-0.14, 0, 0, 1.6), { turn: 180, middle: [[-15, X]], ...LOOK_UP }), [0, 0, -0.14]],
    [250, P({ turn: 180 }, feet()), [0, 0, -0.04]],
  ] },
  { file: "brazos_cruzados", name: "Brazos cruzados", keys: [
    [25, P(feet(), arms(CROSS_R, CROSS_L), { neck: [[-10, X]], middle: [[-4, X]] })],
    [220, P(feet(), arms(CROSS_R, CROSS_L), { neck: [[-12, X], [10, Z]], middle: [[-4, X]] })],
    [260, P(feet())],
  ] },
  { file: "al_cielo", name: "Al cielo", keys: [
    [30, P(feet(), both(UP), LOOK_UP)],
    [130, P(feet(), both([[-0.22, -0.04, 0.9], [-0.25, -0.08, 1.26]]), { neck: [[-30, X]] })],
    [200, P(feet(), both(UP), LOOK_UP)],
    [240, P(feet())],
  ] },
  { file: "cuna", name: "La cuna", keys: (() => {
    const cradle = arms([[-0.2, -0.1, 0.36], [0.16, -0.3, 0.42]], [[0.2, -0.1, 0.34], [-0.16, -0.32, 0.4]]);
    const k = [[20, P(feet(), cradle, { middle: [[8, X]] })]];
    for (let i = 0; i < 6; i++) k.push([45 + i * 30, P(feet(), cradle, { middle: [[8, X], [i % 2 ? -22 : 22, Z]], neck: [[10, X]] })]);
    k.push([45 + 6 * 30 + 30, P(feet())]);
    return k;
  })() },
  { file: "topo_gigio", name: "Topo Gigio", keys: (() => {
    const ears = both([[-0.36, -0.02, 0.72], [-0.12, 0.0, 0.84]]);
    return [[25, P(feet(), ears)], [110, P(feet(), ears, { neck: [[18, Z]], middle: [[10, Z]] })], [200, P(feet(), ears, { neck: [[-18, Z]], middle: [[-10, Z]] })], [235, P(feet(), ears)], [270, P(feet())]];
  })() },
  { file: "avion", name: "Avión", keys: (() => {
    const wings = both([[-0.48, -0.02, 0.6], [-0.86, -0.04, 0.58]]);
    const k = [[20, P(feet(), wings)]];
    for (let i = 0; i < 4; i++) k.push([50 + i * 45, P(feet(-0.08), wings, { middle: [[i % 2 ? -20 : 20, Y], [10, X]] }), [0, 0, -0.08]]);
    k.push([270, P(feet())]);
    return k;
  })() },
  { file: "rodillas", name: "De rodillas", keys: [
    [18, P(kneel(), both([[-0.42, 0.04, 0.72], [-0.62, 0.06, 1.0]]), { middle: [[-22, X]], ...LOOK_UP }), [0, -0.8, -0.47]],
    [70, P(kneel(), both([[-0.42, 0.06, 0.72], [-0.64, 0.08, 1.02]]), { middle: [[-25, X]], neck: [[-30, X]] }), [0, -1.5, -0.47]],
    [170, P(kneel(), both([[-0.42, 0.06, 0.72], [-0.64, 0.08, 1.02]]), { middle: [[-25, X]], neck: [[-30, X]] }), [0, -1.5, -0.47]],
    [205, P({ rl: [[-0.12, -0.38, -0.2], [-0.13, -0.42, -0.5]], ll: kneel(-0.42).ll }), [0, -1.5, -0.42]],
    [250, P(feet(-0.04, 0, -0.0)), [0, -1.5, -0.04]],
  ] },
  { file: "robot", name: "Robot", keys: (() => {
    const A = arms([[-0.22, 0, 0.3], [-0.24, -0.06, 0.7]], [[0.22, 0, 0.3], [0.22, -0.4, 0.32]]);
    const B = arms([[-0.22, 0, 0.3], [-0.22, -0.4, 0.32]], [[0.22, 0, 0.3], [0.24, -0.06, 0.7]]);
    const k = [[20, P(feet(), A)]];
    for (let i = 0; i < 8; i++) {
      const pose = P(feet(), i % 2 ? B : A, { neck: [[i % 2 ? 25 : -25, Z]] });
      k.push([30 + i * 28, pose], [30 + i * 28 + 20, pose]); // quieto y salto seco: movimiento de robot
    }
    k.push([30 + 8 * 28 + 25, P(feet())]);
    return k;
  })() },
  { file: "grito", name: "El grito", keys: (() => {
    const fists = (h) => both([[-0.42, 0, 0.42 + h], [-0.42, -0.08, 0.78 + h]]);
    const k = [[20, P(feet(-0.08, 0, 0, 1.3), fists(0), { middle: [[-10, X]], neck: [[-25, X]] }), [0, 0, -0.08]]];
    for (let i = 0; i < 6; i++) k.push([45 + i * 28, P(feet(-0.08, 0, 0, 1.3), fists(i % 2 ? 0.06 : -0.04), { middle: [[-12, X]], neck: [[-28, X], [i % 2 ? 10 : -10, Z]] }), [0, 0, -0.08]]);
    k.push([45 + 6 * 28 + 35, P(feet())]);
    return k;
  })() },
  { file: "banderin", name: "Baile del banderín", keys: (() => {
    const belly = [[-0.22, -0.06, 0.3], [0.02, -0.2, 0.34]];
    const k = [[20, P(feet(), { r: belly, l: [[0.3, -0.05, 0.75], [0.36, -0.06, 1.12]] })]];
    for (let i = 0; i < 8; i++) {
      const s = i % 2 ? 1 : -1;
      k.push([40 + i * 25, P(feet(-0.07, s * 0.07), { r: belly, l: [[0.3, -0.05, 0.75], [0.36 + s * 0.08, -0.06, 1.1]], body: [[s * 10, Y]], middle: [[-s * 14, Y]] }), [s * 0.07, 0, -0.07]]);
    }
    k.push([40 + 8 * 25 + 30, P(feet())]);
    return k;
  })() },
];

if (require.main === module) {
  const dirs = ["data", "out"].map((d) => path.join(E.ROOT, d, "media", "animations", "celebration", "creadores"));
  for (const d of dirs) fs.mkdirSync(d, { recursive: true });
  FESTEJOS.forEach((f, i) => {
    console.log(f.file);
    const text = buildAnim(f, 10 + i);
    for (const d of dirs) fs.writeFileSync(path.join(d, `${f.file}.anim`), text);
  });
  console.log("ok", FESTEJOS.length, "festejos");
}
module.exports = { buildAnim, poseQuats, FESTEJOS, X, Y, Z, RUN_END, P, both, arms, feet, UP, LOOK_UP };

