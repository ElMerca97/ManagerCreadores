// Vecinos que caminan por las veredas y autos que andan por las calles, siempre alrededor del jugador.
#ifndef _HPP_CIUDAD_TRANSITO
#define _HPP_CIUDAD_TRANSITO

#include <map>
#include <random>
#include <vector>

#include "terreno.hpp"
#include "scene/scene3d/node.hpp"

namespace Ciudad {

  class Transito {
    public:
      Transito(boost::intrusive_ptr<blunted::Node> padre, Terreno *terreno);
      // jugador en p, la cámara mira a camYaw; todo se dibuja corrido por origen. noche 0..1: menos gente
      void Paso(const blunted::Vector3 &p, float camYaw, const blunted::Vector3 &origen, float noche, float dt);

    private:
      struct Persona { float ciclo; std::vector<float> uv; std::vector<unsigned int> idx; std::vector<std::vector<float>> pos, nor; int n; }; // por cuadro; el último, parado
      struct Movil {
        boost::intrusive_ptr<blunted::Geometry> g;
        bool auto_ = false, vivo = false;
        int calle = 0, tramo = 0, sentido = 1; // va del punto 'tramo' al siguiente en ese sentido
        float t = 0, lado = 0, vel = 0, velMax = 0, rumbo = 0, fase = 0;
        blunted::Vector3 pos;
        int quien = 0;
      };
      bool Nacer(Movil &m, const blunted::Vector3 &p, float camYaw);
      void Andar(Movil &m, const blunted::Vector3 &jugador, float dt);
      void Dibujar(Movil &m, bool deformar);
      blunted::Vector3 Lugar(const Movil &m, blunted::Vector3 *dir) const;

      Terreno *terreno;
      std::vector<Persona> personas;
      std::vector<Movil> moviles;
      std::map<int, std::vector<std::pair<int, int>>> cruces; // nodo -> (calle, punto)
      std::mt19937 azar;
      int cuadros = 0, vuelta = 0;
  };

}

#endif
