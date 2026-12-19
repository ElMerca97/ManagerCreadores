// Las 4 copas de la Liga en 3D para la ceremonia de la final (media/objects/trophies/copa_N.ase), las mismas formas que
// las de torneo_arte.js: piezas de revolución (perfil radio/altura en metros, la base en z = 0) y asas como medio toro.
// Materiales: un color liso por textura de 4x4 (oro, plata, madera, verde, hielo); la luz del estadio les da el brillo.
// Uso: node tools/creadores/copas_3d.js  (escribe en data/ y out/)
const fs = require("fs");
const path = require("path");
const png = require("./cuerpo/png.js");

const ROOT = path.resolve(__dirname, "..", "..");
const DIRS = ["data", "out"].map((d) => path.join(ROOT, d, "media", "objects", "trophies"));
const MATS = { oro: [222, 172, 58], plata: [205, 212, 222], madera: [74, 46, 26], verde: [40, 130, 90], hielo: [170, 235, 255] };
const MAT_IDS = Object.keys(MATS);

// pieza de revolución: profile = [[r, z], ...] de abajo hacia arriba; seg lados (4 con giro 45°: una caja)
function lathe(profile, mat, seg = 32, twist = 0, flat = false) {
  const v = [], f = [];
  profile.forEach(([r, z]) => { for (let i = 0; i < seg; i++) { const a = twist + (i / seg) * 2 * Math.PI; v.push([r * Math.cos(a), r * Math.sin(a), z]); } });
  for (let k = 0; k + 1 < profile.length; k++)
    for (let i = 0; i < seg; i++) {
      const a = k * seg + i, b = k * seg + (i + 1) % seg, c = (k + 1) * seg + i, d = (k + 1) * seg + (i + 1) % seg;
      f.push([a, b, d], [a, d, c]);
    }
  return { v, f, mat, flat };
}

// medio toro vertical (asa) en el plano XZ, centrado en (cx, cz), del lado side (+1 / -1); sy estira en altura
function handle(cx, cz, R, r, side, mat, sy = 1) {
  const v = [], f = [], A = 20, B = 10;
  for (let i = 0; i <= A; i++) {
    const a = -Math.PI / 2 + (i / A) * Math.PI; // media vuelta, hacia afuera
    for (let j = 0; j < B; j++) {
      const b = (j / B) * 2 * Math.PI, rr = R + r * Math.cos(b);
      v.push([cx + side * rr * Math.cos(a), r * Math.sin(b), cz + rr * Math.sin(a) * sy]);
    }
  }
  for (let i = 0; i < A; i++) for (let j = 0; j < B; j++) {
    const a = i * B + j, b = i * B + (j + 1) % B, c = (i + 1) * B + j, d = (i + 1) * B + (j + 1) % B;
    f.push(side > 0 ? [a, d, b] : [a, b, d], side > 0 ? [a, c, d] : [a, d, c]);
  }
  return { v, f, mat, flat: false };
}

function sphere(cz, R, mat) {
  const prof = [];
  for (let i = 0; i <= 16; i++) { const t = -Math.PI / 2 + (i / 16) * Math.PI; prof.push([Math.max(0.0001, R * Math.cos(t)), cz + R * Math.sin(t)]); }
  return lathe(prof, mat, 28);
}

const base = (h = 0.1, r0 = 0.12, r1 = 0.105) => lathe([[0.0001, 0], [r0, 0], [r1, h], [0.0001, h]], "madera", 4, Math.PI / 4, true);

