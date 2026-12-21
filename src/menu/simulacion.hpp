// Partidos que no se juegan en la cancha (Liga, carrera, Ser Leyenda): el mismo cálculo en los tres modos.
#ifndef _HPP_MENU_SIMULACION
#define _HPP_MENU_SIMULACION

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace Simulacion {

  // el nivel del equipo: el promedio de los titulares, y las figuras (los 3 mejores) pesan la mitad más; así una leyenda se nota
  inline float Strength(std::vector<float> starters, float fallback = 0.6f) {
    if (starters.empty()) return fallback;
    std::sort(starters.rbegin(), starters.rend());
    int n = (int)starters.size(), k = std::min(3, n);
    float avg = 0, top = 0;
    for (int i = 0; i < n; i++) avg += starters[i];
    for (int i = 0; i < k; i++) top += starters[i];
    avg /= n;
    top /= k;
    return avg + 0.5f * (top - avg);
  }

  // la racha: puntos de los últimos partidos (3 ganar, 1 empatar, 0 perder), de -0.02 (todos perdidos) a +0.02
  inline float Form(const std::vector<int> &points) {
    if (points.empty()) return 0;
    float sum = 0;
    for (int p : points) sum += p;
    return 0.04f * (sum / (3.0f * points.size()) - 0.5f);
  }

  // goles por Poisson, ~3 por partido; el local, un poco más
  inline void Result(float home, float away, std::mt19937 &rng, int &hg, int &ag) {
    float d = home - away;
    float lh = std::min(5.0f, std::max(0.3f, 1.55f * std::exp(3.5f * d) + 0.15f));
    float la = std::min(5.0f, std::max(0.3f, 1.35f * std::exp(-3.5f * d) + 0.1f));
    hg = std::poisson_distribution<int>(lh)(rng);
    ag = std::poisson_distribution<int>(la)(rng);
  }

  // autocontrol: una leyenda entre titulares parejos sube el nivel más que en el promedio solo; la racha va de -0.02 a 0.02
  inline bool SelfCheck() {
    std::vector<float> plain(8, 0.75f), star = plain;
    star[0] = 0.93f;
    float avgGain = (0.93f - 0.75f) / 8;
    return Strength(star) - Strength(plain) > avgGain * 1.5f && Form({ 3, 3, 3 }) > 0.019f && Form({ 0, 0 }) < -0.019f && Form({}) == 0;
  }
}

#endif
