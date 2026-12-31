// Pantallas del mundo abierto de Ser Leyenda (src/ciudad): la calle con el minimapa, el mapa grande y adentro de cada lugar.
#ifndef _HPP_MENU_CIUDADPAGES
#define _HPP_MENU_CIUDADPAGES

#include <functional>
#include <vector>

#include "utils/gui2/windowmanager.hpp"
#include "utils/gui2/page.hpp"
#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "utils/gui2/widgets/image.hpp"

using namespace blunted;

class CiudadPage : public Gui2Page {
  public:
    CiudadPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~CiudadPage();
    virtual void Process();
    virtual void ProcessWindowingEvent(WindowingEvent *event);
  protected:
    void Datos();     // hora, energía, plata, calle, dónde entrar
    void Minimapa();
    Gui2Image *mapa = 0, *barra = 0, *tapa = 0;
    Gui2Caption *hora = 0, *plata = 0, *calle = 0, *accion = 0, *meta = 0, *lejos = 0, *velocidad = 0, *ayuda = 0, *cargando = 0;
    std::vector<Gui2View*> aviso; // la noticia del partido o del entrenamiento, unos segundos
    unsigned long avisoHasta = 0, guardado = 0;
    int vuelta = 0, cerca = -2, energia = -1, charla = 0;
    void Hablar(const std::string &quien, const std::string &que); // el globo de lo que te dicen
    Gui2Image *globo = 0;
    Gui2Caption *quien = 0, *dicho[2] = { 0, 0 };
    unsigned long dichoHasta = 0;
};

class CiudadMapaPage : public Gui2Page {
  public:
    CiudadMapaPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual void ProcessWindowingEvent(WindowingEvent *event);
  protected:
    void Volver();
    std::vector<Gui2Button*> nav;
};

class CiudadLugarPage : public Gui2Page {
  public:
    CiudadLugarPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual void ProcessWindowingEvent(WindowingEvent *event);
  protected:
    void Opcion(const std::string &texto, std::function<void()> fn, bool activa = true);
    void Otra(const std::string &mensaje); // la misma pantalla, actualizada
    void Salir();
    std::vector<Gui2Button*> nav;
    int lugar;
    float y = 0;
};

// Mi carrera: subir los atributos con experiencia
class LegendSkillsPage : public Gui2Page {
  public:
    LegendSkillsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual void ProcessWindowingEvent(WindowingEvent *event);
  protected:
    std::vector<Gui2Button*> nav;
};

#endif
