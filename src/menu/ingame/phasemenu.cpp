// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "phasemenu.hpp"
#include "../../lang.hpp"

#include "main.hpp"

#include "../gameplan.hpp"
#include "../pagefactory.hpp"
#include "../matchbridge.hpp"

using namespace blunted;

MatchPhasePage::MatchPhasePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  GetGameTask()->GetMatch()->Pause(true);

  nextPhase = (e_MatchPhase)pageData.properties->GetInt("nextphase");

  std::string phaseName;
  if (nextPhase == e_MatchPhase_2ndHalf) phaseName = Tr("segundo tiempo", "second half");
  else if (nextPhase == e_MatchPhase_1stExtraTime) phaseName = Tr("1.ª parte de la prórroga", "1st extra time");
  else if (nextPhase == e_MatchPhase_2ndExtraTime) phaseName = Tr("2.ª parte de la prórroga", "2nd extra time");
  else if (nextPhase == e_MatchPhase_Penalties) phaseName = Tr("penales", "penalties");

  buttonNext = new Gui2Button(windowManager, "button_next", 0, 0, 30, 3, Tr("empezar ", "begin ") + phaseName);
  // como el descanso de Final: cambios y tácticas antes de seguir
  Gui2Button *button1 = new Gui2Button(windowManager, "button1", 0, 0, 30, 3, Tr("tácticas", "tactics"));
  Gui2Button *button2 = new Gui2Button(windowManager, "button2", 0, 0, 30, 3, Tr("cambios", "substitutions"));

  buttonNext->sig_OnClick.connect(boost::bind(&MatchPhasePage::ContinueGame, this));
  button1->sig_OnClick.connect(boost::bind(&MatchPhasePage::GoGamePlan, this));
  button2->sig_OnClick.connect(boost::bind(&MatchPhasePage::GoSubstitutions, this));

  grid = new Gui2Grid(windowManager, "grid", 10, 10, 80, 80);

  grid->AddView(buttonNext, 0, 0);
  grid->AddView(button1, 1, 0);
  grid->AddView(button2, 2, 0);

  grid->UpdateLayout(0.5);

  this->AddView(grid);
  grid->Show();

  buttonNext->SetFocus();

  // descanso como en el FIFA/PES: resultado, posesión y tiros del primer tiempo
  if (nextPhase == e_MatchPhase_2ndHalf) {
    Match *match = GetGameTask()->GetMatch();
    float p0 = match->GetMatchData()->GetPossessionTime_ms(0), p1 = match->GetMatchData()->GetPossessionTime_ms(1);
    int pos0 = p0 + p1 > 0 ? int(round(p0 / (p0 + p1) * 100)) : 50;
    const std::string lines[3] = {
      match->GetTeam(0)->GetTeamData()->GetName() + "  " + int_to_str(match->GetMatchData()->GetGoalCount(0)) + " - " + int_to_str(match->GetMatchData()->GetGoalCount(1)) + "  " + match->GetTeam(1)->GetTeamData()->GetName(),
      Tr("Posesión  ", "Possession  ") + int_to_str(pos0) + "% - " + int_to_str(100 - pos0) + "%",
      Tr("Tiros  ", "Shots  ") + int_to_str(match->GetMatchData()->GetShots(0)) + " - " + int_to_str(match->GetMatchData()->GetShots(1)) };
    Gui2Image *bg = new Gui2Image(windowManager, "phase_stats_bg", 15, 27, 70, 17);
    this->AddView(bg);
    bg->LoadImage("media/menu/backgrounds/black.png");
    bg->Show();
    for (int i = 0; i < 3; i++) {
      Gui2Caption *c = new Gui2Caption(windowManager, "phase_stats" + int_to_str(i), 0, 0, 68, 3, lines[i]);
      c->SetPosition(50 - c->GetTextWidthPercent() / 2, 28.5f + i * 4.6f);
      if (i == 0) c->SetColor(Vector3(240, 205, 114));
      this->AddView(c);
      c->Show();
    }
  }

  this->Show();
}

MatchPhasePage::~MatchPhasePage() {
}

void MatchPhasePage::GoGamePlan() {

  Properties properties;
  properties.Set("teamID", MatchBridge::UserTeam());
  CreatePage(e_PageID_MatchTactics, properties);
}

void MatchPhasePage::GoSubstitutions() {
  Properties properties;
  properties.Set("teamID", MatchBridge::UserTeam());
  CreatePage(e_PageID_MatchSubs, properties);
}

void MatchPhasePage::ContinueGame() {
  GetMenuTask()->ReleaseAllButtons();
  GetGameTask()->GetMatch()->Pause(false);
  GoBack(); // back to gamepage
}

void MatchPhasePage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape()) {
    ContinueGame();
    event->Ignore();
  } else {
    Gui2Page::ProcessWindowingEvent(event);
  }
}
