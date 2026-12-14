// Esqueleto, animaciones y piel del jugador como los arma el motor (HumanoidBase / Animation::Apply), para previsualizar
// fuera del juego: player.object da las articulaciones (orden en profundidad = número de hueso del color de vértice),
// cada .anim da la rotación local de cada articulación, y cada vértice se mueve con v' = R * (v - origen en pose base) + P.
const fs = require("fs");
const path = require("path");
const ase = require("./ase");

const ROOT = path.join(__dirname, "..", "..", "..");
const DATA = path.join(ROOT, "data", "media");

// ---------- cuaterniones [x, y, z, w] ----------
const qmul = (a, b) => [
  a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
  a[3] * b[1] + a[1] * b[3] + a[2] * b[0] - a[0] * b[2],
  a[3] * b[2] + a[2] * b[3] + a[0] * b[1] - a[1] * b[0],
  a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2],
];
const qnorm = (q) => { const l = Math.hypot(...q) || 1; return q.map((x) => x / l); };
const qaxis = (deg, axis) => { const a = (deg * Math.PI) / 360, s = Math.sin(a), n = ase.norm(axis); return [n[0] * s, n[1] * s, n[2] * s, Math.cos(a)]; };
const qrot = (q, v) => {
  const u = [q[0], q[1], q[2]], uv = ase.cross(u, v), uuv = ase.cross(u, uv);
  return [v[0] + uv[0] * 2 * q[3] + uuv[0] * 2, v[1] + uv[1] * 2 * q[3] + uuv[1] * 2, v[2] + uv[2] * 2 * q[3] + uuv[2] * 2];
};
const qlerp = (a, b, t) => { const d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]; if (d < 0) b = b.map((x) => -x); return qnorm(a.map((x, i) => x * (1 - t) + b[i] * t)); };
const qinv = (q) => [-q[0], -q[1], -q[2], q[3]];

// ---------- esqueleto ----------
function loadSkeleton() {
  const xml = fs.readFileSync(path.join(DATA, "objects", "players", "player.object"), "utf8");
  const joints = [], stack = [];
  const re = /<node>|<\/node>|<name>([^<]+)<\/name>|<position>([^<]+)<\/position>/g;
  let m, current = null;
  while ((m = re.exec(xml))) {
    if (m[0] === "<node>") { current = { parent: stack.length ? stack[stack.length - 1] : -1 }; stack.push(joints.length); joints.push(current); }
    else if (m[0] === "</node>") { stack.pop(); }
    else if (m[1] && !joints[stack[stack.length - 1]].name) joints[stack[stack.length - 1]].name = m[1].trim(); // el primer <name> es el del nodo (después vienen los de <geometry>)
    else if (m[2] && !joints[stack[stack.length - 1]].pos) joints[stack[stack.length - 1]].pos = m[2].split(",").map(Number);
  }
  return joints;
}
const SKELETON = loadSkeleton();
const JOINT_NAMES = SKELETON.map((j) => j.name);

// ---------- animaciones ----------
function parseAnim(text) {
  const anim = { player: [], joints: {}, tail: "" };
  const lines = text.split(/\r?\n/);
  let i = 0;
  for (; i < lines.length; i++) {
    const t = lines[i].split(",");
    if (!lines[i] || t[0] === "extension" || t[0][0] === "<") break;
    const keys = [];
    if (t[0] === "player") for (let k = 1; k + 3 < t.length; k += 4) keys.push([+t[k], [+t[k + 1], +t[k + 2], +t[k + 3]]]);
    else for (let k = 1; k + 4 < t.length; k += 5) keys.push([+t[k], [+t[k + 1], +t[k + 2], +t[k + 3], +t[k + 4]]]);
    if (t[0] === "player") anim.player = keys; else anim.joints[t[0]] = keys;
  }
  anim.tail = lines.slice(i).join("\n");
  return anim;
}
const loadAnim = (file) => parseAnim(fs.readFileSync(file, "utf8"));

function sampleKeys(keys, frame, lerp) {
  if (!keys.length) return null;
  if (frame <= keys[0][0]) return keys[0][1];
  for (let i = 1; i < keys.length; i++) if (frame <= keys[i][0]) {
    const t = (frame - keys[i - 1][0]) / (keys[i][0] - keys[i - 1][0]);
    return lerp(keys[i - 1][1], keys[i][1], t);
  }
  return keys[keys.length - 1][1];
}
const vlerp = (a, b, t) => a.map((x, i) => x * (1 - t) + b[i] * t);
const frameCount = (anim) => Math.max(...Object.values(anim.joints).map((k) => k[k.length - 1][0]), anim.player.length ? anim.player[anim.player.length - 1][0] : 0);

// pose -> rotación y posición derivadas de cada articulación
function forward(anim, frame) {
  const playerPos = sampleKeys(anim.player, frame, vlerp) || [0, 0, 0];
  const R = [], P = [];
  SKELETON.forEach((j, i) => {
    const local = sampleKeys(anim.joints[j.name] || [], frame, qlerp) || [0, 0, 0, 1];
    if (j.parent < 0) { R[i] = qnorm(local); P[i] = [playerPos[0] + j.pos[0], playerPos[1] + j.pos[1], playerPos[2] + j.pos[2]]; }
    else { const pr = R[j.parent], pp = P[j.parent], o = qrot(pr, j.pos); R[i] = qnorm(qmul(pr, local)); P[i] = [pp[0] + o[0], pp[1] + o[1], pp[2] + o[2]]; }
  });
  return { R, P };
}

const BASE = forward(loadAnim(path.join(DATA, "animations", "base.anim.util")), 0);

// pesos del color de vértice: cada canal = hueso * 10 + peso * 9 (en 0-255)
function bonesOf(color) {
  const out = [];
  let total = 0;
  for (const c of color) {
    const v = Math.round(c * 255), id = Math.floor(v / 10), w = (v - id * 10) / 9;
    if (w > 0.01) { out.push([id, w]); total += w; }
  }
  return out.map(([id, w]) => [id, w / total]);
}

// HumanoidBase hornea la malla de la pose base a la recta al cargarla; en juego queda R * R_base^-1 * (v - origen) + P
function skinPoint(p, bones, pose) {
  let r = [0, 0, 0];
  for (const [id, w] of bones) {
    const q = qrot(qmul(pose.R[id], qinv(BASE.R[id])), ase.sub(p, BASE.P[id]));
    r = r.map((x, k) => x + (q[k] + pose.P[id][k]) * w);
  }
  return r;
}

// el peinado cuelga del cuello (articulación 2) con su rotación absoluta: punto del modelo -> marco del peinado y vuelta
const meshToHair = (p) => qrot(qinv(BASE.R[2]), ase.sub(p, BASE.P[2]));
const hairToMesh = (h) => { const q = qrot(BASE.R[2], h); return [q[0] + BASE.P[2][0], q[1] + BASE.P[2][1], q[2] + BASE.P[2][2]]; };

module.exports = { meshToHair, hairToMesh, qmul, qnorm, qaxis, qrot, qlerp, qinv, SKELETON, JOINT_NAMES, parseAnim, loadAnim, sampleKeys, frameCount, forward, BASE, bonesOf, skinPoint, DATA, ROOT };
