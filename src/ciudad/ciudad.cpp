#include "ciudad.hpp"

#include <cmath>
#include <fstream>
#include <set>
#include <SDL2/SDL.h>

#include "../main.hpp"
#include "cuerpo.hpp"
#include "terreno.hpp"
#include "transito.hpp"
#include "managers/usereventmanager.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"
#include "systems/graphics/rendering/interface_renderer3d.hpp"

using namespace blunted;

namespace Ciudad {

  namespace {
    std::mutex estadoMutex;
    Estado estado;
    PlayerPreview::Look aspecto;
    int versionAspecto = 0, versionLugar = 0;

    const float VISTA = 430, CERCA = 105; // metros hasta el centro de la cuadra: calles y casas / árboles, autos y muebles completos
    const float FOV = 52;

    float Dif(float a) { while (a > pi) a -= 2 * pi; while (a < -pi) a += 2 * pi; return a; }
    float Suave(float a, float b, float x) { x = clamp((x - a) / (b - a), 0.0f, 1.0f); return x * x * (3 - 2 * x); }
    Vector3 Adelante(float rumbo) { return Vector3(-std::sin(rumbo), std::cos(rumbo), 0); }
    double Ahora() { return SDL_GetPerformanceCounter() * 1000.0 / SDL_GetPerformanceFrequency(); }
  }

  // ---------- lugares

