#include "cinematic.hpp"

#include "match.hpp"
#include "team.hpp"
#include "ball.hpp"
#include "referee.hpp"
#include "drill.hpp"
#include "intro.hpp"
#include "player/player.hpp"
#include "player/humanoid/humanoidbase.hpp"
#include "../main.hpp"
#include "base/log.hpp"
#include "base/utils.hpp"
#include "base/math/bluntmath.hpp"
#include "managers/environmentmanager.hpp"
#include "systems/graphics/rendering/interface_renderer3d.hpp"
#include "utils/gui2/windowmanager.hpp"
#include "utils/gui2/widgets/image.hpp"
#include "utils/database.hpp"
#include "../menu/menutask.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <map>
#include <vector>

using namespace blunted;

namespace Cinematic {

  namespace {

    // guion: logo, salida del túnel (la presentación de intro.cpp con cámaras propias), vuelta al estadio con el partido
    // en juego y después las jugadas armadas: cabezazo, atajada, chilena, barrida y tiro libre; festejo y logo final.
    enum State { S_Nexora, S_Tunnel, S_Orbit, S_Play, S_Celebration, S_Creadores, S_Done };
    enum Play { P_Header, P_Save, P_Chilena, P_Tackle, P_FreeKick, P_Count };
    enum Phase { F_Wait, F_Cross, F_Shot, F_Hold };
    const char *playNames[] = { "cabezazo", "atajada", "chilena", "barrida", "tiro_libre" };
    const int maxTries[] = { 8, 6, 8, 12, 10 };

    const unsigned long NEXORA_MS = 7200, TUNNEL_END_MS = 20800, ORBIT_MS = 9000, CELEBRATION_MS = 8500, CREADORES_MS = 6200;
    const float SLOW = 0.25f; // cámara lenta 4x, grabada en el momento
    const float TUNNEL_Y = 23.6f, LINE_Y = 10.0f; // como intro.cpp

    Match *match = 0;
    bool active = false, started = false, logoOnly = false, stadiumOnly = false;
    bool tourRequested = false, tour = false, tourEnding = false;
    const unsigned long TOUR_MS = 34000;
    const unsigned long STADIUM_MS = 8000, STADIUM_AERIAL_MS = 4500; // CREADORES_CINEMA=estadio: vista aérea y pasada baja por la tribuna
    unsigned long tunnelClip = 0; // donde arranca la toma del túnel (sin el logo de Nexora: el plano quieto del principio se corta)
    State state = S_Nexora;
    Play play = P_Header;
    Phase phase = F_Wait;
    unsigned long start = 0, stateStart = 0, phaseStart = 0, lastTouchSeen = 0, rivalTouchSeen = 0, shotTime = 0;
    unsigned long clipPrepare = 0, clipIn = 0; // tiempos de video (Recorder) para la edición
    int tries = 0;
    bool goalSeen = false, slow = false;
    Gui2Image *logos[2] = { 0, 0 };

    Player *taker = 0, *scorer = 0, *striker = 0, *defender = 0;
    Player *header = 0, *partner = 0; // el 5 que cabecea; el compañero parado al lado de la pelota en los tiros libres
    bool placed = false;
    unsigned long slideStart = 0; // la barrida: cuándo se tiró (0 = todavía corre hacia la pelota)
    bool contact = false;         // le llegó: tocó la pelota o el árbitro cobró falta
    Vector3 kickPos, target, shotTarget, spot;

    // camisetas reales (tools/creadores/kit_disenos.js): en la salida del túnel van rotando mientras caminan y cada jugada
    // la juega otro cruce. El equipo 0 ataca, el 1 defiende (su arquero lleva la otra camiseta del club)
    struct Kit { const char *team; int num; };
    const Kit OWN = { 0, 0 }; // las camisetas propias del partido (Maldonado y Garra)
    const Kit DRESS[][2] = {
      { { "Club Moda", 1 }, { "Ferrocarril", 1 } },          // 0 túnel
      { { "Los Niños F.C.", 1 }, { "Garra Fútbol", 2 } },     // 1 túnel
      { { "Ferrocarril", 2 }, { "Club Moda", 2 } },           // 2 túnel
      { { "Garra Fútbol", 1 }, { "Los Niños F.C.", 2 } },     // 3 túnel
      { { "Club Moda", 1 }, { "Ferrocarril", 1 } },           // 4 cabezazo
      { { "Los Niños F.C.", 1 }, { "Garra Fútbol", 1 } },     // 5 atajada
      { { "Ferrocarril", 1 }, { "Maldonado Creadores", 2 } }, // 6 chilena
      { { "Garra Fútbol", 1 }, { "Club Moda", 2 } },          // 7 barrida
      { { "Maldonado Creadores", 1 }, { "Los Niños F.C.", 2 } }, // 8 tiro libre y festejo
    };
    struct Club { std::string kitUrl; std::vector<int> numbers; };
    std::map<std::string, Club> clubs;
    int dressed = -1; // -1: las propias
    unsigned long flight_ms = 0;
    bool cut = true;
    Vector3 smoothEye, smoothLook;

    unsigned long Now() { return match->GetActualTime_ms(); }
    unsigned long Since(unsigned long t) { return Now() - t; }
    float Ease(float u) { u = clamp(u, 0.0f, 1.0f); return u * u * (3 - 2 * u); }
    Vector3 Lerp(const Vector3 &a, const Vector3 &b, float u) { return a * (1.0f - u) + b * u; }
    float Attack() { return -match->GetTeam(0)->GetSide(); } // hacia dónde ataca el equipo 0 (eje x)
    Vector3 Goal() { return Vector3(Attack() * pitchHalfW, 0, 0); }
    Vector3 Away(const Vector3 &p) { return (p.Get2D() - Goal()).GetNormalized(Vector3(-Attack(), 0, 0)); } // de espaldas al arco
    float Sign(float v) { return v < 0 ? -1.0f : 1.0f; }
    // CREADORES_VARIANT=1..6: cada versión cambia lados de las jugadas y ángulos de cámara
    int Solo() { static int s = -2; if (s == -2) { const char *e = getenv("CREADORES_SOLO"); s = e ? atoi(e) : -1; } return s; } // prueba: solo esa jugada, en bucle
    // CREADORES_DESDE=N: arranca directo en la jugada N y sigue el guion normal hasta el final (regrabar solo el cierre)
    int From() { static int s = -2; if (s == -2) { const char *e = getenv("CREADORES_DESDE"); s = e ? atoi(e) : -1; } return s; }
    bool Skip() { return Solo() >= 0 || From() >= 0; } // sin túnel ni vuelta al estadio
    int Variant() { static int v = -1; if (v < 0) { const char *e = getenv("CREADORES_VARIANT"); v = e ? std::max(1, atoi(e)) : 1; } return v; }
    float Mirror() { return Variant() % 2 ? 1.0f : -1.0f; }

    void SetState(State s) {
      const char *names[] = { "nexora", "tunel", "estadio", "jugada", "festejo", "creadores", "fin" };
      state = s;
      stateStart = Now();
      cut = true;
      Recorder::Event(names[s], (float)tries);
    }

