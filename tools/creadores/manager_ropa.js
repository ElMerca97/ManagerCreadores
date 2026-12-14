// Ropa del manager (modo carrera): texturas de equipación 1024 x 1024 con el mismo molde que referee_kit.png
// (camiseta adelante x 0-512 y atrás 512-1024 hasta y 420, pantalón y 420-580, medias y 580-770). El molde del motor no
// tiene mangas largas ni pantalón largo: las medias van del color del pantalón para que la pierna se lea de un tono.
// Uso: node tools/creadores/manager_ropa.js -> data y out/media/objects/players/textures/manager/ropa_N.png
const fs = require("fs");
const path = require("path");
const PNG = require("./cuerpo/png.js");
const ROOT = path.join(__dirname, "..", "..");
const ref = PNG.read(path.join(ROOT, "out", "media", "objects", "players", "textures", "referee_kit.png"));
const MAIN = [41, 141, 25], DARK = [42, 90, 34];
const same = (p, c) => Math.abs(p[0] - c[0]) + Math.abs(p[1] - c[1]) + Math.abs(p[2] - c[2]) < 12;

// orden = OUTFIT_NAMES de menu/career.cpp
const OUTFITS = [
  { name: "Traje", shirt: [38, 42, 52], cuello: [38, 42, 52], pants: [30, 33, 40], front: "traje" },
  { name: "Buzo", shirt: [24, 26, 30], cuello: [24, 26, 30], pants: [24, 26, 30], front: "buzo" },
  { name: "Camisa", shirt: [236, 238, 242], cuello: [236, 238, 242], pants: [36, 44, 70], front: "camisa" },
  { name: "Campera", shirt: [150, 28, 36], cuello: [20, 20, 24], pants: [22, 22, 26], front: "campera" },
  { name: "Chomba", shirt: [212, 167, 58], cuello: [30, 30, 34], pants: [228, 228, 230], front: "chomba" },
];

function paint(o) {
  const img = { w: ref.w, h: ref.h, ch: 4, data: Buffer.from(ref.data) };
  const set = (x, y, c) => { const i = (y * img.w + x) * 4; img.data[i] = c[0]; img.data[i + 1] = c[1]; img.data[i + 2] = c[2]; };
  const shirtAt = (x, y) => y < 420 && (same(get(x, y), MAIN) || same(get(x, y), DARK));
  function get(x, y) { const i = (y * ref.w + x) * 4; return [ref.data[i], ref.data[i + 1], ref.data[i + 2]]; }
  for (let y = 0; y < img.h; y++) for (let x = 0; x < img.w; x++) {
    const p = get(x, y);
    if (!same(p, MAIN) && !same(p, DARK)) continue;
    if (y >= 420) { set(x, y, o.pants); continue; }
    let c = same(p, DARK) ? o.cuello : o.shirt;
    const front = x < 512, cx = front ? 256 : 768, dx = Math.abs(x - cx);
    if (front && o.front === "traje") { // saco abierto: camisa blanca en V y corbata
      const v = dx < 70 - y * 0.28;
      if (v) c = dx < 9 && y > 30 ? [150, 24, 34] : [240, 240, 244];
      if (!v && Math.abs(dx - (70 - y * 0.28)) < 3) c = [20, 22, 28]; // solapa
      if (y > 200 && dx === 0) c = [20, 22, 28];
    }
    if (o.front === "buzo") { // franjas doradas a los costados y en las mangas
      const side = front ? x : x - 512;
      if ((side > 100 && side < 112) || (side > 400 && side < 412)) c = [212, 167, 58];
      if (front && y > 60 && y < 110 && dx > 60 && dx < 90) c = [212, 167, 58]; // escudo
    }
    if (front && o.front === "camisa") {
      if (dx < 2 && y > 20) c = [200, 204, 212];
      if (dx < 4 && y > 20 && y % 60 < 6) c = [90, 96, 110]; // botones
      if (y < 26 && dx < 46) c = [214, 218, 226];
    }
    if (o.front === "campera") {
      if (front && dx < 3) c = [200, 200, 205]; // cierre
      if (y > 380) c = [20, 20, 24]; // cintura
    }
    if (front && o.front === "chomba" && y < 120 && dx < 4) c = [30, 30, 34];
    set(x, y, c);
  }
  return img;
}

OUTFITS.forEach((o, i) => {
  const img = paint(o);
  for (const dir of ["data", "out"]) {
    const d = path.join(ROOT, dir, "media", "objects", "players", "textures", "manager");
    fs.mkdirSync(d, { recursive: true });
    PNG.write(path.join(d, `ropa_${i}.png`), img);
  }
  console.log(`ropa_${i}.png`, o.name);
});
