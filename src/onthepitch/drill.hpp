// Entrenamiento del modo carrera como minijuego en la cancha: 5 jugadas a balón parado seguidas.
// El árbitro, en vez de reanudar normal, prepara la siguiente jugada del ejercicio; al terminar, fin del partido.
#ifndef _HPP_ONTHEPITCH_DRILL
#define _HPP_ONTHEPITCH_DRILL

#include "../gamedefines.hpp"
#include "base/math/vector3.hpp"

#include <string>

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

// Tanda de penales de verdad: eliminatoria de la Liga o de la carrera empatada después de la prórroga. 5 por lado
// y después muerte súbita; el árbitro la encadena como el entrenamiento. Los goles no van al marcador del partido.
namespace Shootout {
  void Reset();               // partido nuevo (el árbitro)
  void Start();
  bool Active();
  bool Next(Match *match, e_SetPiece &setPiece, blunted::Vector3 &restartPos, int &teamID); // false: ya hay ganador
  void Goal();                // entró el penal que se está pateando
  void Taken(unsigned long time_ms);
  bool TimedOut(unsigned long time_ms);
  bool Result(int &home, int &away); // los penales convertidos, si el último partido se definió así
  bool Decided(const int kicks[2], const int goals[2]);
  const std::string &Record(int team); // un caracter por penal pateado: 1 gol, 0 errado (vacío si no hubo tanda)
}

#endif