    void Slow(bool on) {
      if (on == slow) return;
      slow = on;
      Recorder::SetSpeed(on ? SLOW : 1.0);
      Recorder::Event(on ? "lenta_on" : "lenta_off");
    }

    void Clip(unsigned long in) { Recorder::Event("clip", (float)in); } // tramo [in, ahora] para la edición

    void ShowLogo(int which) { // 0 nada, 1 Nexora, 2 Creadores
      for (int i = 0; i < 2; i++) if (logos[i]) { if (which == i + 1) logos[i]->Show(); else logos[i]->Hide(); }
      cinemaFX.logo = which;
      cinemaFX.logoStart_ms = EnvironmentManager::GetInstance().GetTime_ms();
    }

    Gui2Image *MakeLogo(const std::string &name, const std::string &file) {
      // a pantalla completa: el área de Gui2 es 4:3 y centrada, así que se estira hacia los costados
      Gui2WindowManager *wm = GetMenuTask()->GetWindowManager();
      int cw, ch, bpp;
      GetScene2D()->GetContextSize(cw, ch, bpp);
      float wPercent = wm->GetWidthPercent(cw), hPercent = wm->GetHeightPercent(ch);
      Gui2Image *image = new Gui2Image(wm, name, (100 - wPercent) * 0.5f, (100 - hPercent) * 0.5f, wPercent, hPercent);
      image->LoadImage(file);
      wm->GetRoot()->AddView(image);
      image->Hide();
      return image;
    }

    Player *Keeper(int team) {
      std::vector<Player*> players;
      match->GetTeam(team)->GetActivePlayers(players);
      for (Player *p : players) if (p->GetFormationEntry().role == e_PlayerRole_GK) return p;
      return 0;
    }

    bool Outfield(Player *p) { return p && p->GetFormationEntry().role != e_PlayerRole_GK; }

    // las jugadas tienen dueño por dorsal: cabezazo el 5, chilena el 10, tiros libres el 10 y el 16
    Player *Shirt(const std::string &number) {
      std::vector<Player*> players;
      match->GetTeam(0)->GetActivePlayers(players);
      for (Player *p : players) if (match->GetTeam(0)->GetShirtNumberText(p) == number) return p;
      return 0;
    }
    // los dos tiros libres (la atajada y el gol): uno cada uno, alternando según la versión
    std::string KickNumber() { return (play == P_FreeKick) == (Variant() % 2 == 1) ? "10" : "16"; }

    // el que centra: el más cerca de la pelota que no sea de los que rematan
    Player *Crosser() {
      std::vector<Player*> mates;
      match->GetTeam(0)->GetActivePlayers(mates);
      Player *best = 0;
      float bestD = 1e9f;
      for (Player *p : mates) {
        std::string n = match->GetTeam(0)->GetShirtNumberText(p);
        if (!Outfield(p) || n == "5" || n == "10" || n == "16") continue;
        float d = (p->GetPosition().Get2D() - kickPos.Get2D()).GetLength();
        if (d < bestD) { bestD = d; best = p; }
      }
      return best;
    }

    const Club &LoadClub(const std::string &name) {
      auto it = clubs.find(name);
      if (it != clubs.end()) return it->second;
      Club &c = clubs[name];
      DatabaseResult *r = GetDB()->Query("select id, kit_url from teams where name = '" + name + "' and id < 9001 limit 1");
      if (!r->data.empty()) {
        std::string id = r->data[0][0];
        c.kitUrl = "databases/default/" + r->data[0][1];
        delete r;
        r = GetDB()->Query("select nationalteamformationorder from players where team_id = " + id + " order by formationorder");
        for (auto &row : r->data) c.numbers.push_back(atoi(row[0].c_str()));
      } else Log(e_Error, "Cinematic", "LoadClub", "no está el club " + name);
      delete r;
      return c;
    }

    // which: fila de DRESS (-1: las propias). flash: la edición pone un destello (en el túnel, cambian a la vista)
    void Dress(int which, bool flash) {
      if (which == dressed) return;
      dressed = which;
      for (int i = 0; i < 2; i++) {
        const Kit &k = which < 0 ? OWN : DRESS[which][i];
        if (!k.team) { match->GetTeam(i)->Disguise("", 1, std::vector<int>()); continue; }
        const Club &c = LoadClub(k.team);
        match->GetTeam(i)->Disguise(c.kitUrl, k.num, c.numbers);
      }
      if (flash) Recorder::Event(which < 0 ? "cambio_propios" : "cambio_otros");
    }

    // ---------- la pelota: tiros resueltos con su propia física (Predict incluye efecto, rebotes y red) ----------

    void Kick(const Vector3 &to, unsigned long time_ms, const Vector3 &spin) {
      Ball *ball = match->GetBall();
      Vector3 from = ball->Predict(0);
      float t = time_ms * 0.001f;
      Vector3 v = (to - from) * (1.0f / t);
      v.coords[2] += 4.9f * t;
      ball->SetRotation(spin, 1.0f);
      for (int i = 0; i < 14; i++) {
        ball->SetMomentum(v);
        Vector3 err = to - ball->Predict(time_ms);
        if (err.GetLength() < 0.02f) break;
        v += err * (1.0f / t);
      }
      ball->Touch(v); // avisa a la IA (arquero, marcas) de la trayectoria nueva
      shotTime = Now();
    }

    // el tiro libre tiene que pasar por encima de la barrera: se prueba de más rápido a más lento
    bool ClearsWall(unsigned long time_ms) {
      std::vector<Player*> rivals;
      match->GetTeam(1)->GetActivePlayers(rivals);
      Ball *ball = match->GetBall();
      for (Player *p : rivals) {
        if (!Outfield(p)) continue;
        Vector3 pos = p->GetPosition().Get2D();
        if ((pos - kickPos.Get2D()).GetLength() > 8) continue;
        for (unsigned long t = 0; t < time_ms; t += 10) {
          Vector3 b = ball->Predict(t);
          if ((b.Get2D() - pos).GetLength() < 0.75f && b.coords[2] < 2.45f) return false;
        }
      }
      return true;
    }

    float AwayFromKeeper(const Vector3 &from) {
      Player *gk = Keeper(1);
      return gk ? (gk->GetPosition().coords[1] > from.coords[1] * 0.3f ? -1.0f : 1.0f) : (from.coords[1] > 0 ? -1.0f : 1.0f);
    }

    void FreeKickShot() {
      float side = kickPos.coords[1] > 0.3f ? -1.0f : 1.0f; // al ángulo del lado contrario a donde quedó la pelota
      Player *gk = Keeper(1);
      if (gk && std::fabs(kickPos.coords[1]) < 0.3f) side = gk->GetPosition().coords[1] > 0 ? -1.0f : 1.0f;
      shotTarget = Vector3(Attack() * (pitchHalfW + 0.25f), side * (goalHalfWidth - 0.3f), goalHeight - 0.27f);
      Vector3 spin(0, 0, -side * Attack() * 34.0f); // efecto hacia adentro: sale por afuera de la barrera y se cierra
      for (flight_ms = 660; flight_ms <= 1400; flight_ms += 60) {
        Kick(shotTarget, flight_ms, spin);
        if (ClearsWall(flight_ms)) break;
      }
    }

