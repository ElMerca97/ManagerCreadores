#include "relator.hpp"

#include "match.hpp"
#include "team.hpp"
#include "drill.hpp"
#include "player/player.hpp"
#include "../data/teamdata.hpp"
#include "../data/playerdata.hpp"

#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"
#include "scene/resources/soundbuffer.hpp"

#include "../main.hpp"
#include "base/log.hpp"

#include <deque>
#include <map>
#include <vector>
#include <boost/filesystem.hpp>

namespace Relator {

  namespace {

    const std::string DIR = "media/sounds/relator/";

    struct Clip { boost::intrusive_ptr<Sound> sound; unsigned long ms; };

    Match *match = 0;
    std::map<std::string, Clip> clips;
    std::map<std::string, int> variants, lastVariant; // gol -> 4 (gol_1..gol_4), y la última que sonó
    std::deque<std::string> pending;
    Clip *playing = 0;
    unsigned long busyUntil = 0, lastSpoke = 0;
    int priority = 0;
    bool welcomed, firstHalf, secondHalf;
    Player *lastToucher = 0;
    unsigned long lastTouchTime = 0;
    Player *shooter = 0;
    unsigned long shotAt = 0;

    float Volume() { return GetConfiguration()->GetReal("audio_volume", 0.5f) * GetConfiguration()->GetReal("audio_relator", 1.0f); }

    void Load(const std::string &name) {
      std::string file = DIR + name + ".wav";
      if (clips.count(name) || !boost::filesystem::exists(file)) return;
      unsigned long bytes = (unsigned long)boost::filesystem::file_size(file);
      // duración desde la cabecera (las grabaciones propias pueden venir en otra frecuencia)
      unsigned long byteRate = 44100;
      if (FILE *f = fopen(file.c_str(), "rb")) { unsigned char h[32]; if (fread(h, 1, 32, f) == 32) byteRate = h[28] | (h[29] << 8) | (h[30] << 16) | (h[31] << 24); fclose(f); }
      if (byteRate == 0 || bytes < 44 || bytes - 44 > 4 * 1024 * 1024) return; // el WAVLoader del motor lee hasta 4 MB
      boost::intrusive_ptr < Resource<SoundBuffer> > buffer = ResourceManagerPool::GetInstance().GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)->Fetch(file, true, true);
      Clip c;
      c.sound = boost::static_pointer_cast<Sound>(ObjectFactory::GetInstance().CreateObject("relator_" + name, e_ObjectType_Sound));
      GetScene3D()->CreateSystemObjects(c.sound);
      c.sound->SetSoundBuffer(buffer);
      c.sound->SetGain(0.0f);
      c.sound->SetLoop(false);
      GetScene3D()->AddObject(c.sound);
      c.ms = (unsigned long)((unsigned long long)(bytes - 44) * 1000 / byteRate);
      clips[name] = c;
    }

    // gol -> gol_3 (al azar, sin repetir la anterior); "" si no hay ninguna
    std::string Pick(const std::string &event) {
      int n = variants[event];
      if (n == 0) return "";
      int v = 1 + rand() % n;
      if (n > 1 && v == lastVariant[event]) v = v % n + 1;
      lastVariant[event] = v;
      return event + "_" + int_to_str(v);
    }

    std::string PlayerClip(Player *p) { return p ? "jugador_" + int_to_str(p->GetPlayerData()->GetDatabaseID()) : ""; }
    std::string TeamClip(int team) { return "equipo_" + int_to_str(match->GetTeam(team)->GetTeamData()->GetDatabaseID()); }

    // lo más importante corta lo que se esté diciendo; lo igual o menos importante espera a que termine (o se descarta)
    void Say(const std::vector<std::string> &parts, int prio) {
      if (!match || parts.empty() || parts[0].empty() || !clips.count(parts[0]) || Volume() <= 0.0f) return;
      unsigned long now = match->GetActualTime_ms();
      bool busy = now < busyUntil || !pending.empty();
      if (busy && prio <= priority) return;
      if (busy && playing) playing->sound->SetGain(0.0f);
      pending.clear();
      for (const std::string &p : parts) if (clips.count(p)) pending.push_back(p);
      busyUntil = 0;
      priority = prio;
    }

