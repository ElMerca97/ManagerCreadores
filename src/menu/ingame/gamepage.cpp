// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "gamepage.hpp"
#include "../../lang.hpp"

#include "../pagefactory.hpp"
#include "../matchbridge.hpp"
#include "../career.hpp"
#include "../legend.hpp"
#include "../gameplan.hpp"

#include "main.hpp"

#include "replaymenu.hpp"
#include "phasemenu.hpp"
#include "gameover.hpp"

#include "../../onthepitch/match.hpp"
#include "../../onthepitch/cinematic.hpp"

using namespace blunted;

GamePage::GamePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData), match(0), bench(0) {

  Gui2Caption *betaSign = new Gui2Caption(windowManager, "caption_betasign", 0, 0, 0, 2, Tr("ManagerCreadores - basado en Gameplay Football", "ManagerCreadores - based on Gameplay Football"));
  betaSign->SetColor(Vector3(180, 180, 180));
  betaSign->SetTransparency(0.3f);
  this->AddView(betaSign);
  float w = betaSign->GetTextWidthPercent();
  betaSign->SetPosition(50 - w * 0.5f, 97.0f);
  betaSign->Show();
  if (Cinematic::Enabled()) betaSign->Hide(); // el video de presentación va limpio

  this->Show();

  this->SetFocus();
}

GamePage::~GamePage() {

  // todonow: only when connected in the first place?
  // problem is, this function may be called outside of gametask's or match's lifetime.

  if (match) {
    //GetGameTask()->matchLifetimeMutex.lock();
    //if (GetGameTask()->GetMatch() != 0) {

      if (Verbose()) printf("disconnecting signals\n");

      match->sig_OnMatchPhaseChange.disconnect(boost::bind(&GamePage::GoMatchPhasePage, this));
      match->sig_OnShortReplayMoment.disconnect(boost::bind(&GamePage::GoShortReplayPage, this));
      match->sig_OnExtendedReplayMoment.disconnect(boost::bind(&GamePage::GoExtendedReplayPage, this));
      match->sig_OnGameOver.disconnect(boost::bind(&GamePage::GoGameOverPage, this));

    //}
    //GetGameTask()->matchLifetimeMutex.unlock();
  }

}

bool forceHalftimePage = false; // orden "entretiempo" del modo guion (menutask.cpp): abre el menú aunque juegue la CPU

void GamePage::Process() {

  if (match && forceHalftimePage) {
    forceHalftimePage = false;
    Properties properties;
    properties.Set("nextphase", (int)e_MatchPhase_2ndHalf);
    CreatePage((int)e_PageID_MatchPhase, properties);
    return;
  }

  if (Cinematic::TakeTourOver()) { // recorrido del estadio: se sale como al abandonar (ingame.cpp), cerrando esta página y su panel
    this->Exit();
    GetMenuTask()->SetMenuAction(e_MenuAction_Menu);
    delete this;
    return;
  }

  if (!match) {
    GetGameTask()->matchLifetimeMutex.lock();
    if (GetGameTask()->GetMatch() != 0) {

      match = GetGameTask()->GetMatch();

      if (Verbose()) printf("connecting signals\n");

      match->sig_OnMatchPhaseChange.connect(boost::bind(&GamePage::GoMatchPhasePage, this));
      match->sig_OnShortReplayMoment.connect(boost::bind(&GamePage::GoShortReplayPage, this));
      match->sig_OnExtendedReplayMoment.connect(boost::bind(&GamePage::GoExtendedReplayPage, this));
      match->sig_OnGameOver.connect(boost::bind(&GamePage::GoGameOverPage, this));

    }
    GetGameTask()->matchLifetimeMutex.unlock();
  }

  if (match && !bench && !Cinematic::Enabled() && !Cinematic::Touring()) {
    int team = BenchPanel::BenchTeam();
    if (team >= 0) {
      bench = new BenchPanel(windowManager, match, team);
      this->AddView(bench);
    }
  }

  if (match && !Cinematic::Enabled() && !Cinematic::Touring()) MatchCoachTick(match);
  if (match && !bench && Legend::MatchPending()) MatchRatingsTick(match); // sin panel del banco: la nota de la leyenda se cuenta igual

  Gui2Page::Process();
}

void GamePage::GoShortReplayPage() {
  // todo
  CreatePage((int)e_PageID_Replay);
}

