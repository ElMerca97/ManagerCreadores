// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#ifndef _HPP_MENU_PHASE
#define _HPP_MENU_PHASE

#include "utils/gui2/windowmanager.hpp"

#include "utils/gui2/page.hpp"
#include "utils/gui2/widgets/root.hpp"
#include "utils/gui2/widgets/grid.hpp"
#include "utils/gui2/widgets/button.hpp"

#include "../../onthepitch/match.hpp"

#include "../../gamedefines.hpp"

using namespace blunted;

// marcador arriba y estadísticas enfrentadas a la derecha (entretiempo y final del partido)
void MatchSummary(Gui2WindowManager *wm, Gui2Page *page, Match *match, const std::string &title, const std::string &clock, const std::string &statsTitle);

class MatchPhasePage : public Gui2Page {

  public:
    MatchPhasePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~MatchPhasePage();

    void GoGamePlan(int teamID);
    void GoReplay();
    void GoCamera();
    void GoSettings();
    void GoPreQuit();

    Gui2Button *buttonNext;

    void ContinueGame();
    virtual void ProcessWindowingEvent(WindowingEvent *event);

  protected:
    Gui2Grid *grid;
    e_MatchPhase nextPhase;

};

#endif
