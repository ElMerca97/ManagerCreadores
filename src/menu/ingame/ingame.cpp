// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "ingame.hpp"
#include "../../lang.hpp"

#include "main.hpp"
#include "../gameplan.hpp"
#include "../controllerselect.hpp"
#include "../pagefactory.hpp"
#include "../matchbridge.hpp"
#include "../legend.hpp"

#include "replaymenu.hpp"

#include "../settings.hpp"
#include "../uistyle.hpp"
#include "../../onthepitch/team.hpp"

using namespace blunted;

IngamePage::IngamePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  teamID = pageData.properties->GetInt("teamID", 0);
  if (MatchBridge::Active()) teamID = MatchBridge::UserTeam(); // desde el banco el teclado no es de ningún equipo
  else if (BenchPanel::BenchTeam() >= 0) teamID = BenchPanel::BenchTeam(); // carrera desde el banco: el club del usuario (puede ser visitante)

  GetGameTask()->GetMatch()->Pause(true);

  // como la pausa del FIFA: fondo atenuado, panel al centro con el marcador y "Reanudar" primero
  int px, py, pw, ph;
  windowManager->GetCoordinates(0, 0, 100, 100, px, py, pw, ph);
  float side = px * 100.0f / std::max(pw, 1);
  UiStyle::Image(windowManager, this, "ingame_dim", -side, 0, 100 + side * 2, 100, "media/menu/ui/dim.png");
  UiStyle::Panel(windowManager, this, "ingame_panel", 31, 10, 38, 80);
  // con dos jugadores, de quién es la pausa: los cambios y las tácticas son de ese equipo
  bool twoPlayers = false;
  for (const SideSelection &s : GetMenuTask()->GetControllerSetup()) twoPlayers |= s.side != 0 && (s.side > 0 ? 1 : 0) != teamID;
  std::string pauseTitle = Tr("Pausa", "Paused");
  if (twoPlayers && !MatchBridge::Active()) pauseTitle += "  ·  " + GetGameTask()->GetMatch()->GetTeam(teamID)->GetTeamData()->GetShortName();
  Gui2Caption *title = UiStyle::Text(windowManager, this, "ingame_title", 0, 13, 5, pauseTitle, UiStyle::GOLD);
  title->SetPosition(50 - title->GetTextWidthPercent() * 0.5f, 13);
  Match *match = GetGameTask()->GetMatch();
  std::string score = match->GetTeam(0)->GetTeamData()->GetShortName() + "  " + int_to_str(match->GetScore(0)) + " - " + int_to_str(match->GetScore(1)) + "  " + match->GetTeam(1)->GetTeamData()->GetShortName();
  Gui2Caption *scoreLine = UiStyle::Text(windowManager, this, "ingame_score", 0, 19.5, 3.4, score);
  scoreLine->SetPosition(50 - scoreLine->GetTextWidthPercent() * 0.5f, 19.5);
  { // datos del partido, como en la pausa del FIFA/PES: posesión y tiros
    float p0 = match->GetMatchData()->GetPossessionTime_ms(0), p1 = match->GetMatchData()->GetPossessionTime_ms(1);
    int pos0 = p0 + p1 > 0 ? int(round(p0 / (p0 + p1) * 100)) : 50;
    std::string stats = Tr("Posesión ", "Possession ") + int_to_str(pos0) + "% - " + int_to_str(100 - pos0) + "%    " + Tr("Tiros ", "Shots ") +
                        int_to_str(match->GetMatchData()->GetShots(0)) + " - " + int_to_str(match->GetMatchData()->GetShots(1));
    Gui2Caption *statsLine = UiStyle::Text(windowManager, this, "ingame_stats", 0, 23.6, 2.2, stats, UiStyle::MUTED);
    statsLine->SetPosition(50 - statsLine->GetTextWidthPercent() * 0.5f, 23.6);
  }

  Gui2Button *buttonResume = new Gui2Button(windowManager, "button_resume", 0, 0, 32, 4.2, Tr("Reanudar partido", "Resume match"));
  buttonResume->sig_OnClick.connect(boost::bind(&IngamePage::Resume, this));
  // un solo botón para la táctica, la formación y los cambios (dos pestañas adentro); en todos los modos, también en Ser Leyenda
  Gui2Button *buttonGamePlan = new Gui2Button(windowManager, "button_gameplan", 0, 0, 32, 4.2, Tr("Táctica y cambios", "Tactics and subs"));
  Gui2Button *buttonCameraSettings = new Gui2Button(windowManager, "button_camerasettings", 0, 0, 32, 4.2, Tr("Cámara", "Camera settings"));
  Gui2Button *buttonSystemSettings = new Gui2Button(windowManager, "button_systemsettings", 0, 0, 32, 4.2, Tr("Ajustes", "Settings"));
  Gui2Button *buttonReplay = new Gui2Button(windowManager, "button_replay", 0, 0, 32, 4.2, Tr("Repetición", "Replay"));
  Gui2Button *buttonPreQuit = new Gui2Button(windowManager, "button_quit", 0, 0, 32, 4.2, Tr("Abandonar partido", "Forfeit match"));

  buttonGamePlan->sig_OnClick.connect(boost::bind(&IngamePage::GoGamePlan, this));
  buttonCameraSettings->sig_OnClick.connect(boost::bind(&IngamePage::GoCameraSettings, this));
  buttonSystemSettings->sig_OnClick.connect(boost::bind(&IngamePage::GoSystemSettings, this));
  buttonReplay->sig_OnClick.connect(boost::bind(&IngamePage::GoReplay, this));
  buttonPreQuit->sig_OnClick.connect(boost::bind(&IngamePage::GoPreQuit, this));


  Gui2Grid *grid = new Gui2Grid(windowManager, "grid", 34, 28, 32, 60);

  // sin "Opciones visuales" (cambiar la camiseta en pleno partido): la equipación se elige antes, en Opciones del partido
  // Ser Leyenda: el control no pasa a otro lado ni a la CPU
  bool legend = Legend::MatchPending();
  std::vector<Gui2Button*> order = { buttonResume };
  if (!legend) order.push_back(buttonGamePlan); // Ser Leyenda: sos jugador, no DT: sin táctica ni cambios
  order.push_back(buttonReplay);
  order.push_back(buttonCameraSettings);
  if (!legend) {
    Gui2Button *buttonControllerSelect = new Gui2Button(windowManager, "button_controllerselect", 0, 0, 32, 4.2, Tr("Elegir controles", "Controller select"));
    buttonControllerSelect->sig_OnClick.connect(boost::bind(&IngamePage::GoControllerSelect, this));
    order.push_back(buttonControllerSelect);
  }
  order.push_back(buttonSystemSettings);
  order.push_back(buttonPreQuit);
  for (size_t i = 0; i < order.size(); i++) grid->AddView(order[i], i, 0);

  grid->UpdateLayout(0.5);

  this->AddView(grid);
  grid->Show();

  buttonResume->SetFocus();

  this->Show();
}