const CUPS = [
  // 0 Copa Creadores
  [base(), lathe([[0.07, 0.1], [0.04, 0.12], [0.026, 0.16], [0.026, 0.2], [0.042, 0.215], [0.026, 0.23], [0.03, 0.27], [0.06, 0.29], [0.12, 0.35], [0.152, 0.44], [0.16, 0.52], [0.168, 0.53], [0.15, 0.53], [0.13, 0.48], [0.0001, 0.42]], "oro"),
   handle(0.15, 0.44, 0.06, 0.012, 1, "oro", 1.3), handle(-0.15, 0.44, 0.06, 0.012, -1, "oro", 1.3)],
  // 1 Copa de Campeones
  [base(0.1, 0.12, 0.11), lathe([[0.08, 0.1], [0.05, 0.12], [0.03, 0.17], [0.03, 0.22], [0.05, 0.25], [0.09, 0.42], [0.125, 0.6], [0.14, 0.62], [0.12, 0.62], [0.0001, 0.56]], "plata"),
   handle(0.1, 0.44, 0.1, 0.014, 1, "plata", 1.7), handle(-0.1, 0.44, 0.1, 0.014, -1, "plata", 1.7)],
  // 2 Copa Continental
  [base(), lathe([[0.075, 0.1], [0.06, 0.13], [0.04, 0.2], [0.036, 0.3], [0.045, 0.4], [0.06, 0.46], [0.0001, 0.47]], "oro"),
   lathe([[0.062, 0.15], [0.062, 0.17]], "verde"), lathe([[0.042, 0.27], [0.042, 0.29]], "verde"), lathe([[0.055, 0.41], [0.055, 0.43]], "verde"),
   sphere(0.56, 0.11, "oro")],
  // 3 Copa Diamante
  [base(), lathe([[0.075, 0.1], [0.05, 0.13], [0.02, 0.25], [0.012, 0.3]], "plata"),
   lathe([[0.0001, 0.29], [0.15, 0.46], [0.15, 0.475], [0.1, 0.53], [0.0001, 0.53]], "hielo", 8, 0, true)],
];

function header() {
  // el cargador lee la cabecera por posición (aseloader.cpp): la del pilón verde, con un material por color
  const green = fs.readFileSync(path.join(ROOT, "out", "media", "objects", "helpers", "green.ase"), "utf8");
  const mat0 = green.slice(green.indexOf("\t*MATERIAL 0 {"), green.indexOf("\t*MATERIAL 1 {"));
  const mats = MAT_IDS.map((m, i) => mat0.replace("*MATERIAL 0 {", `*MATERIAL ${i} {`).replace("media/objects/helpers/green.png", `media/objects/trophies/${m}.png`)
    .replace(/\*MATERIAL_SELFILLUM [0-9.]+/, m === "hielo" ? "*MATERIAL_SELFILLUM 0.5000" : "*MATERIAL_SELFILLUM 0.1500"));
  return green.slice(0, green.indexOf("*MATERIAL_LIST")) + `*MATERIAL_LIST {\n\t*MATERIAL_COUNT ${MAT_IDS.length}\n${mats.join("")}}\n`;
}

const fx = (n) => (Math.abs(n) < 0.00005 ? 0 : n).toFixed(4);
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const norm = (a) => { const l = Math.hypot(a[0], a[1], a[2]) || 1; return [a[0] / l, a[1] / l, a[2] / l]; };

function geom(m, name) {
  const fn = m.f.map((t) => norm(cross(sub(m.v[t[1]], m.v[t[0]]), sub(m.v[t[2]], m.v[t[0]]))));
  const acc = m.v.map(() => [0, 0, 0]);
  m.f.forEach((t, i) => t.forEach((vi) => { acc[vi] = [acc[vi][0] + fn[i][0], acc[vi][1] + fn[i][1], acc[vi][2] + fn[i][2]]; }));
  const vn = acc.map(norm);
  const L = [`*GEOMOBJECT {`, `\t*NODE_NAME "${name}"`, `\t*NODE_TM {`, `\t\t*NODE_NAME "${name}"`, `\t\t*INHERIT_POS 0 0 0`, `\t\t*INHERIT_ROT 0 0 0`, `\t\t*INHERIT_SCL 0 0 0`,
    `\t\t*TM_ROW0 1.0000\t0.0000\t0.0000`, `\t\t*TM_ROW1 0.0000\t1.0000\t0.0000`, `\t\t*TM_ROW2 0.0000\t0.0000\t1.0000`, `\t\t*TM_ROW3 0.0000\t0.0000\t0.0000`, `\t\t*TM_POS 0.0000\t0.0000\t0.0000`, `\t}`,
    `\t*MESH {`, `\t\t*TIMEVALUE 0`, `\t\t*MESH_NUMVERTEX ${m.v.length}`, `\t\t*MESH_NUMFACES ${m.f.length}`, `\t\t*MESH_VERTEX_LIST {`];
  m.v.forEach((p, i) => L.push(`\t\t\t*MESH_VERTEX ${i}\t${p.map(fx).join("\t")}`));
  L.push(`\t\t}`, `\t\t*MESH_FACE_LIST {`);
  m.f.forEach((t, i) => L.push(`\t\t\t*MESH_FACE ${i}:    A: ${t[0]} B: ${t[1]} C: ${t[2]} AB: 1 BC: 1 CA: 1\t *MESH_SMOOTHING 1 \t*MESH_MTLID 0`));
  L.push(`\t\t}`, `\t\t*MESH_NUMTVERTEX 1`, `\t\t*MESH_TVERTLIST {`, `\t\t\t*MESH_TVERT 0\t0.5000\t0.5000\t0.0000`, `\t\t}`, `\t\t*MESH_NUMTVFACES ${m.f.length}`, `\t\t*MESH_TFACELIST {`);
  m.f.forEach((_, i) => L.push(`\t\t\t*MESH_TFACE ${i}\t0\t0\t0`));
  L.push(`\t\t}`, `\t\t*MESH_NORMALS {`);
  m.f.forEach((t, i) => {
    L.push(`\t\t\t*MESH_FACENORMAL ${i}\t${fn[i].map(fx).join("\t")}`);
    t.forEach((vi) => L.push(`\t\t\t\t*MESH_VERTEXNORMAL ${vi}\t${(m.flat ? fn[i] : vn[vi]).map(fx).join("\t")}`));
  });
  L.push(`\t\t}`, `\t}`, `\t*PROP_MOTIONBLUR 0`, `\t*PROP_CASTSHADOW 1`, `\t*PROP_RECVSHADOW 0`, `\t*MATERIAL_REF ${MAT_IDS.indexOf(m.mat)}`, `}`);
  return L.join("\n") + "\n";
}

