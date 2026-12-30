// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "pagefactory.hpp"

#include "mainmenu.hpp"
#include "credits.hpp"
#include "settings.hpp"
#include "controllerselect.hpp"
#include "startmatch/teamselect.hpp"
#include "startmatch/matchoptions.hpp"
#include "startmatch/loadingmatch.hpp"
#include "ingame/gamepage.hpp"
#include "ingame/phasemenu.hpp"
#include "ingame/gameover.hpp"
#include "ingame/ingame.hpp"
#include "ingame/replaymenu.hpp"
#include "gameplan.hpp"
#include "cameramenu.hpp"
#include "league/league.hpp"
#include "league/league_calendar.hpp"
#include "league/league_forward.hpp"
#include "league/league_inbox.hpp"
#include "league/league_management.hpp"
#include "league/league_standings.hpp"
#include "league/league_system.hpp"
#include "league/league_team.hpp"
#include "careerpages.hpp"
#include "torneopages.hpp"
#include "editor.hpp"

#include "../main.hpp"
#include "legendpages.hpp"
#include "ciudadpages.hpp"
#include "utils/gui2/widgets/image.hpp"
#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "uistyle.hpp"
#include "../lang.hpp"

namespace {

  // estilo del inicio en las pantallas sueltas (opciones, controles, cámara...): las que no traen ningún panel ni imagen
  // reciben el panel azul de las demás (media/menu/backgrounds/black.png) detrás de su contenido, y el título en dorado
  class BackPanel : public Gui2Image {
    public:
      BackPanel(Gui2WindowManager *wm, const std::string &name, float x, float y, float w, float h) : Gui2Image(wm, name, x, y, w, h) {}
      virtual void SetZPriority(int prio) { Gui2Image::SetZPriority(prio - 1); } // detrás de lo que ya tiene la página
  };

  // la barra de título, la de ayudas y el logo (UiStyle::Title / Hints) son de la pantalla, no del contenido
  bool IsChrome(Gui2View *v) {
    float w, h;
    v->GetSize(w, h);
    const std::string &n = v->GetName();
    return w >= 99 || (n.size() > 5 && n.compare(n.size() - 5, 5, "_logo") == 0);
  }

  bool HasImage(Gui2View *v) {
    if (dynamic_cast<Gui2Image*>(v)) return true;
    for (Gui2View *c : v->GetChildren()) if (!IsChrome(c) && HasImage(c)) return true;
    return false;
  }

