// Tono de piel del jugador 3D: saca los oscuros que cincuenta.js había sorteado y usa la foto sólo si la medida es muy clara
// (la luz de cada foto pesa más que la piel: en el medio de la escala la medida no sirve).
// Uso: node tools/reales/pieles.js <fotos> <caras.txt> <tonos.json> [segundos]            mide (se puede repetir: sigue donde quedó)
//      node tools/reales/pieles.js --aplicar <tonos.json> <database.sqlite> [otra.sqlite]  lo pasa a los jugadores
const fs = require("fs"), path = require("path"), { spawnSync } = require("child_process");
const OSCURA_SEGURO = 0.3; // claridad 0..1: debajo de esto, en la muestra que se miró, no hubo errores
if (process.argv[2] === "--aplicar") {
  const { DatabaseSync } = require("node:sqlite"), tonos = JSON.parse(fs.readFileSync(process.argv[3], "utf8"));
  const src = fs.readFileSync(path.join(__dirname, "fotos_bajar.js"), "utf8"); // el mismo nombre de archivo que las fotos
  const slug = new Function(src.match(/const FOLD = "[^"]*";/)[0] + src.match(/function slug\(name\) \{[\s\S]*?\n\}/)[0] + ";return slug")();
  const SORTEADA = new Set(["ARG", "URU", "CHI", "PAR", "CRO", "JPN", "KOR", "MEX", "SRB", "POL", "UKR", "TUR", "CZE", "AUT"]); // en las demás no se toca
  const nat = new Map(), limpio = (x) => x.replace(/\s+RET$/, "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase();
  for (const t of JSON.parse(fs.readFileSync(path.join(__dirname, "cincuenta.json"), "utf8"))) for (const p of t.players) nat.set(limpio(p.name), p.nat);
  for (const f of process.argv.slice(4)) {
    const db = new DatabaseSync(f), set = db.prepare("update players set skincolor = ? where id = ?");
    let n = 0;
    const plano = (x) => x.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase();
    db.exec("begin");
    for (const p of db.prepare("select p.id, p.skincolor skin, p.firstname || ' ' || p.lastname name from players p join teams t on t.id = p.team_id where t.league_id > 1").all()) {
      const l = tonos[slug(p.name.trim())], n0 = nat.get(plano(p.name.trim()));
      const skin = l < OSCURA_SEGURO ? Math.max(3, p.skin) : p.skin > 2 && SORTEADA.has(n0) && !(l < 0.42) ? p.skin - 2 : p.skin;
      if (skin !== p.skin) { set.run(skin, p.id); n++; }
    }
    db.exec("commit"); db.close();
    console.log(f, n, "jugadores");
  }
  return;
}
const [dir, caras, out, seg] = process.argv.slice(2), end = Date.now() + (+seg || 45) * 1000;
const r = fs.existsSync(out) ? JSON.parse(fs.readFileSync(out, "utf8")) : {};
let left = 0;
for (const line of fs.readFileSync(caras, "utf8").split(/\r?\n/)) {
  const [name, , , x, y, s, ok] = line.split("\t");
  if (!name || r[name] !== undefined || !+ok || !(+s > 20) || !fs.existsSync(path.join(dir, name + ".jpg"))) continue;
  if (Date.now() > end) { left++; continue; }
  // mejillas y nariz: el centro de la cara, sin pelo, barba ni fondo
  const box = `crop=${Math.round(s * 0.44)}:${Math.round(s * 0.2)}:${Math.round(+x + s * 0.28)}:${Math.round(+y + s * 0.45)}`;
  const px = spawnSync("ffmpeg", ["-v", "error", "-i", path.join(dir, name + ".jpg"), "-filter_complex", `[0]split[a][b];[a]${box},scale=1:1:flags=area[c];[b]scale=1:1:flags=area[d];[c][d]hstack`, "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"]).stdout;
  if (!px || px.length < 6) continue;
  const lum = (i) => (0.3 * px[i] + 0.59 * px[i + 1] + 0.11 * px[i + 2]) / 255;
  r[name] = +(lum(0) * (1 + 0.4 * (0.45 - lum(3)))).toFixed(3);
}
fs.writeFileSync(out, JSON.stringify(r, null, 1));
console.log("medidas", Object.keys(r).length, "quedan", left);
