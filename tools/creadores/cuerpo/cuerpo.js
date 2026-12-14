// Arma media/objects/players/models/fullbody.ase desde el original de GF (fuente/fullbody_gf.ase): manos con dedos y
// cabeza de Quaternius (cabeza_q.js: materiales "qhead" y "qeye", texturas por tono de piel y color de ojos).
// Escribe en data/ y en out/. Antes: node cabeza_q.js (texturas); después: node pelo.js (peinados sobre esta cabeza).
// Uso: node tools/creadores/cuerpo/cuerpo.js [--solo-manos] [--salida archivo.ase]
const fs = require("fs");
const path = require("path");
const ase = require("./ase");
const { buildHand } = require("./manos");
const E = require("./esqueleto");

const SRC = path.join(__dirname, "fuente", "fullbody_gf.ase");

function build(opts = {}) {
  const src = ase.read(SRC);
  let text = src.text;
  const replace = []; // [bloque viejo, texto nuevo]
  const obj = (n) => src.objects.find((o) => o.name === n);
  // arm_left está del lado -x (es el brazo derecho del jugador): la palma mira hacia +x, al cuerpo
  for (const [name, medial] of [["arm_left", [1, 0, 0]], ["arm_right", [-1, 0, 0]]]) {
    const hand = buildHand(obj(name), medial);
    hand.mtl = 6; // piel lisa (sin el mapa de normales del brazo, que en la mano no tiene sentido)
    replace.push([obj(name).block, ase.write(hand)]);
  }
  if (!opts.soloManos) {
    const head = require("./cabeza_q");
    const built = head.buildHead(obj("head"));
    replace.push([obj("head").block, built.objects.map((m) => ase.write(m)).join("\n")]);
  }
  // de atrás para adelante, así los índices de los bloques siguen valiendo; el material nuevo va después (corre los índices)
  replace.sort((a, b) => b[0].start - a[0].start).forEach(([b, t]) => { text = text.slice(0, b.start) + t + text.slice(b.end); });
  if (!opts.soloManos) text = require("./cabeza_q").addFaceMaterial(text);
  return text;
}

if (require.main === module) {
  const text = build({ soloManos: process.argv.includes("--solo-manos") });
  const i = process.argv.indexOf("--salida");
  const outs = i > 0 ? [process.argv[i + 1]] : ["data", "out"].map((d) => path.join(E.ROOT, d, "media", "objects", "players", "models", "fullbody.ase"));
  for (const f of outs) { fs.writeFileSync(f, text); console.log("ok", f); }
}
module.exports = { build };
