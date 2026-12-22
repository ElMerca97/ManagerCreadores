// Pantallas de Ser Leyenda: inicio (continuar / nueva), crear jugador y la pantalla de la leyenda.
#ifndef _HPP_MENU_LEGENDPAGES
#define _HPP_MENU_LEGENDPAGES

#include "utils/gui2/windowmanager.hpp"
#include "utils/gui2/page.hpp"
#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/editline.hpp"
#include "utils/gui2/widgets/choice.hpp"

using namespace blunted;

class LegendStartPage : public Gui2Page {
  public:
    LegendStartPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void Continue();
    void NewLegend();
};

class LegendNewPage : public Gui2Page {
  public:
    LegendNewPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void Create();
  protected:
    Gui2EditLine *firstName, *lastName;
    Gui2Choice *position, *age, *skin, *hair, *hairColor, *height;
};

class LegendPage : public Gui2Page {
  public:
    LegendPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void CallTrial();
    void Play();
    void Sign();
    void Reject();
    void Simulate();
    void NewSeason();
    void ShowTable();
    void GoMainMenu();
    virtual void ProcessWindowingEvent(WindowingEvent *event);
  protected:
    void Reload();
    std::vector<Gui2Button*> nav; // los mosaicos
};

class LegendTablePage : public Gui2Page {
  public:
    LegendTablePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
};

#endif
