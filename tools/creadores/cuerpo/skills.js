// Skills de regate (media/animations/ballcontrol/skills/*.anim): controles de balón con firulete antes del toque.
// Llegan caminando con pelota (5 m/s, lo que pide el motor para un control) y salen 45° a la derecha (el motor también
// carga cada anim en espejo: hacia la izquierda). Cada una lleva su specialvar1 (51-55): el filtro de propiedades de CrudeSelection
// las deja afuera del regate normal; la IA (elizacontroller.cpp) y la persona (humancontroller.cpp) piden la que quieren.
// Pasos: cada pie queda plantado en el suelo mientras apoya (no patina) y vuela al próximo apoyo, o por un camino propio.
// Uso: node tools/creadores/cuerpo/skills.js   (escribe en data/ y out/)
const fs = require("fs");
const path = require("path");
const E = require("./esqueleto");
const F = require("./festejos");

const V = 0.05; // m por cuadro (5 m/s a 100 cuadros por segundo)
const ANKLE_Z = 0.092, HIP_Z = 0.96;
const lerp = (a, b, t) => a.map((x, i) => x + (b[i] - x) * t);
function track(keys, f) { // [[frame, valor]] -> valor interpolado
  if (f <= keys[0][0]) return keys[0][1];
  for (let i = 1; i < keys.length; i++) if (f <= keys[i][0]) {
    const t = (f - keys[i - 1][0]) / (keys[i][0] - keys[i - 1][0]);
    return Array.isArray(keys[i][1]) ? lerp(keys[i - 1][1], keys[i][1], t) : keys[i - 1][1] + (keys[i][1] - keys[i - 1][1]) * t;
  }
  return keys[keys.length - 1][1];
}
const yawDir = (deg) => [-Math.sin((deg * Math.PI) / 180), -Math.cos((deg * Math.PI) / 180)]; // adelante con ese giro

