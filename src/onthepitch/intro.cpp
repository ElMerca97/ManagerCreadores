#include "intro.hpp"
#include "cinematic.hpp"

#include "match.hpp"
#include "team.hpp"
#include "referee.hpp"
#include "drill.hpp"
#include "../menu/uistyle.hpp"
#include "player/player.hpp"
#include "../main.hpp"
#include "../data/playerdata.hpp"
#include "../data/teamdata.hpp"
#include "../menu/uistyle.hpp"
#include "lang.hpp"
#include "officials.hpp"
#include "player/playerofficial.hpp"
#include "base/log.hpp"
#include "base/utils.hpp"
#include "base/math/bluntmath.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"
#include "scene/objects/geometry.hpp"
#include "utils/gui2/widgets/image.hpp"
#include "utils/gui2/widgets/caption.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <map>
#include <tuple>

using namespace blunted;
using UiStyle::GOLD;
using UiStyle::WHITE;

namespace Intro {

  namespace {

    // línea de tiempo (ms de partido desde que arranca la intro)
    const unsigned long FANS_HOME_END = 5000; // los hinchas del local llegando por la calle
    const unsigned long FANS_END = 10000;     // los del visitante
    const unsigned long ARRIVAL_END = FANS_END + 9000;   // la cámara llega desde afuera hasta el túnel
    const unsigned long CLOSEUP_END = FANS_END + 15000;  // los equipos salen del túnel
    const unsigned long WALKOUT_END = FANS_END + 21000;  // formados en la mitad de la cancha
    const unsigned long HOME_END = FANS_END + 27000;     // formación del local
    const unsigned long END = FANS_END + 33000;          // formación del visitante; pitazo inicial

    const float TUNNEL_Y = 23.6f;             // la manga del túnel, bajo los palcos (enfrente de la cámara de TV)
    const float LINE_Y = 10.0f;               // donde se forman los equipos, mirando a la cámara de TV
    const Vector3 HIDDEN(0, 0, -10);

    Match *match = 0;
    bool active = false, started = false;
    unsigned long t0 = 0;

    struct Walker {
      Player *player;
      Vector3 queue, line, kickoff;
      unsigned long release;
    };
    std::vector<Walker> walkers;

    // ---------- hinchas llegando a la cancha ----------

    struct Fan { PlayerOfficial *official; float x; };
    std::vector<Fan> fans;
    float laneY = -55; // la vereda del estadio, del lado de la cámara de TV (hinchas.txt de cada uno); ahí termina la calle
    std::string streetKind = "ciudad"; // qué calle: barrio, pueblo o ciudad
    std::string signFile; // el cartel con el nombre del estadio, para la fachada (el viejo y las canchitas del barrio no tienen)
    float stadiumFront = -45, stadiumTop = 10; // la fachada que se ve desde la calle: dónde está y qué tan alta es
    Gui2View *fanBanners[2] = { 0, 0 };
    boost::intrusive_ptr<Geometry> street, sign;

    // la calle (tools/blender/calle_gf.py) por donde van al estadio, que queda al fondo; PrepareStreet ya le hizo lugar
    boost::intrusive_ptr<Geometry> PlaceModel(const std::string &file, const Vector3 &position) {
      auto model = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("calle", e_ObjectType_Geometry));
      GetScene3D()->CreateSystemObjects(model);
      model->SetGeometryData(ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch(file, true));
      model->SetLocalMode(e_LocalMode_Absolute);
      model->SetPosition(position, false);
      match->GetDynamicNode()->AddObject(model);
      return model;
    }

    void CreateStreet() {
      street = PlaceModel("media/objects/stadiums/hinchada/calle_" + streetKind + ".ase", Vector3(0, laneY, 0));
      if (std::ifstream(signFile).good()) sign = PlaceModel(signFile, Vector3(0, stadiumFront - 0.3f, clamp(stadiumTop * 0.62f, 4.5f, 16.0f)));
    }

    void ClearStreet() {
      for (auto *model : { &street, &sign }) if (*model) {
        match->GetDynamicNode()->RemoveObject(*model);
        (*model)->Exit();
        model->reset();
      }
    }

    // cada grupo camina por el medio de la calle hacia el estadio, en filas de tres, desparejos; el visitante, más atrás,
    // así cada uno tiene su toma; caminan a ~0,85 m/s
    void PlaceFans() {
      fans.clear();
      for (PlayerOfficial *o : match->GetOfficials()->GetFans()) {
        int team = o->GetTeamIndex(), i = 0;
        for (const Fan &f : fans) i += f.official->GetTeamIndex() == team;
        Fan f;
        f.official = o;
        f.x = (i % 3 - 1) * 1.6f + random(-0.4f, 0.4f);
        Vector3 start(f.x, laneY - (team == 0 ? 33.0f : 47.0f) - (i / 3) * 1.9f + random(-0.5f, 0.5f), 0);
        o->CastHumanoid()->ResetPosition(start, start + Vector3(0, 10, 0)); // mirando al estadio (es un punto, no una dirección)
        fans.push_back(f);
      }
    }