  void Bounds(Gui2View *v, float &x0, float &y0, float &x1, float &y1) {
    for (Gui2View *c : v->GetChildren()) {
      if (IsChrome(c)) continue;
      if (!dynamic_cast<Gui2Button*>(c) && !c->GetChildren().empty()) { Bounds(c, x0, y0, x1, y1); continue; } // rejillas: lo de adentro
      float x, y, w, h;
      c->GetDerivedPosition(x, y);
      c->GetSize(w, h);
      x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x + w); y1 = std::max(y1, y + h);
    }
  }

  void AutoPanel(Gui2WindowManager *wm, Gui2Page *page) {
    if (HasImage(page)) return;
    float x0 = 1000, y0 = 1000, x1 = -1000, y1 = -1000;
    Bounds(page, x0, y0, x1, y1);
    if (x1 <= x0) return;
    Gui2Caption *title = 0; // el de más arriba, directo en la página
    float titleY = 1000;
    for (Gui2View *c : page->GetChildren()) {
      Gui2Caption *cap = dynamic_cast<Gui2Caption*>(c);
      float x, y;
      if (cap) { cap->GetPosition(x, y); if (y < titleY) { titleY = y; title = cap; } }
    }
    if (title) { title->SetColor(Vector3(212, 167, 58)); title->Redraw(); }
    float mx = 2.5f, my = 2.5f * wm->GetAspectRatio();
    float px = std::max(0.5f, x0 - mx), py = std::max(0.5f, y0 - my);
    BackPanel *panel = new BackPanel(wm, page->GetName() + "_panel", px, py, std::min(99.5f, x1 + mx) - px, std::min(99.5f, y1 + my) - py);
    page->AddView(panel);
    panel->LoadImage("media/menu/backgrounds/black.png");
    panel->Show();
  }

  bool EndsWith(const std::string &s, const std::string &tail) { return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0; }

  // Carrera, Ser Leyenda y Ajustes, como las del partido amistoso: barra de título con la sección (si la pantalla no tiene
  // su propio título arriba) y barra de ayudas con las teclas (si no trae la suya)
  void AddChrome(Gui2WindowManager *wm, Gui2Page *page, int id) {
    std::string section;
    if (id >= e_PageID_Career_Start && id <= e_PageID_Career_Stadium) section = Tr("Modo carrera", "Career mode");
    else if ((id >= e_PageID_Legend_Start && id <= e_PageID_Legend_Table) || id == e_PageID_Legend_Training || id == e_PageID_Legend_Skills) section = Tr("Ser Leyenda", "Become a Legend");
    else if (id == e_PageID_Settings || (id >= e_PageID_Gameplay && id <= e_PageID_Audio) || id == e_PageID_Language || id == e_PageID_ControlsList) section = Tr("Ajustes", "Settings");
    else if (id >= e_PageID_Editor && id <= e_PageID_EditorPlayer) section = Tr("Equipos", "Teams");
    if (section.empty()) return;
    bool band = false, hints = false, topText = false;
    for (Gui2View *c : page->GetChildren()) {
      float x, y, w, h;
      c->GetPosition(x, y);
      c->GetSize(w, h);
      if (EndsWith(c->GetName(), "_band")) band = true;
      if (w >= 99 && y >= 90 && !dynamic_cast<Gui2Image*>(c)) hints = true;
      if (dynamic_cast<Gui2Caption*>(c) && y <= 8) topText = true;
    }
    std::string name = page->GetName() + "_chrome";
    if (!band) { if (topText) UiStyle::Header(wm, page, name, 11.8f, false); /* su título va a lo ancho: sin logo, que lo tapaba */ else UiStyle::Title(wm, page, name, 8, 5, section); }
    if (!hints) UiStyle::Hints(wm, page, name + "_help", id == e_PageID_Gameplay ? Tr("Arriba / abajo: elegir  ·  Izquierda / derecha: ajustar  ·  Esc: volver", "Up / down: select  ·  Left / right: adjust  ·  Esc: back")
                                                                              : Tr("Flechas: moverse  ·  Enter: elegir  ·  Esc: volver", "Arrows: move  ·  Enter: select  ·  Esc: back"));
  }

}

