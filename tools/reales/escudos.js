// Escudos oficiales (Wikipedia) para el juego: de <carpeta>/<sigla>.png a tools/reales/escudos/<sigla>.png, 512 x 512 con
// fondo transparente, y a databases/default/images_teams/reales/ (data y out). Son marcas registradas: no van a git.
// Los que son oscuros y no se leen sobre los menús van en blanco (el original queda como <sigla>_original.png, para las
// camisetas claras) o con un borde blanco.
// Uso: node tools/reales/escudos.js <carpeta de PNG RGBA de 8 bits>
const fs = require("fs"), path = require("path"), PNG = require("../creadores/cuerpo/png");
const ROOT = path.resolve(__dirname, "../.."), dir = process.argv[2], S = 512;
const BLANCO = ["juv", "tot"], BORDE = { kor: 9, fla: 9, sui: 9 };

function encajar(im, lado, margen) { // entero y centrado, promediando el área (alfa premultiplicado)
  const z = Math.max(im.w, im.h) / (lado - 2 * margen), out = { w: lado, h: lado, ch: 4, data: new Uint8Array(lado * lado * 4) };
  const ox = (lado - im.w / z) / 2, oy = (lado - im.h / z) / 2, n = Math.max(2, Math.ceil(z * 2));
  for (let y = 0; y < lado; y++) for (let x = 0; x < lado; x++) {
    const s = [0, 0, 0, 0];
    for (let j = 0; j < n; j++) for (let i = 0; i < n; i++) {
      const u = Math.floor((x + (i + 0.5) / n - ox) * z), v = Math.floor((y + (j + 0.5) / n - oy) * z);
      if (u < 0 || v < 0 || u >= im.w || v >= im.h) continue;
      const k = (v * im.w + u) * 4, a = im.data[k + 3];
      for (let c = 0; c < 3; c++) s[c] += im.data[k + c] * a;
      s[3] += a;
    }
    const k = (y * lado + x) * 4;
    if (s[3]) { for (let c = 0; c < 3; c++) out.data[k + c] = Math.round(s[c] / s[3]); out.data[k + 3] = Math.round(s[3] / (n * n)); }
  }
  return out;
}
function borde(im, r) {
  const src = Uint8Array.from(im.data), { w, h } = im, disco = [];
  for (let j = -r; j <= r; j++) for (let i = -r; i <= r; i++) if (i * i + j * j <= r * r) disco.push([i, j]);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    let m = 0;
    for (const [i, j] of disco) { const u = x + i, v = y + j; if (u >= 0 && v >= 0 && u < w && v < h) m = Math.max(m, src[(v * w + u) * 4 + 3]); if (m === 255) break; }
    const k = (y * w + x) * 4, a = src[k + 3] / 255;
    for (let c = 0; c < 3; c++) im.data[k + c] = Math.round(src[k + c] * a + 255 * (1 - a));
    im.data[k + 3] = m;
  }
}
if (require.main === module) for (const f of fs.readdirSync(dir).filter((x) => x.endsWith(".png"))) {
  const s = path.basename(f, ".png"), im = encajar(PNG.read(path.join(dir, f)), S, BORDE[s] ? 14 : 4);
  if (im.data.length !== S * S * 4) throw new Error("no es RGBA: " + f);
  if (BLANCO.includes(s)) { PNG.write(path.join(__dirname, "escudos", s + "_original.png"), im); for (let i = 0; i < im.data.length; i += 4) for (let c = 0; c < 3; c++) im.data[i + c] = 255; }
  if (BORDE[s]) borde(im, BORDE[s]);
  const png = path.join(__dirname, "escudos", s + ".png");
  PNG.write(png, im);
  for (const base of ["data", "out"]) fs.copyFileSync(png, path.join(ROOT, base, "databases/default/images_teams/reales", s, s + "_logo.png"));
}
module.exports = { encajar, borde };
