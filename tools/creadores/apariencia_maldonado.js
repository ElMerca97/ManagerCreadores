// Apariencia de los jugadores de Maldonado Creadores sacada de sus fotos (fotos/jugadores) y de las figuritas del
// álbum (altura y peso). Lo que el motor sabe dibujar: piel 1 (clara) a 4, peinados short01/02, medium01/02, long01,
// bald (+barba / +candado) y pelo black, brown, darkblonde, blonde, red.
// Uso: node --experimental-sqlite tools/creadores/apariencia_maldonado.js <database.sqlite> [...]
const { DatabaseSync } = require("node:sqlite");
const LOOKS = [
  // nombre, apellido, piel, peinado, pelo, altura, peso (null = no se toca)
  ["Nicolas", "Mercadal", 2, "short02+barba", "black", null, null],
  ["Cristian", "Mendez", 2, "short02+barba", "black", 1.74, 94],
  ["Facundo", "Solla", 1, "short02+candado", "brown", 1.76, 70],
  ["Rodrigo", "Severo", 1, "short01+barba", "black", 1.82, 78],
  ["Agustin", "Severo", 1, "medium01+barba", "brown", 1.72, 67],
  ["Aaron", "Nieves", 1, "short02", "black", 1.78, 72],
  ["Santiago", "Garaza", 1, "long01+barba", "brown", 1.80, 75],
  ["Nahuel", "Sanguinetti", 1, "short01", "black", 1.78, 72],
  ["Matias", "Gonzalez", 2, "short01+barba", "black", 1.72, 78],
  ["Guillermo", "Mercadal", 2, "short01+barba", "black", 1.73, 98],
  ["Matias", "Cal", 1, "long01+barba", "darkblonde", 1.85, 94],
];
for (const file of process.argv.slice(2)) {
  const db = new DatabaseSync(file);
  const up = db.prepare("update players set skincolor = ?, hairstyle = ?, haircolor = ?, height = coalesce(?, height), weight = coalesce(?, weight) " +
    "where firstname = ? and lastname = ? and team_id = (select id from teams where name = 'Maldonado Creadores')");
  let n = 0;
  for (const [first, last, skin, hair, color, height, weight] of LOOKS) n += up.run(skin, hair, color, height, weight, first, last).changes;
  console.log(file, n, "jugadores");
  db.close();
}
