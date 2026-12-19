// Ceremonia de la final de la Liga (menu/torneo): cuando termina la final, antes de la pantalla de fin del partido,
// el campeón festeja, se junta frente a la cámara de TV, el capitán levanta la copa (media/objects/trophies/copa_N.ase)
// entre papelitos de colores y después dan la vuelta olímpica con la copa. Enter / A la saltea.
#ifndef _HPP_CEREMONY
#define _HPP_CEREMONY

#include "gamedefines.hpp"

class Match;
class Player;

namespace Ceremony {

  void Start(Match *match);  // al crear el partido
  void Stop(Match *match);   // al terminar
  void Tick(Match *match);   // cada paso del partido
  void Put(Match *match);    // la copa en las manos del capitán (con los nodos del cuerpo ya puestos)

  // true mientras la ceremonia retiene el fin del partido (la arranca la primera vez, si es la final de la Liga)
  bool Holding(Match *match);
  bool Active();
  void Skip(Match *match);
  bool Command(Player *player, PlayerCommandQueue &commandQueue);
  bool Camera(Match *match, Vector3 &eye, Vector3 &look, float &fov);

}

#endif
