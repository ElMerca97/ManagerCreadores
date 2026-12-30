// Pantallas de Ser Leyenda: inicio (continuar / nueva), crear jugador y la pantalla de la leyenda.
#ifndef _HPP_MENU_LEGENDPAGES
#define _HPP_MENU_LEGENDPAGES

#include "utils/gui2/windowmanager.hpp"
#include "utils/gui2/page.hpp"
#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/editline.hpp"
#include "utils/gui2/widgets/choice.hpp"
#include "playerpreview.hpp"

using namespace blunted;

class LegendStartPage : public Gui2Page {
  public:
    LegendStartPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void Continue();
    void NewLegend();
    void ExistingLegend();
};

class LegendNewPage : public Gui2Page {
  public:
    LegendNewPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void Create();
    void FillPlayers();
  protected:
    bool existing = false;
    Gui2Choice *team = 0, *player = 0;
    std::vector<int> teamIDs, playerIDs;
    Gui2EditLine *firstName = 0, *lastName = 0;
    Gui2Choice *position, *age, *skin, *hair, *hairColor, *height, *format;
};

class LegendPage : public Gui2Page {
  public:
    LegendPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void GoTo(int lugar); // lo marca en el GPS y vuelve a la calle
    void NewSeason();
    void ShowTable();
    void GoMainMenu();
    virtual void ProcessWindowingEvent(WindowingEvent *event);
    virtual void Process();
  protected:
    void Reload();
    void ShowPlayer(); // tu jugador en 3D, a la izquierda
    int previewRect[4];
    std::vector<Gui2Button*> nav; // los mosaicos
};

PlayerPreview::Look LegendLook(); // cómo se ve tu jugador, con la camiseta de su club
void PlayLegendMatch(Gui2Page *page); // el próximo partido: opciones de partido y a la cancha

class LegendTrainingPage : public Gui2Page {
  public:
    LegendTrainingPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void OnDrill(int kind);
    void SetLevel(int index);
    virtual void ProcessWindowingEvent(WindowingEvent *event);
  protected:
    int level = 1;
    std::vector<Gui2Button*> nav, levels; // los botones (se navega al más cercano) y los de la dificultad
};

class LegendTablePage : public Gui2Page {
  public:
    LegendTablePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
};

#endif