  const std::vector<Lugar> &Lugares() {
    static const std::vector<Lugar> lugares = [] {
      std::vector<Lugar> r;
      std::ifstream f(std::string(CARPETA) + "lugares.txt");
      for (std::string l; std::getline(f, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        std::vector<std::string> c;
        for (size_t a = 0; a <= l.size();) { size_t b = std::min(l.find('|', a), l.size()); c.push_back(l.substr(a, b - a)); a = b + 1; }
        if (c.size() < 5) continue;
        Lugar p;
        size_t dos = c[0].find(':');
        p.tipo = c[0].substr(0, dos);
        if (dos != std::string::npos) p.club = atoi(c[0].c_str() + dos + 1);
        p.x = (float)atof(c[1].c_str()); p.y = (float)atof(c[2].c_str());
        p.rumbo = (float)atof(c[3].c_str()) - pi * 0.5f; // en el archivo, el ángulo desde el este
        p.nombre = c[4];
        if (c.size() > 6) { p.largo = (float)atof(c[5].c_str()); p.ancho = (float)atof(c[6].c_str()); }
        r.push_back(p);
      }
      return r;
    }();
    return lugares;
  }

  int Buscar(const std::string &tipo, float x, float y) {
    int mejor = -1;
    float d = 1e12f;
    const std::vector<Lugar> &l = Lugares();
    for (size_t i = 0; i < l.size(); i++) {
      float dx = l[i].x - x, dy = l[i].y - y, q = dx * dx + dy * dy;
      if (l[i].tipo == tipo && q < d) { d = q; mejor = i; }
    }
    return mejor;
  }

  int Sede(int club) {
    const std::vector<Lugar> &l = Lugares();
    for (size_t i = 0; i < l.size(); i++) if (l[i].tipo == "sede" && l[i].club == club) return i;
    return -1;
  }

  int CanchaDe(int club) {
    int s = Sede(club);
    return s < 0 ? Buscar("cancha", 0, 0) : Buscar("cancha", Lugares()[s].x, Lugares()[s].y);
  }

  Estado Ver() { std::lock_guard<std::mutex> l(estadoMutex); return estado; }
  void Poner(const Estado &e) { std::lock_guard<std::mutex> l(estadoMutex); bool lista = estado.lista && std::hypot(e.x - estado.x, e.y - estado.y) < 40; estado = e; estado.lista = lista; versionLugar++; }
  void Ajustar(float minuto, float energia) { std::lock_guard<std::mutex> l(estadoMutex); estado.minuto = minuto; estado.energia = energia; }
  void Control(bool activo) { std::lock_guard<std::mutex> l(estadoMutex); estado.control = activo; }
  void Destino(int lugar) { std::lock_guard<std::mutex> l(estadoMutex); estado.destino = lugar; }
  void Aspecto(const PlayerPreview::Look &k) {
    std::lock_guard<std::mutex> l(estadoMutex);
    const PlayerPreview::Look &a = aspecto;
    if (versionAspecto && a.skin == k.skin && a.hairstyle == k.hairstyle && a.haircolor == k.haircolor && a.kit == k.kit && a.height == k.height &&
        a.eyes == k.eyes && a.eyeColor == k.eyeColor && a.nose == k.nose && a.lips == k.lips && a.scan == k.scan) return; // igual: no hay que rearmarlo
    aspecto = k;
    versionAspecto++;
  }

  // ---------- escena

  Escena::Escena() : fin(false), px(0), py(0) {
    Log(e_Notice, "Ciudad", "Escena", "arranca");
    Estado e = Ver();
    px = e.x; py = e.y;
    origen = Vector3(std::floor(e.x), std::floor(e.y), 0);
    camYaw = e.camara;
    nodo = boost::intrusive_ptr<Node>(new Node("ciudad"));
    terreno = new Terreno();

    camara = boost::static_pointer_cast<Camera>(ObjectFactory::GetInstance().CreateObject("camera_ciudad", e_ObjectType_Camera));
    GetScene3D()->CreateSystemObjects(camara);
    camara->Init();
    camara->SetFOV(FOV);
    camara->SetCapping(0.2f, 650.0f);
    nodo->AddObject(camara);

    for (int i = 0; i < 9; i++) {
      boost::intrusive_ptr<Light> l = boost::static_pointer_cast<Light>(ObjectFactory::GetInstance().CreateObject(i ? "ciudad_foco" + int_to_str(i) : "ciudad_sol", e_ObjectType_Light));
      GetScene3D()->CreateSystemObjects(l);
      l->SetType(i ? e_LightType_Point : e_LightType_Directional);
      l->SetShadow(i == 0 && GetGraphicsPreset().shadowMapSize != 0);
      l->SetRadius(i ? 17.0f : 1000000.0f);
      l->SetColor(Vector3(0));
      if (i) l->Disable();
      nodo->AddObject(l);
      (i ? focos[i - 1] : sol) = l;
    }
    cuerpo = 0;
    transito = new Transito(nodo, terreno);
    cinemaFX.ciudad = true;
    GetGraphicsSystem()->getPhaseMutex.lock();
    GetScene3D()->AddNode(nodo);
    GetGraphicsSystem()->getPhaseMutex.unlock();
    hilo = std::thread([this] { Cargar(); });
  }

  Escena::~Escena() {
    fin = true;
    hilo.join();
    blobShadows.count = 0;
    delete transito;
    delete cuerpo;
    GetGraphicsSystem()->getPhaseMutex.lock();
    PlayerPreview::Destroy(nodo);
    cuadras.clear();
    camara.reset(); sol.reset();
    for (auto &f : focos) f.reset();
    GetScene3D()->DeleteNode(nodo);
    nodo.reset();
    cinemaFX.ciudad = false; cinemaFX.night = 0; cinemaFX.ambiente = 1;
    GetGraphicsSystem()->getPhaseMutex.unlock();
    delete terreno;
    Limpiar();
    std::lock_guard<std::mutex> l(estadoMutex);
    estado.lista = false;
  }

  void Escena::Cargar() {
    while (!fin) if (!PasoDeCarga()) SDL_Delay(60);
  }

  void Escena::Agregar(boost::intrusive_ptr<Geometry> &donde, int i, int j, boost::intrusive_ptr<Geometry> g) {
    if (!g) return;
    GetGraphicsSystem()->getPhaseMutex.lock();
    mutex.lock();
    g->SetPosition(Vector3(terreno->x0 + i * terreno->lado, terreno->y0 + j * terreno->lado, 0) - origen);
    nodo->AddObject(g);
    donde = g;
    mutex.unlock();
    GetGraphicsSystem()->getPhaseMutex.unlock();
  }

  void Escena::Sacar(boost::intrusive_ptr<Geometry> &g) {
    if (!g) return;
    if (!g->GetGeometryData()) { g.reset(); return; } // cuadra sin objetos
    GetGraphicsSystem()->getPhaseMutex.lock();
    mutex.lock();
    nodo->RemoveObject(g);
    boost::intrusive_ptr<Geometry> viejo = g;
    g.reset();
    mutex.unlock();
    viejo->Exit();
    GetGraphicsSystem()->getPhaseMutex.unlock();
  }

  // una cosa por vez, siempre la más urgente. Sólo este hilo agrega o borra cuadras del mapa; los demás las leen con mutex
  bool Escena::PasoDeCarga() {
    const float x = px, y = py, lado = terreno->lado;
    auto dist = [&](int k) { return std::hypot(terreno->x0 + (k % terreno->nx + 0.5f) * lado - x, terreno->y0 + (k / terreno->nx + 0.5f) * lado - y); };

    for (auto &c : cuadras) { // sacar: con margen, para no cargar y descargar al ir y volver
      float d = dist(c.first);
      if (d > VISTA + 60) {
        Sacar(c.second.fija); Sacar(c.second.lejos); Sacar(c.second.cerca);
        mutex.lock(); cuadras.erase(c.first); mutex.unlock();
        ResourceManagerPool::GetInstance().GetManager<VertexBuffer>(e_ResourceType_VertexBuffer)->RemoveUnused();
        return true;
      }
      if (c.second.cerca && d > CERCA + 50) {
        if (c.second.lejos) c.second.lejos->Enable();
        Sacar(c.second.cerca);
        ResourceManagerPool::GetInstance().GetManager<VertexBuffer>(e_ResourceType_VertexBuffer)->RemoveUnused();
        return true;
      }
    }

    int mejor = -1, ni = 0, nj = 0;
    bool detalle = false;
    float menos = 1e9f;
    for (int j = 0; j < terreno->ny; j++) for (int i = 0; i < terreno->nx; i++) {
      int k = j * terreno->nx + i;
      float d = dist(k);
      auto c = cuadras.find(k);
      if (c == cuadras.end() && d < VISTA && d < menos) { mejor = k; menos = d; detalle = false; ni = i; nj = j; }
      if (c != cuadras.end() && !c->second.cerca && d < CERCA && d + 90 < menos) { mejor = k; menos = d + 90; detalle = true; ni = i; nj = j; }
    }
    if (menos > 200) { std::lock_guard<std::mutex> l(estadoMutex); if (std::hypot(estado.x - x, estado.y - y) < 60) estado.lista = true; }
    if (mejor < 0) return false;

    if (!detalle) {
      Cuadra nueva;
      mutex.lock(); Cuadra &c = cuadras[mejor] = nueva; mutex.unlock();
      Agregar(c.fija, ni, nj, terreno->Fija(ni, nj));
      std::vector<Vector3> faroles;
      boost::intrusive_ptr<Geometry> g = terreno->Copias(ni, nj, false, &faroles);
      mutex.lock(); c.faroles = faroles; mutex.unlock();
      Agregar(c.lejos, ni, nj, g);
    } else {
      Cuadra &c = cuadras[mejor];
      boost::intrusive_ptr<Geometry> g = terreno->Copias(ni, nj, true, 0);
      if (!g) { // cuadra sin objetos: una vacía no se puede dibujar, así que se marca con la de lejos
        c.cerca = boost::static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("ciudad_nada", e_ObjectType_Geometry));
        return true;
      }
      Agregar(c.cerca, ni, nj, g);
      if (c.lejos) c.lejos->Disable();
    }
    return true;
  }

