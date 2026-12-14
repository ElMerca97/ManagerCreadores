// Entrenamiento del modo carrera como minijuego en la cancha: 5 jugadas a balón parado seguidas.
// El árbitro, en vez de reanudar normal, prepara la siguiente jugada del ejercicio; al terminar, fin del partido.
#ifndef _HPP_ONTHEPITCH_DRILL
#define _HPP_ONTHEPITCH_DRILL

#include "../gamedefines.hpp"
#include "base/math/vector3.hpp"

class Match;

namespace Drill {
  enum Kind { None = -1, Penalties, FreeKicks, DefendCorners, Count };
  const int ATTEMPTS = 5;

  void Start(Kind kind);  // antes de cargar el partido; el club del usuario es el equipo 0
  void Stop();
  Kind Active();
  void Reset();            // partido nuevo (también la revancha)
  // próxima jugada; false si ya no quedan (fin del ejercicio)
  bool Next(Match *match, e_SetPiece &setPiece, blunted::Vector3 &restartPos, int &teamID);
  void Taken(unsigned long time_ms);
  bool TimedOut(unsigned long time_ms);
  int Score(Match *match); // aciertos del usuario
}

#endif
