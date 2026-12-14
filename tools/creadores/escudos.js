// Limpia los escudos que dejó el usuario en out/: saca el fondo pintado (blanco, negro o el damero de
// "transparencia falsa") con un relleno desde los bordes, recorta, achica a 512 px y copia a data/ y out/.
// Los originales quedan en tools/creadores/fotos/escudos_originales/. Los que ya traen transparencia sólo se achican.
const fs = require("fs");
const path = require("path");
const png = require("./cuerpo/png.js");

const ROOT = path.join(__dirname, "..", "..");
const rel = "databases/default/images_teams/creadores";
const SRC = path.join(ROOT, "out", rel);
const ORIG = path.join(__dirname, "fotos", "escudos_originales");
const MAX = 512;
fs.mkdirSync(ORIG, { recursive: true });

function removeBackground(im) {
  const { w, h } = im, n = w * h, rgba = Buffer.alloc(n * 4);
  for (let i = 0; i < n; i++) { for (let c = 0; c < 3; c++) rgba[i * 4 + c] = im.data[i * im.ch + c]; rgba[i * 4 + 3] = im.ch === 4 ? im.data[i * 4 + 3] : 255; }
  if (rgba[3] === 0) return { w, h, ch: 4, data: rgba }; // ya tiene transparencia
  const lum = (i) => (rgba[i * 4] + rgba[i * 4 + 1] + rgba[i * 4 + 2]) / 3;
  const sat = (i) => Math.max(rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]) - Math.min(rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]);
  // el umbral sale del propio fondo: el damero oscuro de algunos va por 135
  const L = [];
  for (let x = 0; x < w; x++) L.push(lum(x), lum((h - 1) * w + x));
  L.sort((a, b) => a - b);
  const light = L[L.length >> 1] > 110, cut = light ? Math.min(165, L[Math.floor(L.length * 0.02)] - 12) : 55;
  const pass = (i) => sat(i) < 30 && (light ? lum(i) > cut : lum(i) < cut);
  const bg = new Uint8Array(n), stack = [];
  const push = (i) => { if (!bg[i] && pass(i)) { bg[i] = 1; stack.push(i); } };
  for (let x = 0; x < w; x++) { push(x); push((h - 1) * w + x); }
  for (let y = 0; y < h; y++) { push(y * w); push(y * w + w - 1); }
  while (stack.length) {
    const i = stack.pop(), x = i % w, y = (i / w) | 0;
    if (x > 0) push(i - 1); if (x < w - 1) push(i + 1); if (y > 0) push(i - w); if (y < h - 1) push(i + w);
  }
  for (let i = 0; i < n; i++) {
    if (bg[i]) { rgba[i * 4 + 3] = 0; continue; }
    // borde suave: medio transparente si toca el fondo
    const x = i % w, y = (i / w) | 0;
    if ((x > 0 && bg[i - 1]) || (x < w - 1 && bg[i + 1]) || (y > 0 && bg[i - w]) || (y < h - 1 && bg[i + w])) rgba[i * 4 + 3] = 150;
  }
  return { w, h, ch: 4, data: rgba };
}

function cropAndShrink(im) {
  let x0 = im.w, y0 = im.h, x1 = -1, y1 = -1;
  for (let y = 0; y < im.h; y++) for (let x = 0; x < im.w; x++) if (im.data[(y * im.w + x) * 4 + 3] > 20) { x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
  if (x1 < 0) return im;
  const cw = x1 - x0 + 1, chh = y1 - y0 + 1, s = Math.min(1, MAX / Math.max(cw, chh));
  const W = Math.max(1, Math.round(cw * s)), H = Math.max(1, Math.round(chh * s)), out = Buffer.alloc(W * H * 4);
  // promedio por caja, con alfa premultiplicado
  for (let Y = 0; Y < H; Y++) for (let X = 0; X < W; X++) {
    const sx0 = x0 + Math.floor(X / s), sx1 = Math.max(sx0 + 1, x0 + Math.floor((X + 1) / s)), sy0 = y0 + Math.floor(Y / s), sy1 = Math.max(sy0 + 1, y0 + Math.floor((Y + 1) / s));
    let r = 0, g = 0, b = 0, a = 0, k = 0;
    for (let y = sy0; y < sy1 && y <= y1; y++) for (let x = sx0; x < sx1 && x <= x1; x++) {
      const i = (y * im.w + x) * 4, al = im.data[i + 3];
      r += im.data[i] * al; g += im.data[i + 1] * al; b += im.data[i + 2] * al; a += al; k++;
    }
    const o = (Y * W + X) * 4;
    if (a) { out[o] = r / a; out[o + 1] = g / a; out[o + 2] = b / a; }
    out[o + 3] = k ? a / k : 0;
  }
  return { w: W, h: H, ch: 4, data: out };
}

// carpeta del disco -> carpeta en la base (sin ñ en las rutas que lee el juego)
const FOLDER = { "los_niños": "los_ninos" };
for (const dir of fs.readdirSync(SRC)) {
  const club = FOLDER[dir] || dir;
  const file = path.join(SRC, dir, dir + "_logo.png");
  if (!fs.existsSync(file)) continue;
  const orig = path.join(ORIG, club + ".png");
  if (!fs.existsSync(orig)) fs.copyFileSync(file, orig);
  const im = png.read(orig);
  if (Math.max(im.w, im.h) <= MAX && im.ch === 4) { console.log("sin cambios", club); continue; } // los de antes, ya listos
  const out = cropAndShrink(removeBackground(im));
  for (const root of ["out", "data"]) {
    fs.mkdirSync(path.join(ROOT, root, rel, club), { recursive: true });
    png.write(path.join(ROOT, root, rel, club, club + "_logo.png"), out);
  }
  console.log(club, `${im.w}x${im.h} -> ${out.w}x${out.h}`);
}
