// Lo que lee el juego de tools/ciudad: mallas por cuadra, por dónde se puede caminar y las calles.
#ifndef _HPP_CIUDAD_TERRENO
#define _HPP_CIUDAD_TERRENO

#include <fstream>
#include <string>
#include <vector>

#include "scene/objects/geometry.hpp"

namespace Ciudad {

  const char *const CARPETA = "media/objects/ciudad/";

  // un objeto con su malla propia; estatico: sin copia en memoria (sólo la de la placa)
  struct Malla {
    struct Parte { std::vector<float> pos, nor, uv; std::vector<unsigned int> idx; };
    std::vector<Parte> partes; // por material
    Malla() : partes(10) {}
  };

  struct Calle { std::string nombre; bool mano, servicio; float ancho; std::vector<int> nodo; std::vector<blunted::Vector3> p; };

  class Terreno {
    public:
      Terreno();
      ~Terreno();

      int nx = 0, ny = 0;
      float x0 = 0, y0 = 0, lado = 120;

      int En(float x, float y) const;             // 0 vereda o pasto, 1 calle, 2 obstáculo bajo, 3 pared
      bool Libre(float x, float y, float r) const;
      std::string NombreDeCalle(float x, float y) const;
      const std::vector<Calle> &Calles() const { return calles; }

      // sólo el hilo de carga
      boost::intrusive_ptr<blunted::Geometry> Fija(int i, int j);
      boost::intrusive_ptr<blunted::Geometry> Copias(int i, int j, bool cerca, std::vector<blunted::Vector3> *faroles);
      // un modelo suelto (los autos que andan), con su color 565
      boost::intrusive_ptr<blunted::Geometry> Modelo(const std::string &nombre, unsigned int color);

    private:
      struct Copia { unsigned char modelo, escala; short x, y, z; unsigned short ang, tinte; };
      typedef std::vector<char> Bloque;
      struct Mod { std::string nombre; bool tieneLejos, lejosEsCerca; Bloque cerca, lejos; };

      Bloque LeerBloque(std::ifstream &f);
      void Sumar(Malla &m, const Bloque &b, float x, float y, float z, float ang, float escala, unsigned int tinte);
      boost::intrusive_ptr<blunted::Geometry> Armar(Malla &m, const std::string &nombre);
      const std::vector<char> &Datos(int i, int j);

      std::ifstream archivo;
      std::vector<unsigned int> tabla;
      std::vector<Mod> modelos;
      std::vector<unsigned char> choque;
      int cw = 0, ch = 0;
      std::vector<Calle> calles;
      std::vector<blunted::Material> materiales;
      std::vector<char> datos; // la última cuadra leída
      int datosDe = -1, serie = 0, farola = -1;
  };

  // textura de los carteles de las sedes: escudo y nombre de cada club
  boost::intrusive_ptr< blunted::Resource<blunted::Surface> > CartelesDeSedes(const std::string &recurso);
  // saca de memoria las mallas y texturas que ya no usa nadie
  void Limpiar();

}

#endif
