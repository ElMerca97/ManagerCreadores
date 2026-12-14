// Carta del goleador en 3D (onthepitch/goalcard.cpp): un rectángulo de esquinas redondeadas parado sobre el pasto,
// con la textura de la carta (480 x 680, la pinta el juego en cada gol sobre media/objects/helpers/goalcard.png).
// El frente mira a -y (la cámara de TV); atrás, a 1 cm, otra cara con la textura espejada para que se lea de los dos
// lados. Caras en sentido antihorario vistas de frente, como las de officials/redcard.ase.
// Uso: node tools/creadores/goalcard.js -> data y out/media/objects/helpers/goalcard.ase (+ goalcard.png de muestra)
const fs = require("fs");
const path = require("path");
const W = 4.2, H = W * 680 / 480, R = W * 22 / 480, SEG = 8, INSET = 2 / 480; // radio de las esquinas de la carta
const f = (n) => n.toFixed(4);

// contorno antihorario visto de frente (x a la derecha, z arriba), empezando abajo a la derecha
const corners = [[W / 2 - R, R, -90], [W / 2 - R, H - R, 0], [-W / 2 + R, H - R, 90], [-W / 2 + R, R, 180]];
const outline = [];
for (const [cx, cz, a0] of corners) for (let k = 0; k <= SEG; k++) {
  const a = (a0 + 90 * k / SEG) * Math.PI / 180;
  outline.push([cx + Math.cos(a) * R, cz + Math.sin(a) * R]);
}
const uv = ([x, z], back) => { const u = INSET + (1 - 2 * INSET) * (x + W / 2) / W; return [back ? 1 - u : u, INSET + (1 - 2 * INSET) * z / H]; };

const verts = [], tverts = [], faces = [], normals = [];
for (const back of [false, true]) {
  const y = back ? 0.01 : 0, base = verts.length;
  verts.push([0, y, H / 2]); tverts.push(uv([0, H / 2], back));
  for (const p of outline) { verts.push([p[0], y, p[1]]); tverts.push(uv(p, back)); }
  const n = outline.length;
  for (let i = 0; i < n; i++) {
    const a = base + 1 + i, b = base + 1 + (i + 1) % n;
    faces.push(back ? [base, b, a] : [base, a, b]);
    normals.push(back ? [0, 1, 0] : [0, -1, 0]);
  }
}

const header = fs.readFileSync(path.join(__dirname, "..", "..", "out", "media", "objects", "helpers", "spark_gold.ase"), "utf8");
const material = header.slice(header.indexOf("\t*MATERIAL 0 {"), header.indexOf("*GEOMOBJECT"));
let s = header.slice(0, header.indexOf("*MATERIAL_LIST")) + "*MATERIAL_LIST {\n\t*MATERIAL_COUNT 1\n" +
  material.replace("media/objects/helpers/spark_gold.png", "media/objects/helpers/goalcard.png").replace(/\*MATERIAL_SELFILLUM [0-9.]+/, "*MATERIAL_SELFILLUM 1.0000") +
`*GEOMOBJECT {
\t*NODE_NAME "GoalCard"
\t*NODE_TM {
\t\t*NODE_NAME "GoalCard"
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
\t\t*MESH_NUMFACES ${faces.length}
\t\t*MESH_VERTEX_LIST {
${verts.map((v, i) => `\t\t\t*MESH_VERTEX ${i}\t${v.map(f).join("\t")}`).join("\n")}
\t\t}
\t\t*MESH_FACE_LIST {
${faces.map((t, i) => `\t\t\t*MESH_FACE ${i}:    A: ${t[0]} B: ${t[1]} C: ${t[2]} AB: 1 BC: 1 CA: 1\t *MESH_SMOOTHING 1 \t*MESH_MTLID 0`).join("\n")}
\t\t}
\t\t*MESH_NUMTVERTEX ${tverts.length}
\t\t*MESH_TVERTLIST {
${tverts.map((t, i) => `\t\t\t*MESH_TVERT ${i}\t${f(t[0])}\t${f(t[1])}\t0.0000`).join("\n")}
\t\t}
\t\t*MESH_NUMTVFACES ${faces.length}
\t\t*MESH_TFACELIST {
${faces.map((t, i) => `\t\t\t*MESH_TFACE ${i}\t${t.join("\t")}`).join("\n")}
\t\t}
\t\t*MESH_NORMALS {
${faces.map((t, i) => `\t\t\t*MESH_FACENORMAL ${i}\t${normals[i].map(f).join("\t")}\n${t.map((v) => `\t\t\t\t*MESH_VERTEXNORMAL ${v}\t${normals[i].map(f).join("\t")}`).join("\n")}`).join("\n")}
\t\t}
\t}
\t*PROP_MOTIONBLUR 0
\t*PROP_CASTSHADOW 0
\t*PROP_RECVSHADOW 0
\t*MATERIAL_REF 0
}
`;
for (const dir of ["data", "out"]) {
  const p = path.join(__dirname, "..", "..", dir, "media", "objects", "helpers");
  fs.writeFileSync(path.join(p, "goalcard.ase"), s);
  fs.copyFileSync(path.join(__dirname, "..", "..", dir, "media", "menu", "cards", "card_gold.png"), path.join(p, "goalcard.png"));
  console.log("ok", dir, verts.length, "vértices", faces.length, "caras");
}
