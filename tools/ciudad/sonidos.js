// Genera los sonidos de la calle de Ser Leyenda, sin grabaciones de nadie: media/sounds/ciudad_*.wav (mono, 22 kHz).
// Uso: node tools/ciudad/sonidos.js [carpeta de sonidos]
const fs = require("fs"), path = require("path");
const DIR = process.argv[2] || path.join(__dirname, "../../data/media/sounds"), R = 22050, PI2 = Math.PI * 2;
let seed = 7;
const rnd = () => (seed = (seed * 1103515245 + 12345) >>> 0) / 4294967296, az = (a, b) => a + (b - a) * rnd();
const nuevo = (s) => new Float32Array(Math.round(s * R));
// pone una señal en otra; lo que se pasa del final sigue en el principio, así el lazo no se corta
const poner = (y, x, s, g = 1) => { const o = Math.round(s * R); for (let i = 0; i < x.length; i++) y[(o + i) % y.length] += x[i] * g; return y; };
const onda = (dur, f) => { const y = nuevo(dur); let p = 0; for (let i = 0; i < y.length; i++) { const t = i / R, [hz, amp, forma] = f(t, t / dur); p += hz / R; const s = Math.sin(PI2 * p); y[i] = amp * (forma ? s + forma * Math.sin(PI2 * 2 * p) + forma * 0.5 * Math.sin(PI2 * 3 * p) : s); } return y; };
const bajo = (x, hz) => { const a = 1 - Math.exp(-PI2 * hz / R), y = new Float32Array(x.length); let s = 0; for (let v = 0; v < 2; v++) for (let i = 0; i < x.length; i++) y[i] = s += a * (x[i] - s); return y; }; // dos vueltas: empieza como termina
const alto = (x, hz) => { const l = bajo(x, hz); return x.map((v, i) => v - l[i]); };
const ruido = (s) => nuevo(s).map(() => rnd() * 2 - 1);
const env = (x, ataque, cae) => x.map((v, i) => v * Math.min(1, i / R / ataque) * Math.exp(-Math.max(0, i / R - ataque) / cae));
const cola = (x, s = 0.01) => { const n = Math.round(s * R); for (let i = 0; i < n; i++) x[x.length - 1 - i] *= i / n; return x; };
const suma = (...p) => { const y = new Float32Array(Math.max(...p.map(([x]) => x.length))); for (const [x, g] of p) for (let i = 0; i < x.length; i++) y[i] += x[i] * g; return y; };
const viento = (s, hz, g) => { const x = bajo(bajo(ruido(s), hz), hz); return x.map((v, i) => v * g * (0.65 + 0.35 * Math.sin(PI2 * 2 * i / x.length + 1) * Math.sin(PI2 * 3 * i / x.length))); };

