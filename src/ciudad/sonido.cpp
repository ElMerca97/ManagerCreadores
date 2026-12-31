#include "sonido.hpp"

#include <algorithm>
#include <cmath>
#include <boost/filesystem.hpp>

#include "../main.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"

using namespace blunted;

namespace Ciudad {

  Sonido::Sonido() {
    static const char *ARCHIVOS[TOTAL] = { "ciudad_dia", "ciudad_noche", "ciudad_motor", "ciudad_electrico", "ciudad_transito", "ciudad_tambores", "hinchada_bombo",
      "ciudad_paso1", "ciudad_paso2", "ciudad_bocina", "ciudad_bocina2", "ciudad_perro", "ciudad_campana" };
    boost::mutex::scoped_lock l(GetGraphicsSystem()->getPhaseMutex);
    for (int i = 0; i < TOTAL; i++) {
      std::string archivo = std::string("media/sounds/") + ARCHIVOS[i] + ".wav";
      if (!boost::filesystem::exists(archivo)) { Log(e_Warning, "Ciudad", "Sonido", "falta " + archivo); continue; }
      auto datos = ResourceManagerPool::GetInstance().GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)->Fetch(archivo, true, true);
      sonidos[i] = boost::static_pointer_cast<Sound>(ObjectFactory::GetInstance().CreateObject(std::string("calle_") + ARCHIVOS[i], e_ObjectType_Sound));
      GetScene3D()->CreateSystemObjects(sonidos[i]);
      sonidos[i]->SetSoundBuffer(datos);
      sonidos[i]->SetGain(0);
      sonidos[i]->SetLoop(i < LAZOS);
      GetScene3D()->AddObject(sonidos[i]);
      if (i < LAZOS) sonidos[i]->Poke(e_SystemType_Audio);
    }
  }

  Sonido::~Sonido() {
    boost::mutex::scoped_lock l(GetGraphicsSystem()->getPhaseMutex);
    for (auto &s : sonidos) if (s) { GetScene3D()->DeleteObject(s); s.reset(); }
  }

  void Sonido::Volumen(int cual, float v) {
    v *= general;
    if (!sonidos[cual] || std::fabs(v - puesto[cual]) < (v == 0 ? 1e-6f : 0.004f)) return;
    puesto[cual] = v;
    sonidos[cual]->SetGain(v);
  }

  void Sonido::Tocar(int cual, float v, float tono) {
    if (!sonidos[cual] || v < 0.01f) return;
    sonidos[cual]->SetPitch(tono);
    sonidos[cual]->SetGain(v * general);
    sonidos[cual]->Poke(e_SystemType_Audio);
  }

  void Sonido::Paso(const Escucha &e) {
    auto azar = [](float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); };
    auto cerca = [](float d, float alcance) { float v = std::max(0.0f, 1 - d / alcance); return v * v; };
    general = GetConfiguration()->GetReal("audio_volume", 0.5f);

    // pasos: uno cada zancada
    if (e.vehiculo == 0 && e.paso > 0.4f && !e.adentro) {
      andado += e.paso * e.dt;
      if (andado > (e.paso > 5 ? 1.35f : e.paso > 2.5f ? 1.0f : 0.72f)) { andado = 0; pie = !pie; Tocar(pie ? PASO1 : PASO2, e.paso > 5 ? 0.55f : e.paso > 2.5f ? 0.38f : 0.22f, azar(0.92f, 1.08f)); }
    } else andado = 0.4f;
    if (e.bocina) Tocar(BOCINA, 0.7f, e.vehiculo == 1 ? 1.7f : 1.0f);
    if (e.otraBocina) Tocar(BOCINA2, 0.4f, azar(0.9f, 1.1f));

    if (!e.adentro && (perro -= e.dt) < 0) { perro = e.noche > 0.5f ? azar(14, 45) : azar(40, 110); Tocar(PERRO, azar(0.08f, 0.22f), azar(0.8f, 1.25f)); }
    const int h = int(e.minuto / 60) % 24;
    if (hora >= 0 && h == (hora + 1) % 24 && h >= 8 && h <= 22 && cerca(e.plaza, 750) > 0.01f) { campanas = (h + 11) % 12 + 1; campanada = 0; } // la Catedral da la hora
    hora = h;
    if (campanas > 0 && (campanada -= e.dt) < 0) { campanas--; campanada = 1.9f; Tocar(CAMPANA, 0.7f * cerca(e.plaza, 750) + 0.03f, 1); }

    if ((desde += e.dt) < 0.05f) return; // los que suenan siempre, 20 veces por segundo
    const float dt = desde;
    desde = 0;
    silencio += ((e.adentro ? 0.35f : 1.0f) - silencio) * std::min(1.0f, dt * 4);
    const bool motor = e.vehiculo > 1;
    const float afuera = silencio * (motor ? 0.55f : 1.0f); // desde el auto se escucha menos la calle
    Volumen(DIA, 0.55f * (1 - e.noche) * afuera);
    Volumen(NOCHE, 0.42f * e.noche * afuera);
    Volumen(TRANSITO, 0.6f * e.transito * afuera);
    Volumen(TAMBORES, h >= 18 && h < 23 ? 0.75f * cerca(e.plaza, 260) * afuera : 0);
    Volumen(HINCHADA, e.hayPartido ? 0.6f * cerca(e.estadio, 420) * afuera : 0);
    // cambios: las revoluciones suben y caen en cada marcha
    const float v = std::fabs(e.velocidad) / std::max(1.0f, e.maxima), marcha = std::fmod(v * 4, 1.0f), rpm = v < 0.02f ? 0 : 0.25f + (v < 0.99f ? marcha : 1) * 0.55f + v * 0.35f;
    revoluciones += (rpm - revoluciones) * std::min(1.0f, dt * 6);
    if (motor && sonidos[MOTOR]) sonidos[MOTOR]->SetPitch(0.75f + revoluciones * 1.25f);
    Volumen(MOTOR, motor ? (0.20f + 0.30f * revoluciones) * silencio : 0);
    if (e.vehiculo == 1 && sonidos[ELECTRICO]) sonidos[ELECTRICO]->SetPitch(0.5f + v * 1.3f);
    Volumen(ELECTRICO, e.vehiculo == 1 ? 0.35f * std::min(1.0f, v * 3) * silencio : 0);
  }

}
