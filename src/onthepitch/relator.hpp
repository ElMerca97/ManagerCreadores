// El relator: frases grabadas (media/sounds/relator, tools/creadores/relator.js) que se encadenan según lo que pasa en el
// partido: bienvenida con los equipos, arranque, remates, atajadas, palos, goles con el nombre del goleador, faltas,
// tarjetas, córners, fuera de juego, entretiempo y final; y de vez en cuando el nombre del que tiene la pelota.
// Una sola voz: lo más importante corta a lo menos importante. Volumen: audio_volume * audio_relator (0 lo apaga).

#ifndef _HPP_RELATOR
#define _HPP_RELATOR

#include <string>

class Match;
class Player;

namespace Relator {

  void Start(Match *match); // al crear el partido: carga frases y los nombres de los dos planteles
  void Stop(Match *match);
  void Tick(Match *match);  // bienvenida, arranques, remates, atajadas y nombres (mirando el partido)
  // avisos del motor: gol, gol_en_contra, palo, corner, saque_arco, falta, amarilla, roja, penal, offside, entretiempo, final
  void Event(const std::string &event, Player *who = 0);

}

#endif
