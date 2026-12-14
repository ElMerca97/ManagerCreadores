// Aro de puntería para penales y tiros libres (Aim, onthepitch/aim.cpp): toro parado en el plano YZ (de frente al
// arco, que está sobre el eje X), radio 0.38 m; y el círculo del pasto (aim_ring_ground.ase), radio 1.1 m. Uso: node tools/creadores/aim_ring.js -> data y out/media/objects/helpers/aim_ring.ase
const fs = require("fs");
const path = require("path");
const SEG = 36, SIDES = 8;
// ground: acostado en el pasto (córners y tiros libres lejanos), más grande
function make(R, r, ground, file) {
const f = (n) => n.toFixed(4);
const verts = [], normals = [];
for (let i = 0; i < SEG; i++) {
  const a = (i / SEG) * 2 * Math.PI;
  for (let j = 0; j < SIDES; j++) {
    const b = (j / SIDES) * 2 * Math.PI;
    // en el plano del aro: (y, z); el tubo sale también hacia x
    const ny = Math.cos(a) * Math.cos(b), nz = Math.sin(a) * Math.cos(b), nx = Math.sin(b);
    const v = [r * nx, (R + r * Math.cos(b)) * Math.cos(a), (R + r * Math.cos(b)) * Math.sin(a)], n = [nx, ny, nz];
    verts.push(ground ? [v[2], v[1], v[0]] : v); // x <-> z: el aro queda en el plano XY
    normals.push(ground ? [n[2], n[1], n[0]] : n);
  }
}
const faces = [];
const id = (i, j) => (i % SEG) * SIDES + (j % SIDES);
for (let i = 0; i < SEG; i++) for (let j = 0; j < SIDES; j++) {
  const t1 = [id(i, j), id(i + 1, j), id(i + 1, j + 1)], t2 = [id(i, j), id(i + 1, j + 1), id(i, j + 1)];
  faces.push(ground ? t1.reverse() : t1, ground ? t2.reverse() : t2); // el cambio de ejes da vuelta las caras
}
// el cargador lee la cabecera por posición (aseloader.cpp): se copia la del pilón verde, con su primer material
const green = fs.readFileSync(path.join(__dirname, "..", "..", "out", "media", "objects", "helpers", "green.ase"), "utf8");
const material = green.slice(green.indexOf("\t*MATERIAL 0 {"), green.indexOf("\t*MATERIAL 1 {"))
  .replace("media/objects/helpers/green.png", "media/objects/helpers/yellow.png").replace(/\*MATERIAL_SELFILLUM [0-9.]+/, "*MATERIAL_SELFILLUM 1.0000");
let s = green.slice(0, green.indexOf("*MATERIAL_LIST")) + `*MATERIAL_LIST {
\t*MATERIAL_COUNT 1
${material}}
*GEOMOBJECT {
\t*NODE_NAME "AimRing"
\t*NODE_TM {
\t\t*NODE_NAME "AimRing"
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
\t\t*MESH_NUMTVERTEX 1
\t\t*MESH_TVERTLIST {
\t\t\t*MESH_TVERT 0\t0.5000\t0.5000\t0.0000
\t\t}
\t\t*MESH_NUMTVFACES ${faces.length}
\t\t*MESH_TFACELIST {
${faces.map((_, i) => `\t\t\t*MESH_TFACE ${i}\t0\t0\t0`).join("\n")}
\t\t}
\t\t*MESH_NORMALS {
${faces.map((t, i) => `\t\t\t*MESH_FACENORMAL ${i}\t${normals[t[0]].map(f).join("\t")}\n${t.map((v) => `\t\t\t\t*MESH_VERTEXNORMAL ${v}\t${normals[v].map(f).join("\t")}`).join("\n")}`).join("\n")}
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
  if (fs.existsSync(p)) { fs.writeFileSync(path.join(p, file), s); console.log("ok", dir, file); }
}
}
make(0.38, 0.055, false, "aim_ring.ase");
make(1.1, 0.07, true, "aim_ring_ground.ase");
