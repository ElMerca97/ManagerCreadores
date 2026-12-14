// La hinchada de los estadios (src/onthepitch/hinchada.cpp):
//  - texturas base de media/objects/stadiums/hinchada: trapo, bandera y público de cada fondo (local y visita). Los
//    estadios de Blender las usan por nombre y el juego las repinta con los colores y el escudo de cada club; acá solo
//    importan el tamaño (el juego pisa la textura del mismo tamaño) y que se vean bien en los renders de Blender.
//  - sonidos media/sounds/hinchada_*.wav (44,1 kHz estéreo, 8 s): bombo, trompetas, canto, palmas y festejo. Todo
//    sintetizado acá, con melodías propias.
// Uso: node tools/creadores/hinchada.js
const fs = require("fs");
const path = require("path");
const PNG = require("./cuerpo/png.js");

const ROOT = path.join(__dirname, "..", "..");
const DIRS = ["data", "out"];

// --- Texturas base ---
function solidImg(w, h, f) {
  const img = { w, h, ch: 4, data: Buffer.alloc(w * h * 4) };
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const c = f(x, y), i = (y * w + x) * 4; img.data[i] = c[0]; img.data[i + 1] = c[1]; img.data[i + 2] = c[2]; img.data[i + 3] = 255; }
  return img;
}
const SIDE = { local: [[30, 70, 170], [240, 240, 240]], visita: [[190, 30, 40], [240, 240, 240]] };
const crowd = PNG.read(path.join(ROOT, "data", "media", "textures", "stadium", "publico_hd.png")); // tools/creadores/grada.js
for (const dir of DIRS) {
  const out = path.join(ROOT, dir, "media", "objects", "stadiums", "hinchada");
  fs.mkdirSync(out, { recursive: true });
  for (const [side, [c1, c2]] of Object.entries(SIDE)) {
    PNG.write(path.join(out, `trapo_${side}.png`), solidImg(512, 256, (x, y) => (y < 26 || y >= 230 ? c2 : c1)));
    PNG.write(path.join(out, `bandera_${side}.png`), solidImg(256, 128, (x) => ((x >> 5) % 2 ? c2 : c1)));
    // público: publico_hd con la ropa del color del lado (del pecho para abajo), como lo pinta el juego
    const img = { w: crowd.w, h: crowd.h, ch: 4, data: Buffer.alloc(crowd.w * crowd.h * 4) };
    for (let y = 0; y < crowd.h; y++) for (let x = 0; x < crowd.w; x++) {
      const i = (y * crowd.w + x), s = i * crowd.ch, d = i * 4;
      let [r, g, b] = [crowd.data[s], crowd.data[s + 1], crowd.data[s + 2]];
      const a = crowd.ch === 4 ? crowd.data[s + 3] : 255;
      const l = (r * 0.3 + g * 0.59 + b * 0.11) / 255, seat = g > r + 10 && g > b + 10 && l < 0.3;
      if (a >= 100 && (seat || y > crowd.h * 31 / 64)) {
        const c = seat ? c1.map((v) => v * 0.35) : (Math.floor(x * 22 / crowd.w) % 3 === 1 ? c2 : c1).map((v) => v * (0.45 + l * 0.9));
        [r, g, b] = c.map((v) => Math.min(255, Math.round(v)));
      }
      img.data[d] = r; img.data[d + 1] = g; img.data[d + 2] = b; img.data[d + 3] = a;
    }
    PNG.write(path.join(out, `publico_${side}.png`), img);
  }
}
if (crowd.w !== 2048 || crowd.h !== 256) throw new Error("publico_hd.png cambió de tamaño: hinchada.cpp espera 2048 x 256");