    Vector3 FansCenter(int team) {
      Vector3 sum(0); int n = 0;
      for (const Fan &f : fans) if (f.official->GetTeamIndex() == team) { sum += f.official->GetPosition(); n++; }
      return n ? sum * (1.0f / n) : Vector3(0, laneY - 40.0f, 0);
    }

    // abajo a la izquierda: escudo y "Llegan los hinchas de ..."
    Gui2View *FanBanner(Gui2WindowManager *wm, Team *team, int index) {
      Gui2View *v = new Gui2View(wm, "intro_fans" + int_to_str(index), 0, 0, 100, 100);
      UiStyle::Panel(wm, v, "intro_fans_bg" + int_to_str(index), 4, 78, 46, 11);
      Gui2Image *crest = new Gui2Image(wm, "intro_fans_crest" + int_to_str(index), 5.2f, 79.2f, 8.6f * 9 / 16, 8.6f);
      crest->LoadImage(team->GetTeamData()->GetLogoUrl());
      v->AddView(crest);
      crest->Show();
      UiStyle::Text(wm, v, "intro_fans_t" + int_to_str(index), 11.2f, 79.8f, 2.4f, Tr("LLEGAN LOS HINCHAS DE", "HERE COME THE FANS OF"), GOLD);
      UiStyle::Text(wm, v, "intro_fans_n" + int_to_str(index), 11.2f, 83.0f, 4.2f, team->GetTeamData()->GetName());
      return v;
    }

    unsigned long Elapsed() { return started ? match->GetActualTime_ms() - t0 : 0; }

    float Ease(float u) { u = clamp(u, 0.0f, 1.0f); return u * u * (3 - 2 * u); }
    Vector3 Lerp(const Vector3 &a, const Vector3 &b, float u) { return a * (1.0f - u) + b * u; }

    // ---------- fuegos artificiales ----------

    const char *COLORS[] = { "red", "gold", "green", "cyan", "magenta", "white" };
    const int COLOR_COUNT = 6, SPARKS = 30; // por color: 1 cohete + 29 chispas

    struct Spark { boost::intrusive_ptr<Geometry> geometry; Vector3 position, velocity; };
    std::vector<Spark> sparks[COLOR_COUNT];
    struct Burst { int color; Vector3 from, at; unsigned long launch, dies; bool exploded; };
    std::vector<Burst> bursts;
    unsigned long nextBurst = 0;

