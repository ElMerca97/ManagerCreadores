// PNG mínimo (8 bits, RGB o RGBA, sin entrelazado) para leer y escribir texturas sin dependencias.
const fs = require("fs");
const zlib = require("zlib");

const CRC = new Int32Array(256).map((_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c; });
const crc32 = (buf) => { let c = -1; for (const b of buf) c = CRC[(c ^ b) & 255] ^ (c >>> 8); return (c ^ -1) >>> 0; };

function chunk(type, data) {
  const out = Buffer.alloc(12 + data.length);
  out.writeUInt32BE(data.length, 0);
  out.write(type, 4, "ascii");
  data.copy(out, 8);
  out.writeUInt32BE(crc32(out.subarray(4, 8 + data.length)), 8 + data.length);
  return out;
}

// img: { w, h, ch (3|4), data: Uint8Array w*h*ch }
function write(file, img) {
  const head = Buffer.alloc(13);
  head.writeUInt32BE(img.w, 0); head.writeUInt32BE(img.h, 4);
  head[8] = 8; head[9] = img.ch === 4 ? 6 : 2;
  const stride = img.w * img.ch, raw = Buffer.alloc((stride + 1) * img.h);
  for (let y = 0; y < img.h; y++) Buffer.from(img.data.buffer, img.data.byteOffset + y * stride, stride).copy(raw, y * (stride + 1) + 1);
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", head), chunk("IDAT", zlib.deflateSync(raw, { level: 9 })), chunk("IEND", Buffer.alloc(0))]));
}

function read(file) {
  const buf = fs.readFileSync(file);
  let pos = 8, w, h, type, depth, idat = [], palette = null, trns = null;
  while (pos < buf.length) {
    const len = buf.readUInt32BE(pos), t = buf.toString("ascii", pos + 4, pos + 8), d = buf.subarray(pos + 8, pos + 8 + len);
    if (t === "IHDR") { w = d.readUInt32BE(0); h = d.readUInt32BE(4); depth = d[8]; type = d[9]; if (d[12]) throw new Error("PNG entrelazado: " + file); }
    if (t === "PLTE") palette = d;
    if (t === "tRNS") trns = d;
    if (t === "IDAT") idat.push(d);
    pos += 12 + len;
  }
  if (depth !== 8) throw new Error("PNG de " + depth + " bits: " + file);
  const bpp = { 0: 1, 2: 3, 3: 1, 4: 2, 6: 4 }[type], stride = w * bpp;
  const raw = zlib.inflateSync(Buffer.concat(idat)), px = new Uint8Array(stride * h);
  for (let y = 0; y < h; y++) {
    const f = raw[y * (stride + 1)], line = raw.subarray(y * (stride + 1) + 1, (y + 1) * (stride + 1));
    for (let x = 0; x < stride; x++) {
      const a = x >= bpp ? px[y * stride + x - bpp] : 0, b = y ? px[(y - 1) * stride + x] : 0, c = x >= bpp && y ? px[(y - 1) * stride + x - bpp] : 0;
      let v = line[x];
      if (f === 1) v += a; else if (f === 2) v += b; else if (f === 3) v += (a + b) >> 1;
      else if (f === 4) { const p = a + b - c, pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c); v += pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }
      px[y * stride + x] = v & 255;
    }
  }
  const out = new Uint8Array(w * h * 4);
  for (let i = 0; i < w * h; i++) {
    if (type === 2 || type === 6) { out.set(px.subarray(i * bpp, i * bpp + 3), i * 4); out[i * 4 + 3] = type === 6 ? px[i * 4 + 3] : 255; }
    else if (type === 3) { const k = px[i]; out.set(palette.subarray(k * 3, k * 3 + 3), i * 4); out[i * 4 + 3] = trns && k < trns.length ? trns[k] : 255; }
    else { const g = px[i * bpp]; out[i * 4] = out[i * 4 + 1] = out[i * 4 + 2] = g; out[i * 4 + 3] = type === 4 ? px[i * 2 + 1] : 255; }
  }
  return { w, h, ch: 4, data: out };
}

// color promedio (0-1) de una imagen
function average(img) {
  const s = [0, 0, 0];
  for (let i = 0; i < img.w * img.h; i++) for (let k = 0; k < 3; k++) s[k] += img.data[i * 4 + k];
  return s.map((x) => x / (img.w * img.h * 255));
}

module.exports = { read, write, average };
