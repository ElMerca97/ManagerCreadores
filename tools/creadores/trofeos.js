// Dibuja las copas y la medalla de la vitrina del modo carrera (media/menu/career/), en data/ y out/.
const path = require("path");
const fs = require("fs");
const png = require("./cuerpo/png.js");

const W = 128, H = 192, SS = 4; // supermuestreo para bordes suaves

// forma: devuelve [r,g,b] o null para el punto (x, y) en 0..W, 0..H
function render(shape) {
  const img = { w: W, h: H, ch: 4, data: Buffer.alloc(W * H * 4) };
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    let r = 0, g = 0, b = 0, n = 0;
    for (let sy = 0; sy < SS; sy++) for (let sx = 0; sx < SS; sx++) {
      const c = shape(x + (sx + 0.5) / SS, y + (sy + 0.5) / SS);
      if (c) { r += c[0]; g += c[1]; b += c[2]; n++; }
    }
    const i = (y * W + x) * 4;
    if (n) { img.data[i] = r / n; img.data[i + 1] = g / n; img.data[i + 2] = b / n; img.data[i + 3] = 255 * n / (SS * SS); }
  }
  return img;
}

// metal con brillo según la posición horizontal (luz desde la izquierda)
const metal = (base, x, cx, half) => {
  const t = Math.max(-1, Math.min(1, (x - cx) / half));
  const k = 1.25 - 0.55 * (t + 1) / 2 + (Math.abs(t + 0.45) < 0.12 ? 0.35 : 0);
  return base.map((v) => Math.min(255, v * k));
};

function cup(base, big) {
  const cx = 64, top = big ? 14 : 24, bowlW = big ? 46 : 40, bowlH = big ? 82 : 70;
  return (x, y) => {
    const dx = x - cx;
    // copa: media elipse
    if (y >= top && y <= top + bowlH) {
      const t = (y - top) / bowlH, half = bowlW * Math.sqrt(Math.max(0, 1 - t * t * 0.9)) * (1 - 0.35 * t * t);
      if (Math.abs(dx) <= half) {
        if (y < top + 4) return base.map((v) => v * 0.7); // borde
        if (big && Math.hypot(dx, y - (top + 32)) < 11 && star(dx, y - (top + 32), 11)) return [255, 250, 220];
        return metal(base, x, cx, half);
      }
    }
    // asas
    for (const s of [-1, 1]) {
      const hx = cx + s * (bowlW + 4), hy = top + 26, d = Math.hypot((x - hx) / 1.0, (y - hy) / 1.4);
      if (d > 10 && d < 16 && s * (x - hx) > -6) return metal(base, x, cx, bowlW);
    }
    // pie y base
    const stemTop = top + bowlH, baseTop = H - 34;
    if (y >= stemTop && y < baseTop && Math.abs(dx) < 7 + 10 * Math.pow((y - stemTop) / (baseTop - stemTop), 3)) return metal(base, x, cx, 16);
    if (y >= baseTop && y < H - 22 && Math.abs(dx) < 30) return metal(base, x, cx, 30);
    if (y >= H - 22 && y < H - 4 && Math.abs(dx) < 38) return [70, 45, 25].map((v, i) => v + (Math.abs(y - (H - 13)) < 2.5 ? base[i] * 0.5 : 0)); // madera con placa
    return null;
  };
}

function star(x, y, r) {
  const a = Math.atan2(y, x) + Math.PI / 2, d = Math.hypot(x, y);
  const k = ((a % (2 * Math.PI / 5)) + 2 * Math.PI / 5) % (2 * Math.PI / 5) / (2 * Math.PI / 5);
  const lim = r * (0.45 + 0.55 * Math.abs(2 * k - 1));
  return d < lim;
}

function medal() {
  const gold = [235, 185, 60];
  return (x, y) => {
    const dx = x - 64;
    // cinta en V
    if (y < 96) {
      if (Math.abs(dx + 18 - y * 0.12) < 14 && dx < 0 + y * 0.2) return [40, 80, 200];
      if (Math.abs(dx - 18 + y * 0.12) < 14 && dx > 0 - y * 0.2) return [220, 40, 50];
    }
    const d = Math.hypot(dx, y - 130);
    if (d < 46) {
      if (d > 40) return gold.map((v) => v * 0.75);
      if (star(dx, y - 130, 24)) return [255, 245, 200];
      return metal(gold, x, 64, 40);
    }
    return null;
  };
}

const outs = [
  ["copa.png", render(cup([230, 180, 55], false))],
  ["copa_plata.png", render(cup([200, 205, 215], false))],
  ["copa_campeon.png", render(cup([245, 195, 50], true))],
  ["medalla.png", render(medal())],
];
for (const root of ["data", "out"]) {
  const dir = path.join(__dirname, "..", "..", root, "media", "menu", "career");
  fs.mkdirSync(dir, { recursive: true });
  for (const [name, img] of outs) png.write(path.join(dir, name), img);
}
console.log("ok");