    void SaveShot() {
      // remate de media distancia a donde el arquero llega volando: la idea es que la saque
      Player *gk = Keeper(1);
      float gy = gk ? gk->GetPosition().coords[1] : 0;
      float side = std::fabs(gy) > 1.0f ? -Sign(gy) : -Sign(kickPos.coords[1]);
      shotTarget = Vector3(Attack() * (pitchHalfW + 0.2f), clamp(gy + side * 1.7f, -goalHalfWidth + 0.45f, goalHalfWidth - 0.45f), 1.15f);
      for (flight_ms = 700; flight_ms <= 1300; flight_ms += 60) {
        Kick(shotTarget, flight_ms, Vector3(0, 0, side * Attack() * 12.0f));
        if (ClearsWall(flight_ms)) break;
      }
    }

    Player *NearestMate(const Vector3 &to) {
      std::vector<Player*> mates;
      match->GetTeam(0)->GetActivePlayers(mates);
      Player *best = 0;
      float bestD = 1e9f;
      for (Player *p : mates) {
        if (p == taker || !Outfield(p)) continue;
        float d = (p->GetPosition().Get2D() - to).GetLength();
        if (d < bestD) { bestD = d; best = p; }
      }
      return best;
    }

    void Cross() {
      Vector3 at;
      if (play == P_Chilena) {
        Vector3 sp = striker ? striker->GetPosition().Get2D() : spot;
        at = sp + Away(sp) * 0.25f + Vector3(0, 0, 1.78f); // donde la animación de chilena toca la pelota
      } else {
        Player *mate = header ? header : NearestMate(Vector3(Attack() * (pitchHalfW - 6.0f), kickPos.coords[1] > 0 ? -1.5f : 1.5f, 0));
        at = mate ? mate->GetPosition().Get2D() : Vector3(Attack() * (pitchHalfW - 6.0f), 0, 0);
        at.coords[0] = clamp(at.coords[0] * Attack(), pitchHalfW - 9.0f, pitchHalfW - 4.5f) * Attack(); // ni encima del arquero ni lejos
        at.coords[1] = clamp(at.coords[1], -5.0f, 5.0f);
        at.coords[2] = 1.85f;
        if (header) at += (kickPos.Get2D() - at.Get2D()).GetNormalized(0) * 0.3f; // a la frente: él mira al que centra
      }
      target = at;
      flight_ms = (unsigned long)clamp((target - kickPos).GetLength() / 17.0f * 1000.0f, play == P_Chilena ? 1300.0f : 900.0f, 1500.0f) / 10 * 10;
      Kick(target, flight_ms, Vector3(0, 0, Sign(kickPos.coords[1]) * Attack() * 14.0f)); // centro cerrado hacia el arco
    }

    void Finish(const Vector3 &ball) { // el remate después del centro, según la jugada
      if (play == P_Save) {
        // a una distancia que el arquero alcanza volando: la idea es que la saque
        Player *gk = Keeper(1);
        float gy = gk ? gk->GetPosition().coords[1] : 0;
        float side = std::fabs(gy) > 1.2f ? -Sign(gy) : (ball.coords[1] > 0 ? -1.0f : 1.0f);
        shotTarget = Vector3(Attack() * (pitchHalfW + 0.3f), clamp(gy + side * 1.6f, -goalHalfWidth + 0.5f, goalHalfWidth - 0.5f), 0.9f);
        flight_ms = (unsigned long)clamp((shotTarget - ball).GetLength() / 13.0f * 1000.0f, 450.0f, 800.0f) / 10 * 10;
      } else {
        float side = AwayFromKeeper(ball);
        shotTarget = Vector3(Attack() * (pitchHalfW + 0.3f), side * (goalHalfWidth - 0.45f), play == P_Chilena ? 1.3f : 0.55f);
        flight_ms = (unsigned long)clamp((shotTarget - ball).GetLength() / 16.0f * 1000.0f, 280.0f, 800.0f) / 10 * 10;
      }
      Kick(shotTarget, flight_ms, Vector3(0));
    }

    void ForcePlay() {
      Player *none = 0;
      taker = striker = defender = header = partner = none;
      placed = false;
      slideStart = 0;
      contact = false;
      clipPrepare = 0;
      phase = F_Wait;
      phaseStart = Now();
      Slow(false);
      Dress(4 + play, false);
      if (play == P_FreeKick) {
        kickPos = Vector3(Attack() * (pitchHalfW - penaltyBoxDepth - 5.5f), ((tries + Variant()) % 3 - 1) * 1.5f, 0);
      } else if (play == P_Save) {
        kickPos = Vector3(Attack() * (pitchHalfW - penaltyBoxDepth - 8.0f), ((tries + Variant()) % 2 ? 1 : -1) * 5.0f, 0); // de media distancia, algo cruzado
      } else if (play == P_Tackle) {
        kickPos = Vector3(Attack() * 4.0f, ((tries + Variant()) % 2 ? 1 : -1) * 7.0f, 0); // saque en el medio: el que recibe arranca y lo barren
      } else {
        float y = ((tries + Variant() / 2) % 2 == 0 ? -1.0f : 1.0f) * (pitchHalfH - 3.0f);
        kickPos = Vector3(Attack() * (pitchHalfW - 9.0f), y, 0); // centro desde la banda, cerca del córner
      }
      spot = Vector3(Attack() * (pitchHalfW - 7.5f), kickPos.coords[1] > 0 ? -1.0f : 1.0f, 0);
      Player *kicker = play == P_FreeKick || play == P_Save ? Shirt(KickNumber()) : play == P_Tackle ? none : Crosser();
      match->GetTeam(0)->GetController()->SetForcedTaker(kicker);
      match->GetReferee()->ForceSetPiece(e_SetPiece_FreeKick, kickPos, 0, 1500);
      lastTouchSeen = Now() + 2500; // ignora toques hasta que se prepare la jugada
      rivalTouchSeen = Now() + 2500;
      Recorder::Event(playNames[play], (float)tries);
    }

    void NextPlay() {
      tries = 0;
      if (Solo() >= 0) { ForcePlay(); cut = true; return; }
      if (play == P_FreeKick) {
        match->GetTeam(0)->GetController()->SetForcedTaker(0); // el saque del medio no se lleva al goleador del festejo
        SetState(S_Celebration); scorer = taker; Slow(false); clipIn = Recorder::Time_ms(); return;
      }
      play = (Play)(play + 1);
      ForcePlay();
      cut = true;
    }

    void Retry() {
      tries++;
      Recorder::Event("reintento", (float)tries);
      if (tries >= maxTries[play] && play != P_FreeKick && Solo() < 0) { Recorder::Event("sin_lograr", (float)play); NextPlay(); return; }
      ForcePlay();
      cut = true;
    }

    Player *NewTouch(int team, unsigned long &seen) {
      Player *p = match->GetTeam(team)->GetLastTouchPlayer();
      if (!p || p->GetLastTouchTime_ms() <= seen) return 0;
      seen = p->GetLastTouchTime_ms();
      return p;
    }

