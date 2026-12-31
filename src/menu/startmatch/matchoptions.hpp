// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#ifndef _HPP_MENU_MATCHOPTIONS
#define _HPP_MENU_MATCHOPTIONS

#include "utils/gui2/windowmanager.hpp"

#include "utils/gui2/widgets/menu.hpp"
#include "utils/gui2/widgets/root.hpp"
#include "utils/gui2/widgets/grid.hpp"
#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/image.hpp"
#include "utils/gui2/widgets/choice.hpp"
#include "utils/gui2/widgets/iconselector.hpp"

#include <functional>

using namespace blunted;

// pelota y árbitro del partido (tools/creadores/balones.js), con su vista previa al lado: en las opciones del partido
// rápido y en el centro de la Liga. Se guardan en la configuración al cambiar (match_ball, match_referee) y valen para
// todos los modos. Place() va después de acomodar la grilla: pone las vistas previas a la altura de cada opción
struct MatchLooks {
  Gui2Choice *ball = 0, *referee = 0;
  std::vector<Gui2Image*> ballImg, refImg;
  void Create(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float w, float h, float previewH = 0); // previewH 0: del alto de la fila
  void Place(Gui2WindowManager *wm, float x);
  void PlaceAt(float bx, float by, float rx, float ry); // las vistas previas en un lugar fijo (el panel de la derecha de las opciones)
  void Update(); // muestra la vista previa elegida y guarda
};

// Liga, Carrera y Leyenda pasan por las mismas opciones antes del partido, con los equipos y la modalidad que ya puso el
// modo (y en la carrera, su estadio). cancel deshace lo que el modo dejó pendiente si se vuelve con Esc
void OpenMatchOptions(Gui2Page *from, std::function<void()> cancel);

class MatchOptionsPage : public Gui2Page {

  public:
    MatchOptionsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~MatchOptionsPage();

    void GoLoadingMatchPage();
    virtual void ProcessWindowingEvent(WindowingEvent *event);

    Gui2Button *buttonStart;

    void UpdateKits();
    void UpdateLooks();
    void UpdatePreview(); // la foto y los datos del estadio, a la derecha

  protected:
    Gui2Choice *formatChoice, *difficultyChoice, *durationChoice, *stadiumChoice, *hourChoice;
    Gui2Choice *kitChoice[2] = { 0, 0 };
    MatchLooks looks;
    Gui2Image *kitImage[2][2] = { { 0, 0 }, { 0, 0 } }; // [lado][camiseta 1 o 2]
    std::vector<Gui2Image*> stadiumImg;
    Gui2Caption *stadiumName = 0, *stadiumInfo = 0, *ballName = 0, *refName = 0;
    bool fixed = false; // viene de un modo (OpenMatchOptions)
    std::string fixedStadium; // el de la carrera, que no se elige
    std::function<void()> cancel;

};

#endif
