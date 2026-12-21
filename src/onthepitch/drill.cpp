#include "drill.hpp"

#include "match.hpp"
#include "team.hpp"
#include "player/player.hpp"
#include "teamAIcontroller.hpp"
#include "../lang.hpp"
#include "base/utils.hpp"
#include "base/log.hpp"

#include <algorithm>

namespace Drill {

  Kind kind = None;
  int attempt = 0;
  unsigned long deadline = 0;

  void Start(Kind k) { kind = k; attempt = 0; }
  void Stop() { kind = None; }
  Kind Active() { return kind; }
  void Reset() { attempt = 0; deadline = 0; }

  bool Next(Match *match, e_SetPiece &setPiece, blunted::Vector3 &restartPos, int &teamID) {
    if (attempt >= ATTEMPTS) return false;
    const float sideY[ATTEMPTS] = { 0, -6, 6, -10, 10 };
    float rival = match->GetTeam(1)->GetSide(), mine = match->GetTeam(0)->GetSide(); // lado de cada arco
    if (kind == Penalties) {
      setPiece = e_SetPiece_Penalty; teamID = 0;
      restartPos = blunted::Vector3((pitchHalfW - penaltySpotDist) * rival, 0, 0);
    } else if (kind == FreeKicks) {
      setPiece = e_SetPiece_FreeKick; teamID = 0;
      restartPos = blunted::Vector3((pitchHalfW - 15) * rival, sideY[attempt], 0);
    } else {
      setPiece = e_SetPiece_Corner; teamID = 1;
      restartPos = blunted::Vector3(pitchHalfW * mine, attempt % 2 ? pitchHalfH : -pitchHalfH, 0);
    }
    attempt++;
    deadline = 0;
    const char *what[] = { "Penal", "Tiro libre", "Córner" }, *whatEN[] = { "Penalty", "Free kick", "Corner" };
    match->SpamMessage(Tr(what[kind], whatEN[kind]) + " " + int_to_str(attempt) + Tr(" de ", " of ") + int_to_str(ATTEMPTS), 2500);
    return true;
  }

  // tiempo para que la jugada termine sola (gol, atajada, despeje) antes de pasar a la siguiente
  void Taken(unsigned long time_ms) { if (kind != None) deadline = time_ms + (kind == DefendCorners ? 7000 : 4500); }
  bool TimedOut(unsigned long time_ms) { return kind != None && deadline > 0 && time_ms > deadline; }

  int Score(Match *match) {
    if (kind == DefendCorners) return std::max(0, attempt - match->GetScore(1));
    return std::min(ATTEMPTS, match->GetScore(0));
  }
}

namespace Shootout {

  bool active = false, played = false, scoredNow = false;
  int kicks[2] = { 0, 0 }, goals[2] = { 0, 0 }, attempt = 0;
  std::string record[2];
  unsigned long deadline = 0;

  void Reset() { active = played = scoredNow = false; kicks[0] = kicks[1] = goals[0] = goals[1] = attempt = 0; deadline = 0; record[0].clear(); record[1].clear(); }
  const std::string &Record(int team) { return record[team]; }
  void Start() { Reset(); active = played = true; }
  bool Active() { return active; }
  void Goal() { if (active) scoredNow = true; }
  void Taken(unsigned long time_ms) { if (active) deadline = time_ms + 4500; }
  bool TimedOut(unsigned long time_ms) { return active && deadline > 0 && time_ms > deadline; }
  bool Result(int &home, int &away) { if (!played || active) return false; home = goals[0]; away = goals[1]; return true; }

  // ya está: al otro no le alcanzan los que le quedan de los 5, o en la muerte súbita patearon los dos y uno erró
  bool Decided(const int k[2], const int g[2]) {
    if (k[0] <= 5 && k[1] <= 5) return g[0] + (5 - k[0]) < g[1] || g[1] + (5 - k[1]) < g[0];
    return k[0] == k[1] && g[0] != g[1];
  }

  std::string Tally(Match *match) {
    return match->GetTeam(0)->GetTeamData()->GetShortName() + " " + int_to_str(goals[0]) + " - " + int_to_str(goals[1]) + " " + match->GetTeam(1)->GetTeamData()->GetShortName();
  }

  bool Next(Match *match, e_SetPiece &setPiece, blunted::Vector3 &restartPos, int &teamID) {
    if (!active) return false;
    if (attempt > 0) { // cómo salió el anterior (el gol ya se contó, o fue atajado, afuera o se acabó el tiempo)
      int t = (attempt - 1) % 2;
      kicks[t]++;
      if (scoredNow) goals[t]++;
      record[t] += scoredNow ? "1" : "0";
      Log(e_Notice, "Shootout", "penal", "equipo " + int_to_str(t) + (scoredNow ? " gol" : " errado") + ", van " + int_to_str(goals[0]) + "-" + int_to_str(goals[1]));
      scoredNow = false;
      if (Decided(kicks, goals)) {
        active = false;
        for (int i = 0; i < 2; i++) match->GetTeam(i)->GetController()->SetForcedTaker(0);
        int w = goals[0] > goals[1] ? 0 : 1;
        match->SpamMessage(Tr("¡Gana ", "") + match->GetTeam(w)->GetTeamData()->GetName() + Tr(" por penales! ", " wins on penalties! ") + int_to_str(goals[0]) + " - " + int_to_str(goals[1]), 5000);
        return false;
      }
    }
    teamID = attempt % 2;
    setPiece = e_SetPiece_Penalty;
    restartPos = blunted::Vector3((pitchHalfW - penaltySpotDist) * match->GetTeam(1 - teamID)->GetSide(), 0, 0); // al arco del otro
    // quién patea: el primero, el pateador del editor (o el más cercano); después de adelante hacia atrás, el arquero último
    int n = attempt / 2;
    Player *taker = 0;
    if (n > 0) {
      std::vector<Player*> players, order;
      match->GetTeam(teamID)->GetActivePlayers(players);
      for (int i = (int)players.size() - 1; i >= 0; i--) if (players[i]->GetFormationEntry().role != e_PlayerRole_GK) order.push_back(players[i]);
      for (Player *p : players) if (p->GetFormationEntry().role == e_PlayerRole_GK) order.push_back(p);
      if (!order.empty()) taker = order[n % order.size()];
    }
    match->GetTeam(teamID)->GetController()->SetForcedTaker(taker);
    attempt++;
    deadline = 0;
    match->SpamMessage(Tr("Penales  ·  ", "Penalties  ·  ") + Tally(match), 2500);
    return true;
  }
}
