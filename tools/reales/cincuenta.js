// 25 clubes más (liga "Reales", que pasa a llamarse "Clubes del mundo") y la liga "Selecciones" con 25 países.
// Planteles y colores: cincuenta.json (de Wikipedia, diciembre de 2026).
// Uso: node tools/reales/cincuenta.js <database.sqlite>   (se puede correr varias veces: deja el mismo resultado)
const fs = require("fs"), path = require("path");
const { DatabaseSync } = require("node:sqlite");
const db = new DatabaseSync(process.argv[2]);
const q = (s, ...a) => db.prepare(s).all(...a), run = (s, ...a) => db.prepare(s).run(...a);
let seed = 20261225;
const rnd = () => { seed |= 0; seed = (seed + 0x6D2B79F5) | 0; let t = Math.imul(seed ^ (seed >>> 15), 1 | seed); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
const between = (a, b) => a + rnd() * (b - a), pick = (arr) => arr[Math.floor(rnd() * arr.length)], clamp = (v, a, b) => Math.max(a, Math.min(b, v));

const MEDIA = { JUV: 82, ACM: 82, NAP: 83, ROM: 81, LAZ: 79, ATA: 81, TOT: 81, EVE: 79, WHU: 78, LEV: 82, RBL: 81, OLM: 80, LYO: 79, MON: 79, SEV: 78, ATH: 80, FCP: 80, AJX: 78, PSV: 79, GAL: 80,
  BOC: 77, RIV: 78, FLA: 79, PAL: 79, MIA: 77, URU: 82, ARG: 85, BRA: 84, FRA: 86, ESP: 86, ENG: 85, GER: 83, ITA: 82, POR: 85, NED: 83, BEL: 81, CRO: 81, COL: 81, CHI: 77, ECU: 80, PAR: 78, PER: 76,
  MEX: 79, USA: 79, MAR: 82, SEN: 80, JPN: 80, KOR: 79, NOR: 81, SUI: 80 };
const FIGURAS = { "Lionel Messi": 90, "Luis Suárez": 84, "Rodrigo De Paul": 84, "Casemiro": 83, "Luka Modrić": 86, "Christian Pulisic": 85, "Rafael Leão": 86, "Mike Maignan": 87, "Kenan Yıldız": 86, "Gleison Bremer": 85,
  "Kevin De Bruyne": 87, "Scott McTominay": 86, "Rasmus Højlund": 83, "Paulo Dybala": 86, "Donyell Malen": 84, "Matías Soulé": 84, "Charles De Ketelaere": 84, "Éderson": 84, "James Maddison": 85, "Xavi Simons": 85,
  "Sandro Tonali": 86, "Dejan Kulusevski": 84, "Jordan Pickford": 85, "Jack Grealish": 84, "Jarrod Bowen": 84, "Patrik Schick": 84, "Aleix García": 84, "Christopher Nkunku": 85, "Antonio Nusa": 83, "Igor Paixão": 83,
  "Corentin Tolisso": 82, "Aleksandr Golovin": 83, "Folarin Balogun": 82, "Lamine Camara": 82, "Ansu Fati": 82, "Rubén Vargas": 81, "Nico Williams": 86, "Oihan Sancet": 84, "Iñaki Williams": 84, "Unai Simón": 86,
  "Diogo Costa": 87, "Gabri Veiga": 83, "Samu Aghehowa": 84, "Steven Berghuis": 81, "Marc-André ter Stegen": 85, "Ivan Perišić": 82, "Victor Osimhen": 87, "İlkay Gündoğan": 84, "Leroy Sané": 85, "Gabriel Sara": 83,
  "Leandro Paredes": 83, "Juan Fernando Quintero": 82, "Thiago Almada": 84, "Giorgian de Arrascaeta": 85, "Lucas Paquetá": 84, "Pedro": 83, "Vitor Roque": 83, "Raphinha": 88, "Bruno Guimarães": 87, "Estêvão": 85,
  "Rodrigo Bentancur": 83, "Darwin Núñez": 83, "Alexis Mac Allister": 87, "Enzo Fernández": 86, "Nico Paz": 85, "Julián Alvarez": 88, "Emiliano Martínez": 87, "Pedri": 89, "Lamine Yamal": 91, "Mikel Oyarzabal": 86,
  "Fabián Ruiz": 86, "Mikel Merino": 85, "Harry Kane": 90, "Declan Rice": 88, "Jude Bellingham": 88, "Eberechi Eze": 85, "Anthony Gordon": 85, "Florian Wirtz": 88, "Joshua Kimmich": 87, "Kai Havertz": 85,
  "Gianluigi Donnarumma": 89, "Nicolò Barella": 86, "Bruno Fernandes": 88, "Vitinha": 88, "João Neves": 87, "João Félix": 84, "Rúben Neves": 84, "Cristiano Ronaldo": 87, "Cody Gakpo": 86, "Tijjani Reijnders": 86,
  "Jérémy Doku": 86, "Romelu Lukaku": 84, "Leandro Trossard": 85, "Youri Tielemans": 85, "Mateo Kovačić": 84, "Jhon Arias": 83, "Jefferson Lerma": 82, "Moisés Caicedo": 87, "Kendry Páez": 82, "Miguel Almirón": 82,
  "Julio Enciso": 82, "Diego Gómez": 83, "Santiago Giménez": 82, "Raúl Jiménez": 82, "Yassine Bounou": 87, "Achraf Hakimi": 89, "Brahim Díaz": 85, "Bilal El Khannouss": 83, "Nicolas Jackson": 83, "Iliman Ndiaye": 84,
  "Takefusa Kubo": 85, "Ritsu Dōan": 84, "Son Heung-min": 85, "Lee Kang-in": 84, "Erling Haaland": 91, "Martin Ødegaard": 88, "Alexander Sørloth": 85, "Granit Xhaka": 85, "Gregor Kobel": 87, "Breel Embolo": 82,
  "Kylian Mbappé": 91, "Michael Olise": 89, "Rayan Cherki": 86, "Désiré Doué": 87, "Bradley Barcola": 86, "Vinícius Júnior": 89, "Federico Valverde": 88 };

const grupo = (r) => (/GK/.test(r) ? "GK" : /^(CB|LB|RB|DF)/.test(r) ? "DF" : /^(CF|FW)/.test(r) ? "FW" : "MF"), ROL = { GK: "GK", DF: "CB", MF: "CM", FW: "CF" };
const llano = (s) => s.normalize("NFD").replace(/[\u0300-\u036f]/g, "").replace(/ø/g, "o").replace(/ı/g, "i").toLowerCase().trim();
const rgb = (hex) => { const n = parseInt(hex.slice(1), 16); return `${(n >> 16) & 255}, ${(n >> 8) & 255}, ${n & 255}`; };
const HAIR = ["bald", "long01", "medium01", "medium02", "short01", "short02", "short01", "short02", "medium01"], OSCURA = new Set(["CIV", "SEN", "CMR", "GHA", "NGA", "MLI", "GUI", "BFA", "COD", "ANG", "GAB", "JAM", "HAI", "CPV", "GNB", "TOG", "GAM"]);

const lista = JSON.parse(fs.readFileSync(path.join(__dirname, "cincuenta.json"), "utf8"));
db.exec("begin");
const vieja = q("select id from leagues where name in ('Reales', 'Clubes del mundo')")[0].id;
run("update leagues set name = 'Clubes del mundo' where id = ?", vieja);
let sel = q("select id from leagues where name = 'Selecciones'")[0];
if (!sel) { run("insert into leagues (country_id, name, logo_url) values (1, 'Selecciones', 'images_competitions/selecciones.png')"); sel = q("select id from leagues where name = 'Selecciones'")[0]; }
for (const t of lista) for (const { id } of q("select id from teams where shortname = ? and league_id in (?, ?)", t.short, vieja, sel.id)) { run("delete from players where team_id = ?", id); run("delete from teams where id = ?", id); }

const plantilla = { GK: [], DF: [], MF: [], FW: [] };
for (const p of q("select role, profile_xml from players p join teams t on t.id = p.team_id where t.league_id = 1")) plantilla[grupo(p.role)].push(p.profile_xml);
// el que ya está en otro club queda igual (media, cara y perfil) en su selección
const conocido = new Map();
const COLS = "firstname, lastname, role, age, base_stat, profile_xml, skincolor, hairstyle, haircolor, height, weight, eyecolor";
for (const p of q(`select ${COLS} from players p join teams t on t.id = p.team_id where t.league_id = ?`, vieja)) conocido.set(llano(`${p.firstname} ${p.lastname}`), p);
const tactica = q("select tactics_xml from teams where id = 3")[0].tactics_xml;

for (const t of lista) {
  const dir = `images_teams/reales/${t.short.toLowerCase()}/${t.short.toLowerCase()}`;
  run(`insert into teams (league_id, name, logo_url, kit_url, formation_xml, formation_factory_xml, tactics_xml, tactics_factory_xml, shortname, color1, color2) values (?, ?, ?, ?, '', '', ?, ?, ?, ?, ?)`,
    t.tipo === "club" ? vieja : sel.id, t.name, dir + "_logo.png", dir, tactica, tactica, t.short, rgb(t.c1), rgb(t.c2));
  const team = Number(q("select last_insert_rowid() id")[0].id);
  const todos = t.players.map((p) => {
    const name = p.name.replace(/\s+RET$/, ""), viejo = conocido.get(llano(name)), g = grupo((p.pos.match(/GK|DF|MF|FW/) || ["MF"])[0]);
    const media = FIGURAS[name] || (viejo ? Math.round(viejo.base_stat * 100) : clamp(Math.round(MEDIA[t.short] + between(-6, 1)), 68, 88));
    return { name, g, media, nat: p.nat, viejo };
  }).sort((a, b) => b.media - a.media);
  const plantel = [...todos.filter((p) => p.g === "GK").slice(0, 2), ...todos.filter((p) => p.g !== "GK").slice(0, 21)].sort((a, b) => b.media - a.media);
  plantel.forEach((p, i) => {
    let j = p.viejo;
    if (!j) {
      const sp = p.name.indexOf(" "), osc = OSCURA.has(p.nat), alto = +(p.g === "GK" ? between(1.86, 1.97) : between(1.72, 1.92)).toFixed(2);
      j = { firstname: sp > 0 ? p.name.slice(0, sp) : "", lastname: sp > 0 ? p.name.slice(sp + 1) : p.name, age: Math.round(between(19, 33)), base_stat: p.media / 100, profile_xml: pick(plantilla[p.g]), skincolor: osc ? pick([3, 4]) : pick([1, 2]),
        hairstyle: pick(HAIR), haircolor: osc ? "black" : pick(["black", "black", "brown", "brown", "darkblonde"]), height: alto, weight: Math.round(alto * 100 - 105 + between(-3, 5)), eyecolor: Math.floor(rnd() * 9) };
      conocido.set(llano(p.name), j);
    }
    run(`insert into players (team_id, nationalteam_id, ${COLS}, formationorder, nationalteamformationorder, nickname, celebration, eyes, nose, lips) values (?, 0, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0, '', 0, 0, 0, 0)`,
      team, j.firstname, j.lastname, ROL[p.g], j.age, p.media / 100, j.profile_xml, j.skincolor, j.hairstyle, j.haircolor, j.height, j.weight, j.eyecolor, i);
  });
}
db.exec("commit");
// control: 50 equipos nuevos, todos con 2 arqueros y gente para los 11
const mal = q(`select t.shortname, count(p.id) n, sum(p.role = 'GK') gk from teams t left join players p on p.team_id = t.id where t.league_id in (?, ?) group by t.id having n < 18 or gk < 2`, vieja, sel.id);
for (const l of q("select l.name, count(distinct t.id) equipos, count(p.id) jugadores from leagues l join teams t on t.league_id = l.id join players p on p.team_id = t.id group by l.id")) console.log(l.name, l.equipos, l.jugadores);
if (mal.length) { console.log("planteles incompletos:", mal); process.exit(1); }
