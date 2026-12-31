// Prueba antes de publicar una versión: el juego se maneja solo (CREADORES_SCRIPT) y la CPU juega en los dos equipos.
//   1. partido rápido: menú, opciones del partido, unos segundos de juego y fin del partido
//   2. final de la Liga (tools/pruebas/torneo_final.sqlite): fin de la prórroga, tanda de penales si está empatado,
//      ceremonia de la copa y "Continuar" (el resultado tiene que quedar guardado)
// Revisa el log y que no haya crash.txt nuevo; deja capturas y logs en tools/pruebas/resultado y las partidas del jugador como estaban.
// Uso: node tools/pruebas/prueba_version.js [carpeta del juego, por defecto out/]   (unos 8 minutos; no tocar la PC mientras corre)
const fs = require("fs");
const path = require("path");
const { spawnSync } = require("child_process");

const ROOT = path.resolve(__dirname, "..", "..");
const GAME = path.resolve(process.argv[2] || path.join(ROOT, "out"));
const EXE = path.join(GAME, "ManagerCreadores.exe");
const OUT = path.join(__dirname, "resultado"); // fuera del juego: así no se cuela en el instalador
const SAVES = path.join(GAME, "saves");
const CONFIG = path.join(GAME, "prueba_version.config");
const LOG = path.join(GAME, "log.txt");
const CRASH = path.join(GAME, "crash.txt");

if (!fs.existsSync(EXE)) { console.error("No está el juego en " + EXE); process.exit(2); }
fs.mkdirSync(OUT, { recursive: true });

// las partidas del jugador, a un costado; se devuelven siempre, aunque la prueba falle
const backup = fs.mkdtempSync(path.join(GAME, "saves_copia_")) /* no en Temp: Windows borra ahí los archivos con fecha vieja */;
if (fs.existsSync(SAVES)) for (const f of fs.readdirSync(SAVES)) fs.copyFileSync(path.join(SAVES, f), path.join(backup, f));
fs.mkdirSync(SAVES, { recursive: true });
function restore() {
  for (const f of fs.readdirSync(SAVES)) fs.rmSync(path.join(SAVES, f), { force: true });
  for (const f of fs.readdirSync(backup)) fs.copyFileSync(path.join(backup, f), path.join(SAVES, f));
  fs.rmSync(backup, { recursive: true, force: true });
  fs.rmSync(CONFIG, { force: true });
}

// la configuración del jugador, en ventana (los cambios que haga el juego quedan en la copia)
fs.writeFileSync(CONFIG, fs.readFileSync(path.join(GAME, "football.config"), "utf8").replace('"context_fullscreen" "true"', '"context_fullscreen" "false"'));

const shot = (name) => "shot " + path.join(OUT, name + ".bmp");
const MENU = ["wait 9000", "key Space", "wait 2500"];
const results = [];
function check(what, ok, detail) { results.push({ what, ok }); console.log((ok ? "  OK    " : "  FALLA ") + what + (detail ? "  (" + detail + ")" : "")); }

function run(name, lines, env, seconds) {
  const script = path.join(OUT, name + ".txt");
  fs.writeFileSync(script, lines.join("\n") + "\n");
  const crashBefore = fs.existsSync(CRASH) ? fs.statSync(CRASH).mtimeMs : 0;
  console.log("\n" + name + " (hasta " + seconds + " s)");
  const r = spawnSync(EXE, [path.basename(CONFIG)], { cwd: GAME, env: { ...process.env, CREADORES_SCRIPT: script, ...env }, timeout: seconds * 1000, stdio: "ignore" });
  const log = fs.existsSync(LOG) ? fs.readFileSync(LOG, "latin1") : "";
  fs.copyFileSync(LOG, path.join(OUT, name + "_log.txt"));
  const crashed = fs.existsSync(CRASH) && fs.statSync(CRASH).mtimeMs > crashBefore;
  check("terminó solo, sin caída", !crashed && r.status === 0 && !r.error, crashed ? "ver crash.txt" : r.error ? "se pasó de tiempo" : r.status ? "salida " + r.status : "");
  return log;
}

function fixture(file) { // el resultado de la final en la partida de prueba
  const { DatabaseSync } = require("node:sqlite");
  const db = new DatabaseSync(file, { readOnly: true });
  const row = db.prepare("select hg, ag, hp, ap from torneo_partidos where stage = 2").get();
  const state = db.prepare("select state, champion from torneo").get();
  db.close();
  return { ...row, ...state };
}

try {
  // 1. partido rápido: 8 Enter llegan a "Empezar partido"
  let log = run("partido_rapido", [...MENU, ...Array(8).fill(["key Return", "wait 2200"]).flat(), shot("rapido_opciones"), "key Return", "wait 40000",
    "key Return", "wait 15000", shot("rapido_juego"), "finpartido", "wait 4000", shot("rapido_final"), "quit"], {}, 150);
  check("el partido se cargó", log.includes("Done creating match!"));
  const fps = [...log.matchAll(/GraphicsTask::FPS\]: ([\d.]+)/g)].map((m) => +m[1]).slice(-3);
  if (fps.length) console.log("  FPS al final del partido: " + fps.map((f) => f.toFixed(0)).join(", "));

  // 2. final de la Liga: la CPU juega en los dos equipos; "penales" termina la prórroga
  fs.copyFileSync(path.join(__dirname, "torneo_final.sqlite"), path.join(SAVES, "torneo.sqlite"));
  log = run("final_liga", [...MENU, "key Right", "wait 300", "key Right", "wait 600", "key Return", "wait 3000", shot("liga_hub"),
    "key Return", "wait 45000", "key Return", "wait 2500", shot("liga_opciones"), "key Return", "wait 3000", "key Return", "wait 20000", "penales", "wait 15000", shot("liga_tanda"),
    "wait 100000", shot("liga_ceremonia"), "wait 60000", shot("liga_resumen"), "key Return", "wait 5000", shot("liga_campeon"), "quit"],
    { CREADORES_TORNEO_CPU: "1" }, 330);
  const f = fixture(path.join(SAVES, "torneo.sqlite"));
  const draw = f.hg >= 0 && f.hg === f.ag;
  check("la final quedó guardada", f.hg >= 0 && f.state === 3 && f.champion >= 0, f.hg + "-" + f.ag + (draw ? " penales " + f.hp + "-" + f.ap : ""));
  if (draw) check("empate: se definió por penales en la cancha", log.includes("Shootout::penal") && f.hp >= 0 && f.hp !== f.ap);
  check("hubo ceremonia de la copa", log.includes("Ceremony::Finish"));
} finally {
  restore();
}

const failed = results.filter((r) => !r.ok).length;
console.log("\n" + (failed ? failed + " falla(s)" : "Todo bien") + ". Capturas y logs en " + OUT);
process.exit(failed ? 1 : 0);
