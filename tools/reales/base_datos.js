// Nivela las medias de la Liga Creadores, completa planteles a 13 y crea la liga "Reales" (reales.json, de Wikipedia).
// Uso: node tools/reales/base_datos.js <database.sqlite>   (se puede correr varias veces: deja el mismo resultado)
const fs = require("fs"), path = require("path");
const { DatabaseSync } = require("node:sqlite");
const db = new DatabaseSync(process.argv[2]);
const q = (s, ...a) => db.prepare(s).all(...a), run = (s, ...a) => db.prepare(s).run(...a);

// azar con semilla: siempre los mismos números
let seed = 20261214;
const rnd = () => { seed |= 0; seed = (seed + 0x6D2B79F5) | 0; let t = Math.imul(seed ^ (seed >>> 15), 1 | seed); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
const between = (a, b) => a + rnd() * (b - a);
const pick = (arr) => arr[Math.floor(rnd() * arr.length)];
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));

// ---------- 1. Liga Creadores: promedio por equipo y random por jugador, tope 85 ----------
// lo que dijo el usuario (Equipos/*.txt): excelente, muy bien, bien, más o menos; en Club Moda los 3 mejores
const TIER = { excelente: 8, muybien: 5, bien: 0, masomenos: -5 };
const NOTES = {
  1: { Tata: "muybien", Haller: "excelente", ElMercas: "masomenos", "Mato Cal": "masomenos", Bufalo: "bien", Cundo: "bien",
       Rolangas: "muybien", Agus: "muybien", SanGaraza: "muybien", Nieves: "masomenos", NahuelSan: "muybien", Matute: "muybien" },
  2: { Stifler: "excelente", Pablangas: "excelente", Lans: "excelente" },
};
const creadores = q("select t.id from teams t join leagues l on l.id = t.league_id where l.name = 'Liga Creadores' order by t.id");
for (const { id } of creadores) {
  const players = q("select id, lastname, nickname from players where team_id = ? order by formationorder", id);
  const avg = Math.round(between(73, 77)); // equipos parejos
  const notes = NOTES[id] || {};
  const offs = players.map((p) => { const t = notes[p.nickname] || notes[p.lastname]; return t ? TIER[t] : 0; });
  const mean = offs.reduce((a, b) => a + b, 0) / Math.max(1, offs.length);
  players.forEach((p, i) => {
    const media = clamp(Math.round(avg + offs[i] - mean * 0.5 + (offs[i] ? between(-3, 3) : between(-4, 4))), 62, 85); // el que tiene más cracks queda apenas arriba
    run("update players set base_stat = ? where id = ?", media / 100, p.id);
  });
}

// ---------- plantilla para jugadores nuevos (perfil de un jugador del mismo puesto) ----------
const groupOf = (role) => (role.startsWith("GK") ? "GK" : /^(CB|LB|RB)/.test(role) ? "DF" : role.startsWith("CF") ? "FW" : "MF");
const templates = { GK: [], DF: [], MF: [], FW: [] };
for (const p of q("select role, profile_xml from players p join teams t on t.id = p.team_id join leagues l on l.id = t.league_id where l.name = 'Liga Creadores'")) templates[groupOf(p.role)].push(p.profile_xml);
const HAIR = ["bald", "long01", "medium01", "medium02", "short01", "short02", "short01", "short02", "medium01"];
const DARK = new Set(["CIV", "SEN", "CMR", "GHA", "NGA", "MLI", "GUI", "BFA", "COD", "ANG", "GAB", "ZAM", "JAM", "TRI", "HAI", "CPV", "GNB", "TOG", "BEN", "EQG", "CGO", "SLE", "GAM", "KEN", "SUD", "SSD", "ETH", "UGA", "TAN", "ZIM", "MOZ", "RSA"]);
function insertPlayer(team, first, last, role, order, media, opts = {}) {
  const g = groupOf(role), dark = DARK.has(opts.nat) ? true : opts.nat ? rnd() < 0.15 : rnd() < 0.3;
  const skin = dark ? (rnd() < 0.5 ? 3 : 4) : rnd() < 0.5 ? 1 : 2;
  const height = +(g === "GK" ? between(1.84, 1.96) : between(1.70, 1.92)).toFixed(2);
  run(`insert into players (team_id, nationalteam_id, firstname, lastname, role, age, base_stat, profile_xml, skincolor, hairstyle, haircolor,
       height, weight, formationorder, nationalteamformationorder, nickname, celebration, eyes, eyecolor, nose, lips)
       values (?, 0, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0, '', 0, 0, ?, 0, 0)`,
    team, first, last, role, opts.age || Math.round(between(20, 32)), media / 100, pick(templates[g]), skin, pick(HAIR),
    dark ? "black" : pick(["black", "black", "brown", "darkblonde", "blonde"]), height, Math.round(height * 100 - 105 + between(-3, 5)), order,
    Math.floor(rnd() * 9));
}

