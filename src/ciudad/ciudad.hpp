// Mundo abierto de Ser Leyenda: Maldonado a escala 1:1 (OpenStreetMap), armado por tools/ciudad/ciudad.py.
// La escena 3D (Escena) la maneja GameTask como la del menú; la pantalla con el minimapa es menu/ciudadpages.cpp.
// Coordenadas en metros desde la Plaza San Fernando: x al este, y al norte. Los rumbos: 0 = norte, positivos hacia el oeste.
#ifndef _HPP_CIUDAD
#define _HPP_CIUDAD

#include <atomic>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "scene/scene3d/node.hpp"
#include "scene/objects/camera.hpp"
#include "scene/objects/light.hpp"
#include "scene/objects/geometry.hpp"
#include "systems/graphics/rendering/interface_renderer3d.hpp"
#include "../menu/playerpreview.hpp"

namespace Ciudad {

  struct Lugar {
    std::string tipo, nombre; // tipo: casa, sede, cancha, estadio, comida, deportes, barberia, gimnasio, vehiculos, vista
    int club = 0;             // sede: el id del equipo
    float x = 0, y = 0, rumbo = 0, largo = 0, ancho = 0; // canchas: medidas (el rumbo es el del lado largo)
  };
  const std::vector<Lugar> &Lugares();
  int Buscar(const std::string &tipo, float x, float y); // el más cercano de ese tipo, -1 si no hay
  int Sede(int club);
  int CanchaDe(int club); // donde juega: la cancha más cercana a su sede

  // lo que vende la automotora; el 0 es ir a pie
  struct Vehiculo { const char *modelo, *es, *en; int precio; float vmax, acel, radio, largo, ancho; unsigned int color; }; // m/s, m/s2, radio de giro
  const int VEHICULOS = 5;
  const Vehiculo &Datos(int vehiculo);

  // lo que comparten la escena (hilo del juego) y las pantallas (hilo del menú)
  struct Estado {
    float x = 0, y = 0, rumbo = 0, camara = 0; // jugador y cámara
    float minuto = 480, energia = 100;         // del día (0..1440) y 0..100
    bool fiesta = false;                       // hoy hay partido: la hinchada se escucha cerca del estadio
    bool control = false;                      // se camina (hay una pantalla abierta: no)
    bool lista = false;                        // ya se cargó lo que rodea al jugador
    int cerca = -1;                            // lugar donde se puede entrar, índice en Lugares()
    int destino = -1;                          // el del GPS
    std::string calle;
    int vehiculo = 0;                          // el que tiene (Datos), dónde quedó y si va arriba
    float vx = 0, vy = 0, vrumbo = 0, velocidad = 0;
    bool manejando = false, alVehiculo = false; // alVehiculo: está al lado, se puede subir
    int charla = 0, vecino = 0;                // sube cada vez que un vecino te habla, y cuál fue
    bool cambia = false, entrega = false;      // pedidos: subir o bajar; dejar el recién comprado en la calle más cercana
  };
  Estado Ver();
  void Poner(const Estado &e);       // todo de una vez (al abrir la partida, al dormir)
  void Ajustar(float minuto, float energia);
  void Control(bool activo);
  void Destino(int lugar);
  void Bocina();
  void Fiesta(bool hay);             // hoy hay partido en el estadio
  void Subir();                      // o bajar, si va arriba y está casi parado
  void Entregar(int vehiculo);
  void Aspecto(const PlayerPreview::Look &look); // cómo se ve el jugador en la calle

  class Terreno;
  class Cuerpo;
  class Transito;
  class Sonido;

  class Escena {
    public:
      Escena();
      ~Escena();
      void Put(); // un paso por cuadro: mueve al jugador, la cámara, la gente y los autos

    private:
      struct Cuadra {
        boost::intrusive_ptr<blunted::Geometry> fija, lejos, cerca; // calles y casas; árboles de lejos; árboles, autos y muebles de cerca
        std::vector<blunted::Vector3> faroles;
      };
      void Cargar(); // hilo aparte: arma y saca cuadras alrededor del jugador
      bool PasoDeCarga();
      void Agregar(boost::intrusive_ptr<blunted::Geometry> &donde, int i, int j, boost::intrusive_ptr<blunted::Geometry> g);
      void Sacar(boost::intrusive_ptr<blunted::Geometry> &g);
      void Mover(float dt);
      bool Cabe(const Vehiculo &v, float x, float y, float rumbo) const;
      void Estacionar(const Vehiculo &v, float &x, float &y, float &rumbo); // lugar libre junto al cordón más cercano al jugador
      void Camara(float dt);
      void Luz();
      void Recentrar();

      boost::intrusive_ptr<blunted::Node> nodo;
      boost::intrusive_ptr<blunted::Camera> camara;
      boost::intrusive_ptr<blunted::Light> sol;
      boost::intrusive_ptr<blunted::Geometry> vehiculos[VEHICULOS];
      Terreno *terreno;
      Cuerpo *cuerpo;
      Transito *transito;
      Sonido *sonido;
      blunted::LucesFX luces; // las de este cuadro
      blunted::Vector3 ojo;
      std::map<int, Cuadra> cuadras; // la tocan el hilo de carga y Put: siempre con mutex
      std::mutex mutex;
      std::thread hilo;
      std::atomic<bool> fin;
      std::atomic<float> px, py;
      blunted::Vector3 origen; // el mundo se dibuja corrido para que el jugador esté cerca del (0, 0)
      float vel = 0, z = 0, camYaw = 0, camPitch = 0.2f, camDist = 4.4f, manual = 0, calleEn = 0, volante = 0;
      double antesMs = 0;
      int estadio = -1;
      bool camaraLista = false, enCielo = false, adentro = false, frena = false;
  };

}

#endif
