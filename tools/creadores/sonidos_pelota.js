// Genera los sonidos de la pelota (pase, centro, tiro, cabezazo, control, pique) a partir de media/sounds/ballsound.wav.
// Uso: node tools/creadores/sonidos_pelota.js [carpeta de sonidos]   (por defecto data/media/sounds)
const fs = require("fs"), path = require("path");
const DIR = process.argv[2] || path.join(__dirname, "../../data/media/sounds");
const RATE = 44100;

function readWav(file) {
  const b = fs.readFileSync(file);
  let o = 12, ch = 2, data = null;
  while (o < b.length - 8) {
    const id = b.toString("ascii", o, o + 4), sz = b.readUInt32LE(o + 4);
    if (id === "fmt ") ch = b.readUInt16LE(o + 10);
    if (id === "data") data = b.subarray(o + 8, o + 8 + sz);
    o += 8 + sz + (sz & 1);
  }
  const n = data.length / (2 * ch), x = new Float32Array(n);
  for (let i = 0; i < n; i++) { let s = 0; for (let c = 0; c < ch; c++) s += data.readInt16LE((i * ch + c) * 2); x[i] = s / ch / 32768; }
  return x;
}

function writeWav(file, x) { // estéreo 16 bits, cabecera de 44 bytes (la que lee el WAVLoader del motor)
  const b = Buffer.alloc(44 + x.length * 4);
  b.write("RIFF", 0); b.writeUInt32LE(36 + x.length * 4, 4); b.write("WAVE", 8);
  b.write("fmt ", 12); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(2, 22);
  b.writeUInt32LE(RATE, 24); b.writeUInt32LE(RATE * 4, 28); b.writeUInt16LE(4, 32); b.writeUInt16LE(16, 34);
  b.write("data", 36); b.writeUInt32LE(x.length * 4, 40);
  for (let i = 0; i < x.length; i++) { const s = Math.round(Math.max(-1, Math.min(1, x[i])) * 32767); b.writeInt16LE(s, 44 + i * 4); b.writeInt16LE(s, 46 + i * 4); }
  fs.writeFileSync(file, b);
}

let seed = 1;
const rnd = () => { seed = (seed * 1103515245 + 12345) >>> 0; return seed / 4294967296 * 2 - 1; };
const len = (ms) => Math.round(ms * RATE / 1000);
const pitch = (x, f) => { const y = new Float32Array(Math.floor(x.length / f)); for (let i = 0; i < y.length; i++) { const p = i * f, k = Math.floor(p), t = p - k; y[i] = x[k] * (1 - t) + (x[k + 1] || 0) * t; } return y; };
const lowpass = (x, hz) => { const a = 1 - Math.exp(-2 * Math.PI * hz / RATE), y = new Float32Array(x.length); let s = 0; for (let i = 0; i < x.length; i++) y[i] = s += a * (x[i] - s); return y; };
const highpass = (x, hz) => { const l = lowpass(x, hz); return x.map((v, i) => v - l[i]); };
const trim = (x, ms) => { const n = Math.min(x.length, len(ms)), y = x.slice(0, n), f = len(30); for (let i = 0; i < f && i < n; i++) y[n - 1 - i] *= i / f; return y; };
const noise = (ms) => Float32Array.from({ length: len(ms) }, rnd);
const thump = (hz, ms, tau) => Float32Array.from({ length: len(ms) }, (_, i) => Math.sin(2 * Math.PI * hz * i / RATE * (1 + 0.6 * Math.exp(-i / len(15)))) * Math.exp(-i / len(tau)));
const mix = (...parts) => { // [señal, ganancia, desde ms]
  const n = Math.max(...parts.map(([x, , at = 0]) => x.length + len(at))), y = new Float32Array(n);
  for (const [x, g, at = 0] of parts) for (let i = 0; i < x.length; i++) y[i + len(at)] += x[i] * g;
  return y;
};
const env = (x, attackMs, decayMs) => x.map((v, i) => v * Math.min(1, i / len(attackMs)) * Math.exp(-Math.max(0, i - len(attackMs)) / len(decayMs)));
const peak = (x, p) => { const m = x.reduce((a, v) => Math.max(a, Math.abs(v)), 1e-9); return x.map((v) => Math.tanh(v / m * 1.2) / Math.tanh(1.2) * p); };

const ball = readWav(path.join(DIR, "ballsound.wav"));
const sounds = {
  // pase al ras: el golpe seco de siempre, un poco más brillante
  pelota_pase: peak(trim(highpass(pitch(ball, 1.06), 90), 320), 0.8),
  // centro / pase largo: golpe más grave y el aire de la pelota que se va
  pelota_centro: peak(trim(mix([pitch(ball, 0.93), 1], [env(lowpass(highpass(noise(520), 350), 1600), 90, 160), 0.22, 25]), 560), 0.85),
  // tiro: golpe con cuerpo (un bombo grave por debajo) y chasquido
  pelota_tiro: peak(trim(mix([pitch(ball, 0.95), 1], [thump(68, 260, 55), 0.75], [env(highpass(noise(25), 2500), 1, 6), 0.35]), 380), 0.95),
  // cabezazo: apagado, sin chasquido
  pelota_cabezazo: peak(trim(mix([lowpass(pitch(ball, 0.74), 850), 1], [thump(125, 200, 35), 0.6]), 300), 0.75),
  // control, pecho, rebote en un jugador: suave
  pelota_control: peak(trim(lowpass(pitch(ball, 0.9), 1700), 240), 0.55),
  // pique en el césped
  pelota_pique: peak(trim(mix([lowpass(pitch(ball, 0.8), 550), 1], [thump(90, 150, 30), 0.5]), 200), 0.5),
};
for (const [name, x] of Object.entries(sounds)) { writeWav(path.join(DIR, name + ".wav"), x); console.log(name, Math.round(x.length / RATE * 1000) + " ms"); }

// autocomprobación: lo escrito se vuelve a leer igual de largo y sin saturar
for (const name of Object.keys(sounds)) {
  const y = readWav(path.join(DIR, name + ".wav"));
  if (y.length !== sounds[name].length || y.some((v) => !(Math.abs(v) <= 1))) throw new Error("mal escrito: " + name);
}