    bool GoalNow() {
      bool g = match->IsGoalScored() && match->GetLastGoalTeamID() == 0;
      bool fresh = g && !goalSeen;
      goalSeen = match->IsGoalScored();
      return fresh;
    }

    void Success(unsigned long hold_ms) {
      Recorder::Event(std::string(playNames[play]) + "_ok");
      phase = F_Hold;
      phaseStart = Now();
      flight_ms = hold_ms;
    }

    // cuando el árbitro ya acomodó a todos (y la cámara corta): el dueño de la jugada a su lugar
    void Place() {
      Vector3 ball = match->GetBall()->Predict(0).Get2D();
      if (play == P_Header && (header = Shirt("5")) && header != taker) {
        spot = Vector3(Attack() * (pitchHalfW - 6.0f), kickPos.coords[1] > 0 ? -1.5f : 1.5f, 0);
        header->ResetPosition(spot, ball);
      } else header = 0;
      if (play == P_Chilena && (striker = Shirt("10")) && striker != taker) striker->ResetPosition(spot, spot + Away(spot) * 10.0f); // quieto y de espaldas al arco
      else if (play == P_Chilena) striker = 0;
      if (play == P_FreeKick || play == P_Save) {
        partner = Shirt(KickNumber() == "10" ? "16" : "10");
        if (partner && partner != taker) {
          Vector3 back = (ball - Goal()).GetNormalized(Vector3(-Attack(), 0, 0)), side(-back.coords[1], back.coords[0], 0);
          partner->ResetPosition(ball + back * 1.6f + side * 1.3f, Goal());
        } else partner = 0;
      }
    }

    void TickPlay() {
      const RefereeBuffer &buffer = match->GetRefereeBuffer();
      unsigned long t = Since(phaseStart);
      if (clipPrepare == 0 && Now() >= buffer.prepareTime && buffer.active) clipPrepare = Recorder::Time_ms();
      Vector3 ball = match->GetBall()->Predict(0);

      switch (phase) {
        case F_Wait: {
          if (match->IsInSetPiece()) taker = buffer.taker;
          if (!placed && buffer.active && Now() >= buffer.prepareTime + 10) { placed = true; Place(); } // +10: después del paso del árbitro
          if (play == P_Chilena && !striker && placed) {
            // el más cerca del punto espera ahí mismo (quieto: la chilena solo existe parado), de espaldas al arco
            striker = NearestMate(spot);
            if (striker) {
              Vector3 p = striker->GetPosition().Get2D();
              spot = Vector3(clamp(p.coords[0] * Attack(), pitchHalfW - 10.0f, pitchHalfW - 6.0f) * Attack(), clamp(p.coords[1], -2.0f, 2.0f), 0); // la chilena solo sale si el arco queda a menos de 45° de su espalda
            }
          }
          Player *p = NewTouch(0, lastTouchSeen);
          if (p && p == taker && Now() > buffer.startTime) {
            kickPos = ball;
            unsigned long v = Recorder::Time_ms();
            clipIn = std::max(clipPrepare + 300, v > 2600 ? v - 2600 : 0);
            if (play == P_FreeKick) { FreeKickShot(); phase = F_Shot; }
            else if (play == P_Save) { SaveShot(); phase = F_Shot; rivalTouchSeen = Now(); }
            else if (play == P_Tackle) { // el que saca se la lleva él mismo, derecho al arco (un pase lo cortaba otro)
              phase = F_Cross;
              scorer = taker;
              Vector3 ahead = ball.Get2D() + (Goal() - ball.Get2D()).GetNormalized(Vector3(Attack(), 0, 0)) * 2.2f;
              Kick(ahead, 500, Vector3(0));
            }
            else { Cross(); phase = F_Cross; }
            phaseStart = Now();
            Recorder::Event("patada", (float)atof(match->GetTeam(0)->GetShirtNumberText(taker).c_str())); // dorsal del que patea
          }
          if (Since(phaseStart) > 9000) Retry(); // el que patea nunca llegó
          break;
        }

        case F_Cross: {
          if (play == P_Tackle) {
            // el que tiene la pelota (del equipo 0) arranca; un rival a tiro la va a barrer
            Player *carrier = scorer;
            if (!defender && t > 300 && Outfield(carrier)) {
              std::vector<Player*> rivals;
              match->GetTeam(1)->GetActivePlayers(rivals);
              float best = 14.0f;
              for (Player *q : rivals) {
                float d = (q->GetPosition() - carrier->GetPosition()).GetLength();
                bool ahead = (q->GetPosition().coords[0] - carrier->GetPosition().coords[0]) * Attack() > 1.0f; // le sale de frente
                if (Outfield(q) && ahead && d > 3.0f && d < best) { best = d; defender = q; }
              }
              if (defender) { scorer = carrier; shotTime = Now(); clipIn = std::max(clipIn, Recorder::Time_ms() - 2500); }
            }
            if (defender && !slideStart) {
              // se tira recién encima de la pelota: le llega con la barrida (o se lleva al que la tiene: falta)
              Vector3 lead = scorer ? scorer->GetMovement() * 0.2f : Vector3(0);
              if ((defender->GetPosition().Get2D() - (ball.Get2D() + lead)).GetLength() < 1.9f) { slideStart = Now(); Slow(true); Recorder::Event("se_tira"); }
              else if (Since(shotTime) > 6000) Retry(); // no llegó
            }
            if (slideStart) {
              Player *r = NewTouch(1, rivalTouchSeen);
              // le llegó si pasó a menos de un metro de la pelota o del de Maldonado más cercano a ella (el motor no siempre avisa el toque o la falta)
              std::vector<Player*> mates;
              match->GetTeam(0)->GetActivePlayers(mates);
              float toMate = 1e9f;
              for (Player *q : mates) if ((q->GetPosition() - ball).GetLength() < 2.0f) toMate = std::min(toMate, (q->GetPosition() - defender->GetPosition()).GetLength());
              float toBall = (defender->GetPosition().Get2D() - ball.Get2D()).GetLength();
              bool won = (r && r == defender) || toBall < 0.9f, foul = match->GetReferee()->GetCurrentFoulPlayer() == defender || toMate < 1.0f;
              if (!contact && (won || foul)) { contact = true; Recorder::Event(won ? "barrida_pelota" : "barrida_falta"); }
              if (contact && Since(slideStart) > 1100) { Slow(false); Success(300); }
              else if (!contact && Since(slideStart) > 1400) Retry(); // pasó de largo
            }
            else if (!defender && t > 9000) Retry();
            break;
          }
          Player *p = NewTouch(0, lastTouchSeen);
          if (t + 380 > flight_ms) Slow(true); // la llegada del centro, en cámara lenta
          bool finish = p && p != taker && Outfield(p) && ball.coords[2] > 1.0f && (!header || p == header);
          if (play == P_Chilena && p == striker && striker) {
            std::string anim = striker->GetCurrentAnim() ? striker->GetCurrentAnim()->anim->GetName() : "";
            Recorder::Event("anim_" + anim);
            finish = anim.find("bicycle") != std::string::npos; // solo vale la chilena de verdad
          } else if (play == P_Chilena) finish = false;
          if (header && p == header) {
            std::string anim = header->GetCurrentAnim() ? header->GetCurrentAnim()->anim->GetName() : "";
            Recorder::Event("anim_" + anim);
            finish = anim.find("header") != std::string::npos; // de cabeza y de frente, no de rebote en la espalda
          }
          if (!finish && t > 200 && play != P_Chilena && !header) { // la pelota pasa por la cabeza de un compañero aunque la animación no la toque
            std::vector<Player*> mates;
            match->GetTeam(0)->GetActivePlayers(mates);
            for (Player *q : mates) {
              if (q == taker || !Outfield(q) || (header && q != header)) continue;
              if ((q->GetPosition() + Vector3(0, 0, 1.75f) - ball).GetLength() < 0.6f) { finish = true; p = q; }
            }
          }
          if (finish) { scorer = p; Finish(ball); phase = F_Shot; phaseStart = Now(); rivalTouchSeen = Now(); Recorder::Event(play == P_Chilena ? "remate_chilena" : "remate", (float)atof(match->GetTeam(0)->GetShirtNumberText(p).c_str())); }
          else if (t > flight_ms + 1300) Retry();
          break;
        }

        case F_Shot: {
          if ((play == P_FreeKick || play == P_Save) && t > flight_ms * 0.45f) Slow(true);
          if (play == P_Save) {
            Player *r = NewTouch(1, rivalTouchSeen);
            if (r && !Outfield(r)) { Success(1300); break; }
            if (GoalNow() || t > 2500) Retry();
            break;
          }
          if (GoalNow()) { Success(play == P_FreeKick ? 600 : 1300); break; }
          if (t > flight_ms + 1500) Retry();
          break;
        }

        case F_Hold: {
          // hasta 0,7 s después del gol / la atajada en cámara lenta, después vuelve a velocidad normal
          if (slow && t > 700) Slow(false);
          if (t > flight_ms + 700) { Clip(clipIn); NextPlay(); }
          break;
        }
      }
    }

