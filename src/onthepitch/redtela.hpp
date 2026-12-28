#ifndef _HPP_REDTELA
#define _HPP_REDTELA

#include "base/math/vector3.hpp"
#include "scene/resources/geometrydata.hpp"

#include <vector>

using namespace blunted;

// La red del arco como tela: los nudos son masas (Verlet) unidas por hilos que no se estiran; la pelota los empuja,
// la onda corre por la red y se frena sola. Quieta no hace cuentas ni vuelve a subir la malla.
class RedTela {

  public:
    void Armar(std::vector<MaterializedTriangleMesh> &mesh);
    bool Paso(const Vector3 &ball, float dt); // true: la malla cambió

  protected:
    struct Nudo { Vector3 rest, pos, prev, normal; bool fijo; std::vector<float*> vertices; };
    struct Hilo { int a, b; float largo; };
    std::vector<Nudo> nudos[2]; // un arco cada uno
    std::vector<Hilo> hilos[2];
    bool quieta[2] = { true, true };

};

#endif
