// Planteles 2026 (Desktop\Claudio\Equipos\*.txt) -> data_2026/clubs.json y players.json para import_creadores.js.
// Uso: node tools/creadores/plantel_2026.js && node tools/creadores/import_creadores.js tools/creadores/data_2026 tools/creadores/data_2026/crests
// Media según la descripción de cada lista; sin descripción, ~68 con una pequeña variación fija por nombre.
const fs = require("fs");
const path = require("path");

const CLUBS = [
  { id: "maldonado_creadores", name: "Maldonado Creadores", short_name: "MAL", primary_color: "#141418", secondary_color: "#d4a73a", accent_color: "#f0cd72", ai_formation: "2-3-1",
    ai_tactics: { style: "balanced", pressing: "medium", attack_width: "both", tempo: "normal", defensive_line: "medium" } },
  { id: "club_moda", name: "Club Moda", short_name: "MOD", primary_color: "#151515", secondary_color: "#ff2d8a", accent_color: "#ff7ab8", ai_formation: "2-2-2",
    ai_tactics: { style: "possession", pressing: "medium", attack_width: "both", tempo: "normal", defensive_line: "medium" } },
  { id: "ferrocarril", name: "Ferrocarril", short_name: "FER", primary_color: "#1f9e2f", secondary_color: "#ffffff", accent_color: "#7dff4f", ai_formation: "3-2-1",
    ai_tactics: { style: "direct", pressing: "high", attack_width: "both", tempo: "fast", defensive_line: "medium" } },
  { id: "garra_futbol", name: "Garra Fútbol", short_name: "GAR", primary_color: "#c8102e", secondary_color: "#ffffff", accent_color: "#111111", ai_formation: "3-1-2",
    ai_tactics: { style: "counter", pressing: "high", attack_width: "wings", tempo: "fast", defensive_line: "low" } },
];

// [dorsal, nombre, apellido, posición, otras posiciones, media (0 = sin dato)]
const EXC = 81, MUY = 76, BIEN = 70, MAS_O_MENOS = 64, CRACK = 79;
const ROSTERS = {
  maldonado_creadores: [
    [1, "Nicolas", "Mercadal", "POR", [], MUY],
    [0, "Matias", "Haller", "DEF", [], EXC],
    [40, "Guillermo", "Mercadal", "DEF", [], MAS_O_MENOS],
    [369, "Matias", "Cal", "DEF", [], MAS_O_MENOS],
    [13, "Cristian", "Mendez", "DEF", [], BIEN],
    [5, "Facundo", "Solla", "DEF", [], BIEN],
    [69, "Rodrigo", "Severo", "MED", [], MUY],
    [99, "Agustin", "Severo", "MED", [], MUY],
    [10, "Santiago", "Garaza", "MED", [], MUY],
    [11, "Aaron", "Nieves", "DEL", [], MAS_O_MENOS],
    [16, "Nahuel", "Sanguinetti", "MED", [], MUY],
    [6, "Matias", "Gonzalez", "MED", [], MUY],
  ],
  club_moda: [
    [1, "Facu", "Leal", "POR", [], 0],
    [2, "Ger", "Medina", "DEF", [], 0],
    [5, "Manu", "Villalba", "DEF", [], 0],
    [7, "", "Chily", "DEF", ["MED"], 0],
    [8, "Fer", "Costa", "MED", [], 0],
    [9, "Diego", "Bolon", "DEL", [], 0],
    [10, "", "Stifler", "MED", ["DEL"], CRACK],
    [11, "", "Martukitch", "MED", ["DEL"], 0],
    [17, "Mati", "Oliva", "MED", [], 0],
    [33, "Hernán", "Alegresa", "DEL", [], 0],
    [16, "Guille", "Pastorini", "DEF", [], 0],
    [99, "", "Pablangas", "MED", [], CRACK],
    [18, "Juan", "Lans", "DEF", ["MED"], CRACK],
    [23, "Marcos", "Ifran", "MED", [], 0],
  ],
  ferrocarril: [
    [100, "", "Pollini", "MED", ["DEL"], 0], // 100 = dorsal "00"
    [4, "Mateo", "Araujo", "DEF", ["POR"], 0],
    [6, "Alan", "Somos Charrúas", "POR", ["DEF"], 0],
    [7, "Nico", "del Madrid", "DEF", ["MED"], 0],
    [8, "Vale", "Rengo Fernández", "DEF", ["MED"], 0],
    [9, "Loco", "Nieto", "DEL", [], 0],
    [10, "", "PabloUruguayo10", "DEL", [], 0],
    [11, "", "Titinho", "MED", ["DEL"], 0],
    [15, "Mika", "Da Silva", "DEF", ["MED"], 0],
    [17, "Darío", "Laguarda", "MED", ["DEF"], 0],
    [18, "Pablo", "Miguez", "DEF", ["MED"], 0],
    [20, "Fede", "Dunghey", "DEF", ["MED"], 0],
    [21, "", "Rayo", "DEF", ["MED"], 0],
    [22, "Enzo", "Borges", "DEL", [], 0],
    [23, "Nico", "Dumpierrez", "DEL", [], 0],
    [30, "", "Lucas", "DEF", ["MED"], 0],
    [99, "Patrón", "Lacue", "DEF", ["DEL"], 0],
  ],
  garra_futbol: [
    [0, "", "Topeti", "POR", [], 0],
    [0, "", "Mortiz", "POR", [], 0],
    [0, "Gordo", "Braian", "POR", [], 0],
    [0, "Antony", "Lezue", "DEF", [], 0],
    [0, "Andrés", "Barba Futbol", "DEF", [], 0],
    [0, "Nahu", "CDS", "DEF", [], 0],
    [0, "Federico", "Silvera", "DEF", ["MED"], 0],
    [0, "Joan", "Filguera", "DEF", ["MED"], 0],
    [0, "Nico", "Quiroga", "DEF", ["MED"], 0],
    [0, "Facu", "del GS Negro", "MED", [], 0],
    [0, "Rasta", "Ayrton", "MED", [], 0],
    [0, "Brian", "Abeiro", "MED", [], 0],
    [0, "Lucas", "Bhuki", "MED", [], 0],
    [0, "Maxi", "Páez", "MED", ["DEL"], 0],
    [0, "Pedro", "González", "MED", ["DEL"], 0],
    [0, "Santi", "Cotelo", "DEL", [], 0],
    [0, "", "111Aleexx", "MED", [], 0],
    [0, "", "Jooeel", "MED", ["DEL"], 0],
    [0, "Brian", "Viale", "DEL", ["MED"], 0],
    [0, "", "Maicol17", "DEL", [], 0],
    [0, "Lorenzo", "Mederos", "MED", [], 0],
    [0, "Lázaro", "Suárez", "DEL", [], 0],
    [0, "Papo", "Viale", "DEL", ["MED"], 0],
  ],
};

