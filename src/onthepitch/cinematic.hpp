// Video de presentación (estilo intro de juego de fútbol), grabado con el propio motor: CREADORES_CINEMA=1.
// Logo NEXORA -> salida del túnel -> vuelta al estadio -> cabezazo, atajada, chilena, barrida, tiro libre -> festejo -> logo.
// La cámara lenta se graba en el momento (Recorder::SetSpeed). CREADORES_CINEMA=creadores graba solo el logo final.
// Las jugadas se arman forzando balones parados y corrigiendo la pelota con su propia física (si sale mal, se repite;
// el archivo de eventos del Recorder dice qué tramos usar al editar).
#ifndef _HPP_CINEMATIC
#define _HPP_CINEMATIC

#include "gamedefines.hpp"
#include "base/math/vector3.hpp"

class Match;
class Player;

namespace Cinematic {

  bool Enabled();           // variable de entorno CREADORES_CINEMA
  void Start(Match *match); // al crear el partido
  void Stop(Match *match);
  void Tick(Match *match);  // cada paso del partido
  bool Active();            // oculta marcador, radar, nombres y mensajes
  bool Command(Player *player, PlayerCommandQueue &commandQueue); // jugadas armadas: barrida, chilena
  bool Camera(Match *match, blunted::Vector3 &eye, blunted::Vector3 &look, float &fov);

  // recorrido del estadio (modo carrera, página Estadio): el próximo partido que se cargue es sólo un paseo de cámara
  // por la cancha, sin marcador y con los jugadores quietos; al terminar (o con Esc/Enter) se vuelve al menú
  void RequestTour();
  bool Touring();
  void EndTour();
  bool TakeTourOver(); // una vez: terminó el recorrido (por tiempo o con Esc/Enter)

}

#endif
