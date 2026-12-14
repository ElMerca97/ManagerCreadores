// La hinchada de cada equipo: los trapos, las banderas y el público de cada fondo se pintan con los colores y el escudo
// de su club (las texturas comunes de media/objects/stadiums/hinchada, que usan los tres estadios: el local en el fondo
// de x negativa, el visitante enfrente), y de vez en cuando suenan bombos, trompetas, palmas y cantos.

#ifndef _HPP_HINCHADA
#define _HPP_HINCHADA

class Match;

namespace Hinchada {

  void Start(Match *match); // al crear el partido: carga los sonidos
  void Stop(Match *match);
  void Tick(Match *match);  // pinta las texturas apenas están en la placa y reparte los cantos
  void Goal(int team);      // festejo con trompetas

}

#endif