  void Escena::Recentrar() {
    if (std::hypot(px - origen.coords[0], py - origen.coords[1]) < 16) return;
    std::lock_guard<std::mutex> l(mutex);
    origen = Vector3(std::floor(px), std::floor(py), 0);
    for (auto &c : cuadras) {
      Vector3 p = Vector3(terreno->x0 + (c.first % terreno->nx) * terreno->lado, terreno->y0 + (c.first / terreno->nx) * terreno->lado, 0) - origen;
      for (auto &g : { c.second.fija, c.second.lejos, c.second.cerca }) if (g) g->SetPosition(p);
    }
  }

  void Escena::Mover(float dt) {
    static int visto = -1;
    Estado e;
    {
      std::lock_guard<std::mutex> l(estadoMutex);
      e = estado;
      if (visto != versionLugar) { visto = versionLugar; camaraLista = false; px = e.x; py = e.y; vel = 0; camYaw = e.camara; }
    }
    if (!camaraLista) { // recién aparecido, casi siempre con una puerta atrás: se mira desde donde la cámara tenga lugar
      auto lugar = [&](float g) { Vector3 a = Adelante(e.camara + g) * -1.0f; float d = 0.4f; while (d < 4.4f && terreno->En(px + a.coords[0] * d, py + a.coords[1] * d) != 3) d += 0.2f; return d; };
      const Vector3 f = Adelante(e.camara);
      if (lugar(0) < 4.4f) for (float s = 0; s < 2.5f; s += 0.1f) { // unos pasos afuera, sin bajar a la calle
        float nx = px + f.coords[0] * 0.1f, ny = py + f.coords[1] * 0.1f;
        if (terreno->En(nx, ny) == 1 || !terreno->Libre(nx, ny, 0.32f)) break;
        px = nx; py = ny;
      }
      for (float g : { 0.0f, 0.5f, -0.5f, 0.9f, -0.9f, 1.3f, -1.3f, 1.7f, -1.7f }) if (lugar(g) >= 3.8f) { camYaw = Dif(e.camara + g); break; }
    }
    float quiere = 0, rumbo = e.rumbo;
    if (e.control && e.lista) {
      Vector3 d(0);
      bool corre = false, pasea = false;
      float tilt = 0;
      for (IHIDevice *c : GetControllers()) {
        Vector3 v = c->GetDirection();
        float n = v.GetLength();
        if (n > 0.1f && tilt == 0) { d = v; tilt = std::min(1.0f, c->GetTilt()); }
        corre |= c->GetButton(e_ButtonFunction_Sprint);
        pasea |= c->GetButton(e_ButtonFunction_Dribble);
      }
      if (tilt > 0) {
        quiere = corre && e.energia > 0 ? 7.0f : pasea || tilt < 0.6f ? 1.6f : 3.6f;
        float meta = camYaw + std::atan2(-d.coords[0], d.coords[1]);
        rumbo += Dif(meta - rumbo) * (1 - std::exp(-dt * 9));
        rumbo = Dif(rumbo);
      }
      Vector3 m = UserEventManager::GetInstance().GetMouseRelativePos();
      float gx = m.coords[0] * 0.0035f, gy = m.coords[1] * 0.0025f;
      if (UserEventManager::GetInstance().GetJoystickCount() > 0) {
        gx += UserEventManager::GetInstance().GetJoystickAxis(0, 3) * 2.4f * dt;
        gy += UserEventManager::GetInstance().GetJoystickAxis(0, 4) * 1.4f * dt;
      }
      if (std::fabs(gx) + std::fabs(gy) > 0.0005f) manual = 1.6f;
      camYaw = Dif(camYaw - gx);
      camPitch = clamp(camPitch + gy, -0.25f, 1.1f);
    }
    vel += clamp(quiere - vel, -14 * dt, 9 * dt);

    float x = px, y = py;
    const float x0 = x, y0 = y;
    if (vel > 0.02f) {
      Vector3 d = Adelante(rumbo);
      const float R = 0.32f;
      bool encerrado = !terreno->Libre(x, y, R); // apareció contra algo: que pueda salir
      for (float falta = vel * dt; falta > 0; falta -= 0.12f) {
        float paso = std::min(falta, 0.12f), nx = x + d.coords[0] * paso, ny = y + d.coords[1] * paso;
        auto pasa = [&](float a, float b) { return terreno->Libre(a, b, R) || (encerrado && terreno->En(a, b) < 3); };
        if (pasa(nx, ny)) { x = nx; y = ny; }
        else if (pasa(nx, y)) x = nx;
        else if (pasa(x, ny)) y = ny;
        else { // esquinas del recuadro: probar corriéndose un poco
          bool listo = false;
          for (float g : { 0.6f, -0.6f, 1.1f, -1.1f }) {
            Vector3 q = Adelante(rumbo + g) * paso;
            if (pasa(x + q.coords[0], y + q.coords[1])) { x += q.coords[0]; y += q.coords[1]; listo = true; break; }
          }
          if (!listo) break;
        }
      }
    }
    px = x; py = y;
    float real = dt > 0 ? std::hypot(x - x0, y - y0) / dt : 0; // contra una pared no corre en el lugar
    if (real < vel * 0.4f) vel = std::max(real, vel * (1 - std::min(1.0f, dt * 8)));
    z += ((terreno->En(x, y) == 1 ? 0.0f : 0.15f) - z) * (1 - std::exp(-dt * 14));

    // dónde se puede entrar
    int cerca = -1;
    float mejor = 1e9f;
    const std::vector<Lugar> &ls = Lugares();
    for (size_t i = 0; i < ls.size(); i++) {
      const Lugar &l = ls[i];
      float dx = x - l.x, dy = y - l.y, d;
      if (l.largo > 0) { // cancha: adentro o al borde
        Vector3 f = Adelante(l.rumbo);
        float a = std::fabs(dx * f.coords[0] + dy * f.coords[1]) - l.largo * 0.5f, b = std::fabs(dx * f.coords[1] - dy * f.coords[0]) - l.ancho * 0.5f;
        d = std::max(a, b) - 4;
      } else d = std::hypot(dx, dy) - (l.tipo == "estadio" || l.tipo == "vista" ? 8.0f : 3.2f);
      if (d < 0 && d < mejor) { mejor = d; cerca = i; }
    }
    calleEn -= dt;
    std::string calle = e.calle;
    if (calleEn <= 0) { calleEn = 0.5f; calle = terreno->NombreDeCalle(x, y); }

    std::lock_guard<std::mutex> l(estadoMutex);
    if (visto != versionLugar) return; // el menú lo cambió de lugar recién
    estado.x = x; estado.y = y; estado.rumbo = rumbo; estado.camara = camYaw; estado.cerca = cerca; estado.calle = calle;
    if (e.control && e.lista) {
      estado.minuto = e.minuto + dt / 3.0f; // un segundo de juego, 20 de la ciudad
      if (vel > 5) estado.energia = std::max(0.0f, estado.energia - dt * 0.05f);
    }
  }

