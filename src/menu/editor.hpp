// Editor de equipos, como «Editar equipos» de ManagerCreadores_Final (TeamEditor.gd), en tres pantallas:
// elegir el club -> su plantilla en cartas -> un jugador (nombre, posición, media, atributos, edad).
// Escribe en la base de datos que esté abierta (la de serie desde el menú principal: vale para amistosos y carreras nuevas).
#ifndef _HPP_MENU_EDITOR
#define _HPP_MENU_EDITOR

#include "utils/gui2/windowmanager.hpp"
#include "utils/gui2/page.hpp"
#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "utils/gui2/widgets/editline.hpp"
#include "utils/gui2/widgets/iconselector.hpp"
#include "widgets/playercard.hpp"
#include "career.hpp"

using namespace blunted;

class EditorPage : public Gui2Page {
  public:
    EditorPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void GoTeam();
  protected:
    Gui2IconSelector *selector;
};

class EditorTeamPage : public Gui2Page {
  public:
    EditorTeamPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    void GoPlayer(Gui2Button *card);
    void AddPlayer();
  protected:
    int teamID;
};

class EditorPlayerPage : public Gui2Page {
  public:
    EditorPlayerPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~EditorPlayerPage(); // saca el jugador 3D
    void Attribute(int index, int delta); // index 0-5 atributos de la carta, 6 media, 7 edad
    void Look(int index, int delta); // apariencia: 0 piel, 1 peinado, 2 color de pelo, 3 altura, 4 barba, 5 festejo, 6-9 cara
    void Position(int index);
    void Role(int index); // TeamRoles::KEYS[index]: lo toma este jugador, o lo suelta si ya era suyo
    void SaveName();
    void GoAppearance();  // abre la pantalla de apariencia de este jugador
    void SetView(bool face); // apariencia: primer plano de la cara o el cuerpo entero
    virtual void ProcessWindowingEvent(WindowingEvent *event); // arriba desde Posición -> OK -> nombre
  protected:
    void Refresh();
    int playerID;
    int previewRect[4]; // zona del jugador 3D, en píxeles
    PlayerCard *card;
    Gui2EditLine *nameLine, *nicknameLine;
    Gui2Button *saveButton;
    Gui2Caption *values[18] = {}; // 0-7 atributos, 8-12 apariencia, 13 festejo, 14-17 cara (ojos, color, nariz, labios); null si no está en esta pantalla
    bool appearance = false; // pantalla "Editar apariencia" (propiedad "appearance" de la página): solo piel, pelo, altura, barba y cara
    std::vector<Gui2Button*> viewButtons; // apariencia: Cara / Cuerpo
    Gui2Button *appearanceButton = 0; // ficha: va debajo de la rejilla (en ella, la rejilla lo saltea yendo en línea recta)
    std::vector<Gui2Button*> positionButtons, roleButtons;
    int teamID = 0;
};

// el técnico de la carrera (Career::Manager): nombre, ropa, piel, pelo, vello facial, altura y cara, con la vista 3D.
// Propiedad "first": recién creada la carrera (Listo/Esc llevan al centro de mando en lugar de volver)
class ManagerPage : public Gui2Page {
  public:
    ManagerPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~ManagerPage();
    void Look(int index, int delta); // 0 ropa, 1 piel, 2 peinado, 3 color de pelo, 4 vello facial, 5 altura, 6-9 cara
    void SetView(bool face);
    void SaveNames();
    void Done();
    virtual void ProcessWindowingEvent(WindowingEvent *event);
  protected:
    void Refresh();
    Career::Manager look;
    bool first = false;
    int previewRect[4];
    Gui2EditLine *firstLine, *lastLine;
    Gui2Caption *values[10] = {};
    Gui2Button *firstLook = 0;
    std::vector<Gui2Button*> viewButtons;
};

#endif
