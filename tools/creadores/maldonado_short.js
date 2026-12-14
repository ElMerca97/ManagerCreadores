// Shorts de Maldonado Creadores a partir del diseño tools/creadores/fotos/maldonado_short.png (frente a la izquierda,
// espalda a la derecha, fondo blanco). El claro va con la camiseta de local (kit 01) y uno oscuro, de noche como la
// camiseta de visitante, con la 02.
//
// En el atlas del uniforme (1024 px, ver kit_disenos.js) el pantalón es la parte de abajo de los mismos paneles de la
// camiseta: el frente en x 111-402 y la espalda en x 623-914, desde el bajo de la camiseta (y≈420) hasta y≈586 (las
// piernas se separan en el centro abajo). Las dos tiras de más abajo son las medias, que no se tocan.
//
// Antes se le saca el 10 al diseño (queda en fotos/maldonado_short_sin_numero.png): cada fila del recuadro del número
// se tapa con la tela de la misma pierna un poco más a la izquierda, con los bordes mezclados.
//
// Uso: node tools/creadores/maldonado_short.js   (pisa el pantalón de los kits 01 y 02 en data/ y out/)
const fs = require("fs"), path = require("path"), PNG = require("./cuerpo/png");
const ROOT = path.resolve(__dirname, "../..");
const FOTO = path.join(__dirname, "fotos", "maldonado_short.png");
const NUMBER = { x0: 662, x1: 798, y0: 496, y1: 672, shift: 140 }; // el 10, en la pierna izquierda del jugador
const PANELS = { front: { photo: [48, 851], atlas: [106, 408] }, back: { photo: [922, 1726], atlas: [618, 920] } };
const PHOTO_Y = [200, 828];   // de abajo del elástico al bajo (el elástico queda tapado por la camiseta)
const ATLAS_Y = [422, 587];   // del bajo de la camiseta al comienzo de las medias
const NAVY = [20, 26, 46];
// el escudo (castillo y escudo con punta abajo) no se oscurece en el de visitante
const inCrest = (x, y) => (x >= 138 && x <= 244 && y >= 458 && y <= 514) || (y >= 504 && y <= 690 &&
  Math.abs(x - 193) <= 81 * (y <= 624 ? 1 : Math.max(0, 1 - Math.pow((y - 624) / 66, 1.5))));

function read() {
  const p = PNG.read(FOTO), W = p.w, rgb = new Float32Array(W * p.h * 3);
  for (let i = 0; i < W * p.h; i++) for (let k = 0; k < 3; k++) rgb[i * 3 + k] = p.data[i * p.ch + k];
  return { w: W, h: p.h, rgb };
}

function removeNumber(img) {
  const { w, rgb } = img, n = NUMBER, F = 14; // la tela de n.shift px más a la izquierda, mezclada en un borde de F px
  for (let y = n.y0 - F; y <= n.y1 + F; y++) for (let x = n.x0 - F; x <= n.x1 + F; x++) {
    const e = Math.min(x - (n.x0 - F), (n.x1 + F) - x, y - (n.y0 - F), (n.y1 + F) - y), t = Math.min(1, e / F);
    const i = (y * w + x) * 3, j = (y * w + x - n.shift) * 3;
    for (let k = 0; k < 3; k++) rgb[i + k] = rgb[i + k] * (1 - t) + rgb[j + k] * t;
  }
}

// el blanco del fondo (entre las piernas y en las esquinas del bajo) toma el color de la tela más cercana de su fila
function fillBackground(img) {
  const { w, h, rgb } = img, bg = (i) => Math.min(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]) >= 236;
  for (const { photo: [x0, x1] } of Object.values(PANELS)) for (let y = PHOTO_Y[0]; y <= PHOTO_Y[1]; y++) {
    for (let x = x0; x < x1; x++) {
      const i = y * w + x;
      if (!bg(i)) continue;
      let l = x, r = x;
      while (l > x0 && bg(y * w + l)) l--;
      while (r < x1 - 1 && bg(y * w + r)) r++;
      const src = (bg(y * w + l) ? r : bg(y * w + r) ? l : (x - l <= r - x ? l : r));
      for (let k = 0; k < 3; k++) rgb[i * 3 + k] = rgb[(y * w + src) * 3 + k];
    }
  }
}

