// Camisetas reales de la liga "Reales": salen de los dibujos de la equipación de cada club en Wikipedia
// (Kit_body_*, Kit_left_arm_*, Kit_shorts_*, Kit_socks_*: un dibujo con transparencia sobre el color de base).
// El cuerpo (38 x 59 px) se estira sobre el torso del atlas (frente y espalda); mangas, pantalón y medias van con
// su color dominante y el del puño / la banda de las medias. La silueta es la de una camiseta original del juego.
// El dibujo se agranda con contornos lisos (Scale2x) y lleva el escudo del equipo en el pecho (tools/reales/escudos).
//
// Uso: node tools/reales/camisetas.js tools/reales/camisetas_wiki   (los dibujos, en RGBA de 8 bits) [--muestra archivo.png]
//   los dibujos se bajan con kitinfo.json (colores de base y nombres, del infobox de cada club) a <carpeta>/Kit_<parte>_<patrón>.png
const fs = require("fs"), path = require("path"), PNG = require("../creadores/cuerpo/png"), { encajar, borde } = require("./escudos.js");
const ROOT = path.resolve(__dirname, "../..");
const IMG = "databases/default/images_teams";
const [dir] = process.argv.slice(2);
const nuevos = process.argv.includes("--cincuenta"); // los 50 de cincuenta.json en vez de los 20 de kitinfo.json
const mi = process.argv.indexOf("--muestra"), muestra = mi > 0 ? process.argv[mi + 1] : null;
const kitinfo = nuevos ? Object.fromEntries(require("./cincuenta.json").map((t) => {
  const [c1, c2] = [t.c1.slice(1), t.c2.slice(1)], base = {};
  for (const [n, c] of [[1, c1], [2, c2]]) for (const k of ["body", "leftarm", "rightarm", "shorts", "socks"]) base[k + n] = c; // lo que el infobox no diga, en los colores del equipo
  const ok = Object.fromEntries(Object.entries(t.kit).filter(([k, v]) => v && (k.startsWith("pattern") || /^[0-9a-f]{6}$/i.test(v))));
  return [t.short, { ...base, ...ok }];
})) : JSON.parse(fs.readFileSync(path.join(__dirname, "kitinfo.json"), "utf8"));
const mask = PNG.read(path.join(ROOT, "data", IMG, "creadores", "antigiles", "antigiles_kit_01.png")); // 1024 x 1024, la silueta en el alfa

// los dibujos traen pintado de blanco lo que queda fuera de la prenda (el contorno de Wikipedia): es afuera el
// píxel blanco y opaco en casi todos los clubes (un píxel blanco de un solo club es tela: las rayas del Atlético)
const OUTSIDE = {};
for (const part of Object.keys({ b: 1, la: 1, sh: 1, so: 1 })) {
  const files = fs.readdirSync(dir).filter((f) => f.startsWith(`Kit_${{ b: "body", la: "left_arm", sh: "shorts", so: "socks" }[part]}_`));
  let acc = null, w = 0, h = 0;
  for (const file of files) {
    const im = PNG.read(path.join(dir, file));
    if (!acc) { w = im.w; h = im.h; acc = new Float32Array(w * h); }
    if (im.w !== w || im.h !== h) continue;
    for (let i = 0; i < w * h; i++) if (im.data[i * 4 + 3] > 200 && im.data[i * 4] > 245 && im.data[i * 4 + 1] > 245 && im.data[i * 4 + 2] > 245) acc[i]++;
  }
  OUTSIDE[part] = acc ? { w, h, at: (x, y) => x < 0 || y < 0 || x >= w || y >= h || acc[y * w + x] >= files.length * 0.8 } : { at: () => false };
}

const hex = (h) => [parseInt(h.slice(0, 2), 16), parseInt(h.slice(2, 4), 16), parseInt(h.slice(4, 6), 16)];
const PART = { b: "body", la: "left_arm", ra: "right_arm", sh: "shorts", so: "socks" };

