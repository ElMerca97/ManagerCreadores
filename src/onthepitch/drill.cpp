#include "drill.hpp"

#include "match.hpp"
#include "team.hpp"
#include "player/player.hpp"
#include "teamAIcontroller.hpp"
#include "../data/playerdata.hpp"
#include "../lang.hpp"
#include "base/utils.hpp"
#include "base/log.hpp"

#include <algorithm>

namespace Drill {

  Kind kind = None;
  int attempt = 0, level = -1, takerID = -1, successes = 0, evaluated = 0, goalsAt[2] = { 0, 0 };
  bool defending = false; // la jugada en curso es de defender (acierto: no te hacen gol)
  unsigned long deadline = 0;

  const char *NAMES[Count][2] = {
    { "Penales", "Penalties" }, { "Tiros libres", "Free kicks" }, { "Defender córners", "Defending corners" },
    { "Córners a favor", "Attacking corners" }, { "Contragolpe", "Counter-attack" }, { "Desborde por la banda", "Wing play" },
    { "Definición rápida", "Quick finish" }, { "Ida y vuelta", "Back and forth" }, { "Presión alta", "High press" },
    { "Maratón de contras", "Counter marathon" }, { "Defender tiros libres", "Defending free kicks" }, { "Defender contragolpes", "Defending counters" } };

  void Start(Kind k, int lv) { kind = k; level = lv; attempt = successes = evaluated = 0; takerID = -1; }
  void SetTaker(int databaseID) { takerID = databaseID; }
  void Stop() { kind = None; level = -1; takerID = -1; }
  Kind Active() { return kind; }
  int Level() { return level; }
  int Attempts() { return kind == BackAndForth || kind == Marathon ? 8 : kind == HighPress ? 6 : ATTEMPTS; }
  const char *Name(int k, bool english) { return k >= 0 && k < Count ? NAMES[k][english ? 1 : 0] : ""; }
  void Reset() { attempt = successes = evaluated = 0; deadline = 0; }

  // cómo salió la jugada anterior: atacando, si hiciste gol; defendiendo, si no te lo hicieron
  void Evaluate(Match *match) {
    if (evaluated >= attempt) return;
    evaluated = attempt;
    bool ok = defending ? match->GetScore(1) == goalsAt[1] : match->GetScore(0) > goalsAt[0];
    if (ok) successes++;
    Log(e_Notice, "Drill", "intento", std::string(NAMES[kind][0]) + " " + int_to_str(attempt) + (defending ? " (defensa)" : "") + (ok ? ": acierto" : ": fallo") + ", van " + int_to_str(successes));
    if (kind >= AttackCorners) match->SpamMessage(ok ? Tr("¡Bien!", "Nice!") : Tr("Fallaste", "Missed"), 1200);
  }

  // segundos para cerrar la jugada (por nivel: fácil, normal, difícil)
  unsigned long Limit(int k, bool defend) {
    int lv = level < 0 ? 1 : level;
    const unsigned long counter[3] = { 20000, 15000, 11000 }, wing[3] = { 14000, 11000, 8000 }, quick[3] = { 9000, 7000, 5000 },
                        press[3] = { 22000, 17000, 13000 }, marathon[3] = { 16000, 13000, 10000 }, hold[3] = { 11000, 15000, 19000 };
    switch (k) {
      case Penalties: case FreeKicks: return 4500;
      case DefendCorners: case AttackCorners: return 7000;
      case DefendFreeKicks: return 6000;
      case Counter: return counter[lv];
      case WingPlay: return wing[lv];
      case QuickFinish: return quick[lv];
      case HighPress: return press[lv];
      case Marathon: return marathon[lv];
      case DefendCounters: return hold[lv]; // aguantar más es más difícil
      case BackAndForth: return defend ? hold[lv] : counter[lv];
      default: return 6000;
    }
  }

