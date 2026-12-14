// Público de las tribunas a partir del dibujo tools/creadores/fotos/grada.png (arriba 22 personas sobre cielo y la
// franja verde de las butacas; la mitad de abajo de ese archivo no se usa: sus normales no calzan con las figuras).
// Escribe media/textures/stadium/publico_hd.png (2048 x 256) y publico_hd_normal.png en data/ y out/.
//
//  - el cielo pasa a transparente (y oscuro: si quedara claro, los mipmaps lo mezclan en los bordes y salen rayitas);
//  - las butacas quedan del verde que el juego y los scripts reconocen para pintarlas del color del estadio o del club
//    (hinchada.cpp Publico, texturas_hd.crowd): verde con g > r y g > b y luminancia < 0.3;
//  - las normales salen de la silueta suavizada (con la convención de crowd01_normal: R derecha, G hacia abajo).
// Los estadios estiran la baldosa a 7 m de fila (CROWD_TILE en los *_gf.py): unas 3 personas cada metro.
// Uso: node tools/creadores/grada.js
const path = require("path");
const PNG = require("./cuerpo/png.js");

const ROOT = path.join(__dirname, "..", "..");
const SRC = path.join(__dirname, "fotos", "grada.png");
const CROP = { x0: 16, x1: 2156, y0: 0, y1: 344 };     // la mitad de color, sin las esquinas redondeadas
const W = 2048, H = 256;
const SKY = [141, 175, 211];

const src = PNG.read(SRC);
if (src.w !== 2172 || src.h !== 724) throw new Error("grada.png: se esperaba 2172 x 724, es " + src.w + " x " + src.h);
const sw = CROP.x1 - CROP.x0, sh = CROP.y1 - CROP.y0;
const rgba = new Float32Array(sw * sh * 4);              // color y cobertura en la resolución original
const person = new Float32Array(sw * sh);               // 1 donde hay gente (no cielo ni butaca)
// el cielo es lo celeste conectado con el borde de arriba: las camisetas celestes quedan (las rodean gente y butacas)
const skyDist = (x, y) => { const s = ((y + CROP.y0) * src.w + x + CROP.x0) * src.ch; return Math.hypot(src.data[s] - SKY[0], src.data[s + 1] - SKY[1], src.data[s + 2] - SKY[2]); };
const isSky = new Uint8Array(sw * sh), queue = [];
for (let x = 0; x < sw; x++) if (skyDist(x, 0) < 40) { isSky[x] = 1; queue.push(x); }
while (queue.length) {
  const i = queue.pop(), x = i % sw, y = (i - x) / sw;
  for (const [nx, ny] of [[x - 1, y], [x + 1, y], [x, y - 1], [x, y + 1]]) {
    if (nx < 0 || nx >= sw || ny < 0 || ny >= 180) continue;
    const j = ny * sw + nx;
    if (!isSky[j] && skyDist(nx, ny) < 40) { isSky[j] = 1; queue.push(j); }
  }
}
for (let y = 0; y < sh; y++) for (let x = 0; x < sw; x++) {
  const s = ((y + CROP.y0) * src.w + x + CROP.x0) * src.ch, i = y * sw + x;
  let [r, g, b] = [src.data[s], src.data[s + 1], src.data[s + 2]];
  const sky = Math.hypot(r - SKY[0], g - SKY[1], b - SKY[2]);
  let a = isSky[i] ? Math.min(1, Math.max(0, (sky - 16) / 24)) : 1;
  const corner = (x < 30 || x >= sw - 30) && y < 30 && r + g + b < 120;   // borde negro de la esquina redondeada
  if (corner) a = 0;
  const l = (0.3 * r + 0.59 * g + 0.11 * b) / 255;
  const seat = y > 100 && g > r + 12 && g > b + 8 && !(r > 150 && g > 150);  // franja verde (no el amarillo de Brasil)
  if (seat) {
    const shade = Math.min(1.15, Math.max(0.5, l / 0.32));
    [r, g, b] = [34 * shade, 84 * shade, 36 * shade];
  } else if (g > r + 10 && g > b + 10 && l < 0.3) g = Math.max(r, b) + 8;     // que nada más pase por butaca
  rgba.set([r * a, g * a, b * a, a], i * 4);
  person[i] = seat ? 0 : a;
}

