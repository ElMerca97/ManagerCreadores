// Importa los clubes y jugadores de ManagerCreadores_Final a la base de datos del juego (F8).
// Uso: node tools/creadores/import_creadores.js <carpeta con clubs.json y players.json> <carpeta con escudos .png>
// Escribe tools/creadores/creadores.sql y copia los escudos a data/databases/default/images_teams/creadores/.
// Las camisetas las genera make_kits.ps1 a partir de los colores (kits.txt).
// --agregar N: no borra nada; los clubes se numeran desde N y van a creadores_agregar.sql (escudos y camisetas ya hechos).
//   node tools/creadores/import_creadores.js tools/creadores/data_2027 - --agregar 5
const fs = require("fs");
const path = require("path");

const [dataDir, crestDir] = process.argv.slice(2);
const ai = process.argv.indexOf("--agregar"), firstId = ai > 0 ? Number(process.argv[ai + 1]) : 1, adding = ai > 0;
if (!dataDir || !crestDir) {
  console.error("uso: node import_creadores.js <carpeta json> <carpeta escudos>");
  process.exit(1);
}
const ROOT = path.resolve(__dirname, "..", "..");
const IMG = path.join(ROOT, "data", "databases", "default", "images_teams", "creadores");
fs.mkdirSync(IMG, { recursive: true });

const clubs = JSON.parse(fs.readFileSync(path.join(dataDir, "clubs.json"), "utf8")).clubs;
const players = JSON.parse(fs.readFileSync(path.join(dataDir, "players.json"), "utf8")).players;

// Formaciones F8 (arquero + 7, el playerNum del juego), las mismas de career.cpp.
// x: 0 arco propio .. 1 arco rival; y: 0 izquierda .. 1 derecha.
const FORMATIONS = {
  "3-2-2": [["CB", 0.22, 0.2], ["CB", 0.20, 0.5], ["CB", 0.22, 0.8], ["CM", 0.45, 0.35], ["CM", 0.45, 0.65], ["CF", 0.72, 0.33], ["CF", 0.72, 0.67]],
  "3-3-1": [["CB", 0.22, 0.2], ["CB", 0.20, 0.5], ["CB", 0.22, 0.8], ["LM", 0.47, 0.18], ["CM", 0.44, 0.5], ["RM", 0.47, 0.82], ["CF", 0.74, 0.5]],
  "2-3-2": [["CB", 0.22, 0.32], ["CB", 0.22, 0.68], ["LM", 0.46, 0.15], ["CM", 0.42, 0.5], ["RM", 0.46, 0.85], ["CF", 0.72, 0.35], ["CF", 0.72, 0.65]],
  "3-1-3": [["CB", 0.22, 0.2], ["CB", 0.20, 0.5], ["CB", 0.22, 0.8], ["DM", 0.42, 0.5], ["LM", 0.68, 0.15], ["CF", 0.72, 0.5], ["RM", 0.68, 0.85]],
  "2-4-1": [["CB", 0.22, 0.32], ["CB", 0.22, 0.68], ["LM", 0.46, 0.12], ["CM", 0.42, 0.38], ["CM", 0.42, 0.62], ["RM", 0.46, 0.88], ["CF", 0.74, 0.5]],
};
// las formaciones F7 de ManagerCreadores_Final -> la F8 más parecida
const AI_FORMATION = { "2-3-1": "3-2-2", "3-2-1": "3-3-1", "2-2-2": "2-3-2", "3-1-2": "3-1-3", "1-3-2": "2-4-1" };
const ROLE = { POR: "GK", DEF: "CB", MED: "CM", DEL: "CF" };
const SLOT_POS = { GK: "POR", CB: "DEF", DM: "MED", CM: "MED", LM: "MED", RM: "MED", CF: "DEL" };