  void Escena::Camara(float dt) {
    Estado e = Ver();
    manual = std::max(0.0f, manual - dt);
    if (manual == 0 && vel > 0.8f) { // se acomoda sola detrás del jugador
      float d = Dif(e.rumbo - camYaw);
      camYaw = Dif(camYaw + std::sin(d) * std::min(1.0f, vel / 3.6f) * 1.5f * dt);
      camPitch += (0.16f - camPitch) * std::min(1.0f, dt * 0.8f);
    }
    Vector3 atras = Adelante(camYaw) * -1.0f, ojo(px, py, z + 1.62f);
    float largo = 4.3f + std::max(0.0f, vel - 3.6f) * 0.25f, libre = largo, c = std::cos(camPitch), s = std::sin(camPitch);
    for (float d = 0.3f; d <= largo + 0.3f; d += 0.2f)
      if (terreno->En(ojo.coords[0] + atras.coords[0] * d * c, ojo.coords[1] + atras.coords[1] * d * c) == 3) { libre = std::max(0.7f, d - 0.35f); break; }
    if (!camaraLista) { camDist = libre; camaraLista = true; }
    camDist += (libre - camDist) * (1 - std::exp(-dt * (libre < camDist ? 25 : 3)));
    Vector3 p = ojo + atras * (camDist * c) + Vector3(0, 0, camDist * s);
    Vector3 lado(std::cos(camYaw), std::sin(camYaw), 0);
    const float cerca = 1 - std::min(1.0f, camDist / 3); // apenas sobre el hombro; contra una pared, más al costado y más arriba para no tapar todo
    p += lado * (0.35f + 0.35f * cerca) + Vector3(0, 0, 0.45f * cerca);
    p.coords[2] = std::max(p.coords[2], z + 0.35f);
    Quaternion giro, inclina;
    giro.SetAngleAxis(camYaw, Vector3(0, 0, 1));
    inclina.SetAngleAxis(pi * 0.5f - camPitch, Vector3(1, 0, 0));
    camara->SetPosition(p - origen, false);
    camara->SetRotation(giro * inclina, true);
    cinemaFX.horizonte = 0.5f + std::tan(camPitch) / (2 * std::tan(FOV * pi / 360));
  }

