// El jugador de la leyenda caminando por la ciudad: el mismo cuerpo de los partidos, con las animaciones de correr de siempre.
#ifndef _HPP_CIUDAD_CUERPO
#define _HPP_CIUDAD_CUERPO

#include <vector>

#include "scene/scene3d/node.hpp"
#include "scene/objects/geometry.hpp"
#include "../menu/playerpreview.hpp"

namespace Ciudad {

  class Cuerpo {
    public:
      Cuerpo(boost::intrusive_ptr<blunted::Node> padre, const PlayerPreview::Look &look);
      ~Cuerpo();
      // pies en p, mirando a rumbo (0 = +y), a vel m/s
      void Poner(const blunted::Vector3 &p, float rumbo, float vel, float dt);

    private:
      struct Pose { std::vector<blunted::Vector3> pos; std::vector<blunted::Quaternion> rot; };
      typedef std::vector<Pose> Paso; // el ciclo entero (pie izquierdo y derecho), un cuadro cada 10 ms
      struct Hueso { int joint; float peso; };

      void Vestir(const PlayerPreview::Look &look);
      void Deformar(const Pose &p);

      boost::intrusive_ptr<blunted::Node> padre, nodo;
      boost::intrusive_ptr<blunted::Geometry> cuerpo, pelo;
      std::vector<std::vector<float>> crudo;               // por submalla
      std::vector<std::vector<std::vector<Hueso>>> huesos; // por submalla y vértice
      std::vector<blunted::Vector3> origen;
      std::vector<blunted::Quaternion> desgiro;
      Paso trote, pique;
      Pose quieto;
      float escala = 1, fase = 0, mezcla = 0;
  };

}

#endif
