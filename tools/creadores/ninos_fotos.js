// Las camisetas de Los Niños vienen sólo de frente: arma tools/creadores/fotos/los_ninos_diseno_N.png (frente | espalda)
// para kit_disenos.js. La espalda es el mismo frente sin escudo, sponsor ni el cuello en V: esas zonas se
// rellenan con la tela de más abajo siguiendo la diagonal (las rayas del 1 van a 45°) y arriba va una tira de cuello.
const fs = require("fs");
const path = require("path");
const png = require("./cuerpo/png.js");

const SRC = path.join(__dirname, "..", "..", "out", "databases", "default", "images_teams", "creadores", "los_niños");
const KITS = [
  { n: 1, cx: 670, v: [[528, 40], [566, 150], [670, 262]], bandBottom: 55, bandX: [540, 800], boxes: [[767, 257, 953, 443], [422, 312, 528, 393]],
    band: (t) => (t < 0.12 || t > 0.9 ? [205, 165, 80] : [22, 30, 70]) },
  { n: 2, dir: 1, cx: 582, v: [[388, 60], [438, 150], [583, 297]], bandBottom: 78, bandX: [405, 760], boxes: [[677, 287, 848, 473], [292, 330, 440, 436]],
    band: (t) => (t < 0.4 ? [240, 190, 40] : [22, 30, 70]) },
];

function insidePoly(poly, x, y) {
  let c = false;
  for (let i = 0, j = poly.length - 1; i < poly.length; j = i++) {
    const [xi, yi] = poly[i], [xj, yj] = poly[j];
    if ((yi > y) !== (yj > y) && x < ((xj - xi) * (y - yi)) / (yj - yi) + xi) c = !c;
  }
  return c;
}

for (const k of KITS) {
  const im = png.read(path.join(SRC, `los_niños_kit_0${k.n}.png`));
  const { w, h } = im, rgba = Buffer.alloc(w * h * 4);
  for (let i = 0; i < w * h; i++) { for (let c = 0; c < 3; c++) rgba[i * 4 + c] = im.data[i * im.ch + c]; rgba[i * 4 + 3] = 255; }
  // fondo (blanco o damero) a blanco puro, desde los bordes
  const lum = (i) => (rgba[i * 4] + rgba[i * 4 + 1] + rgba[i * 4 + 2]) / 3;
  const sat = (i) => Math.max(rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]) - Math.min(rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]);
  const bg = new Uint8Array(w * h), st = [];
  const push = (i) => { if (!bg[i] && sat(i) < 30 && lum(i) > 150) { bg[i] = 1; st.push(i); } };
  for (let x = 0; x < w; x++) { push(x); push((h - 1) * w + x); }
  for (let y = 0; y < h; y++) { push(y * w); push(y * w + w - 1); }
  while (st.length) { const i = st.pop(), x = i % w; if (x > 0) push(i - 1); if (x < w - 1) push(i + 1); if (i >= w) push(i - w); if (i < w * (h - 1)) push(i + w); }
  for (let i = 0; i < w * h; i++) if (bg[i]) rgba.fill(255, i * 4, i * 4 + 3);

  // espalda
  const back = Buffer.from(rgba);
  const mir = (p) => [2 * k.cx - p[0], p[1]];
  const vpoly = [...k.v, ...k.v.slice(0, -1).reverse().map(mir)];
  // cada zona se reemplaza entera con un mismo corrimiento en diagonal: la tela sigue siendo coherente
  const zones = [(x, y) => insidePoly(vpoly, x, y), ...k.boxes.map(([x0, y0, x1, y1]) => (x, y) => x >= x0 && x <= x1 && y >= y0 && y <= y1)];
  const dirty = (x, y) => zones.some((z) => z(x, y));
  // el cuello en V: espejo vertical de la tela de abajo (sin costura en la punta de la V)
  const yb = k.v[2][1] + 12;
  for (let y = 0; y < yb; y++) for (let x = 0; x < w; x++)
    if (zones[0](x, y)) { const j = (2 * yb - y) * w + x; rgba.copy(back, (y * w + x) * 4, j * 4, j * 4 + 4); }
  for (const [zi, zone] of zones.entries()) {
    if (!zi) continue;
    // hacia el centro del torso: las rayas del 1 sólo admiten bajar a la izquierda
    const box = k.boxes[zi - 1];
    const px = [];
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) if (zone(x, y)) px.push([x, y]);
    const d = k.dir && (box[0] + box[2]) / 2 < k.cx ? 1 : -1, ok = (x, y, t) => x + d * t >= 0 && x + d * t < w && y + t < h && !bg[(y + t) * w + x + d * t] && !dirty(x + d * t, y + t);
    // el corrimiento con menos píxeles sin tela; esos pocos buscan el suyo más abajo
    let shift = 8, worst = Infinity;
    for (let t = 8; t < 700; t += 4) {
      let bad = 0;
      for (let i = 0; i < px.length; i += 7) if (!ok(px[i][0], px[i][1], t)) bad++;
      if (bad < worst) { worst = bad; shift = t; }
    }
    for (const [x, y] of px) {
      let t = shift;
      while (t < 1200 && !ok(x, y, t)) t += 4;
      if (t < 1200) rgba.copy(back, (y * w + x) * 4, ((y + t) * w + x + d * t) * 4, ((y + t) * w + x + d * t) * 4 + 4);
    }
    console.log("zona", shift, worst);
  }
  // cuello redondo: una tira desde el borde de arriba hasta bandBottom
  for (let x = k.bandX[0]; x <= k.bandX[1]; x++) {
    let top = 0;
    while (top < h && bg[top * w + x]) top++;
    for (let y = top; y <= k.bandBottom; y++) back.set(k.band((y - top) / Math.max(1, k.bandBottom - top)), (y * w + x) * 4);
  }

  const out = Buffer.alloc(w * 2 * h * 4);
  for (let y = 0; y < h; y++) { rgba.copy(out, y * w * 8, y * w * 4, (y + 1) * w * 4); back.copy(out, y * w * 8 + w * 4, y * w * 4, (y + 1) * w * 4); }
  png.write(path.join(__dirname, "fotos", `los_ninos_diseno_${k.n}.png`), { w: w * 2, h, ch: 4, data: out });
  console.log("ok", k.n, w * 2, h);
}
