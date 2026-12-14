// Cara del jugador armada por partes, en el espacio de la textura de la cabeza (ver cabeza.js):
// - face0N.png: piel N con las facciones de la foto de Rodrigo Severo (frente, cejas, cuencas, nariz), simetrizada y
//   pasada a "relieve" (foto / foto desenfocada) para que tome el tono de cada piel. Ojos y boca quedan lisos.
// - caras/ojos.png: 20 tipos de ojo x 8 colores (ojo izquierdo del jugador; el motor lo espeja para el derecho).
// - caras/labios.png: 12 tipos de labios x 4 pieles.
// - caras/caras.txt: dónde va cada recorte en la textura y cómo está armado el atlas (lo lee el motor).
// Uso: node tools/creadores/cuerpo/cara.js
const fs = require("fs");
const path = require("path");
const { execFileSync } = require("child_process");
const PNG = require("./png");
const E = require("./esqueleto");
const H = require("./cabeza");

const SIZE = 512;
const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
const mix = (a, b, t) => a.map((x, k) => x + (b[k] - x) * clamp(t, 0, 1));
const smooth = (e0, e1, x) => { const t = clamp((x - e0) / (e1 - e0), 0, 1); return t * t * (3 - 2 * t); };
const EYE_X = 0.031, EYE_Z = H.EYE_Z, MOUTH_Z = H.MOUTH_Z;

// ---------- la foto ----------
const FOTO = path.join(__dirname, "..", "fotos", "jugadores", "rodrigo_severo.png");
// marcas en la foto (píxeles): centro entre los ojos, distancia entre ojos, línea de la boca, inclinación
const F = { cx: 212.3, cy: 134.25, sx: 29.4 / (2 * EYE_X), sz: (165 - 134.25) / (EYE_Z - MOUTH_Z), roll: Math.atan2(133.5 - 135, 227 - 197.6) };
function loadPhoto() {
  const [w, h] = execFileSync("ffprobe", ["-v", "error", "-show_entries", "stream=width,height", "-of", "csv=p=0", FOTO]).toString().trim().split(",").map(Number);
  const raw = execFileSync("ffmpeg", ["-loglevel", "error", "-i", FOTO, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], { maxBuffer: 1 << 26 });
  const px = Float32Array.from(raw, (b) => b / 255);
  // desenfoque gaussiano separable (sigma 4 px): el "fondo" de la piel con su luz; foto / fondo = solo las facciones
  const sig = 4, R = 12, ker = Array.from({ length: 2 * R + 1 }, (_, i) => Math.exp(-((i - R) ** 2) / (2 * sig * sig)));
  const blur = (src, dx, dy) => {
    const out = new Float32Array(src.length);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) for (let c = 0; c < 3; c++) {
      let s = 0, n = 0;
      for (let k = -R; k <= R; k++) {
        const xx = x + k * dx, yy = y + k * dy;
        if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
        s += src[(yy * w + xx) * 3 + c] * ker[k + R]; n += ker[k + R];
      }
      out[(y * w + x) * 3 + c] = s / n;
    }
    return out;
  };
  const bg = blur(blur(px, 1, 0), 0, 1);
  const sample = (img, fx, fy) => { // bilineal
    const x0 = clamp(Math.floor(fx), 0, w - 2), y0 = clamp(Math.floor(fy), 0, h - 2), tx = clamp(fx - x0, 0, 1), ty = clamp(fy - y0, 0, 1);
    return [0, 1, 2].map((c) => {
      const g = (x, y) => img[(y * w + x) * 3 + c];
      return (g(x0, y0) * (1 - tx) + g(x0 + 1, y0) * tx) * (1 - ty) + (g(x0, y0 + 1) * (1 - tx) + g(x0 + 1, y0 + 1) * tx) * ty;
    });
  };
  // relieve en un punto de la cabeza (x izquierda del jugador, z arriba), con la foto mirando de frente
  const at = (x, z) => {
    const dx = x * F.sx, dz = (EYE_Z - z) * F.sz, c = Math.cos(F.roll), s = Math.sin(F.roll);
    const fx = F.cx + dx * c - dz * s, fy = F.cy + dz * c + dx * s;
    const p = sample(px, fx, fy), b = sample(bg, fx, fy);
    const r = p.map((v, k) => v / Math.max(b[k], 0.05));
    const l = (r[0] + r[1] + r[2]) / 3;
    return r.map((v) => clamp(l + (v - l) * 0.35, 0.25, 1.06)); // casi sin color: el tono lo pone la piel
  };
  return (x, z) => { const a = at(x, z), b = at(-x, z); return a.map((v, k) => (v + b[k]) / 2); }; // simétrica
}