    bool Silent() { return !match || Drill::Active() != Drill::None; }

  }

  void Start(Match *m) {
    match = m;
    clips.clear(); variants.clear(); lastVariant.clear(); pending.clear();
    playing = 0; busyUntil = lastSpoke = 0; priority = 0;
    welcomed = firstHalf = secondHalf = false;
    lastToucher = shooter = 0; lastTouchTime = shotAt = 0;
    if (Silent() || !boost::filesystem::exists(DIR)) return;
    // las frases (<evento>_<n>), y de los nombres sólo los de este partido
    for (boost::filesystem::directory_iterator it(DIR), end; it != end; ++it) {
      std::string name = it->path().stem().string();
      if (it->path().extension() != ".wav" || name.compare(0, 7, "equipo_") == 0 || name.compare(0, 8, "jugador_") == 0) continue;
      size_t u = name.rfind('_');
      if (u == std::string::npos) continue;
      Load(name);
      if (clips.count(name)) variants[name.substr(0, u)] = std::max(variants[name.substr(0, u)], atoi(name.c_str() + u + 1));
    }
    for (int t = 0; t < 2; t++) {
      Load(TeamClip(t));
      for (Player *p : m->GetTeam(t)->GetAllPlayers()) Load(PlayerClip(p));
    }
    Log(e_Notice, "Relator", "Start", int_to_str((int)clips.size()) + " clips");
  }

  void Stop(Match *m) {
    if (m != match) return;
    for (auto &c : clips) if (c.second.sound) GetScene3D()->DeleteObject(c.second.sound);
    clips.clear();
    pending.clear();
    playing = 0;
    match = 0;
  }

  void Event(const std::string &event, Player *who) {
    if (Silent()) return;
    unsigned long now = match->GetActualTime_ms();
    bool afterShot = shooter && now - shotAt < 4000;
    if (event == "gol") {
      std::string name = PlayerClip(who);
      Say({ Pick("gol"), "gol_de_1", clips.count(name) ? name : TeamClip(match->GetLastGoalTeamID()) }, 5);
    } else if (event == "gol_en_contra") {
      Say({ Pick("gol"), Pick("gol_en_contra") }, 5);
    } else if (event == "saque_arco") {
      if (afterShot) Say({ Pick("afuera") }, 2);
    } else if (event == "corner") {
      Say({ Pick("corner") }, 1);
    } else {
      int prio = event == "penal" || event == "entretiempo" || event == "final" ? 4 : event == "palo" || event == "roja" || event == "amarilla" ? 3 : 2;
      Say({ Pick(event) }, prio);
    }
    if (event != "palo") shooter = 0;
  }

  void Tick(Match *m) {
    if (m != match || Silent() || clips.empty()) return;
    unsigned long now = m->GetActualTime_ms();

    // la voz: de a un clip, sin pisarse
    if (!pending.empty() && now >= busyUntil) {
      Clip &c = clips[pending.front()];
      Log(e_Notice, "Relator", "Dice", pending.front());
      pending.pop_front();
      c.sound->SetGain(Volume());
      c.sound->Poke(e_SystemType_Audio);
      playing = &c;
      busyUntil = now + c.ms + 120;
      lastSpoke = busyUntil;
    }
    if (pending.empty() && now >= busyUntil) priority = 0;

    if (!welcomed && now > 2500) {
      welcomed = true;
      Say({ Pick("bienvenida"), "hoy_juegan_1", TeamClip(0), "contra_1", TeamClip(1) }, 3);
    }
    bool live = m->IsInPlay() && !m->IsInSetPiece();
    if (live && !firstHalf && m->GetMatchPhase() == e_MatchPhase_1stHalf) { firstHalf = true; Say({ Pick("arranque") }, 3); }
    if (live && !secondHalf && m->GetMatchPhase() == e_MatchPhase_2ndHalf) { secondHalf = true; Say({ Pick("segundo_tiempo") }, 3); }

    // toques: remates, atajadas y, si hace rato que no se habla, el nombre del que la tiene
    Player *p = m->GetLastTouchPlayer();
    unsigned long t = p ? p->GetLastTouchTime_ms() : 0;
    if (!p || (p == lastToucher && t == lastTouchTime)) return;
    lastToucher = p;
    lastTouchTime = t;
    if (!m->IsInPlay()) return;
    bool keeper = p->GetFormationEntry().role == e_PlayerRole_GK;
    if (p->GetCurrentFunctionType() == e_FunctionType_Shot) {
      shooter = p;
      shotAt = now;
      if (rand() % 100 < 45) Say({ Pick("remate") }, 1);
    } else if (shooter && now - shotAt < 3000 && p->GetTeamID() != shooter->GetTeamID()) {
      if (keeper) Say({ Pick("atajada") }, 2);
      shooter = 0;
    } else if (!keeper && live && now > lastSpoke + 9000 && rand() % 100 < 15) {
      std::string name = PlayerClip(p);
      if (clips.count(name)) Say({ name }, 0);
    }
  }

}