// def: { end, turnAt, touch: [frame, pie], steps: [[frame de apoyo, pie, {at?, via?, side?}]], pose(f) -> extra }
// raíz: recta a V hasta turnAt, después 45° a la derecha; giro del cuerpo igual
function build(def) {
  const T = def.turnAt, out = 45;
  const yaw = (f) => (f <= T ? 0 : -out * Math.min(1, (f - T) / 12));
  const root = [];
  { let p = [0, 0]; for (let f = 0; f <= def.end; f++) { root.push(p); const d = yawDir(yaw(f)); p = [p[0] + d[0] * V, p[1] + d[1] * V]; } }
  const rootAt = (f) => root[Math.max(0, Math.min(def.end, Math.round(f)))];
  const z = (f) => (def.z ? def.z(f) : -0.1);
  // apoyos: cada pie queda en el piso "stance" cuadros (a 5 m/s la pierna no da para más) y vuela hasta su próximo apoyo
  const plants = { r: [], l: [] };
  for (const [f, foot, o = {}] of def.steps) {
    const d = yawDir(yaw(f)), side = (foot === "l" ? 1 : -1) * (o.side ?? 0.1), ahead = o.ahead ?? 0.25;
    const r = rootAt(f), at = o.at || [r[0] + d[0] * ahead - d[1] * side, r[1] + d[1] * ahead + d[0] * side];
    plants[foot].push({ f, at, via: o.via });
  }
  for (const foot of ["r", "l"]) plants[foot].forEach((p, i, a) => (p.lift = i + 1 < a.length ? Math.min(p.f + (def.stance ?? 10), a[i + 1].f - 4) : 1e9));
  const footAt = (foot, f) => {
    const a = plants[foot];
    for (let i = 0; i < a.length; i++) {
      const p = a[i], n = a[i + 1];
      if (f < p.f && i === 0) { // antes del primer apoyo: viene volando desde una zancada atrás
        const d = yawDir(0), from = [p.at[0] - d[0] * V * 28, p.at[1] - d[1] * V * 28], t0 = p.f - 18;
        if (f <= t0) return [...from, ANKLE_Z];
        const t = (f - t0) / (p.f - t0);
        return [...lerp(from, p.at, t), ANKLE_Z + 0.16 * Math.sin(Math.PI * t)];
      }
      if (f >= p.f && f <= p.lift) return [...p.at, ANKLE_Z];
      if (n && f > p.lift && f < n.f) {
        const pts = [[p.lift, [...p.at, ANKLE_Z]], ...(n.via || []).map(([vf, v]) => [vf, v]), [n.f, [...n.at, ANKLE_Z]]];
        const t = (f - p.lift) / (n.f - p.lift), q = track(pts, f);
        return n.via ? q : [q[0], q[1], ANKLE_Z + 0.16 * Math.sin(Math.PI * t)];
      }
    }
    return [...a[a.length - 1].at, ANKLE_Z];
  };
  // brazos: balanceo contrario a las piernas, algo abiertos para el equilibrio
  const arms = (f) => {
    const sw = Math.max(-1, Math.min(1, (footAt("l", f)[1] - footAt("r", f)[1]) / 0.6)) * (f <= T ? 1 : -1);
    return { r: [[-0.25, 0.05 * sw, 0.33], [-0.3, -0.18 * sw - 0.05, 0.06]], l: [[0.25, -0.05 * sw, 0.33], [0.3, 0.18 * sw - 0.05, 0.06]] };
  };
  const keys = [];
  for (let f = 0; f <= def.end; f += 3) {
    const extra = def.pose ? def.pose(f) : {};
    const r = rootAt(f), y = extra.turn ?? yaw(f), zz = z(f), hip = [r[0], r[1], HIP_Z + zz];
    const inv = E.qaxis(-y, F.Z);
    const leg = (foot) => {
      const w = footAt(foot, f), a = E.qrot(inv, [w[0] - hip[0], w[1] - hip[1], w[2] - hip[2]]);
      const s = foot === "l" ? 1 : -1, top = [s * 0.087, 0, -0.01], d = Math.hypot(...a.map((x, i) => x - top[i]));
      const h = Math.sqrt(Math.max(0, 0.42 ** 2 - (d / 2) ** 2));
      return [[(top[0] + a[0]) / 2 + s * 0.03, (top[1] + a[1]) / 2 - h, (top[2] + a[2]) / 2], a];
    };
    const pose = Object.assign({ rl: leg("r"), ll: leg("l") }, arms(f), extra, { turn: y });
    keys.push([f, pose, [r[0], r[1], zz]]);
  }
  // misma escritura que los festejos, sin la carrera de GF adelante
  const anim = { player: [], joints: {} };
  for (const j of E.JOINT_NAMES) anim.joints[j] = [];
  for (const [f, pose, m] of keys) {
    const q = F.poseQuats(pose, m[2]);
    anim.player.push([f, m]);
    for (const j of E.JOINT_NAMES) anim.joints[j].push([f, q[j]]);
  }
  const [tf, tfoot] = def.touch, tp = footAt(tfoot, tf), d = yawDir(yaw(tf));
  const ball = [tp[0] + d[0] * 0.1, tp[1] + d[1] * 0.1, 0.11];
  const n = (x) => x.toFixed(6);
  const lines = [["player", ...anim.player.flatMap(([f, p]) => [f, ...p.map(n)])].join(",")];
  for (const j of E.JOINT_NAMES) lines.push([j, ...anim.joints[j].flatMap(([f, q]) => [f, ...q.map(n)])].join(","));
  lines.push(`extension,football,${tf},${ball.map(n).join(",")}`);
  lines.push("<baseanim>", "\ttrue", "</baseanim>", "<specialvar1>", `\t${def.special ?? 50}`, "</specialvar1>", "<type>", "\tballcontrol", "</type>", "");
  return lines.join("\n");
}

// la pelota va delante, a la par del jugador: a 0.55 m de la cadera hasta el toque
const ballAt = (f) => [0, -0.55 - V * f];