const S = {};
{ // de día: brisa, ciudad de fondo, gorriones, zorzal y benteveo
  const L = 26, y = suma([viento(L, 420, 2.2), 1], [viento(L, 110, 5), 1]);
  const gorrion = () => onda(az(0.05, 0.09), (t, u) => [4200 + 1500 * Math.sin(u * 5), Math.sin(Math.PI * u)]);
  for (let k = 0; k < 16; k++) { const t = az(0, L), g = az(0.03, 0.10); for (let i = 0, n = 2 + rnd() * 4 | 0; i < n; i++) poner(y, gorrion(), t + i * az(0.12, 0.2), g); }
  for (let k = 0; k < 4; k++) { let t = az(0, L); const g = az(0.05, 0.10); for (let i = 0; i < 6; i++) { const f = az(1900, 3000), b = az(-500, 500), d = az(0.12, 0.26); poner(y, onda(d, (_, u) => [f + b * u, Math.sin(Math.PI * u) ** 0.7]), t, g); t += d + az(0.03, 0.12); } }
  for (const [t, g] of [[5.2, 0.13], [6.9, 0.10], [18.4, 0.07]]) { // bien-te-veo
    poner(y, onda(0.16, (_, u) => [2300 + 900 * u, Math.sin(Math.PI * u), 0.3]), t, g); poner(y, onda(0.12, (_, u) => [2700 + 300 * u, Math.sin(Math.PI * u), 0.3]), t + 0.24, g);
    poner(y, onda(0.42, (_, u) => [3500 - 1300 * u, Math.sin(Math.PI * u) ** 0.6, 0.3]), t + 0.42, g);
  }
  S.dia = [y, 0.5];
}
{ // de noche: grillos, alguna rana y la brisa
  const L = 20, y = viento(L, 260, 2.6);
  for (const [f, cada, g, de] of [[4350, 0.5, 0.10, 0], [4720, 0.625, 0.07, 0.2], [4050, 0.4, 0.045, 0.33], [5100, 0.8, 0.05, 0.1]])
    for (let t = 0; t < L - 0.01; t += cada) for (let i = 0; i < 3; i++) poner(y, onda(0.022, (_, u) => [f, Math.sin(Math.PI * u)]), t + de + i * 0.036, g * (0.8 + 0.4 * rnd()));
  for (let k = 0; k < 7; k++) poner(y, onda(0.18, (t, u) => [430 + 60 * Math.sin(PI2 * 28 * t), Math.sin(Math.PI * u) * (0.6 + 0.4 * Math.sin(PI2 * 28 * t)), 0.6]), az(0, L), 0.05);
  S.noche = [y, 0.42];
}
{ // motor en marcha: 2 s con ciclos enteros, para que el lazo no se note
  const y = nuevo(2), arm = [[1, 0.5], [2, 1], [3, 0.35], [4, 0.75], [6, 0.4], [8, 0.22], [10, 0.12]];
  for (let i = 0; i < y.length; i++) { const t = i / R; for (const [n, g] of arm) y[i] += g * Math.sin(PI2 * 32 * n * t + n * n + 0.35 * Math.sin(PI2 * 16 * t)); y[i] *= 1 + 0.15 * Math.sin(PI2 * 8 * t); }
  S.motor = [suma([bajo(y, 900), 1], [bajo(alto(ruido(2), 200), 1100), 1.6]), 0.8];
}
{ const y = nuevo(2); for (let i = 0; i < y.length; i++) { const t = i / R; y[i] = Math.sin(PI2 * 220 * t) + 0.5 * Math.sin(PI2 * 440 * t + 0.4 * Math.sin(PI2 * 5 * t)) + 0.35 * Math.sin(PI2 * 1320 * t); } S.electrico = [suma([y, 1], [bajo(ruido(2), 500), 2]), 0.6]; }
{ const L = 6, y = suma([bajo(alto(ruido(L), 180), 900), 1], [bajo(ruido(L), 140), 2.4]); for (let i = 0; i < y.length; i++) y[i] += 0.10 * Math.sin(PI2 * 74 * i / R) + 0.06 * Math.sin(PI2 * 148 * i / R); S.transito = [y, 0.7]; }
{ // cuerda de candombe: chico, repique y piano, con la madera marcando la clave; cuatro compases a 116
  const paso = 60 / 116 / 4, y = nuevo(paso * 64);
  const parche = (f, cae, golpe) => suma([onda(cae * 5, (t) => [f * (1 + 0.5 * Math.exp(-t / 0.012)), Math.exp(-t / cae), 0.25]), 1], [env(bajo(alto(ruido(0.05), 500), 3500), 0.0008, 0.008), golpe]);
  const chico = parche(330, 0.045, 0.9), chicoMano = parche(290, 0.03, 0.4), rep = parche(235, 0.07, 0.9), repMano = parche(205, 0.05, 0.4), piano = parche(88, 0.16, 0.5), pianoMano = parche(76, 0.11, 0.25), madera = suma([onda(0.05, (t) => [1150, Math.exp(-t / 0.010)]), 1], [onda(0.05, (t) => [2300, Math.exp(-t / 0.006)]), 0.5]);
  for (let c = 0; c < 4; c++) for (let n = 0; n < 16; n++) {
    const t = (c * 16 + n) * paso + az(0, 0.006), i = n % 4, v = az(0.85, 1.05);
    if (i) poner(y, i === 1 ? chicoMano : chico, t, (i === 1 ? 0.35 : 0.5) * v);
    if ([0, 3, 6, 10, 12].includes(n)) poner(y, madera, t, 0.35 * v);
    if ([0, 3, 4, 7, 10, 12, 14].includes(n)) poner(y, n % 3 ? rep : repMano, t, 0.55 * v);
    if ([c % 2 ? 15 : 13].includes(n)) poner(y, rep, t, 0.6 * v);
    if ([0, 3, 6, 8, 11, 12].includes(n)) poner(y, n === 0 || n === 8 ? pianoMano : piano, t, 0.95 * v);
  }
  S.tambores = [y, 0.8];
}
for (const [n, f] of [[1, 1], [2, 0.9]]) S["paso" + n] = [cola(suma([env(bajo(ruido(0.13), 700 * f), 0.002, 0.018), 2.2], [poner(nuevo(0.13), env(bajo(alto(ruido(0.07), 600), 2600 * f), 0.003, 0.013), 0.045), 1], [onda(0.13, (t) => [82 * f, Math.exp(-t / 0.02)]), 0.5])), 0.7];
const bocina = (a, b, s) => { const y = nuevo(s); for (let i = 0; i < y.length; i++) { const t = i / R; for (const f of [a, b]) for (let n = 1; n < 8; n += 1) y[i] += Math.sin(PI2 * f * n * t) / n ** 0.8; y[i] *= Math.min(1, t / 0.015, (s - t) / 0.04); } return y; };
S.bocina = [bocina(415, 523, 0.5), 0.7];
{ const y = nuevo(0.75); poner(y, bocina(370, 466, 0.16), 0); poner(y, bocina(370, 466, 0.42), 0.26); S.bocina2 = [bajo(y, 2500), 0.7]; }
{ const y = nuevo(1.5), guau = (f) => env(bajo(suma([onda(0.2, (t, u) => [f * (1.35 - 0.6 * u), 1, 0.8]), 1], [alto(ruido(0.2), 500), 0.35]), 1500), 0.012, 0.055); for (const [t, f, g] of [[0, 470, 1], [0.34, 450, 0.9], [0.95, 480, 0.75]]) poner(y, guau(f), t, g); S.perro = [cola(bajo(y, 1800), 0.05), 0.7]; }
{ const y = nuevo(4.5); for (const [r, g, c] of [[0.5, 0.6, 2.2], [1, 1, 1.5], [1.19, 0.65, 1.1], [1.5, 0.4, 0.9], [2, 0.6, 0.7], [2.51, 0.3, 0.45], [3.01, 0.25, 0.3], [4.1, 0.15, 0.15]]) for (let i = 0; i < y.length; i++) y[i] += g * Math.sin(PI2 * 392 * r * i / R) * Math.exp(-i / R / c) * Math.min(1, i / 40); S.campana = [cola(y, 0.3), 0.75]; }