    // la cámara nunca entra en las tribunas: baja, queda dentro del rectángulo de la cancha y su borde
    Vector3 Inside(Vector3 e) {
      if (e.coords[2] < 16) {
        e.coords[0] = clamp(e.coords[0], -pitchHalfW - 2.5f, pitchHalfW + 2.5f);
        e.coords[1] = clamp(e.coords[1], -pitchHalfH - 2.5f, pitchHalfH + 2.5f);
      }
      if (e.coords[2] < 0.6f) e.coords[2] = 0.6f;
      return e;
    }

    void Smooth(const Vector3 &eye, const Vector3 &look, float eyeRate, float lookRate) {
      Vector3 e = Inside(eye);
      if (cut) { smoothEye = e; smoothLook = look; cut = false; return; }
      smoothEye += (e - smoothEye) * eyeRate;
      smoothLook += (look - smoothLook) * lookRate;
    }

    // los que vienen saliendo del túnel / caminando: el centro del grupo
    Vector3 Walkers() {
      Vector3 sum(0);
      int n = 0;
      for (int team = 0; team < 2; team++) {
        std::vector<Player*> players;
        match->GetTeam(team)->GetActivePlayers(players);
        for (Player *p : players) {
          Vector3 pos = p->GetPosition();
          if (pos.coords[1] > LINE_Y + 1.5f && pos.coords[1] < TUNNEL_Y - 0.5f) { sum += pos; n++; }
        }
      }
      return n ? sum * (1.0f / n) : Vector3(0, TUNNEL_Y - 2, 0);
    }
  }

  bool Enabled() {
    static int enabled = -1;
    if (enabled < 0) { const char *v = getenv("CREADORES_CINEMA"); enabled = v && *v && *v != '0'; }
    return enabled == 1;
  }

  void RequestTour() { tourRequested = true; }
  bool Touring() { return active && tour; }
  void EndTour() {
    if (!tour || tourEnding) return;
    tourEnding = true; // GamePage (hilo del menú) cierra el partido y vuelve al centro de mando
  }
  bool TakeTourOver() {
    if (!tour || !tourEnding) return false;
    tour = tourEnding = false;
    return true;
  }

  void Start(Match *m) {
    tour = tourRequested;
    tourRequested = false;
    tourEnding = false;
    active = (Enabled() || tour) && Drill::Active() == Drill::None;
    if (!active) { tour = false; return; }
    match = m;
    started = false;
    const char *mode = tour ? "" : getenv("CREADORES_CINEMA");
    logoOnly = std::string(mode ? mode : "") == "creadores";
    stadiumOnly = std::string(mode ? mode : "") == "estadio";
    tries = 0;
    goalSeen = slow = false;
    lastTouchSeen = rivalTouchSeen = 0;
    taker = scorer = striker = defender = header = partner = 0;
    dressed = -1;
    clubs.clear();
    play = P_Header;
    cinemaFX.night = 0; // de día, imagen natural (sin tinte ni destellos)
    cinemaFX.natural = 1;
    logos[0] = MakeLogo("cinema_nexora", "media/cinema/nexora_logo.png");
    logos[1] = MakeLogo("cinema_creadores", "media/cinema/creadores_logo.png");
  }

  void Stop(Match *m) {
    if (m != match) return;
    for (int i = 0; i < 2; i++) if (logos[i]) { logos[i]->Exit(); delete logos[i]; logos[i] = 0; }
    cinemaFX = CinemaFX();
    if (Recorder::Active()) Recorder::Stop();
    active = false;
    match = 0;
  }

  bool Active() { return active; }

  void Tick(Match *m) {
    if (!active || m != match) return;
    if (!started) {
      if (m->GetActualTime_ms() < 20) return; // el primer paso coloca a todos para el saque (igual que la intro)
      started = true;
      start = Now();
      if (Recorder::Enabled()) Recorder::Start();
      if (logoOnly) { ShowLogo(2); SetState(S_Creadores); return; }
      if (stadiumOnly || tour) { Intro::Skip(match); SetState(S_Orbit); clipIn = Recorder::Time_ms(); return; }
      SetState(S_Nexora); // sin logo: el plano quieto de la cancha mientras se arma la salida
      ShowLogo(0);
      return;
    }

    unsigned long t = Since(stateStart);
    switch (state) {
      case S_Nexora:
        if (t >= NEXORA_MS || Skip()) { tunnelClip = Recorder::Time_ms() > 800 ? Recorder::Time_ms() - 800 : 0; SetState(S_Tunnel); }
        break;

      case S_Tunnel: {
        // ya cerca del túnel van cambiando de camiseta (cuatro cruces de clubes reales); formados, vuelven a las propias
        unsigned long s = Since(start);
        Dress(s < 9600 || s >= 15800 ? -1 : s < 11200 ? 0 : s < 12700 ? 1 : s < 14200 ? 2 : 3, true);
        if (Since(start) >= TUNNEL_END_MS || Skip()) {
          Dress(-1, true);
          Clip(tunnelClip); // el túnel entero
          Intro::Skip(match); // a sus puestos y saque del medio
          SetState(S_Orbit);
          clipIn = Recorder::Time_ms();
        }
        break;
      }

      case S_Orbit:
        if (tour) { // nadie saca del medio mientras dura el paseo
          match->GetReferee()->AlterSetPiecePrepareTime(Now() + 4000);
          if (t >= TOUR_MS) EndTour();
          break;
        }
        if (stadiumOnly) {
          if (t >= STADIUM_MS) { Clip(clipIn); SetState(S_Done); if (Recorder::Active()) Recorder::Stop(); EnvironmentManager::GetInstance().SignalQuit(); }
          break;
        }
        if (t >= (Skip() ? 1500u : ORBIT_MS)) { Clip(clipIn + 2500); SetState(S_Play); play = Solo() >= 0 ? (Play)Solo() : From() >= 0 ? (Play)From() : P_Header; tries = 0; ForcePlay(); } // el saque del medio queda afuera
        break;

      case S_Play:
        TickPlay();
        break;

      case S_Celebration:
        if (t >= CELEBRATION_MS) { Clip(clipIn); ShowLogo(2); SetState(S_Creadores); clipIn = Recorder::Time_ms(); }
        break;

      case S_Creadores:
        if (t >= CREADORES_MS) {
          Clip(logoOnly ? 0 : clipIn);
          SetState(S_Done);
          if (Recorder::Active()) Recorder::Stop();
          EnvironmentManager::GetInstance().SignalQuit();
        }
        break;

      case S_Done:
        break;
    }
  }

