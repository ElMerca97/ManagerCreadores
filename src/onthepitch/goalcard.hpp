// Carta del goleador en 3D: en lugar del cartel de "¡GOL!", la carta del que marcó aparece parada sobre el pasto, en
// la mitad de su equipo, durante los 2 s en que los jugadores ya están ubicados para sacar del medio. Sale del pasto
// girando y se vuelve a hundir. La forma es media/objects/helpers/goalcard.ase (tools/creadores/goalcard.js) y la
// textura se pinta en cada gol (RenderCardSurface, menu/widgets/playercard.cpp).
#ifndef _HPP_GOALCARD
#define _HPP_GOALCARD

#include "../gamedefines.hpp"

class Match;
class Player;
class PlayerOfficial;

namespace GoalCard {

  void Start(Match *match); // al crear el partido: la carta escondida bajo el pasto
  void Stop(Match *match);
  void Scored(int playerDatabaseID, int teamIndex); // gol (no en contra): se muestra en el próximo saque del medio
  void Kickoff(Match *match); // el árbitro ubica a todos para el saque tras el gol
  void Tick(Match *match);
  bool Showing(); // la carta está en la cancha (guiones de prueba: orden esperarcarta)

}

// Festejo del hat-trick (modo carrera, el club del usuario): el goleador corre hasta el DT en el banco, el DT saca el
// teléfono y se sacan una selfie (animaciones de tools/creadores/cuerpo/selfie.js); flash y cartel "¡HAT-TRICK!".
// Sin DT en la cancha (rival, partido rápido) el hat-trick se festeja como cualquier gol.
namespace Selfie {

  void Reset(Match *match); // partido nuevo: los goles de cada uno vuelven a cero
  void Goal(Match *match, Player *scorer); // cada gol que no es en contra
  void Tick(Match *match);
  bool Active();
  bool PlayerCommand(Player *player, PlayerCommandQueue &commandQueue);           // true: el jugador lo maneja la selfie
  bool ManagerCommand(PlayerOfficial *manager, PlayerCommandQueue &commandQueue); // true: el DT lo maneja la selfie
  bool PhoneInHand(PlayerOfficial *manager);
  bool Camera(blunted::Vector3 &eye, blunted::Vector3 &look, float &fovDeg); // plano de la foto

}

#endif