Gui2Page *PageFactory::CreatePage(const Gui2PageData &pageData) {

  Gui2Page *page = 0;

  if (GetGameTask()->GetMenuScene()) {
    GetGameTask()->GetMenuScene()->RandomizeTargetLocation();
  }

  switch (pageData.pageID) {

    case e_PageID_MainMenu:
      page = new MainMenuPage(windowManager, pageData);
      break;
    case e_PageID_Career_Choice: page = new CareerChoicePage(windowManager, pageData); break;

    case e_PageID_Game:
      page = new GamePage(windowManager, pageData);
      break;

    case e_PageID_Intro:
      page = new IntroPage(windowManager, pageData);
      break;

    case e_PageID_Outro:
      page = new OutroPage(windowManager, pageData);
      break;

    case e_PageID_Credits:
      page = new CreditsPage(windowManager, pageData);
      break;

    case e_PageID_Settings:
      page = new SettingsPage(windowManager, pageData);
      break;

    case e_PageID_ControllerSelect:
      page = new ControllerSelectPage(windowManager, pageData);
      break;

    case e_PageID_TeamSelect:
      page = new TeamSelectPage(windowManager, pageData);
      break;

    case e_PageID_MatchOptions:
      page = new MatchOptionsPage(windowManager, pageData);
      break;

    case e_PageID_LoadingMatch:
      page = new LoadingMatchPage(windowManager, pageData);
      break;

    case e_PageID_MatchPhase:
      page = new MatchPhasePage(windowManager, pageData);
      break;

    case e_PageID_GameOver:
      page = new GameOverPage(windowManager, pageData);
      break;

    case e_PageID_Ingame:
      page = new IngamePage(windowManager, pageData);
      break;

    case e_PageID_PreQuit:
      page = new PreQuitPage(windowManager, pageData);
      break;

    case e_PageID_GamePlan:
      page = new GamePlanPage(windowManager, pageData);
      break;

    case e_PageID_Replay:
      page = new ReplayPage(windowManager, pageData);
      break;

    case e_PageID_Camera:
      page = new CameraPage(windowManager, pageData);
      break;

    case e_PageID_Gameplay:
      page = new GameplayPage(windowManager, pageData);
      break;

    case e_PageID_Controller:
      page = new ControllerPage(windowManager, pageData);
      break;

    case e_PageID_Keyboard:
      page = new KeyboardPage(windowManager, pageData);
      break;

    case e_PageID_Gamepads:
      page = new GamepadsPage(windowManager, pageData);
      break;

    case e_PageID_ControlsList:
      page = new ControlsListPage(windowManager, pageData);
      break;

    case e_PageID_GamepadSetup:
      page = new GamepadSetupPage(windowManager, pageData);
      break;

    case e_PageID_GamepadCalibration:
      page = new GamepadCalibrationPage(windowManager, pageData);
      break;

    case e_PageID_GamepadMapping:
      page = new GamepadMappingPage(windowManager, pageData);
      break;

    case e_PageID_GamepadFunction:
      page = new GamepadFunctionPage(windowManager, pageData);
      break;

    case e_PageID_Graphics:
      page = new GraphicsPage(windowManager, pageData);
      break;

    case e_PageID_Audio:
      page = new AudioPage(windowManager, pageData);
      break;


    // league mode

    case e_PageID_League_Start:
      page = new LeagueStartPage(windowManager, pageData);
      break;

    case e_PageID_League_Start_Load:
      page = new LeagueStartLoadPage(windowManager, pageData);
      break;

    case e_PageID_League_Start_New:
      page = new LeagueStartNewPage(windowManager, pageData);
      break;

    case e_PageID_League:
      page = new LeaguePage(windowManager, pageData);
      break;

    case e_PageID_League_Forward:
      page = new LeagueForwardPage(windowManager, pageData);
      break;

    case e_PageID_League_Inbox:
      page = new LeagueInboxPage(windowManager, pageData);
      break;

    case e_PageID_League_Team:
      page = new LeagueTeamPage(windowManager, pageData);
      break;

    case e_PageID_League_Team_Formation:
      page = new LeagueTeamFormationPage(windowManager, pageData);
      break;

    case e_PageID_League_Team_PlayerSelection:
      page = new LeagueTeamPlayerSelectionPage(windowManager, pageData);
      break;

    case e_PageID_League_Team_Tactics:
      page = new LeagueTeamTacticsPage(windowManager, pageData);
      break;

    case e_PageID_League_Team_PlayerOverview:
      page = new LeagueTeamPlayerOverviewPage(windowManager, pageData);
      break;

    case e_PageID_League_Team_PlayerDevelopment:
      page = new LeagueTeamPlayerDevelopmentPage(windowManager, pageData);
      break;

    case e_PageID_League_Team_Setup:
      page = new LeagueTeamSetupPage(windowManager, pageData);
      break;

    case e_PageID_League_Calendar:
      page = new LeagueCalendarPage(windowManager, pageData);
      break;

    case e_PageID_League_Standings:
      page = new LeagueStandingsPage(windowManager, pageData);
      break;

    case e_PageID_League_Standings_League:
      page = new LeagueStandingsLeaguePage(windowManager, pageData);
      break;

    case e_PageID_League_Standings_League_Table:
      page = new LeagueStandingsLeagueTablePage(windowManager, pageData);
      break;

    case e_PageID_League_Standings_League_Stats:
      page = new LeagueStandingsLeagueStatsPage(windowManager, pageData);
      break;

    case e_PageID_League_Standings_NCup:
      page = new LeagueStandingsNCupPage(windowManager, pageData);
      break;

    case e_PageID_League_Standings_NCup_Tree:
      page = new LeagueStandingsNCupTreePage(windowManager, pageData);
      break;

    case e_PageID_League_Standings_NCup_Stats:
      page = new LeagueStandingsNCupStatsPage(windowManager, pageData);
      break;

    case e_PageID_League_Standings_ICup1:
      page = new LeagueStandingsICup1Page(windowManager, pageData);
      break;

    case e_PageID_League_Standings_ICup1_GroupTable:
      page = new LeagueStandingsICup1GroupTablePage(windowManager, pageData);
      break;

    case e_PageID_League_Standings_ICup1_Tree:
      page = new LeagueStandingsICup1TreePage(windowManager, pageData);
      break;

    case e_PageID_League_Standings_ICup1_Stats:
      page = new LeagueStandingsICup1StatsPage(windowManager, pageData);
      break;

    case e_PageID_League_Standings_ICup2:
      page = new LeagueStandingsICup2Page(windowManager, pageData);
      break;

    case e_PageID_League_Standings_ICup2_GroupTable:
      page = new LeagueStandingsICup2GroupTablePage(windowManager, pageData);
      break;

    case e_PageID_League_Standings_ICup2_Tree:
      page = new LeagueStandingsICup2TreePage(windowManager, pageData);
      break;

    case e_PageID_League_Standings_ICup2_Stats:
      page = new LeagueStandingsICup2StatsPage(windowManager, pageData);
      break;

    case e_PageID_League_Management:
      page = new LeagueManagementPage(windowManager, pageData);
      break;

    case e_PageID_League_Management_Contracts:
      page = new LeagueManagementContractsPage(windowManager, pageData);
      break;

    case e_PageID_League_Management_Transfers:
      page = new LeagueManagementTransfersPage(windowManager, pageData);
      break;

    case e_PageID_League_System:
      page = new LeagueSystemPage(windowManager, pageData);
      break;

    case e_PageID_League_System_Save:
      page = new LeagueSystemSavePage(windowManager, pageData);
      break;

    case e_PageID_Career_Start: page = new CareerStartPage(windowManager, pageData); break;
    case e_PageID_Career_New: page = new CareerNewPage(windowManager, pageData); break;
    case e_PageID_Career: page = new CareerPage(windowManager, pageData); break;
    case e_PageID_Career_Table: page = new CareerTablePage(windowManager, pageData); break;
    case e_PageID_Career_Squad: page = new CareerSquadPage(windowManager, pageData); break;
    case e_PageID_Career_Training: page = new CareerTrainingPage(windowManager, pageData); break;
    case e_PageID_Career_Trophies: page = new CareerTrophiesPage(windowManager, pageData); break;
    case e_PageID_Career_Stats: page = new CareerStatsPage(windowManager, pageData); break;
    case e_PageID_Career_Stadium: page = new CareerStadiumPage(windowManager, pageData); break;
    case e_PageID_Career_Manager: page = new ManagerPage(windowManager, pageData); break;
    case e_PageID_Legend_Start: page = new LegendStartPage(windowManager, pageData); break;
    case e_PageID_Legend_New: page = new LegendNewPage(windowManager, pageData); break;
    case e_PageID_Legend: page = new LegendPage(windowManager, pageData); break;
    case e_PageID_Legend_Table: page = new LegendTablePage(windowManager, pageData); break;
    case e_PageID_Legend_Training: page = new LegendTrainingPage(windowManager, pageData); break;
    case e_PageID_Legend_Skills: page = new LegendSkillsPage(windowManager, pageData); break;
    case e_PageID_Ciudad: page = new CiudadPage(windowManager, pageData); break;
    case e_PageID_Ciudad_Mapa: page = new CiudadMapaPage(windowManager, pageData); break;
    case e_PageID_Ciudad_Lugar: page = new CiudadLugarPage(windowManager, pageData); break;
    case e_PageID_Torneo_Start: page = new TorneoStartPage(windowManager, pageData); break;
    case e_PageID_Torneo_New: page = new TorneoNewPage(windowManager, pageData); break;
    case e_PageID_Torneo_Pick: page = new TorneoPickPage(windowManager, pageData); break;
    case e_PageID_Torneo_Create: page = new TorneoCreatePage(windowManager, pageData); break;
    case e_PageID_Torneo_Draw: page = new TorneoDrawPage(windowManager, pageData); break;
    case e_PageID_Torneo: page = new TorneoPage(windowManager, pageData); break;
    case e_PageID_Torneo_Table: page = new TorneoTablePage(windowManager, pageData); break;
    case e_PageID_Torneo_Champion: page = new TorneoChampionPage(windowManager, pageData); break;
    case e_PageID_Language: page = new LanguagePage(windowManager, pageData); break;
    case e_PageID_MatchTactics: page = new MatchTacticsPage(windowManager, pageData); break;
    case e_PageID_MatchSubs: page = new MatchSubsPage(windowManager, pageData); break;
    case e_PageID_Editor: page = new EditorPage(windowManager, pageData); break;
    case e_PageID_EditorTeam: page = new EditorTeamPage(windowManager, pageData); break;
    case e_PageID_EditorPlayer: page = new EditorPlayerPage(windowManager, pageData); break;

    case e_PageID_League_System_Settings:
      page = new LeagueSystemSettingsPage(windowManager, pageData);
      break;


    default:
      page = 0;
      break;

  }

  if (page != 0) {
    switch (pageData.pageID) {
      case e_PageID_Settings: case e_PageID_Gameplay: case e_PageID_Controller: case e_PageID_Keyboard: case e_PageID_Gamepads:
      case e_PageID_GamepadSetup: case e_PageID_GamepadMapping: case e_PageID_GamepadFunction: case e_PageID_Graphics: case e_PageID_Language:
      case e_PageID_ControlsList: case e_PageID_ControllerSelect: case e_PageID_TeamSelect: case e_PageID_MatchOptions: case e_PageID_Camera:
      case e_PageID_MatchPhase: case e_PageID_PreQuit: case e_PageID_Credits:
        AutoPanel(windowManager, page);
        break;
      default: break;
    }
    // fuera del partido, detrás de todo, el fondo de "arena" verde (tools/creadores/menu_fifa.ps1); el inicio, la carga y la intro traen el suyo
    bool ownBackground = pageData.pageID == e_PageID_MainMenu || pageData.pageID == e_PageID_Game || pageData.pageID == e_PageID_Intro ||
                         pageData.pageID == e_PageID_Outro || pageData.pageID == e_PageID_LoadingMatch ||
                         pageData.pageID == e_PageID_Ciudad || pageData.pageID == e_PageID_Ciudad_Lugar; // se ve la calle
    // las que muestran un jugador en 3D (PlayerPreview): la arena es una imagen opaca y lo tapaba; se ve la escena 3D del menú
    bool player3D = pageData.pageID == e_PageID_Legend || pageData.pageID == e_PageID_EditorPlayer || pageData.pageID == e_PageID_Career_Manager;
    if (!ownBackground && !GetGameTask()->GetMatch()) {
      float sx, sw;
      UiStyle::ScreenSpan(windowManager, sx, sw);
      if (!player3D) UiStyle::Backdrop(windowManager, page, page->GetName() + "_arena", sx, 0, sw, 100, "media/menu/backgrounds/arena.jpg", -3);
      AddChrome(windowManager, page, pageData.pageID);
    }
    windowManager->GetPagePath()->Push(pageData);
    windowManager->GetRoot()->AddView(page);
  }

  return page;

}
