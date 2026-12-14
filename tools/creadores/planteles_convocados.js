// Pone los convocados reales (las placas de Instagram) en lugar de los jugadores inventados de 7 clubes.
// Uso: node --experimental-sqlite tools/creadores/planteles_convocados.js <database.sqlite>
// Cada convocado toma las estadísticas de un jugador viejo del mismo puesto del club (mismo nivel de equipo);
// los 8 titulares ocupan los puestos de la formación del club; los que sobran van al banco como filas nuevas.
// Nombre "Nombre Apellido" -> firstname/lastname; los apodos de una sola pieza van enteros en lastname (como Club Moda).
const { DatabaseSync } = require("node:sqlite");
const dbFile = process.argv[2];
if (!dbFile) { console.error("uso: node --experimental-sqlite planteles_convocados.js <database.sqlite>"); process.exit(1); }

// [nombre, puesto (POR/DEF/MED/DEL), dorsal opcional]. "Nombre|Apellido" separa; sin "|" es apodo entero.
const TEAMS = {
  "Nacional": [
    ["Kevin|Silva", "POR", 1], ["Tino", "DEF", 3], ["Mateo", "DEF", 4], ["Alex.Killa", "DEF", 5], ["Chispa", "DEF", 6],
    ["A.|Antunez", "MED", 8], ["Diego", "MED", 10], ["Ihogan", "MED", 13], ["Papo", "MED", 18],
    ["Jorgao", "DEL", 9], ["Luna", "DEL", 11], ["Dante", "DEL", 19], ["M.|Olivera", "DEL", 21], ["Gucci", "DEL", 24],
  ],
  "La Doble P": [
    ["Petakka", "POR"], ["Pablosski", "POR"],
    ["Patrón Lacuee", "DEF"], ["Lukasoff", "DEF"], ["No Hay Demo", "DEF"], ["Diego|Ibañez", "DEF"], ["Gonzalo|Godoy", "DEF"], ["Kine Cardona", "DEF"],
    ["Álvaro|Rayo", "MED"], ["Manu|Nuñes", "MED"], ["Bruno|Cabrera", "MED"], ["Mati Barber", "MED"], ["Guiblas", "MED"], ["Arocena", "MED"],
    ["Nacho|Olivo", "DEL"], ["Keca", "DEL"], ["Joaquín|Nuñez", "DEL"], ["Coconaro", "DEL"], ["Bach", "DEL"],
  ],
  "Los Nonos F.C.": [
    ["Javo|Machado", "POR"],
    ["Emi|Medina", "DEF"], ["Mathi DT", "DEF"], ["Bull", "DEF"], ["Guille P", "DEF"],
    ["Juan|Duarte", "MED"], ["Franco|Acosta", "MED"], ["Lucho|Valinotti", "MED"], ["Blacksteeven", "MED"], ["Rustic Barber", "MED"],
    ["Nachi", "DEL"], ["Brian Art", "DEL"], ["Lucas|Capelli", "DEL"], ["Grone Fútbol", "DEL"],
  ],
  "Team La Costa": [
    ["Gato|García", "POR"],
    ["Facu Sie7e", "DEF"], ["Lucas|Corbo", "DEF"], ["Brahian G.", "DEF"],
    ["Anthony", "MED"], ["Renzo P.", "MED"], ["Vitinho", "MED"], ["Kevinzito", "MED"],
    ["El Royo", "DEL"], ["Facu GS", "DEL"], ["Facu|Icardi", "DEL"], ["Maxi Futbolero", "DEL"],
  ],
  "Deportivo MTM": [ // mateando.fc
    ["El Pela Facu", "POR"],
    ["Brownies Luis", "DEF"], ["Bruno|Sosa", "DEF"], ["Ger|Medina", "DEF"], ["Guille MNK", "DEF"],
    ["Ema", "MED"], ["Lucas|Marquez", "MED"], ["Junior", "MED"],
    ["Mishel", "DEL"], ["Nacho|Di Bello", "DEL"], ["Kyoto Shaolin", "DEL"], ["Mati Piñe", "DEL"],
  ],
  "Baconeta F.C.": [
    ["Franco|Barba", "POR", 1],
    ["Chily", "DEF", 7], ["Trelles", "DEF", 3], ["Santi Kine", "DEF", 22], ["Bacon", "DEF", 33],
    ["Santi|Benitez", "MED", 28], ["Newenon", "MED", 17], ["Benja", "MED", 5], ["Facu|Maciel", "MED", 15],
    ["Cifro Hard", "DEL", 9], ["Coconaro", "DEL", 11], ["Maiko", "DEL", 14],
  ],
  "Team Charrúa": [ // unión de las dos placas (fecha 5 y cuartos); dorsales de cuartos, la más nueva
    ["Flaco|Tourn", "POR", 1],
    ["Guillefutbol", "DEF", 4], ["Agus|Lain", "DEF", 13], ["Lea|Piñe", "DEF", 99], ["Maxi|Mathias", "DEF", 5], ["Cabeza Amarilla", "DEF", 8],
    ["Rexo Facu", "MED", 10], ["Enzo|Risso", "MED", 11], ["Valentín|Canale", "MED", 14], ["Pollini", "MED", 9],
    ["El Rufián", "DEL", 77], ["Lagarto", "DEL", 6], ["Montero", "DEL", 80],
  ],
};
const PRIMARY = { POR: "GK", DEF: "CB", MED: "CM", DEL: "CF" };
const primaryOf = role => role.split(",")[0].trim();
const hash = s => [...s].reduce((h, c) => (h * 31 + c.codePointAt(0)) >>> 0, 7);

