// Arte de la Liga (torneo): la carta de diamante de las leyendas (media/menu/cards/card_diamond.png, 480x680 como las
// de ui_final.ps1) y las 4 copas del menú (media/menu/torneo/copa_N.png, 256x384). Escribe en data/ y out/.
// También card_diamond_foto.png (sin la silueta, para las cartas con foto). Las caras de las leyendas: fotos_leyendas.js.
// Uso: node tools/creadores/torneo_arte.js
const path = require("path");
const fs = require("fs");
const png = require("./cuerpo/png.js");

const ROOT = path.resolve(__dirname, "..", "..");
const OUTS = [path.join(ROOT, "data", "media", "menu"), path.join(ROOT, "out", "media", "menu")];
const SS = 3; // supermuestreo

function render(W, H, shape) {
  const img = { w: W, h: H, ch: 4, data: Buffer.alloc(W * H * 4) };
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    let r = 0, g = 0, b = 0, a = 0;
    for (let sy = 0; sy < SS; sy++) for (let sx = 0; sx < SS; sx++) {
      const c = shape(x + (sx + 0.5) / SS, y + (sy + 0.5) / SS);
      if (c) { const al = c[3] === undefined ? 1 : c[3]; r += c[0] * al; g += c[1] * al; b += c[2] * al; a += al; }
    }
    const i = (y * W + x) * 4, n = SS * SS;
    if (a > 0) { img.data[i] = r / a; img.data[i + 1] = g / a; img.data[i + 2] = b / a; img.data[i + 3] = Math.round(255 * a / n); }
  }
  return img;
}
const clamp = (v, a = 0, b = 255) => Math.max(a, Math.min(b, v));
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
// rebote pseudoaleatorio estable
const hash = (n) => { const s = Math.sin(n * 127.1) * 43758.5453; return s - Math.floor(s); };

// ---------- carta de diamante ----------

function roundRect(x, y, x0, y0, w, h, r) {
  const dx = Math.max(x0 + r - x, 0, x - (x0 + w - r)), dy = Math.max(y0 + r - y, 0, y - (y0 + h - r));
  return dx * dx + dy * dy <= r * r;
}

function diamondCard(silhouette) { // sin silueta: card_diamond_foto.png, la foto va detrás (playercard.cpp)
  // en unidades de 240x340 (la imagen va al doble)
  const facets = [];
  for (let i = 0; i < 70; i++) facets.push([hash(i + 1) * 260 - 10, hash(i + 101) * 360 - 10, 0.55 + hash(i + 201) * 0.5]);
  const nearest = (x, y) => { // celda de Voronoi: cada faceta con su brillo, y el borde entre dos
    let d1 = 1e9, d2 = 1e9, k = 0;
    for (const [fx, fy, l] of facets) { const d = (x - fx) ** 2 + (y - fy) ** 2; if (d < d1) { d2 = d1; d1 = d; k = l; } else if (d < d2) d2 = d; }
    return [k, Math.sqrt(d2) - Math.sqrt(d1)];
  };
  return render(480, 680, (px, py) => {
    const x = px / 2, y = py / 2;
    if (!roundRect(x, y, 1.5, 1.5, 237, 337, 18)) return null;
    const border = !roundRect(x, y, 4, 4, 232, 332, 16);
    if (border) { const t = (x + y) / 580; return mix([120, 220, 255], [245, 255, 255], 0.5 + 0.5 * Math.sin(t * 18)); }
    if (!roundRect(x, y, 8.5, 8.5, 223, 323, 12) && roundRect(x, y, 7.5, 7.5, 225, 325, 13)) return [200, 245, 255]; // filete interior
    const [l, edge] = nearest(x, y);
    const v = y / 340;
    let c = mix([28, 92, 150], [8, 22, 48], v); // azul hielo arriba, profundo abajo
    c = c.map((ch) => ch * (0.7 + 0.6 * l));
    if (edge < 1.3) c = mix(c, [190, 240, 255], 0.55 * (1 - edge / 1.3)); // aristas brillantes
    // destellos
    for (let s = 0; s < 9; s++) {
      const sx = 20 + hash(s + 300) * 200, sy = 20 + hash(s + 400) * 300, d = Math.hypot(x - sx, y - sy), r = 3 + hash(s + 500) * 5;
      const star = Math.max(0, 1 - Math.min(Math.abs(x - sx), Math.abs(y - sy)) / 0.8) * Math.max(0, 1 - d / r);
      if (star > 0) c = mix(c, [255, 255, 255], star);
    }
    // silueta del retrato (como las otras cartas)
    const head = ((x - 159) / 26) ** 2 + ((y - 64) / 30) ** 2 <= 1;
    const body = y >= 136 && y <= 174 && Math.abs(x - 159) <= 55 * Math.sqrt(Math.max(0, (y - 120) / 54));
    if (silhouette && (head || body)) c = mix(c, [150, 235, 255], 0.24);
    if (silhouette && x >= 92 && x <= 226 && y >= 150 && y <= 174) c = c.map((ch) => ch * 0.82);
    // líneas de los atributos
    if (Math.abs(y - 214) < 0.6 && x > 24 && x < 216) c = mix(c, [150, 235, 255], 0.65);
    if (Math.abs(x - 120) < 0.5 && y > 226 && y < 302) c = mix(c, [150, 235, 255], 0.3);
    if (Math.abs(y - 309) < 0.5 && x > 60 && x < 180) c = mix(c, [150, 235, 255], 0.25);
    return c;
  });
}