    void CreateSparks() {
      for (int c = 0; c < COLOR_COUNT; c++) {
        boost::intrusive_ptr < Resource<GeometryData> > geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch(std::string("media/objects/helpers/spark_") + COLORS[c] + ".ase", true);
        for (int i = 0; i < SPARKS; i++) {
          Spark s;
          s.geometry = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("spark", e_ObjectType_Geometry));
          GetScene3D()->CreateSystemObjects(s.geometry);
          s.geometry->SetGeometryData(geometry);
          s.geometry->SetLocalMode(e_LocalMode_Absolute);
          s.geometry->SetPosition(HIDDEN, false);
          match->GetDynamicNode()->AddObject(s.geometry);
          s.position = HIDDEN;
          sparks[c].push_back(s);
        }
      }
    }

    void ClearSparks() {
      for (int c = 0; c < COLOR_COUNT; c++) {
        for (Spark &s : sparks[c]) { match->GetDynamicNode()->RemoveObject(s.geometry); s.geometry->Exit(); s.geometry.reset(); }
        sparks[c].clear();
      }
      bursts.clear();
    }

    void Place(Spark &s, const Vector3 &p) { s.position = p; s.geometry->SetPosition(p, false); }

    void TickFireworks(unsigned long t) {
      if (sparks[0].empty()) return;
      const float dt = 0.01f;

      // un cohete nuevo cada medio segundo, más o menos, desde el borde del techo
      if (t < CLOSEUP_END - 2000 && t >= nextBurst) {
        nextBurst = t + 300 + rand() % 450;
        int color = rand() % COLOR_COUNT;
        bool busy = false;
        for (const Burst &b : bursts) busy |= b.color == color;
        if (!busy) {
          float angle = random(-0.15f * pi, 1.15f * pi); // sobre todo los palcos y los fondos, que la cámara ve de frente al llegar
          Burst b;
          b.color = color;
          b.from = Vector3(std::cos(angle) * 54, std::sin(angle) * 37, 28 + 8 * std::max(0.0f, std::sin(angle))); // borde de las bandejas altas o techo de los palcos
          b.at = b.from + Vector3(random(-4.0f, 4.0f), random(-4.0f, 4.0f), random(4.0f, 11.0f));
          b.launch = t; b.exploded = false; b.dies = t + 700 + 1700;
          bursts.push_back(b);
        }
      }

      for (unsigned int i = 0; i < bursts.size(); i++) {
        Burst &b = bursts[i];
        std::vector<Spark> &pool = sparks[b.color];
        if (!b.exploded) {
          float u = (t - b.launch) / 700.0f;
          if (u < 1) { Place(pool[0], Lerp(b.from, b.at, 1 - (1 - u) * (1 - u))); continue; }
          b.exploded = true;
          Place(pool[0], HIDDEN);
          for (int k = 1; k < SPARKS; k++) {
            Vector3 dir(random(-1.0f, 1.0f), random(-1.0f, 1.0f), random(-1.0f, 1.0f));
            pool[k].velocity = dir.GetNormalized(Vector3(0, 0, 1)) * random(9.0f, 13.0f);
            Place(pool[k], b.at);
          }
        }
        if (t >= b.dies) {
          for (Spark &s : pool) Place(s, HIDDEN);
          bursts.erase(bursts.begin() + i--);
          continue;
        }
        for (int k = 1; k < SPARKS; k++) {
          Spark &s = pool[k];
          s.velocity.coords[2] -= 6.0f * dt;
          s.velocity *= 1.0f - 1.1f * dt;
          Place(s, s.position + s.velocity * dt);
        }
      }
    }

    // ---------- la manga del túnel (inflable, como en la Bombonera): afuera mientras salen, después se repliega ----------

    boost::intrusive_ptr<Geometry> manga;

    void CreateManga() {
      const std::string MANGA = match->stadiumDir + "/manga.ase"; // cada estadio nuevo trae la suya, en el mismo lugar
      if (match->stadiumDir.empty() || !std::ifstream(MANGA).good()) return; // estadio viejo: no tiene túnel
      manga = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("manga", e_ObjectType_Geometry));
      GetScene3D()->CreateSystemObjects(manga);
      manga->SetGeometryData(ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch(MANGA, true));
      manga->SetLocalMode(e_LocalMode_Absolute);
      manga->SetPosition(Vector3(0), false);
      match->GetDynamicNode()->AddObject(manga);
    }

    void ClearManga() {
      if (!manga) return;
      match->GetDynamicNode()->RemoveObject(manga);
      manga->Exit();
      manga.reset();
    }

    // ---------- pizarra con la formación ----------

    class LineupBoard : public Gui2Image {
      public:
        // ancho y alto en % de la pantalla; todo lo de adentro, relativo a la pizarra
        LineupBoard(Gui2WindowManager *wm, const std::string &name, Team *team, bool home) : Gui2Image(wm, name, X, Y, W, H), team(team) {
          for (Player *p : team->GetAllPlayers()) (p->IsActive() ? starters : bench).push_back(p);
          for (Player *p : starters) if (p->GetFormationEntry().role != e_PlayerRole_GK) {
            minX = std::min(minX, p->GetFormationEntry().position.coords[0]);
            maxX = std::max(maxX, p->GetFormationEntry().position.coords[0]);
          }
          for (Player *p : starters) maxY = std::max(maxY, std::fabs(p->GetFormationEntry().position.coords[1]));

          Gui2Image *crest = new Gui2Image(wm, name + "_crest", 1.4f, 1.6f, 8.0f * 9 / 16, 8.0f);
          crest->LoadImage(team->GetTeamData()->GetLogoUrl());
          AddView(crest);
          crest->Show(); // en el motor todo nace oculto
          Text(team->GetTeamData()->GetName(), 7.2f, 1.7f, 4.0f, WHITE);
          Text(home ? Tr("ALINEACIÓN  ·  LOCAL", "LINE-UP  ·  HOME") : Tr("ALINEACIÓN  ·  VISITANTE", "LINE-UP  ·  AWAY"), 7.2f, 6.3f, 2.3f, GOLD);

          for (Player *p : starters) {
            Vector3 at = Marker(p);
            Centered(team->GetShirtNumberText(p), at.coords[0], at.coords[1] - 1.15f, 2.3f, Vector3(255, 255, 255));
            Centered(p->GetPlayerData()->GetCallName(), at.coords[0], at.coords[1] + 2.4f, 2.0f, WHITE);
          }

          Text(Tr("SUPLENTES", "SUBSTITUTES"), BENCH_X, PITCH_Y, 2.4f, GOLD);
          for (unsigned int i = 0; i < bench.size(); i++) {
            float y = PITCH_Y + 4.0f + i * std::min(3.4f, 54.0f / std::max<size_t>(bench.size(), 1));
            Text(team->GetShirtNumberText(bench[i]), BENCH_X, y, 2.2f, GOLD);
            Text(bench[i]->GetPlayerData()->GetCallName(), BENCH_X + 2.6f, y, 2.2f, WHITE);
          }
          Redraw();
        }

        virtual void Redraw() {
          if (!team) return; // Gui2Image llama a Redraw antes de que exista la pizarra
          int x, y, w, h;
          windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
          sx = w / W; sy = h / H;
          image->DrawRectangle(0, 0, w, h, Vector3(13, 17, 27), 228);
          image->DrawRectangle(0, 0, w, std::max(2, (int)(sy * 0.45f)), GOLD, 255);

          // la cancha, parada: arriba se ataca
          int px = Px(PITCH_X), py = Py(PITCH_Y), pw = Px(PITCH_W), ph = Py(PITCH_H);
          for (int s = 0; s < 8; s++) image->DrawRectangle(px, py + ph * s / 8, pw, ph / 8 + 1, s % 2 ? Vector3(52, 128, 58) : Vector3(44, 114, 50), 255);
          Vector3 line(235, 240, 235);
          int t = 2;
          auto Box = [&](int bx, int by, int bw, int bh) {
            image->DrawRectangle(bx, by, bw, t, line, 230); image->DrawRectangle(bx, by + bh - t, bw, t, line, 230);
            image->DrawRectangle(bx, by, t, bh, line, 230); image->DrawRectangle(bx + bw - t, by, t, bh, line, 230);
          };
          Box(px, py, pw, ph);
          image->DrawRectangle(px, py + ph / 2 - 1, pw, t, line, 230);
          int boxW = pw * penaltyBoxHalfH / pitchHalfH, boxH = ph * penaltyBoxDepth / (pitchHalfW * 2);
          Box(px + (pw - boxW) / 2, py, boxW, boxH);
          Box(px + (pw - boxW) / 2, py + ph - boxH, boxW, boxH);
          int goalW = pw * goalHalfWidth / pitchHalfH;
          image->DrawRectangle(px + (pw - goalW) / 2, py - 4, goalW, 4, line, 230);
          image->DrawRectangle(px + (pw - goalW) / 2, py + ph, goalW, 4, line, 230);
          Ring(px + pw / 2, py + ph / 2, pw * 0.14f, line);

          Vector3 c1 = team->GetTeamData()->GetColor1(), c2 = team->GetTeamData()->GetColor2();
          for (Player *p : starters) {
            Vector3 at = Marker(p);
            int r = (int)(sy * 1.9f);
            Disc(Px(at.coords[0]), Py(at.coords[1]), r + 2, Vector3(255, 255, 255));
            Disc(Px(at.coords[0]), Py(at.coords[1]), r, c1);
            Disc(Px(at.coords[0]), Py(at.coords[1]), r * 6 / 10, c1 * 0.5f + c2 * 0.5f);
          }
          image->OnChange();
        }

      protected:
        // las coordenadas en % van sobre un área 4:3 (1 % de ancho = 4/3 de 1 % de alto): la cancha de 40 x 60 m
        // mantiene su proporción con PITCH_W = PITCH_H / 2
        static constexpr float X = 44, Y = 12, W = 54, H = 76;
        static constexpr float PITCH_X = 1.6f, PITCH_Y = 11.5f, PITCH_H = 60.0f, PITCH_W = PITCH_H / 2, BENCH_X = 34.5f;

        Team *team = 0;
        std::vector<Player*> starters, bench;
        float sx = 1, sy = 1; // píxeles por % de pantalla
        float minX = 1, maxX = -1, maxY = 0.01f; // líneas de la formación, sin el arquero

        int Px(float v) const { return (int)(v * sx); }
        int Py(float v) const { return (int)(v * sy); }

        Vector3 Marker(Player *p) const { // centro del jugador en la pizarra (% relativos)
          // el arquero abajo; el resto repartido a lo largo de la cancha según su línea (defensa abajo, ataque arriba)
          Vector3 f = p->GetFormationEntry().position;
          float u = p->GetFormationEntry().role == e_PlayerRole_GK ? 0.0f : 0.25f + 0.75f * (f.coords[0] - minX) / std::max(maxX - minX, 0.01f);
          return Vector3(PITCH_X + PITCH_W * (0.5f + 0.38f * clamp(f.coords[1] / maxY, -1.0f, 1.0f)),
                         PITCH_Y + PITCH_H - (u == 0.0f ? 7.5f : 4.5f) - (PITCH_H - 11) * u, 0); // el arquero, con el nombre adentro de la cancha
        }

        void Disc(int cx, int cy, int r, const Vector3 &color) {
          for (int dy = -r; dy <= r; dy++) {
            int half = (int)std::sqrt((float)(r * r - dy * dy));
            image->DrawRectangle(cx - half, cy + dy, half * 2 + 1, 1, color, 255);
          }
        }

        void Ring(int cx, int cy, float r, const Vector3 &color) {
          for (int a = 0; a < 180; a++) image->DrawRectangle(cx + (int)(std::cos(a * pi / 90) * r), cy + (int)(std::sin(a * pi / 90) * r), 2, 2, color, 230);
        }

        Gui2Caption *Text(const std::string &text, float x, float y, float size, const Vector3 &color) {
          Gui2Caption *c = new Gui2Caption(windowManager, name + "_t" + int_to_str(texts++), x, y, W - x - 1, size, text);
          c->SetColor(color);
          AddView(c);
          c->Show();
          return c;
        }

        void Centered(const std::string &text, float cx, float y, float size, const Vector3 &color) {
          Gui2Caption *c = Text(text, 0, y, size, color);
          c->SetPosition(cx - c->GetTextWidthPercent() * 0.5f, y);
        }

        int texts = 0;
    };

    LineupBoard *boards[2] = { 0, 0 };

    Vector3 TunnelSpot(int team) { return Vector3((team == 0 ? -1.0f : 1.0f) * 2.4f, TUNNEL_Y - 1.2f, 0); } // a un costado de la boca del túnel

    void ShowBoard(int which) {
      for (int i = 0; i < 2; i++) if (boards[i]) { if (i == which) boards[i]->Show(); else boards[i]->Hide(); }
    }

    // ---------- salida de los equipos ----------

    void Begin() {
      // el árbitro ya puso a todos en sus puestos del saque: son el destino final
      walkers.clear();
      for (int team = 0; team < 2; team++) {
        std::vector<Player*> players;
        match->GetTeam(team)->GetActivePlayers(players);
        std::stable_sort(players.begin(), players.end(), [](Player *a, Player *b) { // el arquero encabeza la fila
          return (a->GetFormationEntry().role == e_PlayerRole_GK) > (b->GetFormationEntry().role == e_PlayerRole_GK);
        });
        float side = team == 0 ? -1.0f : 1.0f; // el local sale por la izquierda del túnel
        for (unsigned int i = 0; i < players.size(); i++) {
          Walker w;
          w.player = players[i];
          w.kickoff = players[i]->GetPosition().Get2D();
          w.queue = Vector3(side * 0.8f, TUNNEL_Y + i * 0.9f, 0); // la fila sigue adentro de la tribuna: no se ve hasta que sale
          w.line = Vector3(side * (1.6f + i * 1.3f), LINE_Y, 0);
          w.release = ARRIVAL_END - 1500 + i * 650;
          players[i]->ResetPosition(w.queue, Vector3(0, 0, 0));
          walkers.push_back(w);
        }
      }
      match->GetOfficials()->GetReferee()->ResetPosition(Vector3(0, LINE_Y, 0), Vector3(0, -30, 0)); // el árbitro, en el medio de la fila
      if (PlayerOfficial *manager = match->GetOfficials()->GetManager()) manager->ResetPosition(TunnelSpot(manager->GetTeamIndex()), Vector3(0, -30, 0));
      // el saque se prepara de nuevo justo antes del pitazo (ya están ahí): pitazo al terminar la presentación
      match->GetReferee()->AlterSetPiecePrepareTime(t0 + END - 2000);
      PlaceFans();
    }

    int fanBannerShown = -1;
    void ShowFanBanner(int which) { // sólo al cambiar: mostrarlo en cada paso lo hacía parpadear
      if (which == fanBannerShown) return;
      fanBannerShown = which;
      for (int i = 0; i < 2; i++) if (fanBanners[i]) { if (i == which) fanBanners[i]->Show(); else fanBanners[i]->Hide(); }
    }

    void Finish() {
      active = false;
      ShowFanBanner(-1);
      fans.clear();
      ShowBoard(-1);
      ClearSparks();
      ClearManga();
      walkers.clear();
    }

    Walker *Find(Player *player) {
      for (Walker &w : walkers) if (w.player == player) return &w;
      return 0;
    }

    Vector3 smoothLook;
  }

  bool WillRun() { return Drill::Active() == Drill::None && !Cinematic::Touring(); } // en los entrenamientos y en el recorrido del estadio se arranca directo

  bool FansActive() { return active && started && !fans.empty() && Elapsed() < FANS_END; }

  bool FanTarget(PlayerOfficial *official, Vector3 &target, Vector3 &lookAt, float &speed) {
    if (!FansActive()) return false;
    for (const Fan &f : fans) if (f.official == official) {
      target = Vector3(f.x, official->GetPosition().coords[1] + 10.0f, 0); // derecho por la calle, hacia el estadio
      lookAt = target;
      speed = dribbleVelocity;  // sólo si no entra la anim de caminar (refereecontroller.cpp)
      return true;
    }
    return false;
  }

  // Le hace lugar a la calle frente al estadio: lo que tenga parado ahí (casas, árboles, carteles) se entierra. Una casa son
  // varios triángulos sueltos que comparten vértices: se juntan para sacarla entera y no dejarla cortada al medio.
  void PrepareStreet(std::list < boost::intrusive_ptr<Geometry> > &geoms, const std::string &stadium, float scaleY) {
    std::ifstream file("media/objects/stadiums/" + stadium + "/hinchas.txt");
    float y = 0;
    laneY = ((file >> y) && y <= -30 ? y : -101.0f) * scaleY; // el estadio viejo (test) no trae el archivo
    auto is = [&](const char *name) { return stadium.find(name) == 0; };
    streetKind = is("barrio") || is("bombonera") || is("siglo") || is("parquecentral") ? "barrio" : is("campeonsiglo") || is("munich") || is("bahia") ? "pueblo" : "ciudad";

    signFile = "media/objects/stadiums/" + stadium + "/cartel.ase";
    stadiumFront = -20.0f; stadiumTop = 0;

    const float X = 15.5f, Y0 = laneY - 72.0f, Y1 = laneY - 4.0f; // lo que ocupa la calle
    struct Tri { float *v; int id; };
    struct Box { float lo[2], hi[2]; };
    std::vector<Tri> tris;
    std::vector<int> parent;
    std::map<std::tuple<int, int, int>, int> ids;
    std::function<int(int)> root = [&](int i) { while (parent[i] != i) i = parent[i] = parent[parent[i]]; return i; };
    for (auto &geom : geoms) for (MaterializedTriangleMesh &mesh : geom->GetGeometryData()->GetResource()->GetTriangleMeshesRef()) {
      int n = mesh.verticesDataSize / GetTriangleMeshElementCount();
      for (int i = 0; i + 9 <= n; i += 9) {
        float *v = mesh.vertices + i;
        const float high = std::max({ v[2], v[5], v[8] }), front = std::min({ v[1], v[4], v[7] });
        if (high < 0.3f) continue; // el piso queda
        if (high > 3 && front > laneY && front < -20 && std::min({ v[0], v[3], v[6] }) < 8 && std::max({ v[0], v[3], v[6] }) > -8) {
          stadiumFront = std::min(stadiumFront, front);
          stadiumTop = std::max(stadiumTop, high);
        }
        if (std::max({ v[1], v[4], v[7] }) > laneY - 1.0f || std::max({ v[1], v[4], v[7] }) < Y0 - 60.0f) continue;
        int first = -1;
        for (int k = 0; k < 9; k += 3) {
          auto key = std::make_tuple((int)std::lround(v[k] * 20), (int)std::lround(v[k + 1] * 20), (int)std::lround(v[k + 2] * 20));
          auto it = ids.emplace(key, (int)parent.size());
          if (it.second) parent.push_back((int)parent.size());
          int r = root(it.first->second);
          if (first < 0) first = r; else parent[r] = first = root(first);
        }
        tris.push_back({ v, first });
      }
    }
    std::map<int, Box> boxes;
    for (Tri &t : tris) {
      t.id = root(t.id);
      Box &b = boxes.emplace(t.id, Box{ { 1e9f, 1e9f }, { -1e9f, -1e9f } }).first->second;
      for (int k = 0; k < 9; k++) if (k % 3 < 2) { b.lo[k % 3] = std::min(b.lo[k % 3], t.v[k]); b.hi[k % 3] = std::max(b.hi[k % 3], t.v[k]); }
    }
    auto hits = [&](const Box &b) { return b.lo[0] < X && b.hi[0] > -X && b.lo[1] < Y1 && b.hi[1] > Y0; };
    int removed = 0;
    for (Tri &t : tris) {
      Box b = boxes[t.id];
      if (b.hi[0] - b.lo[0] > 60 || b.hi[1] - b.lo[1] > 60) // un alambrado o un muro largo: sólo el tramo que cruza
        b = { { std::min({ t.v[0], t.v[3], t.v[6] }), std::min({ t.v[1], t.v[4], t.v[7] }) }, { std::max({ t.v[0], t.v[3], t.v[6] }), std::max({ t.v[1], t.v[4], t.v[7] }) } };
      if (!hits(b)) continue;
      t.v[2] = t.v[5] = t.v[8] = -20.0f;
      removed++;
    }
    Log(e_Notice, "Intro", "PrepareStreet", stadium + ": calle de " + streetKind + " en y = " + int_to_str((int)laneY) + ", " + int_to_str(removed) + " triángulos despejados");
  }

  void Start(Match *m) {
    match = m;
    active = WillRun();
    fans.clear();
    fanBanners[0] = fanBanners[1] = 0;
    fanBannerShown = -1;
    started = false;
    walkers.clear();
    bursts.clear();
    nextBurst = 0;
    boards[0] = boards[1] = 0;
    if (!active) return;
    CreateSparks();
    CreateManga();
    CreateStreet();
    Gui2WindowManager *wm = GetMenuTask()->GetWindowManager();
    for (int t = 0; t < 2; t++) {
      boards[t] = new LineupBoard(wm, "intro_lineup" + int_to_str(t), m->GetTeam(t), t == 0);
      wm->GetRoot()->AddView(boards[t]);
      boards[t]->Hide();
      fanBanners[t] = FanBanner(wm, m->GetTeam(t), t);
      wm->GetRoot()->AddView(fanBanners[t]);
      fanBanners[t]->Hide();
    }
  }

  void Stop(Match *m) {
    if (m != match) return;
    if (!sparks[0].empty()) ClearSparks();
    ClearManga();
    ClearStreet();
    for (int t = 0; t < 2; t++) if (boards[t]) { boards[t]->Exit(); delete boards[t]; boards[t] = 0; }
    for (int t = 0; t < 2; t++) if (fanBanners[t]) { fanBanners[t]->Exit(); delete fanBanners[t]; fanBanners[t] = 0; }
    fans.clear();
    active = false;
    match = 0;
  }

  bool Active() { return active; }

  void Tick(Match *m) {
    if (!active || m != match) return;
    if (!started) {
      if (m->GetActualTime_ms() < 20) return; // el primer paso coloca a todos para el saque
      started = true;
      t0 = m->GetActualTime_ms();
      Begin();
      return;
    }
    unsigned long t = Elapsed();
    TickFireworks(t);
    if (manga) manga->SetPosition(Vector3(0, 4.5f * clamp((t - (float)WALKOUT_END) / 3000.0f, 0.0f, 1.0f), 0), false); // se mete en el túnel
    ShowFanBanner(fans.empty() || Cinematic::Active() ? -1 : t < FANS_HOME_END ? 0 : t < FANS_END ? 1 : -1); // en las tomas de cine, sin carteles
    if (t >= WALKOUT_END && t < HOME_END) ShowBoard(0);
    else if (t >= HOME_END && t < END) ShowBoard(1);
    if (t >= END) Finish();
  }

  void Skip(Match *m) {
    if (!active || m != match || !started || Elapsed() < 1500) return; // el Enter que arrancó el partido no la saltea
    for (Walker &w : walkers) w.player->ResetPosition(w.kickoff, Vector3(0));
    m->GetReferee()->AlterSetPiecePrepareTime(m->GetActualTime_ms() + 10);
    Finish();
  }

  Vector3 BenchSpot(int team) { return Vector3((team == 0 ? -1.0f : 1.0f) * 6.0f, pitchHalfH + 1.6f, 0); }

  bool ManagerTarget(int team, Vector3 &target, Vector3 &lookAt, float &speed) {
    if (!active || !started) return false;
    unsigned long t = Elapsed();
    if (t < CLOSEUP_END - 1000) { // al lado del túnel mientras salen los jugadores
      target = TunnelSpot(team);
      lookAt = target + Vector3(0, -10, 0);
      speed = idleVelocity;
    } else {
      target = BenchSpot(team);
      lookAt = Vector3(0, LINE_Y, 0);
      speed = walkVelocity;
    }
    return true;
  }

  bool Command(Player *player, PlayerCommandQueue &commandQueue) {
    if (!active || !started) return false;
    Walker *w = Find(player);
    if (!w) return false;
    unsigned long t = Elapsed();
    Vector3 position = player->GetPosition().Get2D(), target = position, facing(0, 1, 0);
    float speed = idleVelocity;
    if (t < w->release) {
      facing = Vector3(0, -1, 0); // esperando en el túnel
    } else if (t < WALKOUT_END) {
      // primero derecho hacia la cancha, después a su lugar en la fila, mirando a la tribuna principal
      target = position.coords[1] > 18.5f ? Vector3(w->queue.coords[0], 18.0f, 0) : w->line;
      facing = Vector3(0, -1, 0);
      speed = dribbleVelocity;
    } else {
      target = w->kickoff;
      facing = (Vector3(0) - w->kickoff).GetNormalized(Vector3(-player->GetTeam()->GetSide(), 0, 0));
      speed = walkVelocity;
    }
    Vector3 toTarget = target - position;
    float distance = toTarget.GetLength();

    PlayerCommand command;
    command.desiredFunctionType = e_FunctionType_Movement;
    command.useDesiredMovement = true;
    command.useDesiredLookAt = true;
    if (distance > 0.4f) {
      command.desiredDirection = toTarget.GetNormalized(facing);
      command.desiredVelocityFloat = distance > 2.0f ? speed : dribbleVelocity;
    } else {
      command.desiredDirection = facing;
      command.desiredVelocityFloat = idleVelocity;
    }
    command.desiredLookAt = position + command.desiredDirection * 10.0f;
    commandQueue.push_back(command);
    return true;
  }

  bool Camera(Match *m, Vector3 &eye, Vector3 &look, float &fov) {
    if (!active || m != match) return false;
    unsigned long t = Elapsed();
    const Vector3 tunnelEye(3.5f, 11.0f, 2.3f), tunnelLook(0, TUNNEL_Y - 2, 1.4f);
    if (t < FANS_END && !fans.empty()) {
      // los hinchas por la calle, desde atrás: la cámara camina con ellos y el estadio queda al fondo
      int team = t < FANS_HOME_END ? 0 : 1;
      float side = team == 0 ? 1.0f : -1.0f, u = ((t - (team == 0 ? 0 : FANS_HOME_END)) / (float)FANS_HOME_END);
      Vector3 center = FansCenter(team);
      eye = Vector3(side * (3.0f - 1.6f * u), center.coords[1] - 8.0f, team == 0 ? 4.4f - 1.8f * u : 2.2f + 1.6f * u);
      float tall = clamp((stadiumTop - 16.0f) / 23.0f, 0.0f, 1.0f); // un estadio alto: más abierta y apenas hacia arriba, para que entre
      look = Vector3(0, center.coords[1] + 14.0f, 3.2f + 2.5f * tall);
      fov = 58 + 9 * tall;
      smoothLook = look;
    } else if (t < ARRIVAL_END) {
      // desde afuera, detrás de la tribuna de enfrente, por encima del techo y hasta el túnel
      float u = Ease((t - (fans.empty() ? 0 : FANS_END)) / (float)(ARRIVAL_END - FANS_END));
      eye = Lerp(Vector3(30, -125, 60), tunnelEye, u) + Vector3(0, 0, std::sin(u * pi) * 14); // entra por el lado abierto (la tribuna baja de TV)
      look = Lerp(Vector3(0, 12, 15), tunnelLook, Ease(u * 1.15f - 0.15f));
      fov = 44 - u * 6;
      smoothLook = look;
    } else if (t < CLOSEUP_END) {
      // los jugadores saliendo: la cámara los sigue
      Vector3 sum(0); int n = 0;
      for (const Walker &w : walkers) if (t >= w.release) { sum += w.player->GetPosition(); n++; }
      Vector3 target = n ? sum * (1.0f / n) + Vector3(0, 0, 1.3f) : tunnelLook;
      smoothLook += (target - smoothLook) * 0.03f;
      eye = tunnelEye + Vector3(-0.8f, 0, 0) * ((t - ARRIVAL_END) / 6000.0f);
      look = smoothLook;
      fov = 38;
    } else if (t < WALKOUT_END) {
      // formados: la cámara pasa por delante de la fila
      float u = Ease((t - CLOSEUP_END) / (float)(WALKOUT_END - CLOSEUP_END));
      eye = Vector3(-11 + 22 * u, LINE_Y - 7.0f, 2.1f);
      look = Vector3(eye.coords[0] * 0.75f, LINE_Y, 1.5f);
      fov = 40;
    } else {
      // formaciones: vista amplia desde arriba de la tribuna, mientras van a sus puestos
      float u = (t - WALKOUT_END) / (float)(END - WALKOUT_END);
      eye = Vector3(-26 + 14 * u, -38, 19);
      look = Vector3(-9 + 6 * u, 0, 0);
      fov = 42;
    }
    return true;
  }

}
