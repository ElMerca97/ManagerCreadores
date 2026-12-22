// Pantallas de la Liga (torneo): inicio, armar el torneo, elegir equipo (por turno), Crea tu equipo (una leyenda),
// el sorteo animado, el centro del torneo, las tablas y la llave, y el campeón con su copa.
#ifndef _HPP_MENU_TORNEOPAGES
#define _HPP_MENU_TORNEOPAGES

#include "utils/gui2/windowmanager.hpp"
#include "utils/gui2/page.hpp"
#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/choice.hpp"
#include "utils/gui2/widgets/iconselector.hpp"
#include "utils/gui2/widgets/image.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "uistyle.hpp"
#include "startmatch/matchoptions.hpp"

using namespace blunted;

namespace blunted { class PlayerCard; }

class TorneoStartPage : public Gui2Page {
  public:
    TorneoStartPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void Continue();
    void NewTorneo();
};

class TorneoNewPage : public Gui2Page {
  public:
    TorneoNewPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void OnCup();
    void Create();
  protected:
    Gui2Choice *format, *teams, *cup, *humans, *mode, *createTeam;
    Gui2Image *cupImage;
    Gui2Caption *cupName;
};

class TorneoPickPage : public Gui2Page {
  public:
    TorneoPickPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void OnTeam();
    void Confirm();
  protected:
    int human;
    Gui2IconSelector *teamSelect;
    Gui2Caption *overall, *status;
    UiStyle::Rating ratings[3];
};

class TorneoCreatePage : public Gui2Page {
  public:
    TorneoCreatePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void PickOwn(int index);
    void PickLegend(int index);
    void Undo();
    void Done();
    void ChangePage(int delta);
    virtual void ProcessWindowingEvent(WindowingEvent *event);
  protected:
    void Reload(const std::string &focus, int own, int page); // own: el del plantel elegido para salir (-1 ninguno)
    int human, selectedOwn = -1, legendPage = 0;
    std::vector<int> squad, legends;
    std::vector<Gui2Button*> nav;
    Gui2Caption *status;
};

class TorneoDrawPage : public Gui2Page {
  public:
    TorneoDrawPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual void Process();
    virtual void ProcessWindowingEvent(WindowingEvent *event);
  protected:
    void Reveal(int i);
    std::vector<Gui2View*> slots; // uno por equipo, en el orden del sorteo
    unsigned long start = 0;
    int shown = 0;
    Gui2View *help, *helpDone; // la barra de ayudas: mientras sale el sorteo y cuando terminó
};

class TorneoPage : public Gui2Page {
  public:
    TorneoPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void Play();
    void Simulate();
    void SimulateUntil();
    void Tables();
    void ShowChampion();
    void NewTorneo();
    void GoMainMenu();
    void UpdateLooks() { looks.Update(); }
    virtual void ProcessWindowingEvent(WindowingEvent *event);
  protected:
    MatchLooks looks; // pelota y árbitro, cuando hay un partido para jugar o ver
    std::vector<Gui2Button*> nav; // los mosaicos
};

class TorneoTablePage : public Gui2Page {
  public:
    TorneoTablePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
};

class TorneoChampionPage : public Gui2Page {
  public:
    TorneoChampionPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual void Process();
    void NewTorneo();
    void Back();
  protected:
    struct Bit { Gui2Image *image; float x, y, vy, vx; };
    std::vector<Bit> confetti;
    Gui2Image *cup;
    float cupX, cupY, cupW, cupH;
    unsigned long start = 0;
};

// el partido de la Liga: cada jugador con su control (0 teclado, 1.. mandos); sin jugadores, CPU contra CPU
void StartTorneoMatch(Gui2WindowManager *windowManager, Gui2Page *page, int fixtureID);

#endif
