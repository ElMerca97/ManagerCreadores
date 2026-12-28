#include "redtela.hpp"

#include "../gamedefines.hpp"
#include "base/geometry/trianglemeshutils.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <tuple>

void RedTela::Armar(std::vector<MaterializedTriangleMesh> &mesh) {
  std::map<std::tuple<int, int, int>, int> ids[2];
  std::set<std::pair<int, int> > unidos[2];
  for (int g = 0; g < 2; g++) { nudos[g].clear(); hilos[g].clear(); quieta[g] = true; }

  for (unsigned int m = 0; m < mesh.size(); m++) {
    int floats = mesh[m].verticesDataSize / GetTriangleMeshElementCount();
    const std::vector<unsigned int> &indices = mesh[m].indices;
    int esquinas = indices.empty() ? floats / 3 : (int)indices.size();
    for (int i = 0; i + 2 < esquinas; i += 3) { // de a triángulos
      float *v[3];
      for (int k = 0; k < 3; k++) v[k] = &mesh[m].vertices[(indices.empty() ? i + k : (int)indices[i + k]) * 3];
      // los palos no pasan de 6 cm detrás de la línea; un triángulo de la red tiene al menos un vértice más atrás
      if (std::max(std::fabs(v[0][0]), std::max(std::fabs(v[1][0]), std::fabs(v[2][0]))) < pitchHalfW + 0.12f) continue;
      int g = v[0][0] < 0 ? 0 : 1, id[3];
      Vector3 p[3];
      for (int k = 0; k < 3; k++) {
        p[k] = Vector3(v[k][0], v[k][1], v[k][2]);
        std::tuple<int, int, int> key((int)std::lround(p[k].coords[0] * 200), (int)std::lround(p[k].coords[1] * 200), (int)std::lround(p[k].coords[2] * 200));
        auto it = ids[g].find(key);
        if (it == ids[g].end()) {
          Nudo n;
          n.rest = p[k]; n.pos = p[k]; n.prev = p[k];
          n.fijo = std::fabs(p[k].coords[0]) < pitchHalfW + 0.06f || p[k].coords[2] < 0.05f; // atada a los palos y al piso
          it = ids[g].insert(std::make_pair(key, (int)nudos[g].size())).first;
          nudos[g].push_back(n);
        }
        id[k] = it->second;
        std::vector<float*> &vs = nudos[g][id[k]].vertices;
        if (std::find(vs.begin(), vs.end(), v[k]) == vs.end()) vs.push_back(v[k]);
      }
      Vector3 normal = (p[1] - p[0]).GetCrossProduct(p[2] - p[0]).GetNormalized(Vector3(0));
      Vector3 centro((g ? 1 : -1) * (pitchHalfW + goalDepth * 0.5f), 0, goalHeight * 0.5f);
      if (normal.GetDotProduct((p[0] + p[1] + p[2]) * (1.0f / 3.0f) - centro) < 0) normal = normal * -1.0f; // hacia afuera del arco
      for (int k = 0; k < 3; k++) {
        nudos[g][id[k]].normal += normal;
        int a = std::min(id[k], id[(k + 1) % 3]), b = std::max(id[k], id[(k + 1) % 3]);
        if (a != b && unidos[g].insert(std::make_pair(a, b)).second) {
          Hilo h = { a, b, (nudos[g][a].rest - nudos[g][b].rest).GetLength() };
          hilos[g].push_back(h);
        }
      }
    }
  }
  for (int g = 0; g < 2; g++) for (Nudo &n : nudos[g]) n.normal.Normalize(Vector3(0, 0, 1));
}

bool RedTela::Paso(const Vector3 &ball, float dt) {
  bool cambio = false;
  const float h = 0.005f; // paso fijo
  const int pasos = std::min(std::max((int)std::lround(dt / h), 1), 10);
  const bool adentro = std::fabs(ball.coords[0]) > pitchHalfW && std::fabs(ball.coords[0]) < pitchHalfW + goalDepth + 1.5f &&
                       std::fabs(ball.coords[1]) < goalHalfWidth + 1.0f && ball.coords[2] < goalHeight + 1.0f;

  for (int g = 0; g < 2; g++) {
    std::vector<Nudo> &ns = nudos[g];
    bool pelota = adentro && (ball.coords[0] > 0) == (g == 1);
    if (quieta[g] && pelota) { // sólo despierta si la pelota llega a tocar
      pelota = false;
      for (const Nudo &n : ns) if (!n.fijo && (ball - n.rest).GetLength() < 0.7f && (ball - n.rest).GetDotProduct(n.normal) > -0.14f) { pelota = true; break; }
    }
    if (quieta[g] && !pelota) continue;
    quieta[g] = false;

    for (int s = 0; s < pasos; s++) {
      for (Nudo &n : ns) {
        if (n.fijo) continue;
        Vector3 vel = (n.pos - n.prev) * 0.988f;
        n.prev = n.pos;
        n.pos += vel + (n.rest - n.pos) * 0.0035f; // peso y tensado la devuelven a su forma
      }
      if (pelota) for (Nudo &n : ns) {
        if (n.fijo) continue;
        Vector3 d = ball - n.pos;
        float fuera = d.GetDotProduct(n.normal);
        float lado2 = std::max(0.0f, d.GetDotProduct(d) - fuera * fuera);
        float empuje = fuera + 0.12f - lado2 * 1.1f; // bolsa redonda alrededor de la pelota
        if (lado2 < 0.5f && empuje > 0) { n.pos += n.normal * empuje; n.prev += n.normal * empuje * 0.75f; }
      }
      for (int it = 0; it < 4; it++) for (const Hilo &l : hilos[g]) {
        Nudo &a = ns[l.a], &b = ns[l.b];
        if (a.fijo && b.fijo) continue;
        Vector3 d = b.pos - a.pos;
        float len = std::max(d.GetLength(), 0.0001f), tope = l.largo * 1.05f; // el hilo tira, no empuja
        if (len <= tope) continue;
        Vector3 c = d * ((len - tope) / len * (a.fijo || b.fijo ? 1.0f : 0.5f));
        if (!a.fijo) a.pos += c;
        if (!b.fijo) b.pos -= c;
      }
    }

    float movimiento = 0;
    for (const Nudo &n : ns) movimiento = std::max(movimiento, std::max((n.pos - n.rest).GetLength() * 0.2f, (n.pos - n.prev).GetLength() * 10.0f));
    bool parar = !pelota && movimiento < 0.0012f;
    for (Nudo &n : ns) {
      if (parar) { n.pos = n.rest; n.prev = n.rest; }
      for (float *v : n.vertices) { v[0] = n.pos.coords[0]; v[1] = n.pos.coords[1]; v[2] = n.pos.coords[2]; }
    }
    quieta[g] = parar;
    cambio = true;
  }
  return cambio;
}