  bool Next(Match *match, e_SetPiece &setPiece, blunted::Vector3 &restartPos, int &teamID) {
    Evaluate(match);
    if (attempt >= Attempts()) return false;
    const float sideY[8] = { 0, -6, 6, -10, 10, -3, 3, 0 };
    float rival = match->GetTeam(1)->GetSide(), mine = match->GetTeam(0)->GetSide(); // lado de cada arco
    int lv = level < 0 ? 1 : level;
    float y = sideY[attempt % 8] * (pitchHalfH / 34.0f);
    defending = false;
    switch (kind) {
      case Penalties:
        setPiece = e_SetPiece_Penalty; teamID = 0;
        restartPos = blunted::Vector3((pitchHalfW - penaltySpotDist) * rival, 0, 0);
        break;
      case FreeKicks: {
        const float dist[3] = { 15, 19, 23 };
        setPiece = e_SetPiece_FreeKick; teamID = 0;
        restartPos = blunted::Vector3((pitchHalfW - (level < 0 ? 15 : dist[lv])) * rival, y, 0);
        break;
      }
      case DefendCorners:
        setPiece = e_SetPiece_Corner; teamID = 1; defending = true;
        restartPos = blunted::Vector3(pitchHalfW * mine, attempt % 2 ? pitchHalfH : -pitchHalfH, 0);
        break;
      case AttackCorners:
        setPiece = e_SetPiece_Corner; teamID = 0;
        restartPos = blunted::Vector3(pitchHalfW * rival, attempt % 2 ? pitchHalfH : -pitchHalfH, 0);
        break;
      case Counter: case Marathon:
        setPiece = e_SetPiece_FreeKick; teamID = 0; // desde tu campo, contra todo el equipo
        restartPos = blunted::Vector3(pitchHalfW * 0.15f * mine, y, 0);
        break;
      case WingPlay:
        setPiece = e_SetPiece_ThrowIn; teamID = 0;
        restartPos = blunted::Vector3(pitchHalfW * 0.55f * rival, attempt % 2 ? pitchHalfH : -pitchHalfH, 0);
        break;
      case QuickFinish:
        setPiece = e_SetPiece_FreeKick; teamID = 0;
        restartPos = blunted::Vector3((pitchHalfW - 28) * rival, y, 0);
        break;
      case BackAndForth:
        defending = attempt % 2 == 1; // una atacás, la otra defendés, sin descanso
        setPiece = e_SetPiece_FreeKick; teamID = defending ? 1 : 0;
        restartPos = blunted::Vector3(pitchHalfW * 0.05f * (defending ? rival : mine), y, 0);
        break;
      case HighPress:
        setPiece = e_SetPiece_FreeKick; teamID = 1; // la tienen ellos cerca de su arco: recuperala y hacé el gol
        restartPos = blunted::Vector3((pitchHalfW - 12) * rival, y, 0);
        break;
      case DefendFreeKicks: {
        const float dist[3] = { 24, 20, 17 };
        setPiece = e_SetPiece_FreeKick; teamID = 1; defending = true;
        restartPos = blunted::Vector3((pitchHalfW - dist[lv]) * mine, y, 0);
        break;
      }
      case DefendCounters:
        setPiece = e_SetPiece_FreeKick; teamID = 1; defending = true;
        restartPos = blunted::Vector3(pitchHalfW * 0.1f * rival, y, 0);
        break;
      default: return false;
    }
    goalsAt[0] = match->GetScore(0); goalsAt[1] = match->GetScore(1);
    // la leyenda patea las del equipo 0
    Player *taker = 0;
    if (takerID >= 0 && teamID == 0) {
      std::vector<Player*> players;
      match->GetTeam(0)->GetActivePlayers(players);
      for (Player *p : players) if (p->GetPlayerData()->GetDatabaseID() == takerID) taker = p;
    }
    match->GetTeam(0)->GetController()->SetForcedTaker(taker);
    attempt++;
    deadline = 0;
    match->SpamMessage(Tr(NAMES[kind][0], NAMES[kind][1]) + std::string(" ") + int_to_str(attempt) + Tr(" de ", " of ") + int_to_str(Attempts()) +
                       (defending ? Tr("  ·  defendé", "  ·  defend") : ""), 2500);
    return true;
  }

  // tiempo para que la jugada termine sola (gol, atajada, despeje) antes de pasar a la siguiente
  void Taken(unsigned long time_ms) { if (kind != None) deadline = time_ms + Limit(kind, defending); }
  bool TimedOut(unsigned long time_ms) { return kind != None && deadline > 0 && time_ms > deadline; }

  int Score(Match *match) {
    Evaluate(match);
    return std::min(Attempts(), successes);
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
