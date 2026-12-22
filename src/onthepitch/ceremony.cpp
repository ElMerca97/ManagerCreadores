#include "ceremony.hpp"

#include "match.hpp"
#include "team.hpp"
#include "player/player.hpp"
#include "../main.hpp"
#include "../data/teamdata.hpp"
#include "../menu/uistyle.hpp"
#include "../menu/torneo.hpp"
#include "../menu/teamroles.hpp"
#include "lang.hpp"
#include "base/utils.hpp"
#include "base/math/bluntmath.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"
#include "scene/objects/geometry.hpp"
#include "utils/gui2/widgets/image.hpp"
#include "utils/gui2/widgets/caption.hpp"

#include <algorithm>
#include <cmath>

using namespace blunted;

extern int creadoresSpeed; // gametask.cpp: x2, x4... la ceremonia se ve a velocidad normal
using UiStyle::GOLD;
using UiStyle::WHITE;

namespace Ceremony {

  namespace {

    // línea de tiempo (ms desde el pitazo final)
    const unsigned long CELEBRATE_END = 3500;  // festejan donde están
    const unsigned long GATHER_END = 9000;     // se juntan frente a la cámara de TV
    const unsigned long LIFT_END = 17000;      // el capitán levanta la copa, los demás saltan
    const unsigned long END = 37000;           // vuelta olímpica

    const int SV_LIFT = 30, SV_JUMP = 31;      // tools/creadores/cuerpo/copa_anims.js
    const Vector3 HIDDEN(0, 0, -10);
    const Vector3 STAGE(0, -6, 0);             // donde levantan la copa (la cámara de TV mira desde y negativo)
    const float CUP_SCALE = 1.35f;             // más grande que la real: en la toma tiene que leerse (copas de 0,5-0,75 m, tools/creadores/copas_3d.js)

    Match *match = 0;
    bool active = false, done = false;
    unsigned long t = 0;
    int winner = 0;
    Player *captain = 0;
    std::vector<Player*> winners;   // el capitán primero
    Gui2View *banners[2] = { 0, 0 }; // uno por equipo: se arman al crear el partido (hilo del menú), en juego solo se muestran
    boost::intrusive_ptr<Geometry> cup;

    float Ease(float u) { u = clamp(u, 0.0f, 1.0f); return u * u * (3 - 2 * u); }

    // ---------- papelitos ----------

    const char *COLORS[] = { "red", "gold", "green", "cyan", "magenta", "white" };
    const int COLOR_COUNT = 6, PER_COLOR = 60;
    struct Piece { boost::intrusive_ptr<Geometry> geometry; Vector3 position, velocity; float spin, phase; };
    std::vector<Piece> pieces;

    void CreateConfetti() {
      for (int c = 0; c < COLOR_COUNT; c++) {
        boost::intrusive_ptr < Resource<GeometryData> > data = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch(std::string("media/objects/helpers/confetti_") + COLORS[c] + ".ase", true);
        for (int i = 0; i < PER_COLOR; i++) {
          Piece p;
          p.geometry = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("confetti", e_ObjectType_Geometry));
          GetScene3D()->CreateSystemObjects(p.geometry);
          p.geometry->SetGeometryData(data);
          p.geometry->SetLocalMode(e_LocalMode_Absolute);
          p.geometry->SetPosition(HIDDEN, false);
          match->GetDynamicNode()->AddObject(p.geometry);
          p.position = HIDDEN;
          p.spin = random(2.0f, 7.0f);
          p.phase = random(0.0f, 6.28f);
          pieces.push_back(p);
        }
      }
    }

    // cada papelito cae despacio meciéndose alrededor de un centro; al tocar el pasto vuelve a salir de arriba
    void Respawn(Piece &p, const Vector3 &center, bool high) {
      p.position = center + Vector3(random(-9.0f, 9.0f), random(-7.0f, 7.0f), high ? random(4.0f, 12.0f) : random(9.0f, 12.0f));
      p.velocity = Vector3(random(-0.4f, 0.4f), random(-0.4f, 0.4f), -random(0.9f, 1.5f));
    }

    void TickConfetti(const Vector3 &center) {
      if (pieces.empty()) return;
      const float dt = 0.01f;
      for (Piece &p : pieces) {
        if (p.position.coords[2] < 0.02f) Respawn(p, center, p.position.coords[2] < -5);
        p.phase += p.spin * dt;
        Vector3 sway(std::cos(p.phase) * 0.6f, std::sin(p.phase * 0.7f) * 0.6f, 0);
        p.position += (p.velocity + sway) * dt;
        p.geometry->SetPosition(p.position, false);
        Quaternion q;
        q.SetAngleAxis(p.phase, Vector3(std::cos(p.phase * 0.3f), std::sin(p.phase * 0.5f), 0.4f).GetNormalized(Vector3(1, 0, 0)));
        p.geometry->SetRotation(q, false);
      }
    }