  bool Command(Player *player, PlayerCommandQueue &commandQueue) {
    if (!active || !started || state != S_Play) return false;
    PlayerCommand command;
    Vector3 pos = player->GetPosition().Get2D();
    if (phase == F_Shot && play != P_Save && player == Keeper(1) && Since(shotTime) < flight_ms * (play == P_FreeKick ? 0.55f : 0.4f)) {
      // en los goles el arquero reacciona tarde: se tira, pero ya no llega (en la atajada juega normal)
      Vector3 ball = match->GetBall()->Predict(0).Get2D();
      command.desiredFunctionType = e_FunctionType_Movement;
      command.useDesiredMovement = true;
      command.desiredDirection = (ball - pos).GetNormalized(Vector3(-Attack(), 0, 0));
      command.desiredVelocityFloat = idleVelocity;
      command.useDesiredLookAt = true;
      command.desiredLookAt = ball;
      commandQueue.push_back(command);
      return true;
    }
    if (play == P_Tackle && phase == F_Cross && player == scorer && defender && !slideStart) {
      // el de Maldonado conduce derecho al arco: el defensor le sale de frente y la barrida llega a la pelota
      command.desiredFunctionType = e_FunctionType_Movement;
      command.useDesiredMovement = true;
      command.desiredDirection = (Goal() - pos).GetNormalized(Vector3(Attack(), 0, 0));
      command.desiredVelocityFloat = walkVelocity;
      command.useDesiredLookAt = true;
      command.desiredLookAt = Goal();
      commandQueue.push_back(command);
      return true;
    }
    if (play == P_Tackle && phase == F_Cross && player == defender && (!slideStart || Since(slideStart) < 700)) {
      // corre hacia la pelota y, ya encima (TickPlay marca slideStart), se tira a barrer
      Vector3 ball = match->GetBall()->Predict(0).Get2D();
      Vector3 lead = scorer ? scorer->GetMovement() * (slideStart ? 0.2f : 0.35f) : Vector3(0);
      command.desiredFunctionType = slideStart ? e_FunctionType_Sliding : e_FunctionType_Movement;
      command.useDesiredMovement = true;
      command.desiredDirection = (ball + lead - pos).GetNormalized(Vector3(Attack(), 0, 0));
      command.desiredVelocityFloat = sprintVelocity;
      command.useDesiredLookAt = true;
      command.desiredLookAt = pos + command.desiredDirection * 10.0f;
      commandQueue.push_back(command);
      return true;
    }
    if (player == header && phase == F_Cross) {
      // mira al que centra; cuando llega la pelota, cabezazo hacia el arco (la animación la elige el motor: pase o remate de cabeza)
      Vector3 toGoal = (Goal() - pos).GetNormalized(Vector3(Attack(), 0, 0));
      if (Since(phaseStart) + 600 > flight_ms) {
        for (e_FunctionType type : { e_FunctionType_Shot, e_FunctionType_ShortPass }) {
          PlayerCommand head;
          head.desiredFunctionType = type;
          head.useDesiredMovement = false;
          head.useDesiredLookAt = false;
          head.touchInfo.inputDirection = toGoal;
          head.touchInfo.inputPower = 1.0f;
          head.touchInfo.desiredDirection = toGoal;
          head.touchInfo.desiredPower = 1.0f;
          head.touchInfo.autoDirectionBias = 0.0f;
          head.touchInfo.autoPowerBias = 0.0f;
          commandQueue.push_back(head);
        }
      }
      Vector3 look = kickPos.Get2D();
      command.desiredFunctionType = e_FunctionType_Movement;
      command.useDesiredMovement = true;
      command.desiredDirection = (look - pos).GetNormalized(Vector3(Attack(), 0, 0));
      command.desiredVelocityFloat = idleVelocity;
      command.useDesiredLookAt = true;
      command.desiredLookAt = look;
      commandQueue.push_back(command);
      return true;
    }
    if (phase == F_Wait && (player == header || player == partner)) {
      // esperan su jugada quietos: el 5 en el área mirando la pelota, el compañero al lado de la pelota mirando el arco
      Vector3 look = player == header ? match->GetBall()->Predict(0).Get2D() : Goal();
      command.desiredFunctionType = e_FunctionType_Movement;
      command.useDesiredMovement = true;
      command.desiredDirection = (look - pos).GetNormalized(Vector3(Attack(), 0, 0));
      command.desiredVelocityFloat = idleVelocity;
      command.useDesiredLookAt = true;
      command.desiredLookAt = look;
      commandQueue.push_back(command);
      return true;
    }
    if (play == P_Chilena && player == striker && (phase == F_Wait || phase == F_Cross)) {
      // espera de espaldas al arco en el punto del centro; cuando llega la pelota, remata hacia atrás (la animación de chilena)
      Vector3 away = Away(pos);
      bool shoot = phase == F_Cross && Since(phaseStart) + 650 > flight_ms;
      if (shoot) {
        PlayerCommand shot;
        shot.desiredFunctionType = e_FunctionType_Shot;
        shot.useDesiredMovement = false;
        shot.useDesiredLookAt = false;
        shot.touchInfo.desiredDirection = (Goal() - pos).GetNormalized(Vector3(Attack(), 0, 0));
        shot.touchInfo.desiredPower = 1.0f;
        shot.touchInfo.autoDirectionBias = 0.0f;
        commandQueue.push_back(shot); // si no hay chilena posible en este cuadro, sigue quieto (abajo)
        if (Solo() >= 0) {
          Vector3 b = match->GetBall()->Predict(330) - player->GetPosition(), f = player->GetDirectionVec(), bd = player->GetBodyDirectionVec();
          fprintf(stderr, "CHILENA t=%lu fl=%lu vel=%d dir=(%.2f,%.2f) body=(%.2f,%.2f) away=(%.2f,%.2f) ball330=(%.2f,%.2f,%.2f) fwd=%.2f anim=%s\n",
                  Since(phaseStart), flight_ms, (int)player->GetEnumVelocity(), f.coords[0], f.coords[1], bd.coords[0], bd.coords[1], away.coords[0], away.coords[1],
                  b.coords[0], b.coords[1], b.coords[2], b.Get2D().GetDotProduct(f), player->GetCurrentAnim() ? player->GetCurrentAnim()->anim->GetName().c_str() : "");
          fflush(stderr);
        }
      }
      {
        Vector3 to = phase == F_Wait ? spot : pos;
        Vector3 d = to - pos;
        command.desiredFunctionType = e_FunctionType_Movement;
        command.useDesiredMovement = true;
        command.desiredDirection = d.GetLength() > 0.4f ? d.GetNormalized(away) : away;
        command.desiredVelocityFloat = d.GetLength() > 2.0f ? walkVelocity : idleVelocity;
        command.useDesiredLookAt = true;
        command.desiredLookAt = pos + away * 10.0f;
      }
      commandQueue.push_back(command);
      return true;
    }
    return false;
  }

