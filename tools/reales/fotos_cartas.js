// Fotos bajadas con fotos_bajar.js -> data/media/menu/faces/<nombre_apellido>.png (150x176, cabeza y hombros, bordes fundidos).
// Uso: node tools/reales/fotos_cartas.js <carpeta de fotos> <caras.txt> [segundos]   (se puede repetir: sigue donde quedó)
//   caras.txt: por línea "nombre ancho alto x y tamaño" de la cara (separado por tabuladores), ver tools/reales/caras.ps1
const fs = require("fs"), path = require("path"), { execFile, execFileSync } = require("child_process");
const PNG = require("../creadores/cuerpo/png");
const [dir, facesFile, limit] = process.argv.slice(2), W = 150, H = 176;
const OUT = path.join(__dirname, "../../data/media/menu/faces");
const mask = { w: W, h: H, ch: 3, data: new Uint8Array(W * H * 3) };
for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) mask.data.fill(Math.round(255 * Math.min(1, Math.min(x, W - 1 - x, y) / 22) * Math.min(1, (H - 1 - y) / (H * 0.22))), (y * W + x) * 3, (y * W + x) * 3 + 3);
const maskFile = path.join(dir, "mascara.png");
PNG.write(maskFile, mask);
const todo = fs.readFileSync(facesFile, "utf8").split(/\r?\n/).map((l) => l.split("\t")).filter((l) => +l[5] >= 36 && !fs.existsSync(path.join(OUT, l[0] + ".png"))); // cara chica: saldría borrosa
const end = Date.now() + (+limit || 55) * 1000;
let done = 0;
const one = ([name, w, h, x, y, size]) => new Promise((ok) => {
  [w, h, x, y, size] = [w, h, x, y, size].map(Number);
  const cw = Math.round(size * 2.55), ch = Math.round(cw * H / W), x0 = Math.round(x + size / 2 - cw / 2), y0 = Math.round(y - size * 0.62);
  // la foto con margen negro transparente para que el recorte pueda salirse
  const pad = cw, f = `[0]format=rgba,pad=${w + 2 * pad}:${h + 2 * pad}:${pad}:${pad}:color=black@0,crop=${cw}:${ch}:${x0 + pad}:${Math.max(0, y0 + pad)},scale=${W}:${H}:flags=lanczos,split[a][b];[b]alphaextract[ba];[1]format=gray[m];[ba][m]blend=all_mode=multiply[al];[a][al]alphamerge`;
  execFile("ffmpeg", ["-y", "-loglevel", "error", "-i", path.join(dir, name + ".jpg"), "-i", maskFile, "-filter_complex", f, "-frames:v", "1", path.join(OUT, name + ".png")], (e) => { if (e) console.log("mal", name, String(e.message).slice(-200)); else done++; ok(); });
});
Promise.all([0, 1, 2].map(async () => { while (todo.length && Date.now() < end) await one(todo.shift()); })).then(() => console.log("hechas", done, "quedan", todo.length));
