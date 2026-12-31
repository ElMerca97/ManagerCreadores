// La luz según la hora: la misma para el partido y para la ciudad de Ser Leyenda. El sol sale a las 6 y se pone a las 19.
#ifndef _HPP_LUZDELDIA
#define _HPP_LUZDELDIA

#include <algorithm>
#include <cmath>

#include "base/math/vector3.hpp"
#include "systems/graphics/rendering/interface_renderer3d.hpp"

struct LuzDelDia {
  blunted::Vector3 sol, color; // hacia dónde está y su luz (0 de noche)
  float dia, noche, tarde;     // 0..1; tarde: sol bajo

  explicit LuzDelDia(float hora) {
    auto suave = [](float a, float b, float x) { x = std::min(1.0f, std::max(0.0f, (x - a) / (b - a))); return x * x * (3 - 2 * x); };
    const float a = (std::fmod(hora, 24.0f) - 6) / 13 * 3.14159265f, alto = std::sin(a);
    dia = suave(-0.12f, 0.12f, alto); noche = 1 - dia; tarde = suave(0.45f, 0.05f, alto) * dia;
    if (std::fmod(hora, 24.0f) < 5 || std::fmod(hora, 24.0f) > 20) { dia = tarde = 0; noche = 1; } // el seno se repite
    sol = blunted::Vector3(std::cos(a), alto * 0.55f, std::max(0.06f, alto * 0.85f + 0.06f)).GetNormalized(); // hemisferio sur: va por el norte
    color = (blunted::Vector3(1.28f, 1.21f, 1.19f) * (1 - tarde) + blunted::Vector3(1.48f, 0.86f, 0.52f) * tarde) * dia;
  }

  // el cielo y el aire (postprocess.frag y efectos.frag)
  void Cielo() const {
    blunted::CinemaFX &fx = blunted::cinemaFX;
    fx.cielo = true;
    fx.night = noche;
    fx.tarde = tarde;
    for (int i = 0; i < 3; i++) { fx.sol[i] = sol.coords[i]; fx.solColor[i] = color.coords[i]; }
    fx.densidad = dia > 0.02f ? 0.0014f + 0.011f * tarde : 0.0f;
  }
};

#endif
