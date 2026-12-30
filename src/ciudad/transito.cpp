#include "transito.hpp"

#include <cmath>
#include <cstring>

#include "../main.hpp"
#include "base/geometry/trianglemeshutils.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"

using namespace blunted;

namespace Ciudad {

  namespace {
    const int VECINOS = 12, AUTOS = 7;
    const float LEJOS = 130; // más allá desaparecen y nacen en otro lado
    float Dif(float a) { while (a > pi) a -= 2 * pi; while (a < -pi) a += 2 * pi; return a; }
    float Rumbo(const Vector3 &d) { return std::atan2(-d.coords[0], d.coords[1]); }
  }

  Transito::Transito(boost::intrusive_ptr<Node> padre, Terreno *terreno) : terreno(terreno), azar(std::random_device{}()) {
    const std::vector<Calle> &calles = terreno->Calles();
    for (size_t c = 0; c < calles.size(); c++) for (size_t i = 0; i < calles[c].nodo.size(); i++) cruces[calles[c].nodo[i]].push_back({ (int)c, (int)i });

    // gente.bin (tools/ciudad/gente.py)
    std::ifstream f(std::string(CARPETA) + "gente.bin", std::ios::binary);
    char firma[4] = {};
    unsigned int cuantas = 0, n = 0;
    f.read(firma, 4); f.read((char*)&cuantas, 4); f.read((char*)&n, 4);
    if (memcmp(firma, "GEN1", 4) != 0) cuantas = 0;
    cuadros = n;
    for (unsigned int k = 0; k < cuantas; k++) {
      Persona p;
      unsigned int nv = 0, ni = 0;
      f.read((char*)&p.ciclo, 4); f.read((char*)&nv, 4); f.read((char*)&ni, 4);
      p.n = nv;
      std::vector<unsigned short> uv(nv * 2), idx(ni);
      f.read((char*)uv.data(), nv * 4); f.read((char*)idx.data(), ni * 2);
      for (unsigned int i = 0; i < nv; i++) { p.uv.push_back(uv[i * 2] / 65535.0f); p.uv.push_back(uv[i * 2 + 1] / 65535.0f); p.uv.push_back(0); }
      p.idx.assign(idx.begin(), idx.end());
      std::vector<char> b(nv * 10);
      for (int q = 0; q <= cuadros; q++) {
        f.read(b.data(), b.size());
        std::vector<float> pos, nor;
        for (unsigned int i = 0; i < nv; i++) {
          short v[3]; signed char w[3];
          memcpy(v, &b[i * 10], 6); memcpy(w, &b[i * 10 + 6], 3);
          for (int c = 0; c < 3; c++) { pos.push_back(v[c] * 0.001f); nor.push_back(w[c] / 127.0f); }
        }
        p.pos.push_back(pos); p.nor.push_back(nor);
      }
      personas.push_back(p);
    }

    Material m;
    m.diffuseTexture = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(std::string(CARPETA) + "gente.png", true, true);
    m.shininess = 0.1f; m.specular_amount = 0.01f; m.self_illumination = Vector3(0);
    for (int k = 0; k < (personas.empty() ? 0 : VECINOS); k++) {
      Movil v;
      v.quien = k % personas.size();
      const Persona &p = personas[v.quien];
      std::string id = "ciudad_vecino" + int_to_str(k);
      boost::intrusive_ptr< Resource<GeometryData> > data(new Resource<GeometryData>(id));
      float *malla = new float[p.n * 15]();
      memcpy(malla, p.pos.back().data(), p.n * 12); memcpy(malla + p.n * 3, p.nor.back().data(), p.n * 12); memcpy(malla + p.n * 6, p.uv.data(), p.n * 12);
      data->GetResource()->SetDynamic(true);
      data->GetResource()->AddTriangleMesh(m, malla, p.n * 15, p.idx);
      v.g = boost::static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject(id, e_ObjectType_Geometry));
      GetScene3D()->CreateSystemObjects(v.g);
      v.g->SetGeometryData(data);
      v.velMax = p.ciclo > 0 ? 1.35f + 0.15f * (k % 3) : 0;
      v.g->Disable();
      padre->AddObject(v.g);
      moviles.push_back(v);
    }
    const char *modelos[AUTOS] = { "hatchback", "suv", "pickup", "omnibus", "hatchback", "suv", "hatchback" };
    const unsigned int colores[AUTOS] = { 0xE73C, 0x3A8A, 0xA145, 0xFFDF, 0x9CD3, 0xDEFB, 0x1A6F };
    for (int k = 0; k < AUTOS; k++) {
      Movil v;
      v.auto_ = true;
      v.g = terreno->Modelo(modelos[k], colores[k]);
      if (!v.g) continue;
      v.velMax = k == 3 ? 8 : 9 + k * 0.4f;
      v.g->Disable();
      padre->AddObject(v.g);
      moviles.push_back(v);
    }
  }

  // punto de la calle, corrido a la vereda o al carril (se maneja por la derecha)
  Vector3 Transito::Lugar(const Movil &m, Vector3 *dir) const {
    const Calle &c = terreno->Calles()[m.calle];
    const Vector3 &a = c.p[m.tramo], &b = c.p[m.tramo + m.sentido];
    Vector3 d = (b - a).GetNormalized(Vector3(0, 1, 0));
    if (dir) *dir = d;
    return a + (b - a) * m.t + Vector3(d.coords[1], -d.coords[0], 0) * m.lado;
  }

  bool Transito::Nacer(Movil &m, const Vector3 &p, float camYaw) {
    const std::vector<Calle> &calles = terreno->Calles();
    for (int intento = 0; intento < 40; intento++) {
      int c = std::uniform_int_distribution<int>(0, calles.size() - 1)(azar);
      const Calle &k = calles[c];
      if (k.servicio) continue;
      int i = std::uniform_int_distribution<int>(0, k.p.size() - 2)(azar);
      if ((k.p[i] - p).GetLength() > LEJOS + 60) continue;
      m.calle = c;
      m.sentido = k.mano || azar() % 2 ? 1 : -1;
      if (!m.auto_ && azar() % 2) m.sentido = -m.sentido;
      m.tramo = m.sentido > 0 ? i : i + 1;
      m.t = std::uniform_real_distribution<float>(0, 1)(azar);
      m.lado = m.auto_ ? (k.mano ? k.ancho * 0.12f : k.ancho * 0.25f) : (k.ancho * 0.5f + 1.5f) * (azar() % 2 ? 1 : -1);
      Vector3 d, q = Lugar(m, &d), r = q - p;
      float l = r.GetLength(), frente = std::fabs(Dif(Rumbo(r) - camYaw));
      if (l > LEJOS - 10 || l < 25 || (frente < 0.9f && l < (m.auto_ ? 90 : 70))) continue; // que no aparezcan a la vista
      if (!m.auto_ && terreno->En(q.coords[0], q.coords[1]) >= 2) continue;
      m.pos = q; m.rumbo = Rumbo(d); m.vel = m.velMax; m.vivo = true;
      return true;
    }
    return false;
  }

  void Transito::Andar(Movil &m, const Vector3 &jugador, float dt) {
    const std::vector<Calle> &calles = terreno->Calles();
    const Calle &c = calles[m.calle];
    Vector3 d, meta = Lugar(m, &d);
    float largo = std::max(0.1f, (float)(c.p[m.tramo + m.sentido] - c.p[m.tramo]).GetLength()), quiere = m.velMax;
    if (m.auto_) {
      float resta = largo * (1 - m.t);
      if (resta < 14 && cruces[c.nodo[m.tramo + m.sentido]].size() > 1) quiere = std::min(quiere, 4.0f); // esquina
      Vector3 frente(-std::sin(m.rumbo), std::cos(m.rumbo), 0);
      auto frenar = [&](const Vector3 &q, float ancho) {
        Vector3 r = q - m.pos;
        float a = r.GetDotProduct(frente), l = std::fabs(r.coords[0] * frente.coords[1] - r.coords[1] * frente.coords[0]);
        if (a > 0 && a < 13 && l < ancho) quiere = a < 6.5f ? 0 : std::min(quiere, (a - 6.5f) * 1.2f);
      };
      frenar(jugador, 1.9f);
      for (const Movil &o : moviles) if (&o != &m && o.vivo) frenar(o.pos, o.auto_ ? 1.8f : 1.5f);
    } else if ((jugador - m.pos).GetLength() < 1.1f) quiere = 0; // se para a mirarte
    m.vel += clamp(quiere - m.vel, -9.0f * dt, 3.0f * dt);
    m.t += m.vel * dt / largo;
    while (m.t >= 1) {
      m.t = (m.t - 1) * largo;
      int punto = m.tramo + m.sentido, nodo = c.nodo[punto];
      std::vector<Movil> salidas; // las calles que salen de esa esquina, menos volver por donde vino
      for (auto &x : cruces[nodo]) for (int s = -1; s <= 1; s += 2) {
        const Calle &k = calles[x.first];
        if (x.second + s < 0 || x.second + s >= (int)k.p.size() || (x.first == m.calle && x.second == punto && s == -m.sentido)) continue;
        if (m.auto_ && ((k.mano && s < 0) || k.servicio)) continue;
        Movil n = m;
        n.calle = x.first; n.tramo = x.second; n.sentido = s;
        n.lado = m.auto_ ? (k.mano ? k.ancho * 0.12f : k.ancho * 0.25f) : (k.ancho * 0.5f + 1.5f) * (m.lado > 0 ? 1 : -1);
        salidas.push_back(n);
        if (x.first == m.calle) salidas.push_back(n); // lo más común es seguir derecho
      }
      if (salidas.empty()) { m.vivo = false; return; }
      const Movil &n = salidas[azar() % salidas.size()];
      m.calle = n.calle; m.tramo = n.tramo; m.sentido = n.sentido; m.lado = n.lado;
      const Calle &k = calles[m.calle];
      m.t /= std::max(0.1f, (float)(k.p[m.tramo + m.sentido] - k.p[m.tramo]).GetLength());
      if (m.t >= 1) m.t = 0.99f;
      meta = Lugar(m, &d);
      break;
    }
    // las esquinas se doblan de a poco: persigue el punto de la calle
    meta = Lugar(m, &d);
    Vector3 r = meta - m.pos;
    float l = r.GetLength();
    if (l > 25) m.pos = meta; else if (l > 0.01f) m.pos += r * std::min(1.0f, (m.vel + 0.4f) * 1.6f * dt / l);
    Vector3 mira = d * 3.0f + r;
    if (m.vel > 0.05f) m.rumbo += Dif(Rumbo(mira) - m.rumbo) * std::min(1.0f, dt * (m.auto_ ? 3.0f : 6.0f));
    m.fase += m.vel * dt;
  }

  void Transito::Dibujar(Movil &m, bool deformar) {
    if (m.auto_ || !deformar) return;
    const Persona &p = personas[m.quien];
    float metros = p.ciclo * 1.35f; // el paso de Rocketbox: unos 1,35 m/s
    float f = m.fase / metros; f = (f - std::floor(f)) * cuadros;
    int i = int(f) % cuadros, j = (i + 1) % cuadros;
    float b = f - std::floor(f);
    if (m.vel < 0.1f) { i = j = cuadros; b = 0; }
    boost::intrusive_ptr< Resource<GeometryData> > data = m.g->GetGeometryData();
    data->resourceMutex.lock();
    float *v = data->GetResource()->GetTriangleMeshesRef()[0].vertices;
    const float *a0 = p.pos[i].data(), *a1 = p.pos[j].data(), *n0 = p.nor[i].data(), *n1 = p.nor[j].data();
    for (int k = 0; k < p.n * 3; k++) { v[k] = a0[k] * (1 - b) + a1[k] * b; v[p.n * 3 + k] = n0[k] * (1 - b) + n1[k] * b; }
    data->resourceMutex.unlock();
    m.g->OnUpdateGeometryData(false);
  }

  void Transito::Paso(const Vector3 &p, float camYaw, const Vector3 &origen, float noche, float dt) {
    vuelta++;
    int gente = 0, sombras = 1; // sin mapa de sombras: la 0 es el jugador (ciudad.cpp) y siguen los peatones cercanos
    for (size_t k = 0; k < moviles.size(); k++) {
      Movil &m = moviles[k];
      if (!m.auto_ && noche > 0.6f && ++gente > VECINOS / 3) { if (m.vivo && (m.pos - p).GetLength() > 50) { m.vivo = false; m.g->Disable(); } if (!m.vivo) continue; }
      if (m.vivo && (m.pos - p).GetLength() > LEJOS + 25) m.vivo = false;
      if (!m.vivo) {
        m.g->Disable();
        if ((vuelta + k) % 10 != 0 || !Nacer(m, p, camYaw)) continue;
        m.g->Enable();
      }
      Andar(m, p, dt);
      if (!m.vivo) { m.g->Disable(); continue; }
      Vector3 r = m.pos - p;
      float l = r.GetLength();
      bool alaVista = std::fabs(Dif(Rumbo(r) - camYaw)) < 1.0f || l < 6;
      Dibujar(m, alaVista && (l < 30 || (vuelta + k) % 3 == 0));
      Quaternion q; q.SetAngleAxis(m.rumbo + (m.auto_ ? pi * 0.5f : pi), Vector3(0, 0, 1)); // los autos miran a +x; la gente, a -y
      m.g->SetRotation(q, false);
      m.g->SetPosition(m.pos - origen + Vector3(0, 0, terreno->En(m.pos.coords[0], m.pos.coords[1]) == 1 ? 0 : 0.15f), true);
      if (!m.auto_ && l < 35 && sombras < 14) { float *s = &blobShadows.data[sombras++ * 3]; s[0] = m.pos.coords[0] - origen.coords[0]; s[1] = m.pos.coords[1] - origen.coords[1]; s[2] = 1.8f; }
    }
    blobShadows.count = sombras;
  }

}
