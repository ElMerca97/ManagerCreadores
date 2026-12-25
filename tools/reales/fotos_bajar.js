// Fotos de los jugadores de los clubes y selecciones: la imagen principal del artículo de cada uno en Wikipedia, sólo si es
// de licencia libre (Wikimedia Commons). Uso: node tools/reales/fotos_bajar.js <carpeta>   (se puede repetir: sigue donde quedó)
//   deja <carpeta>/<nombre_apellido>.jpg y <carpeta>/creditos.json (autor, licencia y archivo de cada una)
const fs = require("fs"), path = require("path");
const dir = process.argv[2];
fs.mkdirSync(dir, { recursive: true });
const teams = [...require("./reales.json"), ...require("./cincuenta.json")];
const H = { headers: { "User-Agent": "node-fetch/1.0" } }, sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function get(u) {
  for (let i = 0; i < 8; i++) {
    await sleep(500);
    let r; try { r = await fetch(u, { ...H, signal: AbortSignal.timeout(20000) }); if (r.ok) return Buffer.from(await r.arrayBuffer()); } catch (e) { await sleep(5000 * (i + 1)); continue; }
    if (r.status !== 429 && r.status < 500) return null;
    await sleep(1000 * (+r.headers.get("retry-after") || 5 * (i + 1)));
  }
  return null;
}
// el mismo nombre de archivo que busca menu/widgets/playercard.cpp
const FOLD = "aaaaaaaceeeeiiiidnooooo_ouuuuy_saaaaaaaceeeeiiiidnooooo_ouuuuy_y";
function slug(name) {
  const b = Buffer.from(name, "utf8"); let s = "";
  for (let i = 0; i < b.length; i++) {
    let c = b[i];
    if (c === 0xc3 && b[i + 1] >= 0x80 && b[i + 1] <= 0xbf) c = FOLD.charCodeAt(b[++i] - 0x80);
    const l = String.fromCharCode(c).toLowerCase();
    if (c < 128 && /[a-z0-9]/.test(l)) s += l; else if (s && !s.endsWith("_")) s += "_";
  }
  return s.replace(/_+$/, "");
}
const api = async (host, params) => { const r = await get(`https://${host}/w/api.php?format=json&formatversion=2&action=query&` + new URLSearchParams(params)); return r ? JSON.parse(r.toString("utf8")).query : null; };
const follow = (q) => { const to = {}; for (const x of [...(q.normalized || []), ...(q.redirects || [])]) to[x.from] = x.to; return (n) => { while (to[n]) n = to[n]; return n; }; };

(async () => {
  const wanted = new Map(); // artículo -> archivo de la foto
  for (let i = 0; i < teams.length; i += 10) {
    const part = teams.slice(i, i + 10), q = await api("en.wikipedia.org", { prop: "revisions", rvprop: "content", rvslots: "main", redirects: 1, titles: part.map((t) => t.wiki.replace(/_/g, " ")).join("|") });
    if (!q) { console.log("sin páginas", i); continue; }
    const at = follow(q);
    for (const t of part) {
      const p = q.pages.find((x) => x.title === at(t.wiki.replace(/_/g, " "))), text = p && p.revisions ? p.revisions[0].slots.main.content : "";
      const links = new Map();
      for (const m of text.matchAll(/\[\[([^\]|#]+)(?:\|([^\]]*))?\]\]/g)) { const shown = (m[2] || m[1]).replace(/\s*\([^)]*\)$/, "").trim(); if (!links.has(shown)) links.set(shown, m[1].trim()); }
      for (const m of text.matchAll(/\{\{sortname\|([^|}]*)\|([^|}]*)(?:\|([^|}=]*))?[^}]*\}\}/gi)) { const shown = `${m[1].trim()} ${m[2].trim()}`; if (!links.has(shown)) links.set(shown, (m[3] || "").trim() || shown); }
      let found = 0;
      for (const j of t.players) { const name = j.name.replace(/ RET$/, ""), page = links.get(j.name) || links.get(name); if (page) { wanted.set(page, slug(name)); found++; } }
      console.log(t.short, found + "/" + t.players.length);
    }
  }
  const titles = [...wanted.keys()], files = new Map(); // archivo de Commons -> foto
  for (let i = 0; i < titles.length; i += 50) {
    const q = await api("en.wikipedia.org", { prop: "pageimages|categories", piprop: "name", pilicense: "free", pilimit: 50, cllimit: "max", clcategories: "Category:Living people", redirects: 1, titles: titles.slice(i, i + 50).join("|") });
    if (!q) continue;
    const at = follow(q);
    // sólo artículos de personas: un enlace a un club o a una página de desambiguación daría otra imagen
    for (const t of titles.slice(i, i + 50)) { const p = q.pages.find((x) => x.title === at(t)); if (p && p.pageimage && p.categories) files.set("File:" + p.pageimage.replace(/_/g, " "), wanted.get(t)); }
  }
  console.log("artículos", titles.length, "con foto libre", files.size);
  const cf = path.join(dir, "creditos.json"), credits = fs.existsSync(cf) ? JSON.parse(fs.readFileSync(cf, "utf8")) : {}, names = [...files.keys()], urls = [];
  const plain = (s) => String(s || "").replace(/<[^>]*>/g, "").replace(/\s+/g, " ").trim();
  for (let i = 0; i < names.length; i += 50) {
    const q = await api("commons.wikimedia.org", { prop: "imageinfo", iiprop: "url|extmetadata", iiextmetadatafilter: "Artist|LicenseShortName", iiurlwidth: 500, titles: names.slice(i, i + 50).join("|") });
    if (!q) continue;
    for (const p of q.pages) {
      const f = files.get(p.title), info = p.imageinfo && p.imageinfo[0];
      if (!f || !info) continue;
      const m = info.extmetadata || {};
      credits[f] = { file: p.title.slice(5), license: plain((m.LicenseShortName || {}).value), artist: plain((m.Artist || {}).value).slice(0, 80) };
      urls.push([info.thumburl || info.url, f]);
    }
  }
  fs.writeFileSync(cf, JSON.stringify(credits, null, 1));
  let ok = 0, bad = 0;
  for (const [u, f] of urls) {
    const out = path.join(dir, f + ".jpg");
    if (fs.existsSync(out)) { ok++; continue; }
    const r = await get(u);
    if (!r) { bad++; continue; }
    fs.writeFileSync(out, r);
    if (++ok % 100 === 0) console.log(ok, "de", urls.length);
  }
  console.log("listo: fotos", ok, "sin bajar", bad);
})();
