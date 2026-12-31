// Vecinos que caminan por las veredas y autos que andan por las calles, siempre alrededor del jugador.
#ifndef _HPP_CIUDAD_TRANSITO
#define _HPP_CIUDAD_TRANSITO

#include <map>
#include <random>
#include <vector>

#include "terreno.hpp"
#include "ciudad.hpp"
#include "scene/scene3d/node.hpp"
#include "systems/graphics/rendering/interface_renderer3d.hpp"

namespace Ciudad {

  // las luces de un vehículo: lámparas de adelante y de atrás, y un haz si alumbra. fuerza 0..1
  void Faros(blunted::LucesFX &luces, const blunted::Vector3 &p, const blunted::Vector3 &origen, const blunted::Vector3 &ojo, float rumbo, const Vehiculo &v, float fuerza, bool frena, bool alumbra);

  class Transito {
    public:
      Transito(boost::intrusive_ptr<blunted::Node> padre, Terreno *terreno);
      struct Obstaculo { blunted::Vector3 pos; float medio, rumbo; bool quieto; }; // medio: la mitad de su largo
      // jugador en p, la cámara mira a camYaw; todo se dibuja corrido por origen. noche 0..1: menos gente
      // frente: lo que tapa la calle además del tránsito (el jugador y su vehículo); maneja: la gente no se para a mirarlo
      void Paso(const blunted::Vector3 &p, float camYaw, const blunted::Vector3 &origen, float noche, float dt, const std::vector<Obstaculo> &frente, bool maneja, blunted::LucesFX &luces, const blunted::Vector3 &ojo, float faros);
      float ruido = 0;     // 0..1: el auto en marcha más cercano (ciudad/sonido.cpp)
      bool bocina = false; // alguien te tocó bocina en este paso
      int habla = -1;      // un vecino que te saludó en este paso
      bool Choca(const blunted::Vector3 &p, float rumbo, float largo, float ancho) const; // el vehículo del jugador contra autos y gente

    private:
      struct Persona { float ciclo; std::vector<float> uv; std::vector<unsigned int> idx; std::vector<std::vector<float>> pos, nor; int n; }; // por cuadro; el último, parado
      struct Movil {
        boost::intrusive_ptr<blunted::Geometry> g;
        bool auto_ = false, vivo = false;
        // la guía: un punto de la calle que va adelante y al que se sigue (del punto 'tramo' al siguiente en ese sentido)
        int calle = 0, tramo = 0, sentido = 1;
        float t = 0, lado = 0, vel = 0, velMax = 0, rumbo = 0, fase = 0, medio = 0.3f, parado = 0, charla = 0, ancho = 1.75f;
        bool frena = false, porVos = false; // porVos: el que le tapa el paso es el jugador

        blunted::Vector3 pos;
        int quien = 0;
      };
      bool Nacer(Movil &m, const blunted::Vector3 &p, float camYaw, float lejos);
      void Andar(Movil &m, const blunted::Vector3 &jugador, float dt, bool maneja, bool alaVista);
      bool Avanzar(Movil &m, float metros);            // la guía; false: no hay por dónde seguir
      bool Seguir(Movil &m);                           // en una esquina o una curva: elige el tramo que viene
      bool Carril(const Movil &m, float *lado) const;  // el lugar libre más a la derecha, esquivando los estacionados
      bool Vereda(const Movil &m) const;               // se puede caminar todo el tramo
      void Dibujar(Movil &m, bool deformar);
      blunted::Vector3 Lugar(const Movil &m, blunted::Vector3 *dir) const;

      Terreno *terreno;
      std::vector<Obstaculo> frente;
      std::vector<Persona> personas;
      std::vector<Movil> moviles;
      std::map<int, std::vector<std::pair<int, int>>> cruces; // nodo -> (calle, punto)
      std::mt19937 azar;
      int cuadros = 0, vuelta = 0;
      float callado = 6, sinBocina = 0;
  };

}

#endif