// atributos de un jugador de media 70 en cada puesto; se desplazan con la media
const TEMPLATE = {
  POR: { pace: 50, shooting: 30, passing: 55, dribbling: 40, defending: 74, physical: 68, ball_control: 62, technique: 58, vision: 55, agility: 74, balance: 68, stamina: 58 },
  DEF: { pace: 64, shooting: 45, passing: 62, dribbling: 55, defending: 78, physical: 76, ball_control: 62, technique: 58, vision: 58, agility: 62, balance: 70, stamina: 72 },
  MED: { pace: 68, shooting: 62, passing: 76, dribbling: 72, defending: 58, physical: 64, ball_control: 75, technique: 74, vision: 76, agility: 70, balance: 66, stamina: 76 },
  DEL: { pace: 76, shooting: 78, passing: 64, dribbling: 74, defending: 38, physical: 70, ball_control: 72, technique: 70, vision: 64, agility: 72, balance: 68, stamina: 66 },
};
const hash = (s) => [...s].reduce((h, c) => (h * 31 + c.charCodeAt(0)) >>> 0, 7);
const slug = (s) => s.normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase().replace(/[^a-z0-9]+/g, "_").replace(/^_|_$/g, "");

const players = [];
for (const club of CLUBS) {
  const roster = ROSTERS[club.id];
  const used = new Set(roster.map((r) => r[0]).filter((n) => n > 0));
  let free = 1;
  for (const [num, first, last, pos, secondary, rating] of roster) {
    const id = slug(club.id + "_" + first + "_" + last);
    const h = hash(id);
    const overall = rating || 68 + (h % 7) - 3;
    let number = num;
    if (!number) { while (used.has(free)) free++; number = free; used.add(free); } // sin dorsal en la lista: el primero libre
    const attributes = {};
    for (const [k, v] of Object.entries(TEMPLATE[pos])) {
      const blend = secondary.length ? v * 0.75 + TEMPLATE[secondary[0]][k] * 0.25 : v;
      attributes[k] = Math.round(Math.min(99, Math.max(10, blend + (overall - 70) + ((h >>> (k.length % 8)) % 7) - 3)));
    }
    players.push({ id, first_name: first, last_name: last, age: 19 + (h % 14), position: pos, secondary_positions: secondary, club_id: club.id, overall, number, attributes });
  }
}

const out = path.join(__dirname, "data_2026");
fs.mkdirSync(out, { recursive: true });
fs.writeFileSync(path.join(out, "clubs.json"), JSON.stringify({ version: 2, clubs: CLUBS }, null, 1));
fs.writeFileSync(path.join(out, "players.json"), JSON.stringify({ version: 2, players }, null, 1));
for (const c of CLUBS) {
  const p = players.filter((x) => x.club_id === c.id);
  console.log(`${c.name}: ${p.length} jugadores, media ${Math.round(p.reduce((s, x) => s + x.overall, 0) / p.length)}`);
}