// ---------- tipos ----------
// w: medio ancho, up/lo: alto del párpado de arriba/abajo, tilt: el rabillo sube (+) o baja (-), peak: dónde está lo más
// alto del párpado (- hacia adentro), hood: párpado caído, lash: grosor de la línea, bags: ojeras, iris: radio, dx: separación
const OJOS = [
  ["Almendra", { w: 0.0135, up: 0.0062, lo: 0.0042, tilt: 0.0008, peak: -0.15, hood: 0.3, lash: 0.0011, bags: 0.2, iris: 0.0052, dx: 0 }],
  ["Redondos", { w: 0.0125, up: 0.0075, lo: 0.0055, tilt: 0, peak: 0, hood: 0.1, lash: 0.0011, bags: 0.15, iris: 0.0054, dx: 0 }],
  ["Rasgados", { w: 0.0145, up: 0.0048, lo: 0.0032, tilt: 0.0022, peak: 0.1, hood: 0.35, lash: 0.0012, bags: 0.1, iris: 0.005, dx: 0 }],
  ["Caídos", { w: 0.0135, up: 0.006, lo: 0.004, tilt: -0.0022, peak: -0.3, hood: 0.45, lash: 0.0011, bags: 0.3, iris: 0.0052, dx: 0 }],
  ["Achinados", { w: 0.014, up: 0.0038, lo: 0.0028, tilt: 0.0012, peak: 0, hood: 0.8, lash: 0.0013, bags: 0.1, iris: 0.0048, dx: 0 }],
  ["Grandes", { w: 0.0148, up: 0.0078, lo: 0.0052, tilt: 0.0004, peak: -0.1, hood: 0.15, lash: 0.0012, bags: 0.15, iris: 0.0057, dx: 0 }],
  ["Chicos", { w: 0.0112, up: 0.0048, lo: 0.0034, tilt: 0.0004, peak: 0, hood: 0.3, lash: 0.001, bags: 0.2, iris: 0.0045, dx: 0 }],
  ["Hundidos", { w: 0.013, up: 0.0055, lo: 0.0038, tilt: 0, peak: -0.1, hood: 0.5, lash: 0.0011, bags: 0.6, iris: 0.005, dx: 0 }],
  ["Saltones", { w: 0.0138, up: 0.0082, lo: 0.006, tilt: -0.0004, peak: 0.05, hood: 0, lash: 0.0009, bags: 0.25, iris: 0.0053, dx: 0 }],
  ["Encapotados", { w: 0.0138, up: 0.0052, lo: 0.004, tilt: -0.0008, peak: 0.2, hood: 1, lash: 0.0012, bags: 0.2, iris: 0.0052, dx: 0 }],
  ["Felinos", { w: 0.0145, up: 0.0055, lo: 0.0035, tilt: 0.003, peak: 0.25, hood: 0.3, lash: 0.0015, bags: 0.05, iris: 0.005, dx: 0 }],
  ["Tristes", { w: 0.013, up: 0.0058, lo: 0.0042, tilt: -0.003, peak: -0.4, hood: 0.4, lash: 0.001, bags: 0.4, iris: 0.005, dx: 0 }],
  ["Juntos", { w: 0.013, up: 0.006, lo: 0.0042, tilt: 0.0006, peak: -0.1, hood: 0.3, lash: 0.0011, bags: 0.2, iris: 0.0051, dx: -0.0025 }],
  ["Separados", { w: 0.013, up: 0.006, lo: 0.0042, tilt: 0.0006, peak: -0.1, hood: 0.3, lash: 0.0011, bags: 0.2, iris: 0.0051, dx: 0.0025 }],
  ["Dormidos", { w: 0.0135, up: 0.0036, lo: 0.0036, tilt: -0.0006, peak: 0.1, hood: 0.7, lash: 0.0012, bags: 0.35, iris: 0.0052, dx: 0 }],
  ["Despiertos", { w: 0.0138, up: 0.0072, lo: 0.0048, tilt: 0.0012, peak: -0.05, hood: 0, lash: 0.0013, bags: 0.05, iris: 0.0052, dx: 0 }],
  ["Ojerosos", { w: 0.0135, up: 0.0058, lo: 0.0044, tilt: 0, peak: -0.1, hood: 0.4, lash: 0.0011, bags: 1, iris: 0.0051, dx: 0 }],
  ["Finos", { w: 0.015, up: 0.0042, lo: 0.0026, tilt: 0.0014, peak: 0.15, hood: 0.4, lash: 0.0012, bags: 0.1, iris: 0.0048, dx: 0 }],
  ["Profundos", { w: 0.0128, up: 0.0058, lo: 0.0042, tilt: 0.0004, peak: -0.2, hood: 0.9, lash: 0.0013, bags: 0.5, iris: 0.005, dx: -0.001 }],
  ["Rodrigo", { w: 0.0136, up: 0.0056, lo: 0.0038, tilt: 0.0012, peak: -0.05, hood: 0.55, lash: 0.0013, bags: 0.3, iris: 0.0052, dx: 0 }],
];
const COLORES = [
  ["Marrón osc.", [0.16, 0.09, 0.05]], ["Marrón", [0.3, 0.18, 0.09]], ["Avellana", [0.42, 0.31, 0.15]], ["Verde", [0.3, 0.42, 0.22]],
  ["Azul", [0.2, 0.34, 0.58]], ["Celeste", [0.42, 0.6, 0.76]], ["Gris", [0.44, 0.49, 0.52]], ["Negro", [0.06, 0.04, 0.03]],
];
// hw: medio ancho, up/lo: grosor de arriba/abajo, bow: arco de cupido, corner: comisuras arriba (+) o abajo (-), tone: color
const LABIOS = [
  ["Normales", { hw: 0.023, up: 0.0055, lo: 0.0072, bow: 0.5, corner: 0, tone: 0.7 }],
  ["Finos", { hw: 0.023, up: 0.0028, lo: 0.0042, bow: 0.3, corner: -0.0005, tone: 0.55 }],
  ["Gruesos", { hw: 0.024, up: 0.0075, lo: 0.0095, bow: 0.6, corner: 0, tone: 0.8 }],
  ["Anchos", { hw: 0.028, up: 0.005, lo: 0.0068, bow: 0.4, corner: 0, tone: 0.7 }],
  ["Chicos", { hw: 0.018, up: 0.005, lo: 0.0065, bow: 0.5, corner: 0, tone: 0.7 }],
  ["Corazón", { hw: 0.021, up: 0.0072, lo: 0.0068, bow: 1, corner: 0, tone: 0.75 }],
  ["Sup. fino", { hw: 0.023, up: 0.0026, lo: 0.0082, bow: 0.4, corner: 0, tone: 0.7 }],
  ["Inf. grueso", { hw: 0.022, up: 0.0045, lo: 0.0098, bow: 0.4, corner: -0.0004, tone: 0.75 }],
  ["Rectos", { hw: 0.024, up: 0.0045, lo: 0.006, bow: 0.05, corner: 0, tone: 0.65 }],
  ["Sonrisa", { hw: 0.025, up: 0.0048, lo: 0.0065, bow: 0.4, corner: 0.0022, tone: 0.7 }],
  ["Serios", { hw: 0.023, up: 0.0045, lo: 0.0062, bow: 0.3, corner: -0.002, tone: 0.65 }],
  ["Carnosos", { hw: 0.026, up: 0.0082, lo: 0.0105, bow: 0.7, corner: 0.0004, tone: 0.85 }],
];

