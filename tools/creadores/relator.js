// Voz del relator: media/sounds/relator/*.wav (22,05 kHz mono), generada con la voz neuronal es-UY-MateoNeural de Microsoft
// (lectura en voz alta de Edge, paquete npm msedge-tts; hace falta internet). Frases por evento (<evento>_<n>.wav), nombres
// de equipos (equipo_<id>.wav) y de jugadores (jugador_<id>.wav, apodo o apellido) de databases/default. El juego las
// encadena (onthepitch/relator.cpp).
// Uso: RELATOR_EDGETTS=<carpeta node_modules/msedge-tts> node tools/creadores/relator.js   (escribe en data/ y out/)
// Para reemplazar la voz por grabaciones propias: mismo nombre de archivo, wav PCM 16 bits (cualquier frecuencia).
const fs = require("fs");
const path = require("path");
const os = require("os");
const { spawnSync } = require("child_process");
const { DatabaseSync } = require("node:sqlite");

const ROOT = path.join(__dirname, "..", "..");
const EDGETTS = process.env.RELATOR_EDGETTS;
if (!EDGETTS) { console.error("falta RELATOR_EDGETTS"); process.exit(1); }
const { MsEdgeTTS, OUTPUT_FORMAT } = require(EDGETTS);
const VOZ = process.env.RELATOR_VOZ || "es-UY-MateoNeural";

// excitado: más rápido, más variación y un poco más agudo
const FRASES = {
  bienvenida: ["¡Muy buenas tardes, amigos! Bienvenidos a una nueva transmisión del fútbol de Creadores.",
               "¡Hola a todos! Les damos la bienvenida a este partidazo.",
               "¡Qué tal, amigos! Estadio lleno, la hinchada copó todo, y ya se viene el partido."],
  hoy_juegan: ["Hoy se enfrentan"],
  contra: ["contra"],
  arranque: ["¡Rueda la pelota! Comenzó el partido.", "¡Arrancó! Ya se juega.", "¡Pitazo inicial! Empieza el partido."],
  segundo_tiempo: ["Comienza el segundo tiempo.", "Vuelve a rodar la pelota, segundo tiempo."],
  entretiempo: ["Final del primer tiempo.", "Se van al descanso."],
  final: ["¡Final del partido! ¡Terminó!", "Pita el árbitro, se terminó el partido."],
  gol: ["¡Gol, gol, gol!", "¡Golazo! ¡Qué golazo!", "¡Adentro! ¡Es gol!", "¡La mandó a guardar! ¡Gol!"],
  gol_de: ["Gol de"],
  gol_en_contra: ["¡En contra! La metió en su propio arco."],
  palo: ["¡En el palo!", "¡Uy! ¡La pelota pegó en el palo!", "¡El palo salvó al arquero!"],
  remate: ["¡Le pega!", "¡Remate!", "¡Sacó el tiro!", "¡Prueba de lejos!"],
  atajada: ["¡Atajó el arquero!", "¡Qué atajada!", "¡Tapada espectacular!", "¡La saca el arquero!"],
  afuera: ["¡Afuera! Se fue cerca.", "Desviado, por poco.", "Pasó rozando el palo."],
  corner: ["Tiro de esquina.", "Córner."],
  falta: ["Falta.", "Infracción, cobra el árbitro."],
  amarilla: ["Tarjeta amarilla.", "Amonestado."],
  roja: ["¡Tarjeta roja! Se va expulsado."],
  penal: ["¡Penal! ¡El árbitro cobra penal!"],
  offside: ["Fuera de juego.", "Levantó la bandera, offside."],
};
const EXCITADAS = new Set(["gol", "gol_en_contra", "palo", "remate", "atajada", "penal", "roja", "arranque", "final"]);

const db = new DatabaseSync(path.join(ROOT, "data", "databases", "default", "database.sqlite"), { readOnly: true });
const hablado = (s) => (s || "").replace(/\bF\.?\s?C\.?$/i, "").trim();
const items = [];
for (const [ev, list] of Object.entries(FRASES)) list.forEach((t, i) => items.push({ file: `${ev}_${i + 1}`, text: t, hot: EXCITADAS.has(ev) }));
for (const t of db.prepare("select id, name from teams").all()) items.push({ file: `equipo_${t.id}`, text: hablado(t.name) + "." });
for (const p of db.prepare("select id, firstname, lastname, nickname from players").all()) {
  const name = (p.nickname || "").trim() || (p.lastname || "").trim() || (p.firstname || "").trim();
  if (name) items.push({ file: `jugador_${p.id}`, text: name + "." });
}

const tmp = fs.mkdtempSync(path.join(os.tmpdir(), "relator-"));
const xml = (s) => s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
async function synth() {
  const tts = new MsEdgeTTS();
  await tts.setMetadata(VOZ, OUTPUT_FORMAT.AUDIO_24KHZ_96KBITRATE_MONO_MP3);
  for (const it of items) {
    // excitadas: más rápido y más agudo, como un relato en vivo
    const opts = it.hot ? { rate: "+12%", pitch: "+8%" } : { rate: "+4%" };
    for (let attempt = 0; ; attempt++) {
      try {
        const { audioStream } = tts.toStream(xml(it.text), opts);
        const chunks = [];
        await new Promise((ok, fail) => { audioStream.on("data", (d) => chunks.push(d)); audioStream.on("close", ok); audioStream.on("error", fail); });
        if (!chunks.length) throw new Error("sin audio");
        fs.writeFileSync(path.join(tmp, it.file + ".mp3"), Buffer.concat(chunks));
        break;
      } catch (e) {
        if (attempt >= 3) throw e;
        await new Promise((r) => setTimeout(r, 2000));
        await tts.setMetadata(VOZ, OUTPUT_FORMAT.AUDIO_24KHZ_96KBITRATE_MONO_MP3);
      }
    }
  }
  tts.close();
}

// voz de transmisión: sin graves de micrófono, comprimida y a volumen parejo
const outDirs = ["data", "out"].map((d) => path.join(ROOT, d, "media", "sounds", "relator"));
outDirs.forEach((d) => fs.mkdirSync(d, { recursive: true }));
synth().then(() => {
for (const it of items) {
  const src = path.join(tmp, it.file + ".mp3"), dst = path.join(outDirs[0], it.file + ".wav");
  const af = `highpass=f=90,lowpass=f=7600,acompressor=threshold=-20dB:ratio=3:attack=5:release=80,loudnorm=I=-15:TP=-1.5:LRA=7,aresample=22050,silenceremove=start_periods=1:start_threshold=-50dB,areverse,silenceremove=start_periods=1:start_threshold=-50dB,areverse,apad=pad_dur=0.08`; // sin el silencio de las puntas: las frases se encadenan
  // bitexact y sin metadatos: el WAVLoader del motor espera "data" justo después de "fmt "
  const r = spawnSync("ffmpeg", ["-v", "error", "-y", "-i", src, "-af", af, "-ac", "1", "-ar", "22050", "-c:a", "pcm_s16le", "-map_metadata", "-1", "-fflags", "+bitexact", "-flags:a", "+bitexact", dst]);
  if (r.status !== 0) { console.error(it.file, String(r.stderr)); process.exit(1); }
  fs.copyFileSync(dst, path.join(outDirs[1], it.file + ".wav"));
}
fs.rmSync(tmp, { recursive: true, force: true });
console.log(items.length + " clips en media/sounds/relator");
}).catch((e) => { console.error(e); process.exit(1); });
