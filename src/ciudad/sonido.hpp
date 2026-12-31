// Lo que se escucha en la calle: pájaros o grillos, tu motor, los autos que pasan, tus pasos, la campana de la Catedral,
// los tambores en la plaza y la hinchada el día del partido. Los sonidos los genera tools/ciudad/sonidos.js.
#ifndef _HPP_CIUDAD_SONIDO
#define _HPP_CIUDAD_SONIDO

#include "scene/objects/sound.hpp"

namespace Ciudad {

  class Sonido {
    public:
      struct Escucha {
        float dt = 0, minuto = 0, noche = 0;
        float paso = 0;                       // m/s a pie
        int vehiculo = 0;                     // en el que va, 0 = a pie
        float velocidad = 0, maxima = 1, transito = 0; // transito: 0..1, el auto que pasa más cerca
        float plaza = 1e9f, estadio = 1e9f;   // metros
        bool bocina = false, otraBocina = false, hayPartido = false, adentro = false; // adentro: hay una pantalla abierta
      };
      Sonido();
      ~Sonido();
      void Paso(const Escucha &e);

    private:
      enum { DIA, NOCHE, MOTOR, ELECTRICO, TRANSITO, TAMBORES, HINCHADA, LAZOS, PASO1 = LAZOS, PASO2, BOCINA, BOCINA2, PERRO, CAMPANA, TOTAL };
      void Volumen(int cual, float v);
      void Tocar(int cual, float v, float tono = 1);
      boost::intrusive_ptr<blunted::Sound> sonidos[TOTAL];
      float puesto[TOTAL] = {}, general = 0.5f, desde = 0, andado = 0, perro = 12, campanada = 0, revoluciones = 0, silencio = 1;
      int campanas = 0, hora = -1;
      bool pie = false;
  };

}

#endif
