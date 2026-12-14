// Lectura y escritura mínima de los .ase de jugadores (formato 3ds Max ASCII que entiende src/loaders/aseloader.cpp).
// Una malla: { name, v: [[x,y,z]], f: [[a,b,c]], uv: [[u,v]], fuv: [[a,b,c]], col: [[r,g,b]] (0-1), fcol: [[a,b,c]], mtl }
// Los vértices van en coordenadas del modelo (el cargador no les aplica NODE_TM); se escriben con TM identidad.
const fs = require("fs");

function objectBlocks(text) {
  const out = [];
  let i = text.indexOf("*GEOMOBJECT {");
  while (i >= 0) {
    let depth = 0, j = text.indexOf("{", i);
    for (; j < text.length; j++) {
      if (text[j] === "{") depth++;
      else if (text[j] === "}" && --depth === 0) break;
    }
    out.push({ start: i, end: j + 1, body: text.slice(i, j + 1) });
    i = text.indexOf("*GEOMOBJECT {", j);
  }
  return out;
}

function parseMesh(body) {
  const num = (re) => [...body.matchAll(re)].map((m) => m.slice(1).map(Number));
  return {
    name: body.match(/\*NODE_NAME "([^"]+)"/)[1],
    v: num(/\*MESH_VERTEX\s+\d+\s+(\S+)\s+(\S+)\s+(\S+)/g),
    f: num(/\*MESH_FACE\s+\d+:\s+A:\s*(\d+)\s+B:\s*(\d+)\s+C:\s*(\d+)/g),
    uv: num(/\*MESH_TVERT\s+\d+\s+(\S+)\s+(\S+)/g),
    fuv: num(/\*MESH_TFACE\s+\d+\s+(\d+)\s+(\d+)\s+(\d+)/g),
    col: num(/\*MESH_VERTCOL\s+\d+\s+(\S+)\s+(\S+)\s+(\S+)/g),
    fcol: num(/\*MESH_CFACE\s+\d+\s+(\d+)\s+(\d+)\s+(\d+)/g),
    mtl: +((body.match(/\*MATERIAL_REF (\d+)/) || [0, -1])[1]),
  };
}

function read(file) {
  const text = fs.readFileSync(file, "utf8");
  return { text, objects: objectBlocks(text).map((b) => Object.assign(parseMesh(b.body), { block: b })) };
}

const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const norm = (a) => { const l = Math.hypot(a[0], a[1], a[2]) || 1; return [a[0] / l, a[1] / l, a[2] / l]; };

// normales suaves por posición (los vértices repetidos por costura de UV comparten normal)
function smoothNormals(m) {
  const key = (p) => p.map((x) => x.toFixed(4)).join(",");
  const acc = new Map();
  const fn = m.f.map((t) => cross(sub(m.v[t[1]], m.v[t[0]]), sub(m.v[t[2]], m.v[t[0]])));
  m.f.forEach((t, i) => t.forEach((vi) => {
    const k = key(m.v[vi]), a = acc.get(k) || [0, 0, 0];
    acc.set(k, [a[0] + fn[i][0], a[1] + fn[i][1], a[2] + fn[i][2]]);
  }));
  return { face: fn.map(norm), vert: m.v.map((p) => norm(acc.get(key(p)) || [0, 0, 1])) }; // vértice sin caras: cualquier normal
}

function write(m, digits = 4) {
  const f = (n) => (Math.abs(n) < 0.5 * 10 ** -digits ? 0 : n).toFixed(digits);
  const n = smoothNormals(m);
  const L = [];
  L.push(`*GEOMOBJECT {`, `\t*NODE_NAME "${m.name}"`, `\t*NODE_TM {`, `\t\t*NODE_NAME "${m.name}"`,
    `\t\t*INHERIT_POS 0 0 0`, `\t\t*INHERIT_ROT 0 0 0`, `\t\t*INHERIT_SCL 0 0 0`,
    `\t\t*TM_ROW0 1.0000\t0.0000\t0.0000`, `\t\t*TM_ROW1 0.0000\t1.0000\t0.0000`, `\t\t*TM_ROW2 0.0000\t0.0000\t1.0000`,
    `\t\t*TM_ROW3 0.0000\t0.0000\t0.0000`, `\t\t*TM_POS 0.0000\t0.0000\t0.0000`, `\t}`,
    `\t*MESH {`, `\t\t*TIMEVALUE 0`, `\t\t*MESH_NUMVERTEX ${m.v.length}`, `\t\t*MESH_NUMFACES ${m.f.length}`, `\t\t*MESH_VERTEX_LIST {`);
  m.v.forEach((p, i) => L.push(`\t\t\t*MESH_VERTEX ${i}\t${p.map(f).join("\t")}`));
  L.push(`\t\t}`, `\t\t*MESH_FACE_LIST {`);
  m.f.forEach((t, i) => L.push(`\t\t\t*MESH_FACE ${i}:    A: ${t[0]} B: ${t[1]} C: ${t[2]} AB: 1 BC: 1 CA: 1\t *MESH_SMOOTHING 1 \t*MESH_MTLID 0`));
  L.push(`\t\t}`, `\t\t*MESH_NUMTVERTEX ${m.uv.length}`, `\t\t*MESH_TVERTLIST {`);
  m.uv.forEach((p, i) => L.push(`\t\t\t*MESH_TVERT ${i}\t${f(p[0])}\t${f(p[1])}\t0.0000`));
  L.push(`\t\t}`, `\t\t*MESH_NUMTVFACES ${m.fuv.length}`, `\t\t*MESH_TFACELIST {`);
  m.fuv.forEach((t, i) => L.push(`\t\t\t*MESH_TFACE ${i}\t${t.join("\t")}`));
  L.push(`\t\t}`);
  if (m.col && m.col.length) {
    L.push(`\t\t*MESH_NUMCVERTEX ${m.col.length}`, `\t\t*MESH_CVERTLIST {`);
    m.col.forEach((c, i) => L.push(`\t\t\t*MESH_VERTCOL ${i}\t${c.map((x) => x.toFixed(3)).join("\t")}`));
    L.push(`\t\t}`, `\t\t*MESH_NUMCVFACES ${m.fcol.length}`, `\t\t*MESH_CFACELIST {`);
    m.fcol.forEach((t, i) => L.push(`\t\t\t*MESH_CFACE ${i}\t${t.join("\t")}`));
    L.push(`\t\t}`);
  }
  L.push(`\t\t*MESH_NORMALS {`);
  m.f.forEach((t, i) => {
    L.push(`\t\t\t*MESH_FACENORMAL ${i}\t${n.face[i].map(f).join("\t")}`);
    t.forEach((vi) => L.push(`\t\t\t\t*MESH_VERTEXNORMAL ${vi}\t${n.vert[vi].map(f).join("\t")}`));
  });
  L.push(`\t\t}`, `\t}`, `\t*PROP_MOTIONBLUR 0`, `\t*PROP_CASTSHADOW 1`, `\t*PROP_RECVSHADOW 1`, `\t*MATERIAL_REF ${m.mtl}`, `}`);
  return L.join("\n");
}

// color de vértice por vértice (el motor lo busca por posición), desde las caras de color
function vertexColors(m) {
  const out = m.v.map(() => null);
  m.f.forEach((t, i) => t.forEach((vi, k) => { if (m.fcol[i]) out[vi] = m.col[m.fcol[i][k]]; }));
  return out;
}

module.exports = { read, write, parseMesh, objectBlocks, smoothNormals, vertexColors, sub, cross, norm };
