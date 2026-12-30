// Texturas de piso y techo de la ciudad, a partir de fotos de Poly Haven (CC0): se empareja el brillo y se fija el color medio.
//   node texturas.mjs <carpeta de fotos> <carpeta de salida>   (necesita ffmpeg)
import { execFileSync } from 'node:child_process';
import path from 'node:path';
const [IN, OUT] = process.argv.slice(2), N = 1024;
const leer = f => execFileSync('ffmpeg', ['-loglevel', 'error', '-i', path.join(IN, f + '_color.jpg'), '-vf', `scale=${N}:${N}`, '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], { maxBuffer: 1 << 26 });
const lum = (a, i) => .3 * a[i] + .59 * a[i + 1] + .11 * a[i + 2];
// color: medio buscado; k: cuánto del contraste queda; v: cuánto de la variación de color; f(x, y): multiplicador del dibujo
function hacer(nombre, foto, color, k, v, f) {
  const a = leer(foto), m = [0, 0, 0], o = Buffer.alloc(a.length); for (let i = 0; i < a.length; i++) m[i % 3] += a[i] / (N * N);
  const L = lum(m, 0);
  for (let i = 0; i < a.length; i += 3) { const l = 1 + (lum(a, i) / L - 1) * k, d = f ? f(i / 3 % N, i / 3 / N | 0) : 1; for (let j = 0; j < 3; j++) o[i + j] = Math.max(0, Math.min(255, color[j] * d * (l + (a[i + j] / m[j] - lum(a, i) / L) * v))); }
  execFileSync('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${N}x${N}`, '-i', '-', '-q:v', '3', path.join(OUT, 'c_' + nombre + '.jpg')], { input: o });
}
hacer('asfalto', 'asphalt_04', [92, 92, 94], 1.1, .3);
hacer('cemento', 'concrete_floor_02', [165, 162, 155], .45, .3);
hacer('pasto', 'leafy_grass', [88, 108, 50], 1.0, .5);
hacer('tejas', 'clay_roof_tiles_02', [172, 92, 58], .9, .6);
// vereda: 4 m = 10 baldosas de 40 cm, cada una con sus 9 vainillas y un tono apenas distinto
const B = N / 10, az = (x, y) => { const s = Math.sin(x * 127.1 + y * 311.7) * 43758.5; return s - Math.floor(s); };
hacer('vereda', 'concrete_floor_02', [172, 167, 156], .4, .3, (x, y) => {
  const bx = x / B | 0, by = y / B | 0, u = x % B, w = y % B, borde = Math.min(u, w, B - u, B - w) < 1.6 ? .66 : 1, surco = ((bx + by) % 2 ? u : w) % (B / 6) < 1.5 ? .88 : 1;
  return borde * surco * (.93 + .14 * az(bx, by));
});
