// Recuadros abajo a la izquierda y a la derecha con el jugador que maneja cada equipo (escudo, dorsal y nombre) y la
// energía de ese jugador y la barra de potencia (con sus zonas, como el FIFA) y el efecto de la puntería de penales / tiros libres (onthepitch/aim.cpp).
#ifndef _HPP_GUI2_VIEW_MATCHHUD
#define _HPP_GUI2_VIEW_MATCHHUD

#include "utils/gui2/view.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "utils/gui2/widgets/image.hpp"

using namespace blunted;

class Match;
class Player;

class Gui2MatchHud : public Gui2View {

  public:
    Gui2MatchHud(Gui2WindowManager *windowManager, Match *match);
    void Put(); // cada cuadro, desde Match::Put

  protected:
    Match *match;
    Player *shown[2];
    Gui2Caption *number[2], *name[2];
    Gui2Image *barBack, *barFill, *zoneGood, *zoneOver;
    Gui2Caption *aimHelp, *curveText;
    Gui2Image *stamina[2][3]; // energía del jugador de cada recuadro: rojo / dorado / verde
    int staminaShown[2];
    float curveShown;
    bool freeKickShown;
    int barPercent; // último ancho dibujado (redimensionar la imagen cuesta)
    int barTeam;
};

#endif
