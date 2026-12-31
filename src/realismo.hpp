#ifndef _HPP_REALISMO
#define _HPP_REALISMO

// Mejoras de realismo, un bit cada una: clave "realismo" del config o CREADORES_REALISMO. 0 = todo como en la 1.19.
// Lo que acá son datos lo escribe la lógica del partido y lo lee el dibujado; leerlo a medio escribir sólo corre algo un cuadro.
namespace Realismo {

  enum {
    e_Cesped = 1,       // hojas de pasto instanciadas que mueve el viento
    e_Rayas = 2,        // franjas del corte por la inclinación de la hoja (dependen de dónde se mire), no pintadas
    e_Contacto = 4,     // sombra pegada a cada botín y a la pelota
    e_Poses = 8,        // elección de animación por velocidad real y pose de los pies
    e_PiesFijos = 16,   // el pie apoyado no patina
    e_PiesSuelo = 32,   // cinemática inversa: la suela a la altura del piso
    e_BotaPelota = 64,  // el botín llega a la pelota en el cuadro del toque
    e_Impulso = 128,    // velocidad y giro del tiro según el botín
    e_Magnus = 256,     // fuerza de Magnus con coeficiente real
    e_Arquero = 512,    // el arquero va adonde la pelota va a cruzar la línea
    e_Red = 1024,       // la red es una tela
    e_CamaraTV = 2048,  // teleobjetivo de TV y repetición en cámara lenta
    e_Aire = 4096,      // luz en el aire por raymarching: rayos de sol y haces de los focos
    e_Todo = 8191
  };

  extern int mask;
  inline bool On(int what) { return (mask & what) != 0; }

  // cancha que se está mostrando (la carga proceduralpitch.cpp); tex[0] = 0: no hay cancha
  struct Cancha { int tex[4]; float halfW, halfH, fullHalfW, fullHalfH, corte; }; // corte: metros de un par de franjas
  extern Cancha cancha;

  // sombras de contacto: x, y, altura de la suela, giro del pie (o 100 = pelota)
  const int CONTACTOS_MAX = 64;
  struct Contactos { int count; float data[CONTACTOS_MAX * 4]; };
  extern Contactos contactos;

}

// Fuerza de Magnus: aceleración = k * velocidad x (-giro). giro en las unidades de Ball (rad/s / 100).
// Coeficiente real de una pelota que gira, Cl = S / (2S + 1) con S = radio * giro / velocidad; 2,4 veces más fuerte que en
// la vida para que la comba se note en una cancha chica. A diferencia de la curva vieja no se apaga al frenarse: dobla más al final.
#include <cmath>
namespace Realismo {
  inline float MagnusK(float speed, float spin) {
    if (speed < 0.5f) return 0.0f;
    if (!On(e_Magnus)) return std::pow(std::sin((speed < 70.0f ? speed / 70.0f : 1.0f) * 3.14159265f * 0.94f), 2.6f) * 30.0f / speed;
    const float S = 0.11f * std::fabs(spin) * 100.0f / speed;
    return 1.4f / (2.0f * S + 1.0f);
  }
}

#endif