const db = new DatabaseSync(dbFile);
const cols = db.prepare("pragma table_info(players)").all().map(c => c.name).filter(c => c !== "id");
db.exec("begin");
for (const [teamName, list] of Object.entries(TEAMS)) {
  const team = db.prepare("select id from teams where name = ?").get(teamName);
  if (!team) throw new Error("no existe el club " + teamName);
  const old = db.prepare("select * from players where team_id = ? order by formationorder").all(team.id);
  if (old.length < 8) throw new Error(teamName + ": menos de 8 jugadores viejos");
  // titulares: cada puesto 0..7 de la formación del club se llena con el primer convocado libre de ese puesto
  const people = list.map(([name, pos, num]) => ({ name, pos, num: num || 0, role: PRIMARY[pos] }));
  const order = [], used = new Set();
  for (let s = 0; s < 8; s++) {
    const want = primaryOf(old[s].role);
    let p = people.find(x => !used.has(x) && x.role === want) || people.find(x => !used.has(x) && x.role !== "GK" && want !== "GK");
    if (!p) throw new Error(teamName + ": no hay convocado para el puesto " + s + " (" + want + ")");
    used.add(p); order.push(p);
  }
  for (const p of people) if (!used.has(p)) order.push(p);
  // plantilla de estadísticas: los viejos del mismo puesto, por turno
  const byRole = {}, turn = {};
  for (const o of old) (byRole[primaryOf(o.role)] = byRole[primaryOf(o.role)] || []).push(o);
  const outfield = old.filter(o => primaryOf(o.role) !== "GK");
  const update = db.prepare("update players set " + cols.map(c => c + " = ?").join(", ") + " where id = ?");
  const insert = db.prepare("insert into players (" + cols.join(", ") + ") values (" + cols.map(() => "?").join(", ") + ")");
  order.forEach((p, i) => {
    const pool = byRole[p.role] || (p.role === "GK" ? old : outfield);
    turn[p.role] = (turn[p.role] || 0);
    const tpl = pool[turn[p.role]++ % pool.length];
    const look = old[i % old.length]; // cara/pelo/altura variados, del lugar que ocupa
    const [first, last] = p.name.includes("|") ? p.name.split("|") : ["", p.name];
    const reused = turn[p.role] > pool.length; // misma plantilla otra vez: un poco distinta
    const row = { ...tpl, skincolor: look.skincolor, hairstyle: look.hairstyle, haircolor: look.haircolor, height: look.height, weight: look.weight,
      firstname: first, lastname: last, nickname: "", formationorder: i, nationalteamformationorder: p.num,
      role: primaryOf(tpl.role) === p.role ? tpl.role : p.role,
      base_stat: reused ? Math.round((tpl.base_stat + ((hash(p.name) % 5) - 2) * 0.01) * 100) / 100 : tpl.base_stat };
    const values = cols.map(c => row[c] === undefined ? null : row[c]);
    if (i < old.length) update.run(...values, old[i].id); else insert.run(...values);
  });
  console.log(teamName + ": " + order.length + " jugadores (" + Math.min(order.length, old.length) + " renombrados, " + Math.max(0, order.length - old.length) + " nuevos)");
}
db.exec("commit");