// ---------- geometría de la textura ----------
// punto de la cara (marco del peinado) que cae en el píxel (px, py) de la textura
const pointAt = (px, py) => H.unproject((px + 0.5) / SIZE, 1 - (py + 0.5) / SIZE);
// recorte de la textura que cubre los puntos de la cara dados (x, z de frente)
function rectOf(points) {
  let x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
  for (const [x, z] of points) {
    const p = frontPoint(x, z), [u, v] = H.project(p);
    const px = u * SIZE, py = (1 - v) * SIZE;
    x0 = Math.min(x0, px); x1 = Math.max(x1, px); y0 = Math.min(y0, py); y1 = Math.max(y1, py);
  }
  x0 = Math.floor(x0) - 2; y0 = Math.floor(y0) - 2;
  return { x: x0, y: y0, w: Math.ceil(x1) + 2 - x0, h: Math.ceil(y1) + 2 - y0 };
}
// punto de la superficie de adelante con esas x, z
function frontPoint(x, z) {
  let a = -0.2, b = 0; // a afuera, b adentro
  for (let i = 0; i < 40; i++) { const m = (a + b) / 2; if (H.sdf([x, m, z]) < 0) b = m; else a = m; }
  return [x, a, z];
}
const box = (cx, cz, rx, rz) => { const r = []; for (let i = 0; i <= 8; i++) for (let j = 0; j <= 8; j++) r.push([cx - rx + (2 * rx * i) / 8, cz - rz + (2 * rz * j) / 8]); return r; };
const EYE_RECT = rectOf(box(EYE_X, EYE_Z, 0.024, 0.014));
const LIP_RECT = rectOf(box(0, MOUTH_Z, 0.034, 0.017));