// --- Sonidos ---
const SR = 44100, LEN = 8, N = SR * LEN;
let seed = 2027;
const rnd = () => ((seed = (seed * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff);
const noise = () => rnd() * 2 - 1;
const note = (name) => { // "A4", "C#5"
  const m = /^([A-G])(#?)(\d)$/.exec(name), base = { C: -9, D: -7, E: -5, F: -4, G: -2, A: 0, B: 2 }[m[1]];
  return 440 * Math.pow(2, (base + (m[2] ? 1 : 0) + (Number(m[3]) - 4) * 12) / 12);
};

// filtro biquad (RBJ): pasa banda, pasa bajos o pasa altos
function biquad(type, f, q) {
  const w = 2 * Math.PI * f / SR, a = Math.sin(w) / (2 * q), c = Math.cos(w);
  let b0, b1, b2;
  if (type === "bp") { b0 = a; b1 = 0; b2 = -a; } else if (type === "lp") { b0 = (1 - c) / 2; b1 = 1 - c; b2 = b0; } else { b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; }
  const a0 = 1 + a, a1 = -2 * c, a2 = 1 - a;
  let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  return (x) => { const y = (b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; };
}
const filter = (buf, f) => { for (let i = 0; i < buf.length; i++) buf[i] = f(buf[i]); return buf; };

// el eco de una cancha abierta: combs paralelos y un poco de pasa bajos
function stadium(buf, wet = 0.35) {
  const out = Float32Array.from(buf), combs = [[1557, 0.78], [1617, 0.77], [1491, 0.79], [1422, 0.8], [2205, 0.7], [3300, 0.55]];
  for (const [d, g] of combs) { const line = new Float32Array(N); for (let i = 0; i < N; i++) { line[i] = buf[i] + (i >= d ? line[i - d] * g : 0); out[i] += line[i] * wet / combs.length; } }
  return filter(out, biquad("lp", 6500, 0.7));
}
// murmullo de fondo, para que no suene a estudio
const murmullo = (level) => filter(Float32Array.from({ length: N }, noise), biquad("bp", 700, 0.6)).map((v, i) => v * level * (0.8 + 0.2 * Math.sin(i / SR * 0.7)));

const add = (dst, src, gain = 1, at = 0) => { for (let i = 0; i < src.length && at + i < N; i++) if (at + i >= 0) dst[at + i] += src[i] * gain; return dst; };

function kick() { // bombo: golpe grave con la piel que baja
  const n = Math.floor(SR * 0.5), b = new Float32Array(n);
  let ph = 0;
  for (let i = 0; i < n; i++) { const t = i / SR, f = 48 + 70 * Math.exp(-t * 18); ph += 2 * Math.PI * f / SR; b[i] = Math.sin(ph) * Math.exp(-t * 6) + noise() * 0.25 * Math.exp(-t * 60); }
  return b;
}
function snare() { // redoblante
  const n = Math.floor(SR * 0.2), b = new Float32Array(n), hp = biquad("hp", 1500, 0.7);
  for (let i = 0; i < n; i++) { const t = i / SR; b[i] = hp(noise()) * Math.exp(-t * 22) * 0.7 + Math.sin(2 * Math.PI * 190 * t) * Math.exp(-t * 30) * 0.4; }
  return b;
}
function cymbal() { // platillo de murga
  const n = Math.floor(SR * 0.9), b = new Float32Array(n), hp = biquad("hp", 5000, 0.7);
  for (let i = 0; i < n; i++) b[i] = hp(noise()) * Math.exp(-i / SR * 4.5) * 0.5;
  return b;
}
const BEAT = Math.floor(SR * 0.5); // 120 por minuto: 16 tiempos en 8 s
function drums(level = 1, fast = false) {
  const b = new Float32Array(N), k = kick(), s = snare(), c = cymbal();
  for (let beat = 0; beat < 16; beat++) {
    const at = beat * BEAT, inBar = beat % 4;
    // el bombo de la hinchada: PUM . PUM-PUM | PUM . PUM-PUM
    if (inBar === 0 || inBar === 2) add(b, k, 1.0 * level, at);
    if (inBar === 2 || inBar === 3) add(b, k, 0.8 * level, at + BEAT / 2);
    if (fast) add(b, k, 0.6 * level, at + BEAT / 2);
    for (let h = 0; h < 2; h++) add(b, s, (h ? 0.35 : 0.55) * level, at + h * BEAT / 2 + BEAT / 4);
    if (inBar === 0) add(b, c, 0.8 * level, at);
  }
  return b;
}

function brass(freq, dur, level = 1) { // trompeta: diente de sierra con brillo que abre, vibrato y un poco de aire
  const n = Math.floor(SR * dur), b = new Float32Array(n), lp = biquad("lp", 2600, 0.9);
  let ph = 0;
  for (let i = 0; i < n; i++) {
    const t = i / SR, env = Math.min(1, t / 0.035) * Math.min(1, (dur - t) / 0.05) * (0.85 + 0.15 * Math.exp(-t * 8));
    ph += freq * (1 + 0.006 * Math.sin(2 * Math.PI * 5.5 * t) * Math.min(1, t / 0.2)) / SR;
    const saw = 2 * (ph - Math.floor(ph + 0.5));
    b[i] = lp(saw * (0.6 + 0.4 * env) + noise() * 0.03) * env * level;
  }
  return b;
}
// melodías propias en Re: [nota, tiempos]
const RIFF = [["A4", .5], ["A4", .5], ["B4", .5], ["A4", .5], ["F#4", 1], ["D4", 1],
  ["E4", .5], ["E4", .5], ["F#4", .5], ["E4", .5], ["C#4", 1], ["A3", 1],
  ["A4", .5], ["A4", .5], ["B4", .5], ["C#5", .5], ["D5", 1], ["B4", 1],
  ["A4", .5], ["F#4", .5], ["E4", .5], ["C#4", .5], ["D4", 2]];
const FANFARE = [["D4", .5], ["F#4", .5], ["A4", .5], ["D5", 1.5], ["A4", .5], ["D5", 2.5],
  ["D4", .5], ["F#4", .5], ["A4", .5], ["D5", .5], ["E5", .5], ["F#5", 1.5], ["E5", .5], ["D5", 3]];
function trumpets(melody, level = 1, harmony = true) {
  const b = new Float32Array(N);
  let at = 0;
  for (const [name, beats] of melody) {
    const f = note(name), dur = beats * 0.5 - 0.04;
    for (const [mul, g, late] of [[1, 1, 0], [1.004, 0.8, 0.012], [0.997, 0.8, 0.02], ...(harmony ? [[0.7492, 0.45, 0.008]] : [])]) // tres trompetas y una más abajo
      add(b, brass(f * mul, dur, g * level), 1, Math.floor(at + late * SR));
    at += beats * BEAT;
  }
  return b;
}

// muchas voces juntas cantando una vocal: dientes de sierra desafinados, cada uno entra un poco tarde, y formantes
function voices(melody, octave, count, vowel, level = 1) {
  const F = { o: [[450, 1], [800, 0.6], [2600, 0.1]], a: [[750, 1], [1200, 0.7], [2600, 0.15]], e: [[420, 1], [1900, 0.5], [2600, 0.2]] }[vowel];
  const dry = new Float32Array(N);
  for (let v = 0; v < count; v++) {
    const det = 1 + (rnd() - 0.5) * 0.035, jit = Math.floor((rnd() - 0.3) * 0.06 * SR), vib = 4.5 + rnd() * 2, g = 0.5 + rnd() * 0.5;
    let at = 0, ph = rnd();
    for (const [name, beats] of melody) {
      if (name) {
        const f = note(name) * octave * det, n = Math.floor(beats * BEAT * 0.92);
        for (let i = 0; i < n; i++) {
          const t = i / SR, env = Math.min(1, t / 0.06) * Math.min(1, (n - i) / (0.08 * SR));
          ph += f * (1 + 0.01 * Math.sin(2 * Math.PI * vib * t)) / SR;
          const j = Math.floor(at) + jit + i;
          if (j >= 0 && j < N) dry[j] += (2 * (ph - Math.floor(ph + 0.5))) * env * g;
        }
      }
      at += beats * BEAT;
    }
  }
  const out = new Float32Array(N);
  for (const [f, g] of F) { const bp = biquad("bp", f, 4); for (let i = 0; i < N; i++) out[i] += bp(dry[i]) * g; }
  return out.map((s) => s * level / Math.sqrt(count));
}
const CHANT = [["D4", 1], ["D4", .5], ["E4", .5], ["F#4", 1], ["D4", 1], ["A4", 1.5], ["F#4", .5], ["E4", 2],
  ["E4", 1], ["E4", .5], ["F#4", .5], ["G4", 1], ["E4", 1], ["F#4", 1.5], ["E4", .5], ["D4", 2]];
const VAMOS = [["A4", .5], ["F#4", 1], [null, .5], ["A4", .5], ["F#4", 1], [null, .5]]; // va-mos . va-mos .

function claps(level = 1) { // palmas de mucha gente: tres y tres, la última más larga
  const b = new Float32Array(N), bp = biquad("bp", 1700, 0.8);
  const pattern = [0, 0.5, 1, 2, 2.5, 3]; // tiempos dentro de cada compás
  for (let bar = 0; bar < 4; bar++) for (const beat of pattern) {
    const at = Math.floor((bar * 4 + beat) * BEAT);
    for (let p = 0; p < 50; p++) {
      const start = at + Math.floor(noise() * 0.025 * SR), g = 0.3 + rnd() * 0.7;
      for (let i = 0; i < 0.05 * SR; i++) if (start + i >= 0 && start + i < N) b[start + i] += noise() * Math.exp(-i / SR * 90) * g;
    }
  }
  return filter(b, bp).map((s) => s * level * 0.25);
}

function roar(level = 1) { // el grito del gol: ruido de mucha gente que sube de golpe y se va apagando
  const b = new Float32Array(N), bp1 = biquad("bp", 550, 0.7), bp2 = biquad("bp", 1400, 1.2);
  for (let i = 0; i < N; i++) {
    const t = i / SR, env = Math.min(1, t / 0.35) * (0.55 + 0.45 * Math.exp(-t * 0.35)) * Math.min(1, (LEN - t) / 1.2);
    const x = noise();
    b[i] = (bp1(x) + bp2(x) * 0.6) * env * level;
  }
  return b;
}

function normalize(b, peak = 0.85) {
  let m = 0;
  for (const v of b) m = Math.max(m, Math.abs(v));
  // bordes suaves: el clip entra y sale sin chasquido
  const fade = Math.floor(0.4 * SR);
  return b.map((v, i) => v / (m || 1) * peak * Math.min(1, i / (0.01 * SR), (N - i) / fade));
}

function wav(file, mono) {
  const data = Buffer.alloc(N * 4);
  for (let i = 0; i < N; i++) {
    const v = Math.max(-1, Math.min(1, mono[i])), l = Math.round(v * 32767), r = Math.round(v * 0.96 * 32767); // apenas abierto
    data.writeInt16LE(l, i * 4); data.writeInt16LE(r, i * 4 + 2);
  }
  const head = Buffer.alloc(44);
  head.write("RIFF", 0); head.writeUInt32LE(36 + data.length, 4); head.write("WAVE", 8); head.write("fmt ", 12);
  head.writeUInt32LE(16, 16); head.writeUInt16LE(1, 20); head.writeUInt16LE(2, 22); head.writeUInt32LE(SR, 24);
  head.writeUInt32LE(SR * 4, 28); head.writeUInt16LE(4, 32); head.writeUInt16LE(16, 34); head.write("data", 36); head.writeUInt32LE(data.length, 40);
  for (const dir of DIRS) fs.writeFileSync(path.join(ROOT, dir, "media", "sounds", file), Buffer.concat([head, data]));
}

// cada capa entra con un volumen medio (RMS) fijo: así las voces no quedan tapadas por el bombo
const rms = (b) => Math.sqrt(b.reduce((a, v) => a + v * v, 0) / b.length) || 1;
const mix = (...parts) => { const b = new Float32Array(N); for (const [p, level] of parts) add(b, p, level / rms(p)); return b; };
const repeat = (m, times) => Array.from({ length: times }, () => m).flat();
const CLIPS = {
  bombo: () => mix([drums(1), 0.2], [murmullo(1), 0.05]),
  trompetas: () => mix([trumpets(RIFF), 0.2], [drums(1), 0.1], [murmullo(1), 0.04]),
  // canto: ya no se sintetiza; hinchada_canto*.wav son grabaciones reales (Wikimedia Commons, ver CREDITOS.txt)
  palmas: () => mix([claps(), 0.16], [voices(repeat(VAMOS, 4), 0.5, 60, "a"), 0.16], [murmullo(1), 0.05]),
  festejo: () => mix([roar(), 0.2], [trumpets(FANFARE, 1, true), 0.14], [drums(1, true), 0.08], [voices([["A4", 6], [null, 2]], 0.5, 60, "a"), 0.12]),
};
for (const [name, make] of Object.entries(CLIPS)) {
  wav(`hinchada_${name}.wav`, normalize(stadium(make())));
  console.log("sonido", name);
}
console.log("hinchada lista");
