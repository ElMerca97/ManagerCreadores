// Recuadros abajo a la izquierda y a la derecha con el jugador que maneja cada equipo (escudo, dorsal y nombre) y la
// energía de ese jugador y la barra de potencia (con sus zonas, como el FIFA) y el efecto de la puntería de penales / tiros libres (onthepitch/aim.cpp).
#ifndef _HPP_GUI2_VIEW_MATCHHUD
#define _HPP_GUI2_VIEW_MATCHHUD

#include "utils/gui2/view.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "utils/gui2/widgets/image.hpp"
#include <vector>
#include <string>

using namespace blunted;

class Match;
class Player;

// lo llama MatchSubstitute (menu/gameplan.cpp) en cada cambio; se muestra al volver al partido, uno detrás del otro
void MatchHudQueueSub(int team, const std::string &outNumber, const std::string &outName, const std::string &inNumber, const std::string &inName);

class Gui2MatchHud : public Gui2View {

  public:
    Gui2MatchHud(Gui2WindowManager *windowManager, Match *match);
    void Put(); // cada cuadro, desde Match::Put

  protected:
    void PutSpin(int team);
    void PutSubCard(); // cuadro del cambio, como el FIFA

  protected:
    Match *match;
    Player *shown[2];
    Gui2Caption *number[2], *name[2];
    Gui2Image *barBack, *barFill, *zoneGood, *zoneOver;
    Gui2Caption *aimHelp, *curveText;
    Gui2Image *spinBall, *spinDot; // modo efecto: la pelota con el punto donde se le pega
    int spinShown;                 // -1 sin dibujar; si no, el modo y la posición del punto dibujados (redibujar cuesta)
    Gui2Image *stamina[2][3]; // energía del jugador de cada recuadro: rojo / dorado / verde
    int staminaShown[2];
    float curveShown;
    bool freeKickShown;
    int barPercent; // último ancho dibujado (redimensionar la imagen cuesta)
    int barTeam;
    // cuadro del cambio: sale (flecha roja arriba) / entra (flecha verde abajo), con dorsal y nombre
    std::vector<std::pair<Gui2View*, Vector3> > subParts; // cada parte y su posición en reposo (se desliza desde la izquierda)
    Gui2Caption *subNum[2], *subName[2];
    Gui2Image *subLogo[2];
    unsigned long subStart; // 0: no se muestra
};

#endif