// ---------- pintura ----------
const SKINS = [1, 2, 3, 4].map((n) => PNG.average(PNG.read(path.join(E.DATA, "objects", "players", "textures", `skin0${n}.png`))));

// ojo izquierdo del jugador (x > 0): [color, opacidad]
function eyePaint(p, o, iris, dark) {
  const x = p[0] - EYE_X - o.dx, z = p[2] - EYE_Z;
  const ex = x / o.w;
  let c = [0, 0, 0], a = 0;
  const over = (col, al) => { const t = clamp(al, 0, 1); c = mix(c, col, a > 0 ? t / Math.max(a + t - a * t, 1e-6) : 1); a = a + t - a * t; };
  // ojeras y sombra de la cuenca (oscurecen la piel que esté debajo)
  const bag = Math.hypot(x / (o.w * 1.1), (z + o.lo + 0.003) / 0.004);
  over([0.18, 0.1, 0.12], o.bags * 0.22 * (1 - smooth(0.5, 1.1, bag)));
  if (Math.abs(ex) < 1.25) {
    const w = Math.sqrt(Math.max(0, 1 - ex * ex));
    // párpado de arriba con su punto más alto corrido, rabillo de afuera (x > 0) más alto o más bajo
    const sk = Math.sqrt(Math.max(0, 1 - ((ex - o.peak) / (1 + Math.abs(o.peak))) ** 2));
    const lift = o.tilt * clamp(ex, -1, 1) * 0.5;
    const up = lift + o.up * sk * (1 - 0.25 * o.hood), lo = lift - o.lo * w;
    // pliegue del párpado
    const crease = up + 0.0022 + 0.0016 * (1 - o.hood);
    over([0.25, 0.15, 0.12], 0.32 * (1 - smooth(0.0004, 0.0014 + 0.0008 * o.hood, Math.abs(z - crease))) * smooth(0, 0.3, sk));
    const inEye = smooth(-0.0005, 0.0005, up - z) * smooth(-0.0005, 0.0005, z - lo);
    if (inEye > 0) {
      let e = [0.8, 0.76, 0.72];
      e = mix(e, e.map((k) => k * 0.75), smooth(0.6, 1, Math.abs(ex))); // rincones
      const ir = Math.hypot(x + 0.0006, z - (up + lo) * 0.25);
      const ic = mix(iris, iris.map((k) => k * 0.55), smooth(o.iris * 0.4, o.iris, ir)); // aro más oscuro afuera
      e = mix(e, ic, 1 - smooth(o.iris - 0.0005, o.iris + 0.0004, ir));
      e = mix(e, [0.02, 0.02, 0.02], 1 - smooth(o.iris * 0.34, o.iris * 0.48, ir));
      e = mix(e, [1, 1, 1], 1 - smooth(0.0004, 0.0009, Math.hypot(x + 0.0018, z - up * 0.55))); // brillo
      e = mix(e, e.map((k) => k * 0.6), smooth(-0.0016, 0, z - up)); // sombra de las pestañas
      over(e, inEye);
    }
    // línea del párpado y pestañas (más gruesa hacia afuera), párpado de abajo
    const lash = o.lash * (0.8 + 0.5 * smooth(-0.5, 1, ex));
    over(dark ? [0.03, 0.02, 0.02] : [0.08, 0.05, 0.04], (1 - smooth(lash * 0.5, lash, Math.abs(z - up - lash * 0.4))) * smooth(0, 0.18, sk));
    over([0.3, 0.18, 0.15], 0.45 * (1 - smooth(0.0003, 0.001, Math.abs(z - lo + 0.0003))) * w);
  }
  return [c, a];
}

