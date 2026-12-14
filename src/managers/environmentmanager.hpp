// written by bastiaan konings schuiling 2008 - 2014
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#ifndef _HPP_MANAGERS_ENVIRONMENT
#define _HPP_MANAGERS_ENVIRONMENT

#include "defines.hpp"

#include "types/singleton.hpp"
#include "types/lockable.hpp"

namespace blunted {

  class EnvironmentManager : public Singleton<EnvironmentManager> {

    public:
      EnvironmentManager();
      virtual ~EnvironmentManager();

      void SignalQuit();
      bool GetQuit();

      // reloj del juego: todo el motor lo usa, así que escalarlo frena todo parejo (grabación de video, cámara lenta)
      unsigned long GetTime_ms();
      void SetTimeScale(double scale);
      double GetTimeScale();
      void Pause_ms(int duration);

    protected:
      Lockable<bool> quit;
      unsigned long startTime_ms;
      boost::posix_time::ptime startTime;
      boost::mutex timeMutex;
      boost::posix_time::ptime scaleSince; // tiempo real desde el último cambio de escala
      double gameSince_ms, timeScale;

  };

  // Grabación de video con el motor (CREADORES_RECORD=<ruta sin extensión>): con el reloj escalado (CREADORES_TIMESCALE,
  // 0,1 por defecto) cada cuadro dibujado se manda a ffmpeg a CREADORES_RECORD_FPS (240) cuadros por segundo de juego,
  // así el video sale parejo aunque el render vaya lento, y deja material para cámara lenta. Los sonidos se anotan
  // aparte (<ruta>_eventos.txt, "ms nombre valor") para mezclarlos después.
  namespace Recorder {
    bool Enabled();  // hay ruta de grabación
    bool Active();   // grabando ahora
    void Start();
    void Stop();
    void SetSpeed(double speed); // 1 normal, 0.25 cámara lenta 4x (el juego va más lento y se graban más cuadros)
    unsigned long Time_ms(); // tiempo de video desde Start (con la cámara lenta incluida)
    void Event(const std::string &name, float value = 1.0f);
    void Frame(int width, int height, const unsigned char *rgba); // desde el render, justo antes de mostrar el cuadro
  }

}

#endif
