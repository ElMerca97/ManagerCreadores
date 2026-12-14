// Paleta del inicio para todos los menús: el panel de fondo de las pantallas (media/menu/backgrounds/black.png, lo
// usan careerpages, editor, settings, gameplan, ingame, gameover, frame y pulldown) pasa a ser el azul en degradé de
// las tarjetas del inicio (media/menu/ui/tile.png), con una línea dorada arriba.
// Uso: node tools/creadores/menu_estilo.js
const fs = require("fs");
const path = require("path");
const PNG = require("./cuerpo/png.js");
const W = 4, H = 256, img = { w: W, h: H, ch: 4, data: Buffer.alloc(W * H * 4) };
const top = [26, 32, 50], bottom = [8, 10, 16], gold = [212, 167, 58];
for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
  const u = y / (H - 1), c = y < 1 ? gold : top.map((t, k) => Math.round(t * (1 - u) + bottom[k] * u)), i = (y * W + x) * 4;
  img.data[i] = c[0]; img.data[i + 1] = c[1]; img.data[i + 2] = c[2]; img.data[i + 3] = y < 1 ? 255 : 228;
}
for (const dir of ["data", "out"]) PNG.write(path.join(__dirname, "..", "..", dir, "media", "menu", "backgrounds", "black.png"), img);
console.log("panel listo");