// achicar a 2048 x 256 promediando (color premultiplicado)
const img = { w: W, h: H, ch: 4, data: Buffer.alloc(W * H * 4) };
const mask = new Float32Array(W * H);
const fx = sw / W, fy = sh / H;
for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
  let r = 0, g = 0, b = 0, a = 0, p = 0, n = 0;
  for (let yy = Math.floor(y * fy); yy < Math.min(sh, Math.ceil((y + 1) * fy)); yy++)
    for (let xx = Math.floor(x * fx); xx < Math.min(sw, Math.ceil((x + 1) * fx)); xx++) {
      const i = yy * sw + xx;
      r += rgba[i * 4]; g += rgba[i * 4 + 1]; b += rgba[i * 4 + 2]; a += rgba[i * 4 + 3]; p += person[i]; n++;
    }
  const o = (y * W + x) * 4, col = a > 0.01 ? [r / a, g / a, b / a] : [36, 34, 34];
  for (let k = 0; k < 3; k++) img.data[o + k] = Math.min(255, Math.round(col[k]));
  img.data[o + 3] = Math.round(a / n * 255);
  mask[y * W + x] = p / n;
}

// normales: la silueta de la gente desenfocada como altura (se repite en x, como la textura)
function blur(f, r) {
  const t = new Float32Array(W * H), o = new Float32Array(W * H);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) { let s = 0; for (let d = -r; d <= r; d++) s += f[y * W + ((x + d + W) % W)]; t[y * W + x] = s / (2 * r + 1); }
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) { let s = 0; for (let d = -r; d <= r; d++) s += t[Math.min(H - 1, Math.max(0, y + d)) * W + x]; o[y * W + x] = s / (2 * r + 1); }
  return o;
}
const h = blur(blur(mask, 4), 4);
const nrm = { w: W, h: H, ch: 3, data: Buffer.alloc(W * H * 3) };
for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
  const dx = h[y * W + (x + 1) % W] - h[y * W + (x - 1 + W) % W];
  const dy = h[Math.min(H - 1, y + 1) * W + x] - h[Math.max(0, y - 1) * W + x];
  const v = [-dx * 3, -dy * 3, 1], len = Math.hypot(...v);
  v.forEach((c, k) => { nrm.data[(y * W + x) * 3 + k] = Math.round(c / len * 127.5 + 127.5); });
}

// autocontrol: arriba transparente, butacas reconocibles, gente opaca abajo
const at = (x, y) => img.data.slice((y * W + x) * 4, (y * W + x) * 4 + 4);
if (at(1000, 2)[3] > 10) throw new Error("arriba debería ser transparente");
let seats = 0;
for (let x = 0; x < W; x++) for (let y = 100; y < 150; y++) {
  const [r, g, b, a] = at(x, y), l = (0.3 * r + 0.59 * g + 0.11 * b) / 255;
  if (a > 200 && g > r + 10 && g > b + 10 && l < 0.3) { seats++; break; }
}
if (seats < 100) throw new Error("no se ven butacas entre la gente: " + seats + " columnas");
if (at(1000, H - 2)[3] < 250) throw new Error("abajo debería ser opaco");

for (const dir of ["data", "out"]) {
  const d = path.join(ROOT, dir, "media", "textures", "stadium");
  PNG.write(path.join(d, "publico_hd.png"), img);
  PNG.write(path.join(d, "publico_hd_normal.png"), nrm);
}
console.log("publico_hd: 2048 x 256 desde grada.png, butacas en", seats, "columnas");
