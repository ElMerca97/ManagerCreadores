// Fotos de las cartas: tools/creadores/fotos/jugadores/<nombre_apellido>.png -> data/media/menu/faces/ (272x320,
// cabeza y hombros, abajo se funde) y las cartas sin la silueta gris (card_<rareza>_foto.png) para ponerlas detrás.
// Las fotos recortadas (con alfa) se encuadran solas por la cabeza; las del álbum (sin alfa) llevan su recorte fijo
// y un borde difuminado. Uso: node tools/creadores/fotos_cartas.js
const fs = require("fs");
const path = require("path");
const { execFileSync } = require("child_process");

const ROOT = path.resolve(__dirname, "..", "..");
const SRC = path.join(__dirname, "fotos", "jugadores");
const OUT = path.join(ROOT, "data", "media", "menu", "faces");
const CARDS = path.join(ROOT, "data", "media", "menu", "cards");
const W = 272, H = 320;
// figuritas del álbum (1024x1536): x, y, ancho del recorte
const ALBUM = { matias_cal: [300, 120, 470], cristian_mendez: [300, 120, 460], nahuel_sanguinetti: [290, 150, 440] };

const probe = (f) => execFileSync("ffprobe", ["-v", "error", "-show_entries", "stream=width,height,pix_fmt", "-of", "csv=p=0", f]).toString().trim().split(",");
const rgba = (f) => execFileSync("ffmpeg", ["-loglevel", "error", "-i", f, "-f", "rawvideo", "-pix_fmt", "rgba", "-"], { maxBuffer: 1 << 28 });
const writePng = (buf, w, h, out) => execFileSync("ffmpeg", ["-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", `${w}x${h}`, "-i", "-", out], { input: buf });

// recorte (x, y, w, h) de la imagen a W x H, con transparencia fuera de la imagen
function crop(src, sw, sh, x0, y0, cw) {
  const ch = cw * H / W, out = Buffer.alloc(W * H * 4);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const sx = Math.floor(x0 + x * cw / W), sy = Math.floor(y0 + y * ch / H);
    if (sx < 0 || sy < 0 || sx >= sw || sy >= sh) continue;
    src.copy(out, (y * W + x) * 4, (sy * sw + sx) * 4, (sy * sw + sx) * 4 + 4);
  }
  return out;
}

fs.mkdirSync(OUT, { recursive: true });
for (const file of fs.readdirSync(SRC).filter((f) => f.endsWith(".png"))) {
  const name = file.slice(0, -4), f = path.join(SRC, file);
  const [sw, sh, fmt] = probe(f);
  const px = rgba(f);
  let img;
  if (ALBUM[name]) {
    const [x, y, cw] = ALBUM[name];
    img = crop(px, +sw, +sh, x, y, cw);
    // borde difuminado (el fondo de la figurita se funde con la carta)
    for (let yy = 0; yy < H; yy++) for (let xx = 0; xx < W; xx++) {
      const e = Math.min(xx, W - 1 - xx, yy) / 60;
      img[(yy * W + xx) * 4 + 3] = Math.round(img[(yy * W + xx) * 4 + 3] * Math.min(1, e));
    }
  } else {
    if (fmt !== "rgba") throw new Error(file + ": hace falta el fondo transparente");
    const A = (x, y) => px[(y * +sw + x) * 4 + 3];
    let top = 0;
    while (top < +sh && ![...Array(+sw).keys()].some((x) => A(x, top) > 128)) top++;
    // ancho de la cabeza a 0,1 m de la coronilla (~ 25 % del alto de la foto entre coronilla y mentón)
    const row = top + Math.round(+sh * 0.06);
    let l = 0, r = +sw - 1;
    while (l < r && A(l, row) < 128) l++;
    while (r > l && A(r, row) < 128) r--;
    const cx = (l + r) / 2, cw = (r - l) * 2.5;
    img = crop(px, +sw, +sh, cx - cw / 2, top - cw * 0.1, cw);
  }
  // abajo se funde: la foto termina sobre la línea del nombre
  for (let yy = Math.round(H * 0.78); yy < H; yy++) for (let xx = 0; xx < W; xx++) {
    const k = (H - 1 - yy) / (H * 0.22);
    img[(yy * W + xx) * 4 + 3] = Math.round(img[(yy * W + xx) * 4 + 3] * k);
  }
  writePng(img, W, H, path.join(OUT, file));
  console.log("foto", name);
}

// cartas sin la silueta: cada fila de la zona de la foto toma el color del fondo a su derecha (degradado vertical)
for (const file of fs.readdirSync(CARDS).filter((f) => /^card_[a-z]+\.png$/.test(f))) {
  const f = path.join(CARDS, file);
  const [cw, ch] = probe(f).map(Number);
  const px = rgba(f), k = cw / 480;
  for (let y = Math.round(55 * k); y < Math.round(352 * k); y++) {
    const ref = (y * cw + Math.round(458 * k)) * 4;
    for (let x = Math.round(178 * k); x < Math.round(456 * k); x++) px.copy(px, (y * cw + x) * 4, ref, ref + 4);
  }
  writePng(px, cw, ch, path.join(CARDS, file.replace(".png", "_foto.png")));
  console.log("carta", file);
}
