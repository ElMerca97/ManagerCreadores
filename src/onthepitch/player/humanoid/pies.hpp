#ifndef _HPP_PIES
#define _HPP_PIES

#include "utils/animation.hpp"
#include "scene/scene3d/node.hpp"

#include <vector>

using namespace blunted;

// Pies del jugador: dónde están y a qué velocidad van en cada cuadro de una animación (para elegir la pose y para el tiro),
// y la cinemática inversa de la pierna.
namespace Pies {

  struct Pose {
    Vector3 pie[2]; // tobillo respecto de la cadera en el piso, ejes de la animación (0 izquierdo, 1 derecho)
    Vector3 vel[2]; // m/s, con el avance del cuerpo
  };
  const std::vector<Pose> &Poses(Animation *anim); // se calcula la primera vez y queda guardada
  void Olvidar();                                  // al terminar el partido: las animaciones se borran
  int PieDelToque(Animation *anim);                // 0, 1 o -1 (cabeza, manos, pecho)
  Vector3 VelocidadBotin(Animation *anim, int cuadro, int pie); // la mayor alrededor del toque, ejes de la animación

  // choque del botín con la pelota: con qué velocidad sale y qué giro le deja no pegarle por el medio.
  // pedido = velocidad que busca el tiro (dirección y fuerza); botin y pelota en m/s, ejes de la cancha. rot en rad/s, como Ball::SetRotation
  Vector3 Impulso(const Vector3 &pedido, const Vector3 &botin, const Vector3 &pelota, Vector3 &rot);

  // mueve el tobillo a target doblando cadera y rodilla (la suela conserva su giro); hay que actualizar los nodos después
  void Alcanzar(Node *muslo, Node *rodilla, Node *tobillo, const Vector3 &target);

  // lo que se recuerda de un cuadro a otro para que el pie apoyado no patine
  struct Estado {
    unsigned long last_ms = 0;
    Vector3 raiz;
    Vector3 antes[2], visto[2], apoyo[2], corrimiento[2];
    bool apoyado[2] = { false, false };
    float peso[2] = { 0, 0 };
    Vector3 golpe; // corrimiento del botín hacia la pelota
    int pieGolpe = -1;
  };

}

#endif