  void Escena::Luz() {
    Estado e = Ver();
    float h = std::fmod(e.minuto / 60, 24.0f), a = (h - 6) / 13 * pi; // sale a las 6 y se pone a las 19
    float alto = std::sin(a), dia = Suave(-0.12f, 0.12f, alto), noche = 1 - dia, tarde = Suave(0.45f, 0.05f, alto) * dia;
    if (dia > 0.05f) {
      sol->SetPosition(Vector3(std::cos(a), alto * 0.55f, std::max(0.12f, alto * 0.85f + 0.1f)).GetNormalized() * 10000.0f); // hemisferio sur: va por el norte
      sol->SetColor((Vector3(0.95f, 0.9f, 0.88f) * 1.35f * (1 - tarde) + Vector3(1.35f, 0.85f, 0.58f) * 1.1f * tarde) * dia);
    } else {
      sol->SetPosition(Vector3(0.3f, 0.4f, 1).GetNormalized() * 10000.0f);
      sol->SetColor(Vector3(0.12f, 0.16f, 0.28f)); // luna
    }
    cinemaFX.night = noche;
    cinemaFX.ambiente = 1 - noche * 0.72f;

    std::vector<std::pair<float, Vector3>> cerca;
    if (noche > 0.3f) {
      std::lock_guard<std::mutex> l(mutex);
      Vector3 centro = Vector3(px, py, 0) + Adelante(camYaw) * 9; // las que se ven
      for (auto &c : cuadras) for (const Vector3 &f : c.second.faroles) {
        float d = std::hypot(f.coords[0] - centro.coords[0], f.coords[1] - centro.coords[1]);
        if (d < 60) cerca.push_back({ d, f });
      }
      std::sort(cerca.begin(), cerca.end(), [](const std::pair<float, Vector3> &a, const std::pair<float, Vector3> &b) { return a.first < b.first; });
    }
    for (size_t i = 0; i < 8; i++) {
      if (i >= cerca.size()) { focos[i]->Disable(); continue; }
      focos[i]->Enable();
      focos[i]->SetPosition(cerca[i].second - origen);
      focos[i]->SetColor(Vector3(1.0f, 0.78f, 0.5f) * 2.2f * Suave(0.3f, 0.8f, noche) * Suave(60, 35, cerca[i].first));
    }
  }