  bool Camera(Match *m, Vector3 &eye, Vector3 &look, float &fov) {
    if (!active || m != match || !started) return false;
    unsigned long t = Since(stateStart), since = Since(start);
    Vector3 ball = match->GetBall()->Predict(0);
    float a = Attack();
    Vector3 goal = Goal();
    fov = 38;
    static int shot = -1;
    auto Shot = [&](int id) { if (id != shot) { shot = id; cut = true; } };

    switch (state) {
      case S_Nexora:
      case S_Tunnel: {
        if (since < 11200) { // arranca en la cancha a media distancia y se acerca despacio a la boca del túnel, por donde salen
          Shot(1);
          float u = Ease((since - 7200.0f) / 4000.0f);
          Vector3 from(7.0f * Mirror(), -1.0f, 5.0f), to(2.0f * Mirror(), TUNNEL_Y - 6.3f, 1.35f);
          Smooth(Lerp(from, to, u), Lerp(Vector3(0, TUNNEL_Y - 3.0f, 1.0f), Vector3(0, TUNNEL_Y - 1.0f, 1.45f), u), 0.3f, 0.3f);
          fov = 40 - 6 * u;
        } else if (since < 14200) { // de costado y de atrás, bajando a la cancha (números)
          Shot(2);
          Smooth(Vector3(-4.5f * Mirror(), TUNNEL_Y - 3.5f, 1.4f + 0.3f * (Variant() % 3)), Walkers() + Vector3(0, 0, 1.25f), 0.05f, 0.08f);
          fov = 36;
        } else if (since < 17500) { // siguiéndolos de atrás, cerca
          Shot(3);
          Vector3 c = Walkers() + Vector3(0, 0, 1.3f);
          Smooth(c + Vector3(2.6f * Mirror(), 3.2f, 0.3f + 0.2f * (Variant() % 3)), c, 0.06f, 0.1f);
          fov = 32;
        } else { // formados: travelling por delante de la fila (caras y escudos)
          Shot(4);
          float u = (since - 17500.0f) / (TUNNEL_END_MS - 17500.0f);
          Vector3 e(-8.0f + 16.0f * u, LINE_Y - 3.2f, 1.6f);
          Smooth(e, Vector3(e.coords[0] * 0.85f, LINE_Y, 1.45f), 0.3f, 0.3f);
          fov = 28;
        }
        break;
      }

      case S_Orbit: {
        if (tour) { // recorrido del estadio: vuelta aérea, pasada por la tribuna, detrás del arco, desde el círculo central y grúa final
          const float tt = (float)t;
          if (tt < 12000) {
            Shot(20);
            float u = tt / 12000.0f, ang = (-100.0f + 360.0f * Ease(u)) * pi / 180.0f;
            Smooth(Vector3(std::cos(ang) * 60.0f, std::sin(ang) * 50.0f, 30.0f - 6.0f * std::sin(u * pi)), Vector3(0, 0, 2.0f), 0.2f, 0.2f);
            fov = 44;
          } else if (tt < 19000) {
            Shot(21);
            float u = Ease((tt - 12000) / 7000.0f);
            Vector3 e(-pitchHalfW + 6.0f + (2 * pitchHalfW - 12.0f) * u, -pitchHalfH - 2.0f, 2.4f + 1.2f * u);
            Smooth(e, Vector3(e.coords[0] * 0.6f, pitchHalfH + 14.0f, 7.0f), 0.3f, 0.3f);
            fov = 46;
          } else if (tt < 25000) {
            Shot(22);
            float u = Ease((tt - 19000) / 6000.0f);
            Smooth(Vector3(pitchHalfW + 2.5f, (-0.8f + 1.6f * u) * pitchHalfH, 6.0f + 2.0f * u), Vector3(-pitchHalfW * 0.4f, (0.6f - 1.2f * u) * pitchHalfH, 3.0f), 0.3f, 0.3f);
            fov = 50;
          } else if (tt < 30000) {
            Shot(23);
            float u = Ease((tt - 25000) / 5000.0f), ang = (60.0f + 240.0f * u) * pi / 180.0f;
            Smooth(Vector3(-pitchHalfW * 0.5f, -pitchHalfH * 0.5f, 1.8f), Vector3(std::cos(ang) * 45.0f, std::sin(ang) * 35.0f, 7.0f), 0.3f, 0.3f); // desde la cancha, lejos de los del saque
            fov = 52;
          } else {
            Shot(24);
            float u = Ease((tt - 30000) / (float)(TOUR_MS - 30000));
            Smooth(Vector3(0, -pitchHalfH - 2.0f - 26.0f * u, 2.5f + 24.0f * u), Vector3(0, 0, 0.5f), 0.25f, 0.25f);
            fov = 46;
          }
          break;
        }
        if (stadiumOnly) {
          if (t < STADIUM_AERIAL_MS) { // desde lo alto y lejos, bajando y girando: el estadio entero
            Shot(6);
            float u = Ease(t / (float)STADIUM_AERIAL_MS), ang = (-125.0f + 55.0f * u) * pi / 180.0f;
            static const float aerialFar = getenv("CREADORES_AERIAL_FAR") ? (float)atof(getenv("CREADORES_AERIAL_FAR")) : 1.0f; // solo para fotos: aleja la toma
            float r = (62.0f - 14.0f * u) * aerialFar;
            Smooth(Vector3(std::cos(ang) * r, std::sin(ang) * r * 0.85f, (34.0f - 12.0f * u) * aerialFar), Vector3(0, 0, 2.0f), 0.3f, 0.3f);
            fov = 44;
          } else { // pasada baja por el costado de la cancha, mirando la tribuna de enfrente
            Shot(7);
            float u = Ease((t - STADIUM_AERIAL_MS) / (float)(STADIUM_MS - STADIUM_AERIAL_MS));
            Vector3 e(-16.0f + 32.0f * u, -pitchHalfH - 2.0f, 2.2f + 1.5f * u);
            Smooth(e, Vector3(e.coords[0] * 0.6f, pitchHalfH + 14.0f, 7.0f), 0.3f, 0.3f);
            fov = 46;
          }
          break;
        }
        // vuelta por el perímetro, del lado de la tribuna principal, siempre mirando a la cancha
        Shot(5);
        float u = Ease(t / (float)ORBIT_MS);
        float from = Variant() <= 2 ? -160.0f : (Variant() <= 4 ? 160.0f : -20.0f), to = Variant() <= 2 ? -20.0f : (Variant() <= 4 ? 20.0f : -160.0f);
        if (Variant() % 2 == 0) std::swap(from, to);
        float ang = (from + (to - from) * u) * pi / 180.0f; // cada versión recorre otro tramo / sentido del perímetro
        Vector3 e(std::cos(ang) * (pitchHalfW + 2.5f), std::sin(ang) * (pitchHalfH + 2.5f), 8.5f - 2.5f * u);
        Smooth(e, Lerp(Vector3(0, 0, 0), ball, 0.6f) + Vector3(0, 0, 0.5f), 0.2f, 0.05f);
        fov = 42;
        break;
      }

      case S_Play: {
        const RefereeBuffer &buffer = match->GetRefereeBuffer();
        bool prepared = Now() >= buffer.prepareTime + 10; // el corte tapa a los que Place() lleva a su lugar
        if (play == P_Tackle) {
          Shot(10 + (prepared ? 1 : 0));
          Smooth(ball + Vector3(-a * 3.5f, ball.coords[1] > 0 ? -10.0f : 10.0f, 3.2f), ball + Vector3(0, 0, 0.5f), 0.05f, 0.12f);
          fov = 36;
        } else if (phase == F_Wait && play == P_FreeKick) {
          if (!prepared) { Shot(20); Smooth(Vector3(goal.coords[0] - a * 12, -pitchHalfH - 2.5f, 10), Vector3(goal.coords[0] - a * 14, 0, 0), 0.05f, 0.05f); break; }
          // giro alrededor del pateador, la barrera y el arquero
          Shot(21);
          float u = Ease((Now() - buffer.prepareTime) / 4500.0f);
          Vector3 dir = (kickPos - goal).GetNormalized(Vector3(-a, 0, 0));
          dir.Rotate2D((75.0f - 105.0f * u) * pi / 180.0f);
          Smooth(kickPos + dir * (4.6f - 0.8f * u) + Vector3(0, 0, 1.4f + 0.5f * u), Lerp(kickPos, goal, 0.3f) + Vector3(0, 0, 1.0f), 0.2f, 0.2f);
          fov = 42;
        } else if (phase == F_Wait) {
          // detrás del que va a centrar, alto para pasar por encima de los carteles, mirando al área
          Shot(30 + (prepared ? 1 : 0));
          Vector3 box(a * (pitchHalfW - 7), 0, 0);
          Vector3 back = (kickPos - box).GetNormalized(Vector3(-a, 0, 0));
          Smooth(kickPos + back * 5.0f + Vector3(0, 0, 3.0f), Lerp(kickPos, box, 0.55f) + Vector3(0, 0, 0.8f), 0.05f, 0.05f);
          fov = 40;
        } else if (play == P_FreeKick) {
          bool late = Since(shotTime) > flight_ms * 0.55f;
          if (!late) { // detrás de la pelota, viéndola pasar por encima de la barrera
            Shot(40);
            Vector3 back = (kickPos - goal).GetNormalized(Vector3(-a, 0, 0));
            Smooth(kickPos + back * 3.5f + Vector3(0, 0, 1.9f), ball, 0.02f, 0.35f);
            fov = 44;
          } else { // al lado del ángulo: la pelota entra arriba mientras vuela el arquero
            Shot(41);
            float s = Sign(shotTarget.coords[1]);
            Smooth(Vector3(goal.coords[0] - a * 5.5f, s * (goalHalfWidth + 3.2f), 1.5f), Lerp(shotTarget, ball, 0.3f), 0.02f, 0.3f);
            fov = 40;
          }
        } else if (play == P_Chilena) {
          // de costado y bajo: la silueta de la chilena entera
          Shot(50);
          Vector3 who = (striker ? striker->GetPosition() : spot) + Vector3(0, 0, 1.2f);
          if (phase == F_Shot || phase == F_Hold) who = Lerp(who, ball, 0.5f);
          Smooth(who + Vector3(-a * 1.5f, who.coords[1] > 0 ? -6.0f : 6.0f, 1.3f), who, 0.04f, 0.15f); // cerca y algo alta: que nadie la tape
          fov = 34;
        } else if (phase == F_Cross) {
          // de costado y en alto, dentro del estadio: el centro entero en cuadro
          Shot(60);
          Vector3 mid = Lerp(kickPos, target, 0.6f);
          Smooth(Vector3(mid.coords[0] - a * 2, Sign(kickPos.coords[1]) * (pitchHalfH + 2.5f), 11.0f), ball, 0.04f, 0.18f);
          fov = 36;
        } else if (play == P_Save) {
          // al lado del palo: el arquero vuela hacia la cámara
          Shot(70);
          Player *gk = Keeper(1);
          Vector3 g = gk ? gk->GetPosition() : goal;
          float s = -Sign(shotTarget.coords[1]);
          Smooth(Vector3(goal.coords[0] - a * 3.5f, s * (goalHalfWidth + 3.5f), 1.4f), Lerp(g, ball, 0.5f) + Vector3(0, 0, 0.7f), 0.03f, 0.15f);
          fov = 38;
        } else {
          // al costado del arco, del lado del centro, a la altura del área chica: el cabezazo y la pelota entrando
          Shot(80);
          float s = Sign(kickPos.coords[1]);
          Smooth(Vector3(goal.coords[0] - a * 3.0f, s * (goalHalfWidth + 6.0f), 1.7f), Lerp(ball, shotTarget, 0.35f) + Vector3(0, 0, 0.3f), 0.05f, 0.15f);
          fov = 40;
        }
        break;
      }

      case S_Celebration: {
        Vector3 who = (scorer ? scorer->GetPosition() : ball) + Vector3(0, 0, 1.2f);
        Vector3 run = scorer ? scorer->GetMovement().Get2D().GetNormalized(Vector3(-a, 0, 0)) : Vector3(-a, 0, 0);
        int now = t < 2800 ? 0 : (t < 5300 ? 1 : 2);
        if (Variant() % 3 == 2 && now > 0) now = 3 - now; // otro orden de planos
        Shot(90 + now);
        if (now == 0) { Smooth(who + run * 5.0f + Vector3(0, 0, 0.4f), who, 0.06f, 0.2f); fov = 32; }        // de frente, corriendo al córner
        else if (now == 1) { Smooth(who + Vector3(-a * 11, who.coords[1] > 0 ? -10 : 10, 9), who, 0.05f, 0.1f); fov = 38; } // general, llegan los compañeros
        else { Smooth(who + Vector3(-a * 3.2f, who.coords[1] > 0 ? -3.0f : 3.0f, 0.5f), who, 0.03f, 0.08f); fov = 30; } // el abrazo, de cerca
        break;
      }

      default:
        Shot(99);
        Smooth(ball + Vector3(-a * 12, -17, 6.5f), ball, 0.05f, 0.05f);
        break;
    }
    eye = smoothEye;
    look = smoothLook;
    return true;
  }

}
