// lector mínimo de glTF (.gltf + .bin): nodos, matrices, accesores y piel en pose de reposo
const fs = require("fs"), path = require("path");
function load(file) {
  const g = JSON.parse(fs.readFileSync(file));
  const bins = g.buffers.map((b) => fs.readFileSync(path.join(path.dirname(file), b.uri)));
  const SIZES = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT4: 16 };
  const READ = { 5126: ["readFloatLE", 4], 5125: ["readUInt32LE", 4], 5123: ["readUInt16LE", 2], 5121: ["readUInt8", 1] };
  function acc(i) {
    const a = g.accessors[i], bv = g.bufferViews[a.bufferView], buf = bins[bv.buffer];
    const n = SIZES[a.type], [fn, sz] = READ[a.componentType], stride = bv.byteStride || n * sz;
    const base = (bv.byteOffset || 0) + (a.byteOffset || 0), out = [];
    for (let k = 0; k < a.count; k++) {
      const e = [];
      for (let c = 0; c < n; c++) e.push(buf[fn](base + k * stride + c * sz));
      if (a.normalized && a.componentType === 5121) for (let c = 0; c < n; c++) e[c] /= 255;
      if (a.normalized && a.componentType === 5123) for (let c = 0; c < n; c++) e[c] /= 65535;
      out.push(n === 1 ? e[0] : e);
    }
    return out;
  }
  // matrices 4x4 por columnas (como glTF)
  const mul = (a, b) => { const r = new Array(16).fill(0); for (let i = 0; i < 4; i++) for (let j = 0; j < 4; j++) for (let k = 0; k < 4; k++) r[j * 4 + i] += a[k * 4 + i] * b[j * 4 + k]; return r; };
  function local(n) {
    if (n.matrix) return n.matrix;
    const [x, y, z, w] = n.rotation || [0, 0, 0, 1], [sx, sy, sz] = n.scale || [1, 1, 1], [tx, ty, tz] = n.translation || [0, 0, 0];
    return [(1 - 2 * (y * y + z * z)) * sx, 2 * (x * y + z * w) * sx, 2 * (x * z - y * w) * sx, 0,
      2 * (x * y - z * w) * sy, (1 - 2 * (x * x + z * z)) * sy, 2 * (y * z + x * w) * sy, 0,
      2 * (x * z + y * w) * sz, 2 * (y * z - x * w) * sz, (1 - 2 * (x * x + y * y)) * sz, 0, tx, ty, tz, 1];
  }
  const world = new Array(g.nodes.length);
  const walk = (i, parent) => { world[i] = mul(parent, local(g.nodes[i])); (g.nodes[i].children || []).forEach((c) => walk(c, world[i])); };
  const I = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1];
  (g.scenes[g.scene || 0].nodes).forEach((r) => walk(r, I));
  const xf = (m, p, w = 1) => [0, 1, 2].map((r) => m[r] * p[0] + m[4 + r] * p[1] + m[8 + r] * p[2] + m[12 + r] * w);
  return { g, acc, world, mul, xf };
}
module.exports = { load };