const SKILLS = [
  { file: "bicicleta", name: "Bicicleta", special: 53, end: 81, turnAt: 54, touch: [54, "r"],
    // la izquierda pasa por encima de la pelota de adentro hacia afuera y apoya bien abierta; sale con la derecha
    steps: [[0, "r"], [14, "l"], [28, "r"], [46, "l", { side: 0.34, via: [[36, [-0.02, ballAt(36)[1] + 0.12, 0.3]], [41, [0.16, ballAt(41)[1] - 0.05, 0.32]]] }], [54, "r", { ahead: 0.45, side: 0.0 }], [68, "l"], [81, "r"]],
    pose: (f) => ({ body: [[f > 36 && f < 54 ? 11 * Math.sin(((f - 36) / 18) * Math.PI) : 0, F.Y]] }) },
  { file: "elastica", name: "Elástica", special: 54, end: 78, turnAt: 50, touch: [50, "r"],
    // la derecha empuja hacia afuera con el exterior y vuelve hacia adentro: firulete en el aire antes del toque
    steps: [[0, "l"], [14, "r"], [30, "l", { side: 0.16 }], [50, "r", { ahead: 0.45, side: -0.02, via: [[40, [-0.22, ballAt(40)[1] + 0.05, 0.12]], [45, [-0.14, ballAt(45)[1], 0.11]]] }], [64, "l"], [78, "r"]],
    pose: (f) => ({ middle: [[f > 36 && f < 52 ? -8 : 0, F.Y]] }) },
  { file: "croqueta", name: "Croqueta", special: 55, end: 80, turnAt: 50, touch: [50, "r"],
    // pasa la pelota de la izquierda a la derecha con dos toques rápidos al costado
    steps: [[0, "r"], [14, "l"], [30, "r", { side: 0.16 }], [40, "l", { ahead: 0.42, side: 0.02 }], [50, "r", { ahead: 0.4, side: 0.04 }], [64, "l"], [80, "r"]] },
  { file: "ruleta", name: "Ruleta", special: 52, end: 84, turnAt: 58, touch: [58, "r"],
    // specialvar1 52: la pide la persona con Habilidad + flechas en giro (HumanController) y a veces la IA
    // la marsellesa: pisa la pelota con la derecha, gira de espaldas y la arrastra con la izquierda
    steps: [[0, "l"], [14, "r"], [30, "l"], [40, "r", { ahead: 0.42, side: 0.03 }], [49, "l", { at: [0.18, ballAt(49)[1] + 0.25] }], [58, "r", { ahead: 0.42, side: 0.02 }], [70, "l"], [84, "r"]],
    // vuelta completa del cuerpo entre la pisada y el arrastre
    pose: (f) => (f > 38 && f < 60 ? { turn: -360 * ((f - 38) / 22) - (f > 58 ? 45 * ((f - 58) / 12) : 0) } : {}) },
  { file: "amague", name: "Amague de tiro", special: 51, end: 72, turnAt: 44, touch: [44, "r"],
    // la persona la pide al cancelar el tiro (HumanController, specialvar1 51): planta la izquierda al lado de la pelota,
    // echa la derecha atrás como para pegarle, la frena por encima de la pelota y sale con un toque hacia el costado
    steps: [[0, "l"], [14, "r"], [28, "l", { side: 0.22, ahead: 0.45 }], [44, "r", { ahead: 0.45, side: -0.02, via: [[33, [-0.12, ballAt(33)[1] + 0.6, 0.36]], [39, [-0.05, ballAt(39)[1] - 0.04, 0.24]]] }], [58, "l"], [72, "r"]],
    pose: (f) => ({ body: [[f > 28 && f < 44 ? -9 * Math.sin(((f - 28) / 16) * Math.PI) : 0, F.Y]] }) },
];

if (require.main === module) {
  const dirs = ["data", "out"].map((d) => path.join(E.ROOT, d, "media", "animations", "ballcontrol", "skills"));
  for (const d of dirs) fs.mkdirSync(d, { recursive: true });
  for (const s of SKILLS) {
    console.log(s.file);
    const text = build(s);
    for (const d of dirs) fs.writeFileSync(path.join(d, `${s.file}.anim`), text);
  }
  console.log("ok", SKILLS.length, "skills");
}
module.exports = { build, SKILLS };