    void ClearConfetti() {
      for (Piece &p : pieces) { match->GetDynamicNode()->RemoveObject(p.geometry); p.geometry->Exit(); p.geometry.reset(); }
      pieces.clear();
    }

    // ---------- la copa y el cartel ----------

    void CreateCup() {
      int n = Torneo::IsActive() ? clamp(Torneo::GetSetup().cup, 0, Torneo::CUP_COUNT - 1) : 0;
      cup = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("copa", e_ObjectType_Geometry));
      GetScene3D()->CreateSystemObjects(cup);
      cup->SetGeometryData(ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch(Torneo::CupModel(n), true));
      cup->SetLocalMode(e_LocalMode_Absolute);
      cup->SetScale(Vector3(CUP_SCALE));
      cup->SetPosition(HIDDEN, false);
      match->GetDynamicNode()->AddObject(cup);
    }

    void ClearCup() {
      if (!cup) return;
      match->GetDynamicNode()->RemoveObject(cup);
      cup->Exit();
      cup.reset();
    }

    // arriba al medio: escudo, "¡CAMPEÓN!" y el nombre de la copa
    // armarlo en pleno partido (hilo del juego) cambiaba el árbol de la interfaz mientras el menú lo recorría: cierre
    Gui2View *CreateBanner(int t) {
      Gui2WindowManager *wm = GetMenuTask()->GetWindowManager();
      Team *team = match->GetTeam(t);
      std::string id = "ceremony" + int_to_str(t);
      Gui2View *banner = new Gui2View(wm, id + "_banner", 0, 0, 100, 100);
      UiStyle::Panel(wm, banner, id + "_bg", 26, 4, 48, 13);
      Gui2Image *crest = new Gui2Image(wm, id + "_crest", 27.5f, 5.2f, 10.6f * 9 / 16, 10.6f);
      crest->LoadImage(team->GetTeamData()->GetLogoUrl());
      banner->AddView(crest);
      crest->Show();
      std::string cupName = Torneo::IsActive() ? Torneo::CupName(Torneo::GetSetup().cup) : "";
      UiStyle::Text(wm, banner, id + "_t", 35.0f, 5.4f, 2.6f, Tr("¡CAMPEÓN DE LA ", "CHAMPIONS OF THE ") + cupName + "!", GOLD);
      UiStyle::Text(wm, banner, id + "_n", 35.0f, 9.2f, 5.0f, team->GetTeamData()->GetName());
      wm->GetRoot()->AddView(banner);
      banner->Hide();
      return banner;
    }

    void ClearBanners() {
      for (Gui2View *&banner : banners) if (banner) { banner->Exit(); delete banner; banner = 0; }
    }

    void Begin() {
      active = true;
      creadoresSpeed = 1;
      t = 0;
      winner = Torneo::DecideWinner(match->GetScore(0), match->GetScore(1));
      winners.clear();
      for (Player *p : match->GetTeam(winner)->GetAllPlayers()) if (p->IsActive()) winners.push_back(p);
      // el capitán del club (editor de roles); si no está en cancha, el primero que no sea el arquero
      int captainID = TeamRoles::Get(match->GetTeam(winner)->GetTeamData()->GetDatabaseID(), "captain");
      captain = 0;
      for (Player *p : winners) if (p->GetPlayerData()->GetDatabaseID() == captainID) captain = p;
      for (Player *p : winners) if (!captain && p->GetFormationEntry().role != e_PlayerRole_GK) captain = p;
      if (!captain && !winners.empty()) captain = winners[0];
      if (captain) { winners.erase(std::find(winners.begin(), winners.end(), captain)); winners.insert(winners.begin(), captain); }
      Log(e_Notice, "Ceremony", "Begin", "campeón: equipo " + int_to_str(winner) + ", " + int_to_str(winners.size()) + " jugadores");
      CreateCup();
      CreateConfetti();
      if (banners[winner]) banners[winner]->Show();
      Log(e_Notice, "Ceremony", "Begin", "copa, papelitos y cartel listos");
    }

    void Finish() {
      Log(e_Notice, "Ceremony", "Finish", "fin a los " + int_to_str(t) + " ms");
      active = false;
      done = true;
      ClearConfetti();
      ClearCup();
      for (Gui2View *banner : banners) if (banner) banner->Hide();
      winners.clear();
      captain = 0;
    }

    int IndexOf(Player *p) {
      for (unsigned int i = 0; i < winners.size(); i++) if (winners[i] == p) return i;
      return -1;
    }

    // lugar de cada uno en la foto: el capitán adelante al medio, los demás en dos filas detrás, mirando a la cámara
    Vector3 PhotoSpot(int i) {
      if (i == 0) return STAGE;
      int row = (i - 1) / 6, col = (i - 1) % 6;
      return STAGE + Vector3((col - 2.5f) * 1.3f, 1.6f + row * 1.3f, 0);
    }

    // vuelta olímpica: un rectángulo 2 m adentro de las líneas, en sentido antihorario arrancando frente a la cámara
    Vector3 LapPoint(float s) {
      const float hw = pitchHalfW - 2.0f, hh = pitchHalfH - 2.0f, perimeter = 4 * (hw + hh);
      s = std::fmod(s, perimeter);
      if (s < 0) s += perimeter;
      if (s < hw) return Vector3(s, -hh, 0);                       // del medio hacia la derecha, frente a la cámara
      s -= hw;
      if (s < 2 * hh) return Vector3(hw, -hh + s, 0);
      s -= 2 * hh;
      if (s < 2 * hw) return Vector3(hw - s, hh, 0);
      s -= 2 * hw;
      if (s < 2 * hh) return Vector3(-hw, hh - s, 0);
      s -= 2 * hh;
      return Vector3(-hw + s, -hh, 0);
    }
    float LapDistance() { return t > LIFT_END ? (t - LIFT_END) * 0.001f * dribbleVelocity : 0; }

    Vector3 GroupCenter() {
      Vector3 sum(0); int n = 0;
      for (Player *p : winners) { sum += p->GetPosition(); n++; }
      return n ? sum * (1.0f / n) : STAGE;
    }

    PlayerCommand Move(Player *player, const Vector3 &target, const Vector3 &lookAt, float speed) {
      Vector3 position = player->GetPosition().Get2D(), toTarget = target - position;
      float distance = toTarget.GetLength();
      Vector3 facing = (lookAt - position).GetNormalized(Vector3(0, -1, 0));
      PlayerCommand command;
      command.desiredFunctionType = e_FunctionType_Movement;
      command.useDesiredMovement = true;
      command.useDesiredLookAt = true;
      if (distance > 0.4f) {
        command.desiredDirection = toTarget.GetNormalized(facing);
        command.desiredVelocityFloat = distance > 2.0f ? speed : dribbleVelocity;
        command.desiredLookAt = position + command.desiredDirection * 10.0f;
      } else {
        command.desiredDirection = facing;
        command.desiredVelocityFloat = idleVelocity;
        command.desiredLookAt = lookAt;
      }
      return command;
    }

    PlayerCommand Special(int specialVar2) {
      PlayerCommand command;
      command.desiredFunctionType = e_FunctionType_Special;
      command.useSpecialVar1 = true;
      command.specialVar1 = 1;
      command.useSpecialVar2 = true;
      command.specialVar2 = specialVar2;
      command.useDesiredMovement = false;
      command.useDesiredLookAt = false;
      return command;
    }

    Vector3 smoothLook;
  }

  void Start(Match *m) {
    match = m;
    active = done = false;
    pieces.clear();
    winners.clear();
    if (Torneo::PendingFinal()) for (int t = 0; t < 2; t++) banners[t] = CreateBanner(t);
    captain = 0;
  }

  void Stop(Match *m) {
    if (m != match) return;
    if (active) Finish();
    ClearBanners();
    active = done = false;
    match = 0;
  }

  bool Holding(Match *m) {
    if (m != match || done) return false;
    if (!active) {
      if (!Torneo::PendingFinal()) { done = true; return false; }
      Begin();
    }
    return active;
  }

  bool Active() { return active; }

  void Tick(Match *m) {
    if (!active || m != match || m->GetPause()) return;
    t += 10;
    if (t >= CELEBRATE_END) TickConfetti(t < LIFT_END ? STAGE + Vector3(0, 1, 0) : GroupCenter());
    if (t >= END) Finish();
  }

  void Put(Match *m) {
    if (!active || m != match || !cup || !captain) return;
    if (t < GATHER_END) { cup->SetPosition(HIDDEN, false); return; }
    // entre las dos manos (los nodos de los codos más el antebrazo, como la bandera de los hinchas)
    const NodeMap &nodes = captain->GetNodeMap();
    auto r = nodes.find("right_elbow"), l = nodes.find("left_elbow");
    if (r == nodes.end() || l == nodes.end()) return;
    Vector3 hr = r->second->GetDerivedPosition() + r->second->GetDerivedRotation() * Vector3(0.04f, 0, -0.27f);
    Vector3 hl = l->second->GetDerivedPosition() + l->second->GetDerivedRotation() * Vector3(-0.04f, 0, -0.27f);
    cup->SetPosition((hr + hl) * 0.5f - Vector3(0, 0, 0.2f * CUP_SCALE), false); // agarrada por el cuerpo de la copa, no por la base
  }

  void Skip(Match *m) {
    if (!active || m != match || t < 1500) return; // el Enter del último pase no la saltea
    Finish();
  }

  bool Command(Player *player, PlayerCommandQueue &commandQueue) {
    if (!active) return false;
    int i = IndexOf(player);
    Vector3 position = player->GetPosition().Get2D();
    if (i < 0) { // los que perdieron: quietos, mirando el festejo; el que quedó entre la cámara de TV y el escenario se corre al costado
      bool inShot = t >= CELEBRATE_END && t < LIFT_END && position.coords[1] < STAGE.coords[1] + 1 && std::fabs(position.coords[0]) < 14;
      Vector3 aside(position.coords[0] < 0 ? -16 : 16, position.coords[1], 0);
      commandQueue.push_back(inShot ? Move(player, aside, STAGE, walkVelocity) : Move(player, position, STAGE, idleVelocity));
      return true;
    }
    bool still = player->GetMovement().GetLength() < 0.5f;
    if (t < CELEBRATE_END) {
      commandQueue.push_back(still ? Special(SV_JUMP) : Move(player, position, STAGE, idleVelocity));
    } else if (t < GATHER_END) {
      commandQueue.push_back(Move(player, PhotoSpot(i), PhotoSpot(i) + Vector3(0, -10, 0), walkVelocity));
    } else if (t < LIFT_END) {
      bool there = (PhotoSpot(i) - position).GetLength() < 0.6f;
      if (there && still) commandQueue.push_back(Special(i == 0 ? SV_LIFT : SV_JUMP));
      else commandQueue.push_back(Move(player, PhotoSpot(i), PhotoSpot(i) + Vector3(0, -10, 0), dribbleVelocity));
    } else {
      // en fila detrás del capitán, a 1,6 m uno del otro, con el punto a seguir 3 m más adelante
      float s = LapDistance() - i * 1.6f;
      Vector3 target = LapPoint(s + 3.0f) + Vector3(0, 0, 0);
      if (s < 0) target = LapPoint(0); // los de atrás arrancan cuando les toca
      commandQueue.push_back(Move(player, target, target, dribbleVelocity));
    }
    return true;
  }

  bool Camera(Match *m, Vector3 &eye, Vector3 &look, float &fov) {
    if (!active || m != match) return false;
    if (t < CELEBRATE_END) {
      // plano general desde la tribuna de TV, acercándose
      float u = Ease(t / (float)CELEBRATE_END);
      Vector3 center = GroupCenter();
      eye = Vector3(center.coords[0] * 0.5f, -pitchHalfH - 14 + 4 * u, 14 - 4 * u);
      look = center + Vector3(0, 0, 1);
      fov = 40;
      smoothLook = look;
    } else if (t < GATHER_END) {
      float u = Ease((t - CELEBRATE_END) / (float)(GATHER_END - CELEBRATE_END));
      eye = Vector3(-8 + 6 * u, STAGE.coords[1] - 16 + 4 * u, 6 - 2.5f * u);
      look = STAGE + Vector3(0, 1.5f, 1.2f);
      fov = 40;
    } else if (t < LIFT_END) {
      // de frente y abajo, cerca del capitán con la copa en alto; girando despacio se abre hasta ver a todo el equipo
      float u = (t - GATHER_END) / (float)(LIFT_END - GATHER_END), open = Ease(u * 1.6f - 0.4f);
      radian a = -0.35f + 0.7f * u;
      float r = 4.2f + 3.3f * open;
      eye = STAGE + Vector3(std::sin(a) * r, -std::cos(a) * r, 1.2f + 0.7f * open);
      look = STAGE + Vector3(0, 0.6f * open, 1.75f - 0.15f * open);
      fov = 36 + 6 * open;
      smoothLook = look;
    } else {
      // la vuelta: la cámara acompaña al grupo desde adentro de la cancha
      Vector3 center = GroupCenter() + Vector3(0, 0, 1.2f);
      smoothLook += (center - smoothLook) * 0.04f;
      Vector3 away = smoothLook.Get2D().GetNormalized(Vector3(0, -1, 0));
      eye = smoothLook.Get2D() - away * 11.0f + Vector3(0, 0, 4.5f);
      look = smoothLook;
      fov = 44;
    }
    return true;
  }

}
