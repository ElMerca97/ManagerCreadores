// Barbas para el editor de jugadores (menu/editor.cpp): el motor no tiene barbas, así que se agrega una cáscara a cada
// peinado -> hairstyles/<peinado>+barba.ase y <peinado>+candado.ase. La cáscara son las caras de la mandíbula de la
// cabeza que se dibuja (fullbody.ase "head"), llevadas al marco de los peinados y separadas 7 mm de la piel; usa el
// material del pelo, así que toma su color. Uso: node tools/creadores/beards.js [--debug]
const fs = require("fs");
const path = require("path");
const root = path.join(__dirname, "..", "..");
const players = path.join(root, "out", "media", "objects", "players");

// shortcut: ajuste a ojo (cajas de fullbody "head" contra models/head.ase, que comparte marco con los peinados);
// si la barba queda corrida en el partido, retocar OFFSET
const OFFSET = [0, 0.3025, -1.541], LIFT = 0.007;

function geomObject(text, name) {
  const start = text.indexOf(`*NODE_NAME "${name}"`);
  if (start < 0) throw new Error("no está " + name);
  const body = text.slice(start, text.indexOf("*GEOMOBJECT", start) >>> 0);
  const verts = [...body.matchAll(/\*MESH_VERTEX\s+\d+\s+(\S+)\s+(\S+)\s+(\S+)/g)].map((m) => [+m[1], +m[2], +m[3]].map((v, i) => v + OFFSET[i]));
  const faces = [...body.matchAll(/\*MESH_FACE\s+\d+:\s+A:\s*(\d+)\s+B:\s*(\d+)\s+C:\s*(\d+)/g)].map((m) => [+m[1], +m[2], +m[3]]);
  return { verts, faces };
}

const sub = (a, b) => a.map((v, i) => v - b[i]);
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const norm = (a) => { const l = Math.hypot(...a) || 1; return a.map((v) => v / l); };
const centroid = (vs, t) => [0, 1, 2].map((k) => (vs[t[0]][k] + vs[t[1]][k] + vs[t[2]][k]) / 3);

const head = geomObject(fs.readFileSync(path.join(players, "models", "fullbody.ase"), "utf8"), "head");
const center = [0, 1, 2].map((k) => head.verts.reduce((s, v) => s + v[k], 0) / head.verts.length);
// normales por vértice, hacia afuera de la cabeza (sea cual sea el sentido de las caras)
const vn = head.verts.map(() => [0, 0, 0]);
for (const t of head.faces) {
  let n = cross(sub(head.verts[t[1]], head.verts[t[0]]), sub(head.verts[t[2]], head.verts[t[0]]));
  for (const i of t) vn[i] = vn[i].map((v, k) => v + n[k]);
}
let outward = 0;
head.verts.forEach((v, i) => (outward += Math.sign(vn[i].reduce((s, n, k) => s + n * (v[k] - center[k]), 0))));
const flip = outward < 0 ? -1 : 1;
const normals = vn.map((n) => norm(n.map((v) => v * flip)));

if (process.argv.includes("--debug")) {
  console.log("center", center.map((v) => v.toFixed(3)).join(" "));
  head.faces.forEach((t, i) => console.log(i, centroid(head.verts, t).map((v) => v.toFixed(3)).join(" ")));
  process.exit(0);
}

// adelante es -y; barba: mandíbula, pera y bigote (debajo de la nariz); candado: solo pera y bigote, al centro
const SHAPES = {
  barba: (c) => c[2] > 0.04 && c[2] < 0.118 && c[1] < -0.025,
  candado: (c) => c[2] > 0.04 && c[2] < 0.118 && c[1] < -0.06 && Math.abs(c[0]) < 0.045,
};

function beardObject(select) {
  const faces = head.faces.filter((t) => select(centroid(head.verts, t)));
  if (!faces.length) throw new Error("ninguna cara elegida");
  const used = [...new Set(faces.flat())], idx = new Map(used.map((v, i) => [v, i]));
  const verts = used.map((v) => head.verts[v].map((c, k) => c + normals[v][k] * LIFT));
  const vnorm = used.map((v) => normals[v]);
  const tris = faces.map((t) => t.map((v) => idx.get(v)));
  const f = (n) => n.toFixed(4);
  return `*GEOMOBJECT {
\t*NODE_NAME "Beard"
\t*NODE_TM {
\t\t*NODE_NAME "Beard"
\t\t*INHERIT_POS 0 0 0
\t\t*INHERIT_ROT 0 0 0
\t\t*INHERIT_SCL 0 0 0
\t\t*TM_ROW0 1.0000\t0.0000\t0.0000
\t\t*TM_ROW1 0.0000\t1.0000\t0.0000
\t\t*TM_ROW2 0.0000\t0.0000\t1.0000
\t\t*TM_ROW3 0.0000\t0.0000\t0.0000
\t\t*TM_POS 0.0000\t0.0000\t0.0000
\t}
\t*MESH {
\t\t*TIMEVALUE 0
\t\t*MESH_NUMVERTEX ${verts.length}
\t\t*MESH_NUMFACES ${tris.length}
\t\t*MESH_VERTEX_LIST {
${verts.map((v, i) => `\t\t\t*MESH_VERTEX ${i}\t${v.map(f).join("\t")}`).join("\n")}
\t\t}
\t\t*MESH_FACE_LIST {
${tris.map((t, i) => `\t\t\t*MESH_FACE ${i}:    A: ${t[0]} B: ${t[1]} C: ${t[2]} AB: 1 BC: 1 CA: 1\t *MESH_SMOOTHING 1 \t*MESH_MTLID 0`).join("\n")}
\t\t}
\t\t*MESH_NUMTVERTEX ${verts.length}
\t\t*MESH_TVERTLIST {
${verts.map((v, i) => `\t\t\t*MESH_TVERT ${i}\t${f(v[0] * 4 + 0.5)}\t${f(v[2] * 4)}\t0.0000`).join("\n")}
\t\t}
\t\t*MESH_NUMTVFACES ${tris.length}
\t\t*MESH_TFACELIST {
${tris.map((t, i) => `\t\t\t*MESH_TFACE ${i}\t${t.join("\t")}`).join("\n")}
\t\t}
\t\t*MESH_NORMALS {
${tris.map((t, i) => `\t\t\t*MESH_FACENORMAL ${i}\t${vnorm[t[0]].map(f).join("\t")}\n${t.map((v) => `\t\t\t\t*MESH_VERTEXNORMAL ${v}\t${vnorm[v].map(f).join("\t")}`).join("\n")}`).join("\n")}
\t\t}
\t}
\t*PROP_MOTIONBLUR 0
\t*PROP_CASTSHADOW 1
\t*PROP_RECVSHADOW 1
\t*MATERIAL_REF 0
}
`;
}

const shapes = Object.fromEntries(Object.entries(SHAPES).map(([k, sel]) => [k, beardObject(sel)]));
for (const dir of ["data", "out"]) {
  const p = path.join(root, dir, "media", "objects", "players", "hairstyles");
  if (!fs.existsSync(p)) continue;
  for (const file of fs.readdirSync(p).filter((n) => /^[a-z0-9]+\.ase$/.test(n))) {
    const hair = fs.readFileSync(path.join(p, file), "utf8").replace(/\s*$/, "\n");
    for (const [name, obj] of Object.entries(shapes)) fs.writeFileSync(path.join(p, file.replace(".ase", `+${name}.ase`)), hair + obj);
  }
  console.log("ok", dir);
}
