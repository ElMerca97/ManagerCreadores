// Camisetas reales de la liga "Reales": salen de los dibujos de la equipación de cada club en Wikipedia
// (Kit_body_*, Kit_left_arm_*, Kit_shorts_*, Kit_socks_*: un dibujo con transparencia sobre el color de base).
// El cuerpo (38 x 59 px) se estira sobre el torso del atlas (frente y espalda); mangas, pantalón y medias van con
// su color dominante y el del puño / la banda de las medias. La silueta es la de una camiseta original del juego.
//
// Uso: node tools/reales/camisetas.js tools/reales/camisetas_wiki   (los dibujos, en RGBA de 8 bits) [--muestra archivo.png]
//   los dibujos se bajan con kitinfo.json (colores de base y nombres, del infobox de cada club) a <carpeta>/Kit_<parte>_<patrón>.png
const fs = require("fs"), path = require("path"), PNG = require("../creadores/cuerpo/png");
const ROOT = path.resolve(__dirname, "../..");
const IMG = "databases/default/images_teams";
const [dir] = process.argv.slice(2);
const mi = process.argv.indexOf("--muestra"), muestra = mi > 0 ? process.argv[mi + 1] : null;
const kitinfo = JSON.parse(fs.readFileSync(path.join(__dirname, "kitinfo.json"), "utf8"));
const mask = PNG.read(path.join(ROOT, "data", IMG, "eredivisie", "afcajax_kit_01.png")); // 1024 x 1024, la silueta en el alfa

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
function dominant(l, x0, y0, x1, y1, skip) {
  const count = new Map();
  for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) {
    if (l.out && l.out.at(x, y)) continue;
    const c = px(l, x, y), k = c.join(",");
    if (skip && Math.abs(c[0] - skip[0]) + Math.abs(c[1] - skip[1]) + Math.abs(c[2] - skip[2]) < 40) continue;
    count.set(k, (count.get(k) || 0) + 1);
  }
  let best = null, n = 0;
  for (const [k, v] of count) if (v > n) { best = k; n = v; }
  return best ? best.split(",").map(Number) : null;
}
const far = (a, b) => Math.abs(a[0] - b[0]) + Math.abs(a[1] - b[1]) + Math.abs(a[2] - b[2]) > 90;

function kit(info, n) {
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
  const neckY = (x) => { let y = 0; while (y < body.h - 1 && body.out.at(x, y)) y++; return y; };
  const collar = [px(body, 19, neckY(19)), px(body, 14, neckY(14))].find((c) => far(c, bodyC)) || (far(shortC, bodyC) ? shortC : sleeve);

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
        const bx = Math.round((back ? 1 - u : u) * (body.w - 1));
        let by = Math.round(Math.max(0, v) * (body.h - 1));
        while (by < body.h - 1 && body.out.at(bx, by)) by++;
        c = px(body, bx, by);
      }
    } else if (y < 580) c = shortC;
    else c = sockTop && y >= 585 && y < 625 ? sockTop : sockC;
    // cuello: la tira que sigue el borde del cuello del modelo (como tools/creadores/kits_lisas.js)
    if (y < 60 && NECK.some((nk) => nk.slice(1).some((b, k) => seg([x, y], nk[k], b) < 12))) c = collar;
    out.data.set(c, i);
    out.data[i + 3] = a;
  }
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
    const k = kit(info, n);
    if (k.missing) { console.log("falta algún dibujo, queda la anterior:", s, n); continue; }
    for (const base of ["data", "out"]) PNG.write(path.join(ROOT, base, IMG, "reales", s, `${s}_kit_0${n}.png`), k.img);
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