// ---------- 2. planteles de menos de 13: se suman jugadores inventados, donde más falta ----------
const NOMBRES = ["Santiago", "Mateo", "Joaquín", "Facundo", "Bruno", "Agustín", "Thiago", "Lucas", "Franco", "Emiliano", "Gonzalo", "Rodrigo", "Martín", "Nicolás", "Diego", "Ignacio", "Maximiliano", "Federico", "Sebastián", "Kevin"];
const APELLIDOS = ["Pereira", "Rodríguez", "Fernández", "Olivera", "Sosa", "Cabrera", "Silva", "Martínez", "Acosta", "De León", "Píriz", "Correa", "Machado", "Viera", "Techera", "Laborde", "Bentancor", "Rocha", "Larrosa", "Cardozo"];
const WANT = { GK: 2, DF: 4, MF: 4, FW: 3 };
for (const { id } of creadores) {
  const players = q("select role, base_stat, formationorder from players where team_id = ?", id);
  if (players.length >= 13) continue;
  const have = { GK: 0, DF: 0, MF: 0, FW: 0 };
  players.forEach((p) => have[groupOf(p.role)]++);
  const avg = Math.round(players.reduce((a, p) => a + p.base_stat, 0) / players.length * 100);
  let order = Math.max(...players.map((p) => p.formationorder)) + 1;
  for (let n = players.length; n < 13; n++) {
    const g = Object.keys(WANT).sort((a, b) => (have[a] - WANT[a]) - (have[b] - WANT[b]))[0]; // el puesto con más falta
    have[g]++;
    insertPlayer(id, pick(NOMBRES), pick(APELLIDOS), { GK: "GK", DF: "CB", MF: "CM", FW: "CF" }[g], order++, clamp(Math.round(avg - 4 + between(-3, 3)), 62, 80));
  }
}

// ---------- 3. liga Reales: el top 20 de Opta con sus planteles de Wikipedia ----------
const clubs = JSON.parse(fs.readFileSync(path.join(__dirname, "reales.json"), "utf8"));
let league = q("select id from leagues where name = 'Reales'")[0];
if (!league) { run("insert into leagues (country_id, name, logo_url) values (1, 'Reales', 'images_competitions/reales.png')"); league = q("select id from leagues where name = 'Reales'")[0]; }
for (const t of q("select id from teams where league_id = ?", league.id)) { run("delete from players where team_id = ?", t.id); run("delete from team_roles where team_id = ?", t.id); }
run("delete from teams where league_id = ?", league.id);
const tactics = q("select tactics_xml from teams where id = 3")[0].tactics_xml;
const POS = { GK: "GK", DF: "CB", MF: "CM", FW: "CF" };
// los cracks de cada plantel, unos puntos arriba del resto
const STARS = new Set(["Bukayo Saka", "Martin Ødegaard", "Declan Rice", "William Saliba", "David Raya", "Harry Kane", "Jamal Musiala", "Michael Olise", "Joshua Kimmich",
  "Erling Haaland", "Rodri", "Phil Foden", "Lamine Yamal", "Pedri", "Raphinha", "Ousmane Dembélé", "Vitinha", "Achraf Hakimi", "Khvicha Kvaratskhelia", "Kylian Mbappé",
  "Vinícius Júnior", "Jude Bellingham", "Federico Valverde", "Thibaut Courtois", "Mohamed Salah", "Virgil van Dijk", "Florian Wirtz", "Alisson Becker", "Cole Palmer",
  "Moisés Caicedo", "Lautaro Martínez", "Bruno Fernandes", "Julián Alvarez", "Jan Oblak", "Gianluigi Donnarumma", "Ollie Watkins", "Alexander Isak", "Bruno Guimarães"]);
const pos = (s) => (s.match(/GK|DF|MF|FW/) || ["MF"])[0];
clubs.forEach((c, rank) => {
  const slug = c.short.toLowerCase();
  run(`insert into teams (league_id, name, logo_url, kit_url, formation_xml, formation_factory_xml, tactics_xml, tactics_factory_xml, shortname, color1, color2)
       values (?, ?, ?, ?, '', '', ?, ?, ?, ?, ?)`, league.id, c.name, `images_teams/reales/${slug}/${slug}_logo.png`, `images_teams/reales/${slug}/${slug}`,
    tactics, tactics, c.short, rgb(c.c1), rgb(c.c2));
  const team = q("select id from teams where league_id = ? and shortname = ?", league.id, c.short)[0].id;
  const avg = 84 - rank * 0.25; // 1.º 84 .. 20.º 79
  const rated = c.players.map((p) => ({ ...p, media: clamp(Math.round(avg + (STARS.has(p.name) ? 5 : between(-5, 2))), 70, 91) }));
  // el orden del plantel: por puesto y de mejor a peor (TeamData elige los titulares por puesto, en este orden)
  rated.sort((a, b) => b.media - a.media);
  // 23 por plantel: los 2 mejores arqueros y los 21 mejores de campo
  const squad = [...rated.filter((p) => pos(p.pos) === "GK").slice(0, 2), ...rated.filter((p) => pos(p.pos) !== "GK").slice(0, 21)].sort((a, b) => b.media - a.media);
  squad.forEach((p, i) => {
    const sp = p.name.indexOf(" "), first = sp > 0 ? p.name.slice(0, sp) : "", last = sp > 0 ? p.name.slice(sp + 1) : p.name;
    insertPlayer(team, first, last, POS[pos(p.pos)], i, p.media, { nat: p.nat });
  });
});
function rgb(hex) { const n = parseInt(hex.replace("#", ""), 16); return `${(n >> 16) & 255}, ${(n >> 8) & 255}, ${n & 255}`; }

for (const r of q("select l.name liga, t.shortname, count(p.id) n, round(avg(p.base_stat) * 100, 1) media, round(max(p.base_stat) * 100) tope from teams t join leagues l on l.id = t.league_id left join players p on p.team_id = t.id group by t.id order by t.id"))
  console.log(r.liga.padEnd(15), r.shortname, String(r.n).padStart(3), r.media, r.tope);