IngamePage::~IngamePage() {
}

void IngamePage::Resume() {
  GetMenuTask()->ReleaseAllButtons();
  GetGameTask()->GetMatch()->Pause(false);
  GoBack();
}

void IngamePage::GoGamePlan() {
  Properties properties;
  properties.Set("teamID", teamID);
  CreatePage(e_PageID_MatchTactics, properties); // la vista simple de Final; la de GF (deslizadores) queda sin usar
}


void IngamePage::GoControllerSelect() {
  Properties properties;
  properties.SetBool("isInGame", true);
  CreatePage(e_PageID_ControllerSelect, properties);
}

void IngamePage::GoCameraSettings() {
  CreatePage(e_PageID_Camera);
}

void IngamePage::GoSystemSettings() {
  CreatePage(e_PageID_Settings);
}

void IngamePage::GoReplay() {
  CreatePage(e_PageID_Replay);
}

void IngamePage::GoPreQuit() {
  CreatePage(e_PageID_PreQuit);
}


void IngamePage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape()) {
    GetMenuTask()->ReleaseAllButtons();
    GetGameTask()->GetMatch()->Pause(false);
  }
  Gui2Page::ProcessWindowingEvent(event);
}



PreQuitPage::PreQuitPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Gui2Root *root = windowManager->GetRoot();
  // como la pausa: panel, título dorado centrado y la pregunta debajo
  float sx, sw;
  UiStyle::ScreenSpan(windowManager, sx, sw);
  UiStyle::Image(windowManager, this, "prequit_dim", sx, 0, sw, 100, "media/menu/ui/dim.png"); // el partido atenuado detrás, como en la pausa
  UiStyle::Panel(windowManager, this, "prequit_panel", 31, 33, 38, 32);
  UiStyle::Centered(windowManager, this, "prequit_title", 50, 36, 5, Tr("Abandonar partido", "Forfeit match"), 34, UiStyle::GOLD);
  UiStyle::Centered(windowManager, this, "caption_prequit_info", 50, 42.5f, 2.4f, Tr("¿Seguro que querés abandonar el partido?", "Are you sure you want to forfeit?"), 34, UiStyle::MUTED);
  Gui2Button *okButton = new Gui2Button(windowManager, "button_prequit_ok", 10, 0, 30, 4.2f, Tr("Sí, abandonar", "OK, forfeit"));
  Gui2Button *cancelButton = new Gui2Button(windowManager, "button_prequit_cancel", 10, 0, 30, 4.2f, Tr("Seguir jugando", "Continue match"));
  okButton->sig_OnClick.connect(boost::bind(&PreQuitPage::GoMenu, this));
  cancelButton->sig_OnClick.connect(boost::bind(&PreQuitPage::GoBack, this));

  Gui2Grid *grid = new Gui2Grid(windowManager, "grid_prequit", 35, 47, 30, 15);

  grid->AddView(cancelButton, 0, 0);
  grid->AddView(okButton, 1, 0);

  grid->UpdateLayout(0.5);

  this->AddView(grid);
  grid->Show();

  cancelButton->SetFocus();

  this->Show();
}

PreQuitPage::~PreQuitPage() {
}

void PreQuitPage::GoMenu() {
  this->Exit();
  GetMenuTask()->SetMenuAction(e_MenuAction_Menu);
  delete this;
}