const q = (s) => "'" + String(s).replace(/'/g, "''") + "'";
const rgb = (hex) => { const n = parseInt(hex.replace("#", ""), 16); return `${(n >> 16) & 255}, ${(n >> 8) & 255}, ${n & 255}`; };

function formationXml(slots) {
  // GF: x -1 (arco propio) .. 1 (arco rival); y +1 = izquierda
  const all = [["GK", 0.0, 0.5], ...slots];
  return all.map(([role, x, y], i) => {
    const gx = role === "GK" ? -1.0 : (x - 0.2) / 0.55 * 2.0 - 1.0;
    const gy = (0.5 - y) * 2.0;
    return `<p${i + 1}><position>${gx.toFixed(2)}, ${gy.toFixed(2)}</position><role>${role}</role></p${i + 1}>`;
  }).join("");
}

// Táctica de GF a partir de la de ManagerCreadores
function tacticsXml(t = {}) {
  const lv = (v, lo, mid, hi) => (v === "high" || v === "fast" || v === "wide" ? hi : v === "low" || v === "slow" || v === "narrow" ? lo : mid);
  const vals = {
    dribble_centermagnet: 0.5,
    dribble_offensiveness: lv(t.style === "direct" ? "high" : "mid", 0.5, 0.65, 0.8),
    position_defense_depth_factor: lv(t.defensive_line, 0.4, 0.55, 0.7),
    position_defense_microfocus_strength: lv(t.pressing, 0.35, 0.55, 0.8),
    position_defense_midfieldfocus: 0.6,
    position_defense_sidefocus_strength: 0.5,
    position_defense_width_factor: 0.55,
    position_offense_depth_factor: lv(t.tempo, 0.5, 0.6, 0.7),
    position_offense_microfocus_strength: 0.6,
    position_offense_midfieldfocus: 0.7,
    position_offense_sidefocus_strength: 0.4,
    position_offense_width_factor: t.attack_width === "both" || t.attack_width === "wide" ? 0.8 : 0.65,
  };
  return Object.entries(vals).map(([k, v]) => `<${k}>${v.toFixed(6)}</${k}>`).join("\n") + "\n";
}

// Atributos 0-100 -> distribución de GF (media ~0.5; base_stat da el nivel)
function profileXml(a) {
  const g = (k, d = 50) => Number(a[k] ?? d);
  const raw = {
    physical_balance: g("balance"), physical_reaction: g("agility"), physical_acceleration: g("pace"),
    physical_velocity: g("pace"), physical_stamina: g("stamina"), physical_agility: g("agility"),
    physical_shotpower: (g("shooting") + g("physical")) / 2, technical_standingtackle: g("defending"),
    technical_slidingtackle: g("defending"), technical_ballcontrol: g("ball_control"), technical_dribble: g("dribbling"),
    technical_shortpass: g("passing"), technical_highpass: (g("passing") + g("vision")) / 2, technical_header: g("physical"),
    technical_shot: g("shooting"), technical_volley: g("shooting") - 5, mental_calmness: g("technique"),
    mental_workrate: g("stamina"), mental_resilience: g("physical"), mental_defensivepositioning: g("defending"),
    mental_offensivepositioning: (g("shooting") + g("vision")) / 2, mental_vision: g("vision"),
  };
  const vals = Object.values(raw);
  const mean = vals.reduce((s, v) => s + v, 0) / vals.length;
  return Object.entries(raw).map(([k, v]) => {
    const x = Math.min(0.95, Math.max(0.05, 0.5 + (v - mean) / 80));
    return `<${k}>${x.toFixed(6)}</${k}>`;
  }).join("\n") + "\n";
}

const hash = (s) => [...s].reduce((h, c) => (h * 31 + c.charCodeAt(0)) >>> 0, 7);
const HAIR = ["short01", "short02", "medium01", "medium02", "long01", "bald"];
const HAIRCOL = ["black", "darkblonde", "blonde", "black"];

let sql = "begin transaction;\n";
if (!adding) {
sql += "delete from players; delete from teams; delete from leagues; delete from tournamentdata; delete from tournaments;\n";
sql += "delete from sqlite_sequence where name in ('players','teams','leagues');\n";
sql += `insert into leagues (id, country_id, name, logo_url) values (1, 1, 'Liga Creadores', 'images_teams/creadores/maldonado_creadores/maldonado_creadores_logo.png');\n`;
}

const kits = [];
clubs.forEach((c, ci) => {
  const teamId = ci + firstId;
  const form = FORMATIONS[c.ai_formation] ? c.ai_formation : AI_FORMATION[c.ai_formation] || "3-2-2";
  const slots = FORMATIONS[form];
  const xml = formationXml(slots);
  const tac = tacticsXml(c.ai_tactics);
  const base = `images_teams/creadores/${c.id}/${c.id}`;  // una carpeta por club: logo y camisetas
  sql += `insert into teams (id, league_id, name, logo_url, kit_url, formation_xml, formation_factory_xml, tactics_xml, tactics_factory_xml, shortname, color1, color2) values (${teamId}, 1, ${q(c.name)}, ${q(base + "_logo.png")}, ${q(base)}, ${q(xml)}, ${q(xml)}, ${q(tac)}, ${q(tac)}, ${q(c.short_name || c.name.slice(0, 3).toUpperCase())}, ${q(rgb(c.primary_color))}, ${q(rgb(c.secondary_color))});\n`;
  kits.push(`${c.id}|${c.primary_color}|${c.secondary_color}|${c.accent_color || c.secondary_color}`);

  const crest = path.join(crestDir, c.id + ".png");
  if (!adding) {
  fs.mkdirSync(path.join(IMG, c.id), { recursive: true });
  if (fs.existsSync(crest)) fs.copyFileSync(crest, path.join(IMG, c.id, c.id + "_logo.png"));
  else console.warn("sin escudo:", c.id);
  }

  // Titulares: arquero + el mejor disponible para cada puesto de la formación; luego el resto (suplentes)
  const squad = players.filter((p) => p.club_id === c.id).sort((a, b) => b.overall - a.overall);
  const order = [];
  const take = (pos) => {
    const free = (x) => !order.includes(x);
    const p = squad.find((x) => free(x) && x.position === pos) || squad.find((x) => free(x) && (x.secondary_positions || []).includes(pos))
      || squad.find((x) => free(x) && x.position !== "POR");
    if (p) order.push(p);
  };
  take("POR");
  slots.forEach(([role]) => take(SLOT_POS[role]));
  squad.forEach((p) => { if (!order.includes(p)) order.push(p); });
  if (order.length < 8) throw new Error(`${c.id}: solo ${order.length} jugadores, F8 necesita 8`);

  order.forEach((p, i) => {
    const h = hash(p.id);
    const roles = [ROLE[p.position] || "CM", ...(p.secondary_positions || []).map((r) => ROLE[r]).filter(Boolean)];
    const baseStat = Math.min(0.85, Math.max(0.4, 0.45 + (p.overall - 50) * 0.01));
    sql += `insert into players (team_id, nationalteam_id, firstname, lastname, role, age, base_stat, profile_xml, skincolor, hairstyle, haircolor, height, weight, formationorder, nationalteamformationorder) values (${teamId}, -1, ${q(p.first_name)}, ${q(p.last_name)}, ${q([...new Set(roles)].join(", "))}, ${p.age}, ${baseStat.toFixed(6)}, ${q(profileXml(p.attributes))}, ${1 + (h % 4)}, ${q(HAIR[(h >>> 3) % HAIR.length])}, ${q(HAIRCOL[(h >>> 6) % HAIRCOL.length])}, ${(1.68 + ((h >>> 9) % 20) / 100).toFixed(2)}, ${70 + ((h >>> 12) % 15)}.0, ${i}, ${p.number || -1});\n`;
  });
});
sql += "commit;\n";

fs.writeFileSync(path.join(__dirname, adding ? "creadores_agregar.sql" : "creadores.sql"), sql);
if (!adding) fs.writeFileSync(path.join(__dirname, "kits.txt"), kits.join("\n") + "\n");
console.log(`${clubs.length} clubes, ${players.length} jugadores -> creadores.sql`);
