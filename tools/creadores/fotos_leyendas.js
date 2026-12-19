// Fotos de las 30 leyendas de la Liga (cartas de diamante): tools/creadores/fotos/leyendas/<archivo>.jpg (fotos libres de
// Wikimedia Commons, ver creditos.json / CREDITOS.txt) -> data/ y out/media/menu/faces/<nombre_apellido>.png, 272x320 como
// las de fotos_cartas.js, con el borde difuminado. Uso: node tools/creadores/fotos_leyendas.js
const fs = require("fs");
const path = require("path");
const { execFileSync } = require("child_process");

const ROOT = path.resolve(__dirname, "..", "..");
const SRC = path.join(__dirname, "fotos", "leyendas");
const W = 272, H = 320;
// archivo -> [nombre de la cara (como playercard.cpp: nombre_apellido sin tildes), centro x de la cabeza, arriba de la
// cabeza, ancho de la cabeza]; medidas en píxeles de la foto achicada a 200 x 260 (hoja de contacto)
const L = {
  baresi: ["franco_baresi", 100, 8, 60], beckenbauer: ["franz_beckenbauer", 100, 15, 68], bobby_charlton: ["bobby_charlton", 97, 20, 50],
  buffon: ["gianluigi_buffon", 90, 12, 70], cafu: ["cafu", 100, 25, 75], cristiano_ronaldo: ["cristiano_ronaldo", 85, 10, 55],
  cruyff: ["johan_cruyff", 100, 20, 65], di_stefano: ["alfredo_di_stefano", 98, 12, 50], eusebio: ["eusebio", 90, 20, 55],
  garrincha: ["garrincha", 105, 5, 35], gerd_muller: ["gerd_muller", 90, 25, 60], henry: ["thierry_henry", 97, 10, 75],
  iniesta: ["andres_iniesta", 97, 12, 60], kaka: ["kaka", 90, 10, 60], maldini: ["paolo_maldini", 95, 20, 60],
  maradona: ["diego_maradona", 60, 25, 40], matthaus: ["lothar_matthaus", 90, 25, 55], messi: ["lionel_messi", 78, 18, 45],
  pele: ["pele", 65, 15, 55], platini: ["michel_platini", 80, 15, 70], puskas: ["ferenc_puskas", 105, 25, 45],
  roberto_carlos: ["roberto_carlos", 95, 18, 72], romario: ["romario", 105, 55, 60], ronaldinho: ["ronaldinho", 100, 8, 85],
  ronaldo_nazario: ["ronaldo_nazario", 90, 10, 75], van_basten: ["marco_van_basten", 90, 5, 75], xavi: ["xavi_hernandez", 90, 15, 65],
  yashin: ["lev_yashin", 100, 20, 60], zico: ["zico", 90, 42, 50], zidane: ["zinedine_zidane", 105, 20, 65],
};

const probe = (f) => execFileSync("ffprobe", ["-v", "error", "-show_entries", "stream=width,height", "-of", "csv=p=0", f]).toString().trim().split(",").map(Number);
const rgba = (f) => execFileSync("ffmpeg", ["-loglevel", "error", "-i", f, "-f", "rawvideo", "-pix_fmt", "rgba", "-"], { maxBuffer: 1 << 28 });
const writePng = (buf, out) => execFileSync("ffmpeg", ["-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", `${W}x${H}`, "-i", "-", out], { input: buf });

const outs = ["data", "out"].map((d) => path.join(ROOT, d, "media", "menu", "faces")).filter((d) => fs.existsSync(path.dirname(d)));
const credits = JSON.parse(fs.readFileSync(path.join(SRC, "creditos.json"), "utf8"));
const lines = ["Fotos de las leyendas (cartas de diamante de la Liga), de Wikimedia Commons:", ""];
for (const [file, [face, cx, top, headW]] of Object.entries(L)) {
  const f = path.join(SRC, file + ".jpg");
  const [sw, sh] = probe(f), px = rgba(f);
  const k = Math.min(200 / sw, 260 / sh); // de la hoja de contacto a la foto
  const cw = headW * 2.4 / k, x0 = cx / k - cw / 2, y0 = top / k - cw * 0.12, ch = cw * H / W;
  const img = Buffer.alloc(W * H * 4);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const sx = Math.floor(x0 + x * cw / W), sy = Math.floor(y0 + y * ch / H);
    if (sx < 0 || sy < 0 || sx >= sw || sy >= sh) continue;
    const i = (y * W + x) * 4;
    px.copy(img, i, (sy * sw + sx) * 4, (sy * sw + sx) * 4 + 4);
    // bordes difuminados (los costados y arriba) y abajo se funde sobre la línea del nombre, como las otras
    const e = Math.min(1, Math.min(x, W - 1 - x, y) / 40) * Math.min(1, (H - 1 - y) / (H * 0.22));
    img[i + 3] = Math.round(255 * Math.max(0, e));
  }
  for (const d of outs) writePng(img, path.join(d, face + ".png"));
  const c = credits[file];
  if (!c) throw new Error(file + ": falta en creditos.json");
  lines.push(`${face}.png: "${c.file}" — ${c.artist || "autor desconocido"} — ${c.license} — https://commons.wikimedia.org/wiki/File:${encodeURI(c.file)}`);
}
fs.writeFileSync(path.join(SRC, "CREDITOS.txt"), lines.join("\n") + "\n");
for (const d of ["data", "out"]) if (fs.existsSync(path.join(ROOT, d, "media", "menu"))) fs.copyFileSync(path.join(SRC, "CREDITOS.txt"), path.join(ROOT, d, "media", "menu", "faces", "CREDITOS_LEYENDAS.txt"));
console.log("ok", Object.keys(L).length, "leyendas");
