// Créditos de las fotos de fotos_cartas.js (lo piden sus licencias) -> data/media/menu/faces/CREDITOS_JUGADORES.txt
// Uso: node tools/reales/fotos_creditos.js <carpeta de fotos>
const fs = require("fs"), path = require("path");
const OUT = path.join(__dirname, "../../data/media/menu/faces");
const all = JSON.parse(fs.readFileSync(path.join(process.argv[2], "creditos.json"), "utf8"));
const used = Object.keys(all).filter((k) => fs.existsSync(path.join(OUT, k + ".png"))).sort();
const bad = used.filter((k) => !all[k].license);
fs.writeFileSync(path.join(OUT, "CREDITOS_JUGADORES.txt"), ["Fotos de los jugadores, de Wikimedia Commons (https://commons.wikimedia.org/wiki/File:<archivo>).", "Recortadas a la cabeza y achicadas; se comparten con la misma licencia que el original.", "",
  ...used.map((k) => `${k}: ${all[k].file} — ${all[k].artist || "autor sin nombrar"} — ${all[k].license || "ver la página"}`), ""].join("\n"));
console.log("fotos con crédito", used.length, "sin licencia anotada", bad.length);