// dibujo de Wikipedia pintado sobre su color de base; si no hay dibujo, el color liso
function layer(info, part, n, w, h) {
  const base = hex(info[(part === "b" ? "body" : part === "la" ? "leftarm" : part === "ra" ? "rightarm" : part === "sh" ? "shorts" : "socks") + n] || "FFFFFF");
  const pat = info["pattern_" + part + n];
  const file = pat && path.join(dir, `Kit_${PART[part]}${pat}.png`);
  const img = file && fs.existsSync(file) ? PNG.read(file) : null;
  const W = img ? img.w : w, H = img ? img.h : h, out = new Uint8Array(W * H * 3);
  for (let i = 0; i < W * H; i++) {
    const a = img ? img.data[i * 4 + 3] / 255 : 0;
    for (let c = 0; c < 3; c++) out[i * 3 + c] = Math.round(base[c] * (1 - a) + (img ? img.data[i * 4 + c] : 0) * a);
  }
  return { w: W, h: H, data: out, base, missing: !!pat && !img, out: OUTSIDE[part === "ra" ? "la" : part] };
}
const px = (l, x, y) => { x = Math.max(0, Math.min(l.w - 1, Math.round(x))); y = Math.max(0, Math.min(l.h - 1, Math.round(y))); return [...l.data.subarray((y * l.w + x) * 3, (y * l.w + x) * 3 + 3)]; };
// color más repetido de una zona (los dibujos son de pocos colores planos)
// con skip se busca un detalle (puño, banda de la media): el negro es el contorno del dibujo y unos pocos píxeles, ruido
function dominant(l, x0, y0, x1, y1, skip) {
  const count = new Map();
  for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) {
    if (l.out && l.out.at(x, y)) continue;
    const c = px(l, x, y), k = c.join(",");
    if (skip && c.every((v) => v < 40)) continue;
    if (skip && Math.abs(c[0] - skip[0]) + Math.abs(c[1] - skip[1]) + Math.abs(c[2] - skip[2]) < 40) continue;
    count.set(k, (count.get(k) || 0) + 1);
  }
  let best = null, n = 0;
  for (const [k, v] of count) if (v > n) { best = k; n = v; }
  return best && !(skip && n < 8) ? best.split(",").map(Number) : null;
}
const far = (a, b) => Math.abs(a[0] - b[0]) + Math.abs(a[1] - b[1]) + Math.abs(a[2] - b[2]) > 90;

// lo que no es tela en el dibujo del cuerpo: el fondo blanco (arriba y el hueco del cuello) y la línea negra del contorno
function contorno(body) {
  const { w, h } = body, m = new Uint8Array(w * h), cola = [];
  const es = (x, y, blanco) => px(body, x, y).every((c) => (blanco ? c > 245 : c < 40));
  for (let x = 0; x < w; x++) for (let y = 0; y < 5; y++) { m[y * w + x] = 1; cola.push([x, y]); }
  for (let c; (c = cola.pop());) for (const [i, j] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
    const x = c[0] + i, y = c[1] + j;
    if (x >= 9 && x <= 28 && y >= 0 && y < 14 && !m[y * w + x] && es(x, y, true)) { m[y * w + x] = 1; cola.push([x, y]); }
  }
  const fondo = Uint8Array.from(m);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    if (!es(x, y, false)) continue;
    let toca = y === h - 1;
    for (let j = -1; j <= 1; j++) for (let i = -1; i <= 1; i++) if (y + j >= 0 && y + j < h && x + i >= 0 && x + i < w && fondo[(y + j) * w + x + i]) toca = true;
    if (toca) m[y * w + x] = 1;
  }
  return m;
}
// el cuerpo sin huecos (lo de afuera toma la tela de abajo), agrandado 8 veces con Scale2x: diagonales lisas, no escalones
function agrandar(body, espalda) {
  const H = body.h, ARRIBA = 5; // filas de fondo sobre los hombros: sin ellas el escote cae donde lo tiene el modelo
  let w = body.w, h = H - ARRIBA - 1, p = new Int32Array(w * h);
  for (let x = 0; x < w; x++) for (let y = 0; y < h; y++) {
    let by = y + ARRIBA;
    while (by < H - 1 && body.fuera[by * w + x]) by++;
    while (by > 0 && body.fuera[by * w + x]) by--; // la línea de abajo toma la tela de arriba
    const c = px(body, x, by);
    p[y * w + x] = (c[0] << 16) | (c[1] << 8) | c[2];
  }
  if (espalda) { // la marca del fabricante sólo va adelante: si el resto del pecho es simétrico, se tapa con el otro lado
    let distintos = 0;
    for (let y = 3; y < 19; y++) for (let x = 0; x < 19; x++) if (lejos(p[y * w + x], p[y * w + w - 1 - x])) distintos++;
    if (distintos < 16 * 19 * 0.2) for (let y = 3; y < 19; y++) for (let x = 0; x < 19; x++) p[y * w + x] = p[y * w + w - 1 - x];
  }
  for (let k = 0; k < 3; k++) {
    const q = new Int32Array(w * h * 4), at = (x, y) => p[Math.max(0, Math.min(h - 1, y)) * w + Math.max(0, Math.min(w - 1, x))], eq = (a, b) => !lejos(a, b);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
      const e = at(x, y), b = at(x, y - 1), d = at(x - 1, y), f = at(x + 1, y), g = at(x, y + 1), o = (y * 4 * w) + x * 2, borde = !eq(b, g) && !eq(d, f);
      q[o] = borde && eq(d, b) ? d : e;
      q[o + 1] = borde && eq(b, f) ? f : e;
      q[o + 2 * w] = borde && eq(d, g) ? d : e;
      q[o + 2 * w + 1] = borde && eq(g, f) ? f : e;
    }
    p = q; w *= 2; h *= 2;
  }
  return (u, v) => { // bilineal
    const fx = Math.max(0, Math.min(w - 1.001, u * w - 0.5)), fy = Math.max(0, Math.min(h - 1.001, v * h - 0.5)), x = Math.floor(fx), y = Math.floor(fy), a = fx - x, b = fy - y;
    const m = [[p[y * w + x], (1 - a) * (1 - b)], [p[y * w + x + 1], a * (1 - b)], [p[(y + 1) * w + x], (1 - a) * b], [p[(y + 1) * w + x + 1], a * b]];
    return [16, 8, 0].map((s) => Math.round(m.reduce((t, [c, k]) => t + ((c >> s) & 255) * k, 0)));
  };
}
const lejos = (a, b) => Math.abs((a >> 16) - (b >> 16)) + Math.abs(((a >> 8) & 255) - ((b >> 8) & 255)) + Math.abs((a & 255) - (b & 255)) > 24;