function lipPaint(p, o, skin, dark) {
  const x = p[0], z = p[2] - MOUTH_Z, ax = Math.abs(x);
  const lip = mix(skin, [skin[0] * 0.78, skin[1] * 0.5, skin[2] * 0.5], (dark ? 0.6 : 1) * o.tone);
  const mx = ax / o.hw;
  let c = [0, 0, 0], a = 0;
  if (mx > 1.15) return [c, a];
  const w = Math.max(0, 1 - mx * mx), line = o.corner * mx * mx; // la comisura sube o baja
  // arco de cupido: dos lomas a los costados del centro
  const bow = o.bow * 0.0016 * (Math.cos(mx * Math.PI * 1.6) - 0.3) * w;
  const top = line + o.up * Math.sqrt(w) + bow, bot = line - o.lo * Math.sqrt(w);
  const inLip = smooth(-0.0005, 0.0005, top - z) * smooth(-0.0005, 0.0005, z - bot);
  if (inLip > 0) {
    let col = z < line ? lip.map((k) => k * 1.04) : lip.map((k) => k * 0.92);
    col = mix(col, col.map((k) => Math.min(1, k * 1.25)), (1 - smooth(0, o.lo * 0.5, Math.abs(z - (line - o.lo * 0.45)))) * 0.5); // brillo abajo
    c = col; a = inLip * smooth(1.15, 0.85, mx);
  }
  // línea de la boca y sombra debajo del labio
  const lineA = (1 - smooth(0.0003, 0.0009, Math.abs(z - line))) * smooth(0, 0.15, w);
  if (lineA > 0) { c = a > 0 ? mix(c, lip.map((k) => k * 0.4), lineA) : lip.map((k) => k * 0.4); a = Math.max(a, lineA); }
  const under = 0.22 * (1 - smooth(0.0006, 0.002, Math.abs(z - bot + 0.0018))) * w;
  if (under > 0 && inLip < 0.5) { c = a > 0 ? c : skin.map((k) => k * 0.6); a = Math.max(a, under); }
  return [c, a];
}

// recorte pintado con supermuestreo: devuelve RGBA
function paintRect(rect, fn, SS = 3) {
  const out = new Uint8Array(rect.w * rect.h * 4);
  for (let y = 0; y < rect.h; y++) for (let x = 0; x < rect.w; x++) {
    let r = 0, g = 0, b = 0, al = 0;
    for (let sy = 0; sy < SS; sy++) for (let sx = 0; sx < SS; sx++) {
      const p = pointAt(rect.x + x + (sx + 0.5) / SS - 0.5, rect.y + y + (sy + 0.5) / SS - 0.5);
      const [c, a] = fn(p);
      r += c[0] * a; g += c[1] * a; b += c[2] * a; al += a;
    }
    const i = (y * rect.w + x) * 4, n = SS * SS;
    if (al > 0) { out[i] = Math.round(clamp(r / al, 0, 1) * 255); out[i + 1] = Math.round(clamp(g / al, 0, 1) * 255); out[i + 2] = Math.round(clamp(b / al, 0, 1) * 255); }
    out[i + 3] = Math.round(clamp(al / n, 0, 1) * 255);
  }
  return out;
}

function atlas(rect, rows, cols, tile) {
  const img = { w: rect.w * cols, h: rect.h * rows, ch: 4, data: new Uint8Array(rect.w * cols * rect.h * rows * 4) };
  for (let r = 0; r < rows; r++) for (let c = 0; c < cols; c++) {
    const t = tile(r, c);
    for (let y = 0; y < rect.h; y++) img.data.set(t.subarray(y * rect.w * 4, (y + 1) * rect.w * 4), (((r * rect.h + y) * img.w) + c * rect.w) * 4);
  }
  return img;
}