// ---------- copas ----------

// metal con luz desde arriba a la izquierda: n es la "normal" horizontal (-1 izquierda .. 1 derecha)
function shade(base, n, v = 0) {
  const diffuse = 0.62 + 0.38 * (-n * 0.6 + 0.4) - v * 0.15;
  const spec = Math.max(0, 1 - Math.abs(n + 0.45) / 0.12) * 0.55 + Math.max(0, 1 - Math.abs(n - 0.55) / 0.06) * 0.25;
  return base.map((c) => clamp(c * diffuse + 255 * spec));
}

const GOLD = [222, 172, 58], SILVER = [205, 212, 222], GREEN = [40, 130, 90], ICE = [150, 225, 250], WOOD = [74, 46, 26];

// perfil de revolución: radio(y) o null; devuelve el color con la normal del cilindro
function lathe(cx, y0, y1, radius, base, x, y) {
  if (y < y0 || y > y1) return null;
  const r = radius((y - y0) / (y1 - y0));
  if (r <= 0 || Math.abs(x - cx) > r) return null;
  return shade(base, (x - cx) / r);
}

function plinth(cx, x, y, top, wTop, wBottom) { // base de madera con placa dorada
  if (y < top || y > 380) return null;
  const t = (y - top) / (380 - top), half = wTop + (wBottom - wTop) * t;
  if (Math.abs(x - cx) > half) return null;
  if (Math.abs(y - (top + (380 - top) * 0.5)) < 6 && Math.abs(x - cx) < half * 0.55) return shade(GOLD, (x - cx) / half);
  return shade(WOOD, (x - cx) / half * 0.7, t);
}

function handle(cx, x, y, side, hx, hy, rx, ry, thick, base) { // asa: anillo elíptico, sólo la mitad de afuera
  const d = Math.hypot((x - (cx + side * hx)) / rx, (y - hy) / ry);
  if (Math.abs(d - 1) * Math.min(rx, ry) > thick || side * (x - (cx + side * hx)) < -rx * 0.35) return null;
  return shade(base, side * 0.5 + (d - 1) * 2);
}

