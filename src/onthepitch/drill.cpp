#include "drill.hpp"

#include "match.hpp"
#include "../lang.hpp"
#include "base/utils.hpp"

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