const ESCUDO = { lado: 58, x: 286, y: 94 }; // en el atlas: el pecho a la izquierda del jugador, a la altura de la marca
function coser(out, s) {
  const file = (n) => path.join(__dirname, "escudos", n + ".png");
  if (!fs.existsSync(file(s))) return console.log("sin escudo", s);
  const { lado, x: ox, y: oy } = ESCUDO, doble = fs.existsSync(file(s + "_original"));
  let luz = 0; // la tela debajo del escudo
  for (let y = 0; y < lado; y++) for (let x = 0; x < lado; x++) { const i = ((oy + y) * out.w + ox + x) * 4; luz += (out.data[i] * 0.3 + out.data[i + 1] * 0.59 + out.data[i + 2] * 0.11) / (lado * lado); }
  const e = encajar(PNG.read(file(doble && luz > 90 ? s + "_original" : s)), lado, doble ? 3 : 0);
  if (doble && luz > 90 && luz < 200) borde(e, 3); // a rayas no se lee ni oscuro ni blanco
  for (let y = 0; y < lado; y++) for (let x = 0; x < lado; x++) {
    const k = (y * lado + x) * 4, i = ((oy + y) * out.w + ox + x) * 4, a = e.data[k + 3] / 255;
    if (a && out.data[i + 3]) for (let c = 0; c < 3; c++) out.data[i + c] = Math.round(out.data[i + c] * (1 - a) + e.data[k + c] * a);
  }
}

