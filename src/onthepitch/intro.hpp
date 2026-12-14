// Presentación del partido, como en la tele: primero los hinchas de los dos clubes llegando a la cancha por la calle de
// afuera (la del lado de la cámara de TV; cada estadio trae en hinchas.txt a qué distancia está libre); después la cámara llega desde afuera del estadio entre fuegos artificiales y baja
// hasta la boca del túnel; los equipos salen en fila hasta la mitad de la cancha y después trotan a sus puestos
// mientras se ven las formaciones (titulares y suplentes), primero del local y luego del visitante.
// Enter / A (o el botón de pase) la saltea.
#ifndef _HPP_INTRO
#define _HPP_INTRO

#include "gamedefines.hpp"

class Match;
class Player;
class PlayerOfficial;

namespace Intro {

  const int FANS_PER_TEAM = 9;

  bool WillRun();             // habrá presentación (no en entrenamientos ni en el recorrido del estadio): officials.cpp crea los hinchas
  bool FansActive();          // los hinchas están en cuadro
  bool FanTarget(PlayerOfficial *fan, Vector3 &target, Vector3 &lookAt, float &speed);
  void Start(Match *match);  // al crear el partido
  void Stop(Match *match);   // al terminar
  void Tick(Match *match);   // cada paso del partido
  void Skip(Match *match);

  bool Active();
  bool Command(Player *player, PlayerCommandQueue &commandQueue); // la salida a la cancha: true si la intro lo mueve
  bool Camera(Match *match, Vector3 &eye, Vector3 &look, float &fov);
  // el manager del usuario (officials.cpp): su lugar en el banco, junto a la boca del túnel; durante la presentación
  // espera afuera del túnel mirando salir a los suyos y camina al banco detrás de ellos (true si la intro lo mueve)
  Vector3 BenchSpot(int team);
  bool ManagerTarget(int team, Vector3 &target, Vector3 &lookAt, float &speed);

}

#endif