const CUPS = [
  // 0 Copa Creadores: clásica de oro, dos asas, base de madera
  (x, y) => {
    const cx = 128;
    return lathe(cx, 40, 190, (t) => 70 * Math.sqrt(Math.max(0, 1 - t * t * 0.92)) * (1 - 0.3 * t * t) + (t < 0.05 ? 4 : 0), GOLD, x, y)
      || handle(cx, x, y, -1, 74, 100, 26, 38, 6, GOLD) || handle(cx, x, y, 1, 74, 100, 26, 38, 6, GOLD)
      || lathe(cx, 190, 290, (t) => 10 + 26 * Math.pow(t, 3) + (Math.abs(t - 0.35) < 0.05 ? 8 : 0), GOLD, x, y)
      || plinth(cx, x, y, 290, 50, 62);
  },
  // 1 Copa de Campeones: plateada, alta, asas grandes de punta a punta
  (x, y) => {
    const cx = 128;
    return lathe(cx, 30, 230, (t) => (t < 0.04 ? 52 : 48 - 26 * Math.pow(t, 1.6)) * (t > 0.75 ? 1 - (t - 0.75) * 1.6 : 1), SILVER, x, y)
      || handle(cx, x, y, -1, 66, 120, 44, 88, 7, SILVER) || handle(cx, x, y, 1, 66, 120, 44, 88, 7, SILVER)
      || lathe(cx, 230, 300, (t) => 14 + 30 * t * t, SILVER, x, y)
      || plinth(cx, x, y, 300, 52, 60);
  },
  // 2 Copa Continental: columna de oro con anillos verdes y un globo arriba
  (x, y) => {
    const cx = 128, gy = 82, gr = 56;
    const dg = Math.hypot(x - cx, y - gy);
    if (dg <= gr) {
      const nx = (x - cx) / gr, ny = (y - gy) / gr, lat = Math.asin(ny), lon = Math.asin(Math.max(-1, Math.min(1, nx / Math.max(0.01, Math.cos(lat)))));
      let c = shade(GOLD, nx * 0.9, ny * 0.5);
      if (Math.abs(Math.sin(lat * 4)) < 0.06 || Math.abs(Math.sin(lon * 3)) < 0.05) c = c.map((v) => v * 0.72); // paralelos y meridianos
      return c;
    }
    return lathe(cx, 136, 300, (t) => 26 - 12 * Math.sin(t * Math.PI) + 14 * Math.pow(t, 4), GOLD, x, y) && (() => {
      const t = (y - 136) / 164;
      const ring = [0.18, 0.55, 0.88].some((r) => Math.abs(t - r) < 0.035);
      return ring ? shade(GREEN, (x - cx) / (26 - 12 * Math.sin(t * Math.PI) + 14 * Math.pow(t, 4))) : lathe(cx, 136, 300, (tt) => 26 - 12 * Math.sin(tt * Math.PI) + 14 * Math.pow(tt, 4), GOLD, x, y);
    })() || plinth(cx, x, y, 300, 46, 56);
  },
  // 3 Copa Diamante: un diamante tallado sobre un pie de plata
  (x, y) => {
    const cx = 128, top = 40, girdle = 104, tip = 230, half = 86;
    if (y >= top && y <= tip) {
      const w = y < girdle ? half * (0.62 + 0.38 * (y - top) / (girdle - top)) : half * (1 - (y - girdle) / (tip - girdle));
      if (Math.abs(x - cx) <= w) {
        const u = (x - cx) / Math.max(1, w), facet = Math.floor((u + 1) * (y < girdle ? 3 : 4));
        const l = 0.55 + 0.45 * hash(facet + (y < girdle ? 10 : 30));
        let c = ICE.map((v) => clamp(v * l + (y < girdle ? 40 : 0)));
        if (Math.abs(((u + 1) * (y < girdle ? 3 : 4)) % 1) < 0.05 || Math.abs(y - girdle) < 1.5) c = [235, 252, 255];
        return c;
      }
    }
    return lathe(cx, 230, 300, (t) => 8 + 30 * t * t, SILVER, x, y) || plinth(cx, x, y, 300, 48, 58);
  },
];

function write(rel, img) {
  for (const dir of OUTS) {
    const f = path.join(dir, rel);
    fs.mkdirSync(path.dirname(f), { recursive: true });
    png.write(f, img);
  }
  console.log("escrito", rel);
}

write(path.join("cards", "card_diamond.png"), diamondCard(true));
write(path.join("cards", "card_diamond_foto.png"), diamondCard(false));
CUPS.forEach((shape, i) => {
  const img = render(256, 384, shape);
  // self-check: cada copa tiene que tapar una buena parte del cuadro y no tocar los bordes de los costados
  let on = 0, edge = 0;
  for (let y = 0; y < 384; y++) for (let x = 0; x < 256; x++) { const a = img.data[(y * 256 + x) * 4 + 3]; if (a) { on++; if (x < 2 || x > 253) edge++; } }
  if (on < 256 * 384 * 0.15 || edge > 0) throw new Error("copa " + i + ": forma rara (" + on + " píxeles, " + edge + " en el borde)");
  write(path.join("torneo", "copa_" + i + ".png"), img);
});