function kit(info, n, s) {
  const body = layer(info, "b", n, 38, 59), arm = layer(info, "la", n, 31, 59), shorts = layer(info, "sh", n, 100, 36), socks = layer(info, "so", n, 100, 36);
  const missing = [body, arm, shorts, socks].some((l) => l.missing);
  // manga: el color de la parte de arriba del dibujo del brazo; puño: otro color en su borde de abajo, si lo hay
  let minX = arm.w;
  for (let y = 0; y < arm.h; y++) for (let x = 0; x < arm.w; x++) if (!arm.out.at(x, y)) minX = Math.min(minX, x);
  const sleeve = dominant(arm, minX + 6, 0, arm.w, arm.h) || arm.base;
  const cuff = dominant(arm, minX, 0, minX + 5, arm.h, sleeve);
  const shortC = dominant(shorts, 0, 0, shorts.w, shorts.h) || shorts.base;
  const sockC = dominant(socks, 0, Math.round(socks.h * 0.4), socks.w, socks.h) || socks.base;
  const sockTop = dominant(socks, 0, 0, socks.w, Math.round(socks.h * 0.35), sockC);
  const bodyC = dominant(body, 0, Math.round(body.h * 0.3), body.w, body.h) || body.base;
  body.fuera = contorno(body);
  const neckY = (x) => { let y = 0; while (y < body.h - 1 && body.fuera[y * body.w + x]) y++; return y; };
  const collar = [px(body, 19, neckY(19)), px(body, 14, neckY(14))].find((c) => far(c, bodyC)) || (far(shortC, bodyC) ? shortC : sleeve);

  const tela = [agrandar(body, false), agrandar(body, true)];
  const S = 1024, out = { w: S, h: S, ch: 4, data: new Uint8Array(S * S * 4) };
  for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) {
    const i = (y * S + x) * 4, a = mask.data[i + 3];
    if (!a) continue;
    let c;
    if (y < 420) {
      const back = x >= 512, lx = back ? x - 512 : x; // cada panel: x 0-512
      const isSleeve = y < 176 && (lx < 112 || lx > 400);
      if (isSleeve) c = cuff && (lx < 18 || lx > 494) ? cuff : sleeve;
      else {
        // torso: el dibujo estirado; la espalda es el frente en espejo
        const u = (lx - 112) / (400 - 112), v = (y - 7) / (411 - 7);
        c = tela[+back](back ? 1 - u : u, Math.max(0, v));
      }
    } else if (y < 580) c = shortC;
    else c = sockTop && y >= 585 && y < 625 ? sockTop : sockC;
    // cuello: la tira que sigue el borde del cuello del modelo (como tools/creadores/kits_lisas.js)
    if (y < 60 && NECK.some((nk) => nk.slice(1).some((b, k) => seg([x, y], nk[k], b) < 12))) c = collar;
    out.data.set(c, i);
    out.data[i + 3] = a;
  }
  coser(out, s);
  return { img: out, missing, preview: [body, arm, shorts, socks] };
}
const NECK = [[[218, 7], [228, 26], [256, 44], [284, 26], [294, 7]], [[731, 7], [753, 13], [783, 13], [805, 7]]];
function seg(p, a, b) {
  const dx = b[0] - a[0], dy = b[1] - a[1], t = Math.max(0, Math.min(1, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / (dx * dx + dy * dy)));
  return Math.hypot(p[0] - a[0] - t * dx, p[1] - a[1] - t * dy);
}

const sheet = [];
for (const [short, info] of Object.entries(kitinfo)) {
  const s = short.toLowerCase();
  for (const n of [1, 2]) {
    const k = kit(info, n, s);
    if (k.missing && !nuevos) { console.log("falta algún dibujo, queda la anterior:", s, n); continue; }
    for (const base of ["data", "out"]) { fs.mkdirSync(path.join(ROOT, base, IMG, "reales", s), { recursive: true }); PNG.write(path.join(ROOT, base, IMG, "reales", s, `${s}_kit_0${n}.png`), k.img); }
    sheet.push(k.img);
  }
  console.log("camisetas", s);
}
// muestra: el frente de cada camiseta (atlas x 0-512, y 0-600) en una grilla de 8 columnas, a 1/4
if (muestra && sheet.length) {
  const cw = 128, ch = 150, cols = 8, rows = Math.ceil(sheet.length / cols), m = { w: cw * cols, h: ch * rows, ch: 3, data: new Uint8Array(cw * cols * ch * rows * 3).fill(60) };
  sheet.forEach((img, k) => {
    const ox = (k % cols) * cw, oy = Math.floor(k / cols) * ch;
    for (let y = 0; y < ch; y++) for (let x = 0; x < cw; x++) {
      const i = ((y * 4) * 1024 + x * 4) * 4;
      if (img.data[i + 3] > 0) m.data.set(img.data.subarray(i, i + 3), ((oy + y) * m.w + ox + x) * 3);
    }
  });
  PNG.write(muestra, m);
}