  void Escena::Put() {
    double t = Ahora();
    float dt = antesMs > 0 ? clamp(float((t - antesMs) * 0.001), 0.0f, 0.1f) : 0.016f;
    antesMs = t;
    static int vestido = -1;
    PlayerPreview::Look look;
    int v;
    { std::lock_guard<std::mutex> l(estadoMutex); look = aspecto; v = versionAspecto; }
    if (!look.hairstyle.empty() && (!cuerpo || vestido != v)) { delete cuerpo; cuerpo = new Cuerpo(nodo, look); vestido = v; }

    static const bool perf = getenv("CREADORES_PERF") != 0; // ms de cada parte en el log
    static double suma[4] = {}, marca;
    static int cuadros = 0;
    auto parte = [&](int i) { if (!perf) return; double a = Ahora(); if (i >= 0) suma[i] += a - marca; marca = a; };
    parte(-1);
    Mover(dt);
    Recentrar();
    Camara(dt);
    parte(0);
    Luz();
    parte(1);
    Estado e = Ver();
    if (cuerpo) cuerpo->Poner(Vector3(px, py, z) - origen, e.rumbo, vel, dt);
    parte(2);
    blobShadows.data[0] = px - origen.coords[0]; blobShadows.data[1] = py - origen.coords[1]; blobShadows.data[2] = 1.8f;
    transito->Paso(Vector3(px, py, 0), camYaw, origen, cinemaFX.night, dt);
    parte(3);
    if (perf && ++cuadros == 200) { Log(e_Notice, "Ciudad", "perf", "mover " + real_to_str(suma[0] / cuadros) + " luz " + real_to_str(suma[1] / cuadros) + " cuerpo " + real_to_str(suma[2] / cuadros) + " transito " + real_to_str(suma[3] / cuadros) + " ms"); cuadros = 0; for (double &x : suma) x = 0; }

    // editor de aspecto (peluquería): el jugador grande se dibuja con la cámara apuntando al cielo
    if (PlayerPreview::IsVisible()) {
      if (!enCielo) camara->SetCapping(0.5f, 2.0f);
      enCielo = true;
      camara->SetPosition(Vector3(0, 0, 300));
      cinemaFX.horizonte = 0;
      cinemaFX.night = 0; cinemaFX.ambiente = 1;
    } else if (enCielo) { enCielo = false; camara->SetCapping(0.2f, 650.0f); }
    PlayerPreview::Process(camara, nodo);
    if (!enCielo) camara->SetCapping(0.2f, 650.0f); // Process la cambia al ocultarse
  }

}