function paintBase(skinIndex, relief) {
  const skin = SKINS[skinIndex - 1];
  const img = { w: SIZE, h: SIZE, ch: 3, data: new Uint8Array(SIZE * SIZE * 3) };
  const nostrils = [-1, 1].map((s) => H.project([s * 0.0068, -0.13, 0.127]));
  for (let py = 0; py < SIZE; py++) for (let px = 0; px < SIZE; px++) {
    const u = (px + 0.5) / SIZE, v = 1 - (py + 0.5) / SIZE;
    let c = skin.slice();
    if (Math.abs(u - 0.5) < 0.22 && v > 0.27 && v < 0.8) {
      const p = H.unproject(u, v), [x, y, z] = p, ax = Math.abs(x);
      // facciones de la foto: de la base de la nariz hasta el nacimiento del pelo, solo de frente
      const m = smooth(0.128, 0.137, z) * smooth(0.226, 0.214, z) * smooth(0.06, 0.047, ax) * smooth(-0.085, -0.1, y);
      if (m > 0) {
        let r = relief(x, z);
        // los ojos de la foto se borran (van los del atlas), queda la sombra de la cuenca
        const eye = 1 - smooth(0.75, 1.15, Math.hypot((ax - EYE_X) / 0.022, (z - EYE_Z) / 0.0085));
        r = mix(r, [0.9, 0.9, 0.9], eye);
        c = mix(c, c.map((k, i) => k * r[i]), m);
      }
      // sombra debajo de la nariz, surco nasolabial y mentón (la foto ahí tiene bigote)
      c = mix(c, c.map((k) => k * 0.9), (1 - smooth(0.004, 0.012, Math.abs(z - 0.117))) * (1 - smooth(0.004, 0.009, ax)) * 0.6);
      const naso = Math.abs(ax - (0.019 + (0.128 - z) * 0.35));
      c = mix(c, c.map((k) => k * 0.9), (1 - smooth(0.001, 0.004, naso)) * smooth(0.09, 0.105, z) * smooth(0.132, 0.122, z) * 0.35);
      c = mix(c, c.map((k) => k * 0.92), (1 - smooth(0.004, 0.012, Math.hypot(x / 1.6, z - 0.082))) * 0.5);
      // modelado (la malla es gruesa para hundir mejillas): luz en el pómulo, sombra debajo de él y en las sienes
      c = mix(c, c.map((k) => Math.min(1, k * 1.05)), (1 - smooth(0.4, 1.2, Math.hypot((ax - 0.046) / 0.014, (z - 0.155) / 0.008))) * 0.8);
      c = mix(c, c.map((k) => k * 0.88), (1 - smooth(0.3, 1.2, Math.hypot((ax - 0.05) / 0.013, (z - 0.126) / 0.016))) * 0.75);
      c = mix(c, c.map((k) => k * 0.92), (1 - smooth(0.3, 1.2, Math.hypot((ax - 0.062) / 0.012, (z - 0.19) / 0.02))) * 0.7);
      for (const nn of nostrils) {
        const d = Math.hypot((u - nn[0]) / 0.006, (v - nn[1]) / 0.004);
        c = mix(c, c.map((k) => k * 0.35), 1 - smooth(0.6, 1.1, d));
      }
    }
    img.data.set(c.map((x) => Math.round(clamp(x, 0, 1) * 255)), (py * SIZE + px) * 3);
  }
  return img;
}

function main() {
  const dirs = ["data", "out"].map((d) => path.join(E.ROOT, d, "media", "objects", "players", "textures"));
  const relief = loadPhoto();
  for (let s = 1; s <= 4; s++) {
    const img = paintBase(s, relief);
    // face.png y nose.png: las que nombra fullbody.ase (el motor las cambia por la del jugador)
    for (const d of dirs) { PNG.write(path.join(d, `face0${s}.png`), img); if (s === 1) for (const f of ["face.png", "nose.png"]) PNG.write(path.join(d, f), img); }
    console.log("piel", s);
  }
  const ojos = atlas(EYE_RECT, OJOS.length, COLORES.length, (r, c) => paintRect(EYE_RECT, (p) => eyePaint(p, OJOS[r][1], COLORES[c][1], c === 7)));
  const labios = atlas(LIP_RECT, LABIOS.length, 4, (r, c) => paintRect(LIP_RECT, (p) => lipPaint(p, LABIOS[r][1], SKINS[c], c >= 2)));
  const txt = [
    `tam ${SIZE}`,
    `ojos ${EYE_RECT.x} ${EYE_RECT.y} ${EYE_RECT.w} ${EYE_RECT.h} ${OJOS.length} ${COLORES.length}`,
    `labios ${LIP_RECT.x} ${LIP_RECT.y} ${LIP_RECT.w} ${LIP_RECT.h} ${LABIOS.length} 4`,
  ].join("\n") + "\n";
  for (const d of dirs) {
    fs.mkdirSync(path.join(d, "caras"), { recursive: true });
    PNG.write(path.join(d, "caras", "ojos.png"), ojos);
    PNG.write(path.join(d, "caras", "labios.png"), labios);
    fs.writeFileSync(path.join(d, "caras", "caras.txt"), txt);
  }
  console.log(txt, "ojos", OJOS.map((o) => o[0]).join(", "), "\ncolores", COLORES.map((o) => o[0]).join(", "), "\nlabios", LABIOS.map((o) => o[0]).join(", "));
}

if (require.main === module) main();
module.exports = { OJOS, COLORES, LABIOS, EYE_RECT, LIP_RECT, paintBase, loadPhoto, SIZE };