const head = header();
for (const dir of DIRS) {
  if (!fs.existsSync(path.dirname(dir))) continue;
  fs.mkdirSync(dir, { recursive: true });
  for (const [m, c] of Object.entries(MATS)) png.write(path.join(dir, m + ".png"), { w: 4, h: 4, ch: 4, data: Buffer.from(Array(16).fill([...c, 255]).flat()) });
  CUPS.forEach((parts, i) => {
    // self-check: la copa entera mide entre 0,5 y 0,75 m y no tiene caras degeneradas de más
    const zs = parts.flatMap((p) => p.v.map((v) => v[2]));
    const h = Math.max(...zs) - Math.min(...zs);
    if (h < 0.5 || h > 0.75) throw new Error("copa " + i + ": alto raro " + h);
    fs.writeFileSync(path.join(dir, `copa_${i}.ase`), head + parts.map((p, k) => geom(p, `Copa${i}_${k}`)).join(""));
  });
  console.log("ok", dir);
}

// papelitos de la ceremonia (media/objects/helpers/confetti_<color>.ase): un rectángulo de 14 x 9 cm (de lejos se tienen que ver) con las dos caras,
// con la textura de las chispas de los fuegos artificiales (intro.cpp) de ese color
const COLORS = ["red", "gold", "green", "cyan", "magenta", "white"];
const green = fs.readFileSync(path.join(ROOT, "out", "media", "objects", "helpers", "green.ase"), "utf8");
const mat0 = green.slice(green.indexOf("\t*MATERIAL 0 {"), green.indexOf("\t*MATERIAL 1 {")).replace(/\*MATERIAL_SELFILLUM [0-9.]+/, "*MATERIAL_SELFILLUM 1.0000");
const quad = { v: [[-0.07, -0.045, 0], [0.07, -0.045, 0], [0.07, 0.045, 0], [-0.07, 0.045, 0], [-0.07, -0.045, 0], [0.07, -0.045, 0], [0.07, 0.045, 0], [-0.07, 0.045, 0]],
  f: [[0, 1, 2], [0, 2, 3], [4, 6, 5], [4, 7, 6]], mat: "oro", flat: true };
for (const c of COLORS) {
  const head = green.slice(0, green.indexOf("*MATERIAL_LIST")) + `*MATERIAL_LIST {\n\t*MATERIAL_COUNT 1\n${mat0.replace("media/objects/helpers/green.png", `media/objects/helpers/spark_${c}.png`)}}\n`;
  const text = head + geom(quad, "Confetti").replace(/\*MATERIAL_REF \d+/, "*MATERIAL_REF 0");
  for (const d of ["data", "out"]) fs.writeFileSync(path.join(ROOT, d, "media", "objects", "helpers", `confetti_${c}.ase`), text);
}
console.log("ok papelitos", COLORS.length);