void GamePage::GoExtendedReplayPage() {

  this->Exit();

  Properties properties;
  ReplayPage *replayPage = static_cast<ReplayPage*>(windowManager->GetPageFactory()->CreatePage((int)e_PageID_Replay, properties, 0));

  // todo: use properties instead?
  int replayHistoryOffset_ms = match->GetReplaySize_ms();
  bool stayInReplay = true;
  replayPage->Autorun(replayHistoryOffset_ms, stayInReplay);

  delete this;
}

void GamePage::GoMatchPhasePage() {

  // mirando desde el banco nadie toca "empezar segundo tiempo": el partido sigue solo
  if (MatchBridge::Active() && !MatchBridge::UserControls()) return;
  { // carrera dirigida desde el banco o partido CPU contra CPU: tampoco hay a quién esperar
    bool controlled = false;
    for (const SideSelection &side : GetMenuTask()->GetControllerSetup()) controlled |= side.side != 0;
    if (!controlled) return;
  }

  e_MatchPhase nextPhase = match->GetMatchPhase();

  Properties properties;
  properties.Set("nextphase", (int)nextPhase);
  CreatePage((int)e_PageID_MatchPhase, properties);

}

void GamePage::GoGameOverPage() {
  CreatePage((int)e_PageID_GameOver);
}

void GamePage::OnCreatedMatch() {
}

void GamePage::ProcessWindowingEvent(WindowingEvent *event) {
  if (Verbose()) if (event->IsEscape()) printf("escape!\n");
  event->Ignore();
}

void GamePage::ProcessKeyboardEvent(KeyboardEvent *event) {

  if (Cinematic::Touring() && (event->GetKeyOnce(SDLK_ESCAPE) || event->GetKeyOnce(SDLK_RETURN))) { Cinematic::EndTour(); return; } // recorrido del estadio: volver

  if (event->GetKeyOnce(SDLK_ESCAPE)) {

    // check which team the keyboard belongs to
    int controllerID = 0;
    const std::vector<IHIDevice*> &controllers = GetControllers();
    for (unsigned int c = 0; c < controllers.size(); c++) {
      if (controllers.at(c)->GetDeviceType() == e_HIDeviceType_Keyboard) {
        controllerID = c;
        break;
      }
    }

    if (Verbose()) printf("controller index %i (keyboard) pressed start\n", controllerID);

    int teamID = 0;
    const std::vector<SideSelection> sides = GetMenuTask()->GetControllerSetup();
    for (unsigned int s = 0; s < sides.size(); s++) {
      if (sides.at(s).controllerID == (signed int)controllerID) {
        teamID = int(round(sides.at(s).side * 0.5 + 0.5));
        break;
      }
    }

    if (Verbose()) printf ("team belonging to this controller seems to be %i\n", teamID);

    Properties properties;
    properties.Set("teamID", teamID);
    CreatePage((int)e_PageID_Ingame, properties);
    return;
  }

  event->Ignore();
}

void GamePage::ProcessJoystickEvent(JoystickEvent *event) {

  // oof, the problem is that we are using a GUI joystick event to find out what ingame HID controller pressed <start>.
  // I think we need a new system in which the game doesn't use its own input system, but uses the GUI one.
  // for now, this hax will have to do

  const std::vector<IHIDevice*> &controllers = GetControllers();
  for (unsigned int c = 0; c < controllers.size(); c++) {

    if (controllers.at(c)->GetDeviceType() == e_HIDeviceType_Gamepad) {
      HIDGamepad *gamepad = static_cast<HIDGamepad*>(controllers.at(c));
      int joyID = gamepad->GetGamepadID(); // these should be the same IDs the GUI system uses as joyID

      if (event->GetButton(joyID, gamepad->GetControllerMapping(gamepad->GetFunctionMapping(e_ButtonFunction_Start)))) {

        if (Verbose()) printf("controller index %i, gamepad/joy ID %i pressed start\n", c, joyID);

        // check which team this controller belongs to
        int teamID = 0;
        const std::vector<SideSelection> sides = GetMenuTask()->GetControllerSetup();
        for (unsigned int s = 0; s < sides.size(); s++) {
          if (sides.at(s).controllerID == (signed int)c) {
            teamID = int(round(sides.at(s).side * 0.5 + 0.5));
            break;
          }
        }

        if (Verbose()) printf ("team belonging to this controller seems to be %i\n", teamID);

        Properties properties;
        properties.Set("teamID", teamID);
        CreatePage((int)e_PageID_Ingame, properties);
        return;
      }

    }

  }

  event->Ignore();
}