for (const [n, [x, pico]] of Object.entries(S)) {
  const m = x.reduce((a, v) => Math.max(a, Math.abs(v)), 1e-9), b = Buffer.alloc(44 + x.length * 2);
  b.write("RIFF", 0); b.writeUInt32LE(36 + x.length * 2, 4); b.write("WAVEfmt ", 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22);
  b.writeUInt32LE(R, 24); b.writeUInt32LE(R * 2, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write("data", 36); b.writeUInt32LE(x.length * 2, 40);
  for (let i = 0; i < x.length; i++) { if (!Number.isFinite(x[i])) throw new Error("señal rota: " + n); b.writeInt16LE(Math.round(x[i] / m * pico * 32767), 44 + i * 2); }
  fs.writeFileSync(path.join(DIR, `ciudad_${n}.wav`), b);
  // los lazos: el salto entre el final y el principio no puede ser mayor que los de adentro
  const salto = Math.abs(x[0] - x[x.length - 1]) / m; let peor = 0; for (let i = 1; i < x.length; i++) peor = Math.max(peor, Math.abs(x[i] - x[i - 1]) / m);
  if (["dia", "noche", "motor", "electrico", "transito", "tambores"].includes(n) && salto > peor * 1.05) throw new Error(`el lazo ${n} hace clic: ${salto.toFixed(3)}`);
  console.log(`ciudad_${n}`, (x.length / R).toFixed(2) + " s", (b.length / 1024 | 0) + " KB");
}
