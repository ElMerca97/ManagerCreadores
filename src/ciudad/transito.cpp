#include "transito.hpp"

#include <algorithm>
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
    const float CERCA = 65; // a pie, los vecinos nacen a esta distancia: si no, casi no te cruzás con nadie
    float Dif(float a) { while (a > pi) a -= 2 * pi; while (a < -pi) a += 2 * pi; return a; }
    float Rumbo(const Vector3 &d) { return std::atan2(-d.coords[0], d.coords[1]); }
    bool Avenida(const Calle &c) { return c.ancho >= 9 || (c.mano && c.ancho > 7 && c.ancho < 7.5f); } // anchos de tools/ciudad/ciudad.py: las de barrio miden 7.6
  }

  void Faros(LucesFX &luces, const Vector3 &p, const Vector3 &origen, const Vector3 &ojo, float rumbo, const Vehiculo &v, float fuerza, bool frena, bool alumbra) {
    const Vector3 f(-std::sin(rumbo), std::cos(rumbo), 0), d(f.coords[1], -f.coords[0], 0), q = p - origen, mira = (ojo - p).GetNormalized(Vector3(0, 0, 1));
    const bool moto = v.ancho < 1;
    const float alto = moto ? 0.95f : v.largo > 9 ? 0.85f : 0.55f + v.largo * 0.05f, frente = mira.GetDotProduct(f), medio = v.largo * 0.5f;
    const Vector3 blanca(1.0f, 0.93f, 0.80f), roja(1.0f, 0.06f, 0.03f);
    for (int lado = moto ? 0 : -1; lado <= 1; lado += 2) {
      const Vector3 w = moto ? Vector3(0) : d * (lado * (v.ancho * 0.5f - 0.27f));
      if (frente > 0.05f) luces.Brillo(q + f * medio + w + Vector3(0, 0, alto), moto ? 0.24f : 0.32f, blanca * (3.0f * fuerza * std::sqrt(frente)));
      if (frente < -0.05f) luces.Brillo(q - f * medio + w + Vector3(0, 0, moto ? 0.35f : alto + 0.15f), moto ? 0.18f : 0.26f, roja * ((frena ? 4.0f : 1.3f) * std::max(fuerza, frena ? 0.6f : 0.0f) * std::sqrt(-frente)));
      if (moto) break;
    }
    if (alumbra) luces.Foco(q + f * (medio + 0.15f) + Vector3(0, 0, alto), moto ? 18.0f : 34.0f, (f + Vector3(0, 0, moto ? -0.16f : -0.07f)).GetNormalized(), moto ? 0.86f : 0.88f, blanca * ((moto ? 4.0f : 9.0f) * fuerza), moto ? 0.02f : 0.035f);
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
      const float medios[AUTOS] = { 2, 2.4f, 2.8f, 6, 2, 2.4f, 2 };
      v.medio = medios[k];
      v.ancho = k == 3 ? 2.5f : 1.8f;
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

  bool Transito::Carril(const Movil &m, float *lado) const {
    const Calle &c = terreno->Calles()[m.calle];
    Movil q = m;
    q.lado = 0;
    Vector3 d, p = Lugar(q, &d), der(d.coords[1], -d.coords[0], 0);
    const float normal = c.mano ? c.ancho * 0.12f : c.ancho * 0.25f, menos = c.mano ? -c.ancho * 0.25f : 0;
    int menosTapado = 1000;
    for (float o = normal; o > menos - 0.01f; o -= 0.2f) {
      int tapado = 0;
      // lo que va a ocupar el auto: de donde está (o, si recién nace, 7 m atrás) hasta la guía y un poco más
      Vector3 fin = p + der * o + d * 2, r = fin - (m.vivo ? m.pos : fin - d * 9);
      float l = r.GetLength();
      if (l < 0.5f) continue;
      r = r / l;
      for (float s = m.vivo ? m.medio * 0.5f : 0; s <= l; s += 1.2f) for (float w = -1.05f; w < 1.1f; w += 1.05f) {
        Vector3 v = fin - r * (l - s) + Vector3(r.coords[1], -r.coords[0], 0) * w;
        bool libre = terreno->En(v.coords[0], v.coords[1]) < 2;
        for (const Obstaculo &x : frente) if (x.quieto) { // el auto del jugador, estacionado
          Vector3 g(-std::sin(x.rumbo), std::cos(x.rumbo), 0), e = v - x.pos;
          libre &= (e - g * clamp(e.GetDotProduct(g), -x.medio, x.medio)).GetLength() > 1.15f;
        }
        tapado += !libre;
      }
      if (tapado < menosTapado) { menosTapado = tapado; *lado = o; }
      if (tapado == 0) return true;
    }
    return m.vivo && menosTapado < 1000; // andando: el que menos toca
  }

  bool Transito::Vereda(const Movil &m) const {
    const Calle &c = terreno->Calles()[m.calle];
    const Vector3 &a = c.p[m.tramo], &b = c.p[m.tramo + m.sentido];
    float largo = (b - a).GetLength(), asfalto = 0;
    auto esquina = [&](int punto) { // 3 calles o más; en una curva, la punta del tramo no es una esquina
      int brazos = 0;
      for (auto &x : cruces.at(c.nodo[punto])) { const Calle &k = terreno->Calles()[x.first]; if (!k.servicio) brazos += (x.second > 0) + (x.second < (int)k.p.size() - 1); }
      return brazos >= 3;
    };
    bool desde = esquina(m.tramo), hasta = esquina(m.tramo + m.sentido);
    Movil q = m;
    for (float s = 0.5f; s < largo; s += 0.75f) {
      q.t = s / largo;
      Vector3 v = Lugar(q, 0);
      int en = terreno->En(v.coords[0], v.coords[1]);
      asfalto = en == 1 && !(desde && s <= 9) && !(hasta && s >= largo - 9) ? asfalto + 0.75f : 0; // cruza una entrada de autos o una esquina, pero no camina por la calle
      if (en >= 2 || asfalto > 4) return false;
    }
    return true;
  }

  bool Transito::Nacer(Movil &m, const Vector3 &p, float camYaw, float lejos) {
    const std::vector<Calle> &calles = terreno->Calles();
    for (int intento = 0; intento < 120; intento++) {
      int c = std::uniform_int_distribution<int>(0, calles.size() - 1)(azar);
      const Calle &k = calles[c];
      if (k.servicio || (m.medio > 4 && !Avenida(k))) continue;
      int i = std::uniform_int_distribution<int>(0, k.p.size() - 2)(azar);
      if ((k.p[i] - p).GetLength() > lejos + 60) continue;
      m.calle = c;
      m.sentido = (m.auto_ && k.mano) || azar() % 2 ? 1 : -1;
      m.tramo = m.sentido > 0 ? i : i + 1;
      m.t = std::uniform_real_distribution<float>(0, 1)(azar);
      m.lado = (k.ancho * 0.5f + 1.5f) * (azar() % 2 ? 1 : -1);
      if (m.auto_ ? !Carril(m, &m.lado) : !Vereda(m)) continue;
      Vector3 d, q = Lugar(m, &d), r = q - p;
      float l = r.GetLength(), frente = std::fabs(Dif(Rumbo(r) - camYaw));
      if (l > lejos - 10 || l < 25 || (frente < 0.9f && l < lejos * (m.auto_ ? 0.7f : 0.55f))) continue; // que no aparezcan a la vista
      if (terreno->En(q.coords[0], q.coords[1]) != (m.auto_ ? 1 : 0)) continue;
      bool ocupado = false;
      for (const Movil &o : moviles) ocupado |= &o != &m && o.vivo && (o.pos - q).GetLength() < o.medio + m.medio + 2;
      if (ocupado) continue;
      m.pos = q; m.rumbo = Rumbo(d); m.vel = m.velMax; m.parado = 0; m.vivo = true;
      return true;
    }
    return false;
  }

  bool Transito::Seguir(Movil &m) {
    const std::vector<Calle> &calles = terreno->Calles();
    int punto = m.tramo + m.sentido, nodo = calles[m.calle].nodo[punto];
    Vector3 d0, d1, p0 = Lugar(m, &d0);
    std::vector<Movil> salidas; // las calles que salen de esa esquina, menos volver por donde vino
    for (auto &x : cruces[nodo]) for (int s = -1; s <= 1; s += 2) {
      const Calle &k = calles[x.first];
      if (x.second + s < 0 || x.second + s >= (int)k.p.size() || (x.first == m.calle && x.second == punto && s == -m.sentido)) continue;
      if (k.servicio || (m.auto_ && k.mano && s < 0) || (m.medio > 4 && k.ancho < 7)) continue;
      Movil n = m;
      n.calle = x.first; n.tramo = x.second; n.sentido = s;
      n.lado = m.auto_ ? (k.mano ? k.ancho * 0.12f : k.ancho * 0.25f) : (k.ancho * 0.5f + 1.5f) * (m.lado > 0 ? 1 : -1);
      if (!m.auto_ && !Vereda(n)) continue;
      // empieza donde se cruzan los dos carriles: así la curva no hace un zigzag
      n.t = 0;
      Vector3 p1 = Lugar(n, &d1), r = p1 - p0;
      float cruz = d0.coords[0] * d1.coords[1] - d0.coords[1] * d1.coords[0], largo = std::max(0.1f, (float)(k.p[x.second + s] - k.p[x.second]).GetLength());
      if (m.auto_ && d0.GetDotProduct(d1) < -0.7f) continue; // no pega la vuelta en U
      if (std::fabs(cruz) > 0.17f) n.t = clamp((r.coords[1] * d0.coords[0] - r.coords[0] * d0.coords[1]) / -cruz, -12.0f, std::min(12.0f, largo)) / largo;
      salidas.push_back(n);
      if (x.first == m.calle) salidas.push_back(n); // lo más común es seguir derecho
    }
    if (m.medio > 4 && std::any_of(salidas.begin(), salidas.end(), [&](const Movil &s) { return Avenida(calles[s.calle]); })) // los colectivos, por las avenidas mientras se pueda: en las de barrio muerden el cordón al doblar
      salidas.erase(std::remove_if(salidas.begin(), salidas.end(), [&](const Movil &s) { return !Avenida(calles[s.calle]); }), salidas.end());
    if (salidas.empty()) {
      if (m.auto_) return false;
      m.tramo = punto; m.sentido = -m.sentido; m.lado = -m.lado; m.t = 0; // el peatón da la vuelta por la misma vereda
      return true;
    }
    Movil n = salidas[azar() % salidas.size()];
    m.calle = n.calle; m.tramo = n.tramo; m.sentido = n.sentido; m.lado = n.lado; m.t = n.t;
    return true;
  }

  bool Transito::Avanzar(Movil &m, float metros) {
    const Calle &c = terreno->Calles()[m.calle];
    m.t += metros / std::max(0.1f, (float)(c.p[m.tramo + m.sentido] - c.p[m.tramo]).GetLength());
    if (m.t >= 1 && !Seguir(m)) { m.t = 1; return false; }
    float lado;
    if (m.auto_ && Carril(m, &lado)) m.lado += clamp(lado - m.lado, -metros * 0.5f, metros * 0.5f);
    return true;
  }

  void Transito::Andar(Movil &m, const Vector3 &jugador, float dt, bool maneja, bool alaVista) {
    const float delante = m.auto_ ? 3 + m.medio : 1.0f; // cuánto se adelanta la guía
    bool sigue = true;
    for (int i = 0; i < 80 && sigue && (Lugar(m, 0) - m.pos).GetLength() < delante; i++) sigue = Avanzar(m, 0.25f);
    Vector3 r = Lugar(m, 0) - m.pos;
    float giro = Dif(Rumbo(r) - m.rumbo), quiere = m.velMax;
    if (!sigue) { // la calle se termina: espera ahí y desaparece cuando no lo mirás
      quiere = 0;
      if (!alaVista) { m.vivo = false; return; }
    }
    if (m.auto_) {
      if (std::fabs(giro) > 0.12f) quiere = std::min(quiere, 4.0f); // esquina
      const Calle &c = terreno->Calles()[m.calle];
      if ((c.p[m.tramo + m.sentido] - m.pos).GetLength() < 16 && cruces[c.nodo[m.tramo + m.sentido]].size() > 1) quiere = std::min(quiere, 5.0f);
      Vector3 f(-std::sin(m.rumbo), std::cos(m.rumbo), 0);
      m.porVos = false;
      auto frenar = [&](const Vector3 &q, float medio, float ancho) {
        Vector3 r = q - m.pos;
        float a = r.GetDotProduct(f) - m.medio - medio, l = std::fabs(r.coords[0] * f.coords[1] - r.coords[1] * f.coords[0]);
        if (a > -medio && a < 9 && l < ancho) quiere = std::min(quiere, std::max(0.0f, (a - 1.8f) * 1.2f));
      };
      const float libre = quiere;
      for (const Obstaculo &o : frente) frenar(o.pos, o.medio, 1.9f);
      m.porVos = quiere < libre && quiere < 0.5f;
      for (const Movil &o : moviles) if (&o != &m && o.vivo && !(m.parado > 3 && o.auto_ && o.parado > 3 && &m < &o)) frenar(o.pos, o.auto_ ? o.medio : 0.3f, o.auto_ ? 1.8f : 1.5f); // trabados entre dos: pasa uno
    } else {
      if (!maneja && (jugador - m.pos).GetLength() < 1.1f) quiere = 0; // se para a mirarte
      if (m.charla > 0) { m.charla -= dt; quiere = 0; giro = Dif(Rumbo(jugador - m.pos) - m.rumbo); } // te habla: se da vuelta hacia vos
      if (std::fabs(giro) > 0.9f) quiere = std::min(quiere, 0.3f); // gira en el lugar
    }
    m.frena = quiere < m.vel - 0.4f || m.vel < 0.3f;
    m.vel += clamp(quiere - m.vel, -9.0f * dt, 3.0f * dt);
    m.parado = m.vel < 0.2f ? m.parado + dt : 0;
    if (m.parado > 15 && !alaVista) { m.vivo = false; return; }
    // avanza siempre hacia donde mira: nunca de costado. El auto dobla sobre el eje de atrás
    const float eje = m.auto_ ? m.medio * 0.6f : 0;
    m.pos -= Vector3(-std::sin(m.rumbo), std::cos(m.rumbo), 0) * (eje - m.vel * dt);
    if (m.auto_) m.rumbo += m.vel * dt * clamp(2 * std::sin(clamp(giro, -pi * 0.5f, pi * 0.5f)) / delante, -1 / 4.2f, 1 / 4.2f);
    else if (m.velMax > 0) m.rumbo += giro * std::min(1.0f, dt * 7);
    m.rumbo = Dif(m.rumbo);
    m.pos += Vector3(-std::sin(m.rumbo), std::cos(m.rumbo), 0) * eje;
    m.fase += m.vel * dt;
  }

  bool Transito::Choca(const Vector3 &p, float rumbo, float largo, float ancho) const {
    Vector3 f(-std::sin(rumbo), std::cos(rumbo), 0);
    for (const Movil &o : moviles) if (o.vivo) {
      float oa = o.auto_ ? 1.0f : 0.25f, lejos = (o.pos - p).GetLength();
      if (lejos > largo * 0.5f + o.medio + 1) continue;
      Vector3 g(-std::sin(o.rumbo), std::cos(o.rumbo), 0);
      for (float a = -1; a <= 1; a += 0.25f) for (float b = -1; b <= 1; b += 0.25f) { // cada uno, una fila de discos a lo largo
        Vector3 d = p + f * (a * (largo * 0.5f - ancho * 0.5f)) - o.pos - g * (b * (o.medio - oa));
        if (d.GetLength() < ancho * 0.5f + oa) return true;
      }
    }
    return false;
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

  void Transito::Paso(const Vector3 &p, float camYaw, const Vector3 &origen, float noche, float dt, const std::vector<Obstaculo> &obstaculos, bool maneja, LucesFX &luces, const Vector3 &ojo, float faros) {
    vuelta++;
    ruido = 0; bocina = false; habla = -1;
    callado -= dt; sinBocina -= dt;
    std::vector<std::pair<float, size_t>> alumbran;
    frente = obstaculos;
    int gente = 0, sombras = 1; // sin mapa de sombras: la 0 es el jugador (ciudad.cpp) y siguen los peatones cercanos
    for (size_t k = 0; k < moviles.size(); k++) {
      Movil &m = moviles[k];
      if (!m.auto_ && noche > 0.6f && ++gente > VECINOS / 3) { if (m.vivo && (m.pos - p).GetLength() > 50) { m.vivo = false; m.g->Disable(); } if (!m.vivo) continue; }
      const float lejos = m.auto_ || maneja ? LEJOS : CERCA;
      if (m.vivo && (m.pos - p).GetLength() > lejos + 25) m.vivo = false;
      if (!m.vivo) {
        m.g->Disable();
        if ((vuelta + k) % 10 != 0 || !Nacer(m, p, camYaw, lejos)) continue;
        m.g->Enable();
      }
      Vector3 r = m.pos - p;
      float l = r.GetLength();
      bool alaVista = std::fabs(Dif(Rumbo(r) - camYaw)) < 1.0f || l < 6;
      Andar(m, p, dt, maneja, alaVista);
      if (!m.vivo) { m.g->Disable(); continue; }
      if (m.auto_) {
        ruido = std::max(ruido, clamp(1 - l / 45, 0.0f, 1.0f) * clamp(1 - l / 45, 0.0f, 1.0f) * (0.25f + 0.75f * std::min(1.0f, m.vel / 9)));
        if (m.porVos && m.parado > 2.2f && l < 15 && sinBocina < 0) { bocina = true; sinBocina = 7; }
        if (faros > 0 && l < 90) alumbran.push_back({ l, k });
      } else if (!maneja && callado < 0 && l < 5 && m.velMax > 0 && alaVista) { habla = k; m.charla = 5; callado = 16; }
      Dibujar(m, alaVista && (l < 30 || (vuelta + k) % 3 == 0));
      Quaternion q; q.SetAngleAxis(m.rumbo + (m.auto_ ? 0 : pi), Vector3(0, 0, 1)); // los autos miran a +y; la gente, a -y
      m.g->SetPosition(m.pos - origen + Vector3(0, 0, terreno->En(m.pos.coords[0], m.pos.coords[1]) == 1 ? 0 : 0.15f), false);
      m.g->SetRotation(q, true); // la última y con aviso: SetPosition sola no pasa el giro a la pantalla
      if (!m.auto_ && l < 35 && sombras < 14) { float *s = &blobShadows.data[sombras++ * 3]; s[0] = m.pos.coords[0] - origen.coords[0]; s[1] = m.pos.coords[1] - origen.coords[1]; s[2] = 1.8f; }
    }
    blobShadows.count = sombras;
    std::sort(alumbran.begin(), alumbran.end());
    for (size_t i = 0; i < alumbran.size(); i++) {
      const Movil &m = moviles[alumbran[i].second];
      Vehiculo v = {};
      v.largo = m.medio * 2; v.ancho = m.ancho;
      Faros(luces, m.pos, origen, ojo, m.rumbo, v, faros, m.frena, i < (graphicsQuality <= e_Quality_Low ? 2 : 5));
    }

    static const bool perf = getenv("CREADORES_PERF") != 0; // control: autos con una rueda fuera de la calle, atravesados o encimados, y gente fuera de la vereda
    static int n = 0, fuera = 0, cruzados = 0, encima = 0, gentes = 0, enCalle = 0, tapados = 0;
    if (!perf || vuelta % 10) return;
    for (const Movil &m : moviles) if (m.vivo) {
      Vector3 f(-std::sin(m.rumbo), std::cos(m.rumbo), 0), s(f.coords[1], -f.coords[0], 0), d;
      Lugar(m, &d);
      if (!m.auto_) { int en = terreno->En(m.pos.coords[0], m.pos.coords[1]); gentes++; enCalle += en == 1; tapados += en > 1; continue; }
      bool mal = false, toca = false;
      for (float a : { -0.8f, 0.0f, 0.8f }) for (float b : { -0.8f, 0.8f }) { Vector3 q = m.pos + f * (a * m.medio) + s * b; int en = terreno->En(q.coords[0], q.coords[1]); mal |= en != 1; toca |= en > 1; }
      if (mal) Log(e_Notice, "Ciudad", "fuera", real_to_str(m.pos.coords[0]) + " " + real_to_str(m.pos.coords[1]) + " rumbo " + real_to_str(m.rumbo) + " medio " + real_to_str(m.medio) + " vel " + real_to_str(m.vel) + " lado " + real_to_str(m.lado) + (toca ? " TOCA " : " ") + terreno->Calles()[m.calle].nombre);
      n++; fuera += mal; encima += toca; cruzados += std::fabs(Dif(Rumbo(d) - m.rumbo)) > 0.6f;
    }
    if (vuelta % 600 == 0 && n) { Log(e_Notice, "Ciudad", "transito", "autos " + int_to_str(n) + " fuera " + int_to_str(fuera) + " tocando " + int_to_str(encima) + " girando " + int_to_str(cruzados) + " gente " + int_to_str(gentes) + " en la calle " + int_to_str(enCalle) + " tapada " + int_to_str(tapados)); n = fuera = encima = cruzados = gentes = enCalle = tapados = 0; }
  }

}
