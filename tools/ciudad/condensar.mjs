// Junta los cuadros bajados de la API de OpenStreetMap (© colaboradores de OpenStreetMap, ODbL) en mapa.json, con lo justo
// para generar la ciudad: vías, edificios, canchas, plazas, comercios, árboles, paradas...
//   node condensar.mjs <carpeta con los .json de /api/0.6/map.json>
// Cuadros usados: lon -54.978..-54.933, lat -34.9235..-34.8985 (Maldonado, Uruguay), 29/12/2026.
import fs from 'node:fs';
import path from 'node:path';
const dir = process.argv[2], N = new Map, W = new Map, R = new Map;
for (const f of fs.readdirSync(dir)) for (const e of JSON.parse(fs.readFileSync(path.join(dir, f))).elements) (e.type == 'node' ? N : e.type == 'way' ? W : R).set(e.id, e);
const KEEP = ['highway', 'name', 'oneway', 'lanes', 'surface', 'junction', 'building', 'building:levels', 'height', 'leisure', 'landuse', 'natural', 'amenity', 'sport', 'shop', 'barrier',
  'tourism', 'historic', 'office', 'crossing', 'direction', 'tunnel', 'bridge', 'layer', 'waterway', 'area', 'man_made', 'service'];
const tags = t => Object.fromEntries(KEEP.filter(k => t?.[k]).map(k => [k, t[k]]));
const pt = n => [+n.lon.toFixed(6), +n.lat.toFixed(6)];
const ways = [], nodes = [];
for (const w of W.values()) {
  const t = tags(w.tags);
  for (const r of R.values()) if (r.tags?.type == 'multipolygon' && r.members.some(m => m.ref == w.id && m.role == 'outer')) Object.assign(t, tags(r.tags));
  if (!Object.keys(t).some(k => !['name', 'layer', 'surface'].includes(k))) continue;
  const p = w.nodes.filter(i => N.has(i));
  if (p.length > 1) ways.push({ id: w.id, t, n: t.highway ? p : undefined, p: p.map(i => pt(N.get(i))) });
}
for (const n of N.values()) { const t = tags(n.tags); if (Object.keys(t).some(k => k != 'name')) nodes.push({ t, id: n.id, p: pt(n) }); }
fs.writeFileSync(new URL('mapa.json', import.meta.url), '{"ways":[\n' + ways.map(w => JSON.stringify(w)).join(',\n') + '\n],"nodes":[\n' + nodes.map(n => JSON.stringify(n)).join(',\n') + '\n]}\n');
console.log(ways.length, 'vías,', nodes.length, 'puntos');
