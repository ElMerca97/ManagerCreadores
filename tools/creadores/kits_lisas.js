// Cuello y puños de las camisetas lisas (las que arma make_kits.ps1 con los colores del club).
// make_kits.ps1 pinta el cuello como un rectángulo arriba del atlas y el "puño" como una banda abajo de la manga,
// que en el modelo cae en la costura de abajo del brazo. Acá se vuelven al color de la camiseta y se pinta:
// el cuello como una tira que sigue el borde del cuello del modelo (fullbody.ase, objeto "body") y el puño en
// la punta de la manga (las columnas de los bordes de cada panel). Se puede correr más de una vez.
// Uso: node tools/creadores/kits_lisas.js   (todas las de creadores salvo las hechas con diseños; data/ y out/)
const fs = require("fs"), path = require("path"), PNG = require("./cuerpo/png");
const ROOT = path.resolve(__dirname, "../..");
const TEAMS = "databases/default/images_teams/creadores";
const { DESIGNS } = require("./kit_disenos");

// borde del cuello en el atlas: frente (x 0-512) y espalda (x 512-1024)
const NECKS = [[[218, 7], [228, 26], [256, 44], [284, 26], [294, 7]], [[731, 7], [753, 13], [783, 13], [805, 7]]];
const COLLAR = 13, CUFF = 11; // ancho de la tira del cuello y del puño, en píxeles
const SLEEVE_ENDS = [6, 507, 517, 1018]; // la punta de cada manga es una columna del atlas, de y 7 a 143

function distToSegment(p, a, b) {
  const dx = b[0] - a[0], dy = b[1] - a[1], t = Math.max(0, Math.min(1, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / (dx * dx + dy * dy)));
  return Math.hypot(p[0] - a[0] - t * dx, p[1] - a[1] - t * dy);
}

function repaint(img) {
  const S = img.w, d = img.data, px = (x, y) => [...d.subarray((y * S + x) * 4, (y * S + x) * 4 + 3)];
  const same = (a, b) => a.every((v, k) => Math.abs(v - b[k]) < 3);
  const shirt = px(256, 300), old = px(256, 20), trim = same(old, shirt) ? px(256, 50) : old; // 256,20: cuello viejo; 256,50: el nuevo
  const set = (x, y, c) => d.set(c, (y * S + x) * 4);
  for (let y = 0; y < 170; y++) for (let x = 0; x < S; x++) {
    const p = [x, y];
    const oldCollar = y < 40 && ((x > 200 && x < 310) || (x > 710 && x < 820));
    const oldCuff = y > 135 && (x < 108 || (x > 404 && x < 620) || x > 916);
    const collar = NECKS.some((n) => n.slice(1).some((b, i) => distToSegment(p, n[i], b) < COLLAR));
    const cuff = y < 150 && SLEEVE_ENDS.some((e) => Math.abs(x - e) < CUFF);
    if (collar || cuff) set(x, y, trim);
    else if (oldCollar || oldCuff) set(x, y, shirt);
  }
  return img;
}

if (require.main === module) {
  const designed = new Set(DESIGNS.map((k) => k.club));
  for (const club of fs.readdirSync(path.join(ROOT, "data", TEAMS))) {
    if (designed.has(club)) continue;
    for (const n of [1, 2]) {
      for (const base of ["data", "out"]) {
        const file = path.join(ROOT, base, TEAMS, club, `${club}_kit_0${n}.png`);
        if (fs.existsSync(file)) PNG.write(file, repaint(PNG.read(file)));
      }
    }
    console.log("camisetas lisas", club);
  }
}