function sample(img, x, y) {
  const { w, h, rgb } = img;
  x = Math.max(0, Math.min(w - 1.001, x)); y = Math.max(0, Math.min(h - 1.001, y));
  const x0 = Math.floor(x), y0 = Math.floor(y), fx = x - x0, fy = y - y0, c = [0, 0, 0];
  for (const [dx, dy, wt] of [[0, 0, (1 - fx) * (1 - fy)], [1, 0, fx * (1 - fy)], [0, 1, (1 - fx) * fy], [1, 1, fx * fy]])
    for (let k = 0; k < 3; k++) c[k] += rgb[((y0 + dy) * w + x0 + dx) * 3 + k] * wt;
  return c;
}

// de noche: lo crema pasa a azul marino y el atardecer a un dorado apagado, como el reflejo de la luna de la camiseta
// de visitante; las olas y el escudo quedan
function night(c, px, py) {
  if (inCrest(px, py)) return c;
  const max = Math.max(...c), min = Math.min(...c), v = max / 255, s = max ? (max - min) / max : 0;
  if (v < 0.45) return c.map((x) => x * 0.9);                       // olas y franjas oscuras
  const cream = Math.max(0, Math.min(1, (0.55 - s) / 0.35));        // crema (poco saturado) -> marino del todo
  const gold = c.map((x) => x * 0.5);
  return gold.map((g, k) => g * (1 - cream) + NAVY[k] * cream);
}

let cached = null;
function photo() {
  if (!cached) {
    cached = read();
    removeNumber(cached);
    fillBackground(cached);
  }
  return cached;
}

// pinta el pantalón en el atlas (w = 1024, 4 canales); n = 1 local (claro), 2 visitante (oscuro)
function paint(kit, n) {
  const img = photo(), S = kit.w;
  for (const { photo: [px0, px1], atlas: [ax0, ax1] } of Object.values(PANELS)) {
    for (let y = ATLAS_Y[0]; y <= ATLAS_Y[1]; y++) for (let x = ax0; x <= ax1; x++) {
      const px = px0 + (x - ax0 + 0.5) / (ax1 - ax0 + 1) * (px1 - px0), py = PHOTO_Y[0] + (y - ATLAS_Y[0] + 0.5) / (ATLAS_Y[1] - ATLAS_Y[0] + 1) * (PHOTO_Y[1] - PHOTO_Y[0]);
      let c = sample(img, px, py);
      if (n === 2) c = night(c, px, py);
      for (let k = 0; k < 3; k++) kit.data[(y * S + x) * 4 + k] = Math.round(c[k]);
    }
  }
}

if (require.main === module) {
  const img = photo(), out = { w: img.w, h: img.h, ch: 3, data: new Uint8Array(img.w * img.h * 3) };
  for (let i = 0; i < out.data.length; i++) out.data[i] = Math.round(img.rgb[i]);
  // la foto sin el número, sin rellenar el fondo: se relee para que quede blanco como el original
  const clean = PNG.read(FOTO), plain = { w: clean.w, h: clean.h, rgb: new Float32Array(clean.w * clean.h * 3) };
  for (let i = 0; i < clean.w * clean.h; i++) for (let k = 0; k < 3; k++) plain.rgb[i * 3 + k] = clean.data[i * clean.ch + k];
  removeNumber(plain);
  const plainOut = { w: plain.w, h: plain.h, ch: 3, data: Uint8Array.from(plain.rgb, Math.round) };
  PNG.write(path.join(__dirname, "fotos", "maldonado_short_sin_numero.png"), plainOut);
  for (const n of [1, 2]) for (const base of ["data", "out"]) {
    const file = path.join(ROOT, base, "databases/default/images_teams/creadores/maldonado_creadores", `maldonado_creadores_kit_0${n}.png`);
    const kit = PNG.read(file);
    if (kit.w !== 1024 || kit.ch !== 4) throw new Error(file + ": se esperaba un atlas RGBA de 1024");
    paint(kit, n);
    PNG.write(file, kit);
    console.log("short", n, base);
  }
}

module.exports = { paint };
