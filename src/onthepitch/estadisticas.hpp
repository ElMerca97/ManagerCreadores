// CREADORES_STATS=1: cuenta pases, tiros, goles y pérdidas del partido y los deja en el log cada minuto de juego.
// Solo para medir la fluidez (tools/pruebas); apagado no hace nada.
#ifndef _HPP_CREADORES_ESTADISTICAS
#define _HPP_CREADORES_ESTADISTICAS

#include <cmath>
#include <cstdlib>
#include <string>

#include "../main.hpp"
#include "../utils.hpp"

namespace Estadisticas {

  struct Datos {
    bool on = getenv("CREADORES_STATS") != 0;
    int pases[2] = {}, completos[2] = {}, perdidos[2] = {}, altos[2] = {}, tiros[2] = {}, tirosArea[2] = {}, goles[2] = {}, atajadas[2] = {};
    float metros[2] = {};
    int cambios = 0;           // pelota que pasa de un equipo al otro
    int muestras = 0, cerca5 = 0, cerca10 = 0; // jugadores de campo a menos de 5 / 10 m de la pelota, cada medio segundo
    int toques = 0;
    // pase o tiro en el aire: quién lo dio y desde dónde
    int pendienteEquipo = -1, pendienteTipo = 0; void *pendienteJugador = 0; float px = 0, py = 0;
    int ultimoEquipo = -1;
    unsigned long ultimoInforme = 0;
  };
  inline Datos &D() { static Datos d; return d; }

  // tipo: 0 pase corto, 1 pase largo, 2 pase alto, 3 tiro
  inline void Patada(int equipo, void *jugador, int tipo, float x, float y, bool enArea) {
    Datos &d = D(); if (!d.on || equipo < 0 || equipo > 1) return;
    if (tipo == 3) { d.tiros[equipo]++; if (enArea) d.tirosArea[equipo]++; }
    else { d.pases[equipo]++; if (tipo == 2) d.altos[equipo]++; }
    d.pendienteEquipo = equipo; d.pendienteTipo = tipo; d.pendienteJugador = jugador; d.px = x; d.py = y;
  }

  inline void Toque(int equipo, void *jugador, bool arquero, float x, float y) {
    Datos &d = D(); if (!d.on || equipo < 0 || equipo > 1) return;
    d.toques++;
    if (d.ultimoEquipo >= 0 && d.ultimoEquipo != equipo) d.cambios++;
    d.ultimoEquipo = equipo;
    if (d.pendienteEquipo < 0 || jugador == d.pendienteJugador) return;
    int e = d.pendienteEquipo;
    if (d.pendienteTipo == 3) { if (equipo != e && arquero) d.atajadas[equipo]++; }
    else if (equipo == e) { d.completos[e]++; float dx = x - d.px, dy = y - d.py; d.metros[e] += std::sqrt(dx * dx + dy * dy); }
    else d.perdidos[e]++;
    d.pendienteEquipo = -1;
  }

  inline void Amontonados(int a5, int a10) { Datos &d = D(); if (d.on) { d.muestras++; d.cerca5 += a5; d.cerca10 += a10; } }

  inline void Gol(int equipo) { Datos &d = D(); if (d.on && equipo >= 0 && equipo <= 1) { d.goles[equipo]++; d.pendienteEquipo = -1; } }

  inline void Informe(unsigned long tiempo_ms) {
    Datos &d = D(); if (!d.on || tiempo_ms < d.ultimoInforme + 60000) return;
    d.ultimoInforme = tiempo_ms;
    std::string r = "seg " + int_to_str(tiempo_ms / 1000) + " toques " + int_to_str(d.toques) + " cambios " + int_to_str(d.cambios);
    if (d.muestras) r += " a5m " + real_to_str(d.cerca5 / (float)d.muestras) + " a10m " + real_to_str(d.cerca10 / (float)d.muestras);
    for (int e = 0; e < 2; e++) {
      r += " | eq" + int_to_str(e) + " pases " + int_to_str(d.pases[e]) + " ok " + int_to_str(d.completos[e]) + " mal " + int_to_str(d.perdidos[e]) +
           " altos " + int_to_str(d.altos[e]) + " m/pase " + int_to_str(d.completos[e] ? int(d.metros[e] / d.completos[e]) : 0) +
           " tiros " + int_to_str(d.tiros[e]) + " area " + int_to_str(d.tirosArea[e]) + " atajadas " + int_to_str(d.atajadas[e]) + " goles " + int_to_str(d.goles[e]);
    }
    Log(e_Notice, "Match", "stats", r);
  }

}

#endif
