// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "gameover.hpp"
#include "../../lang.hpp"

#include "main.hpp"

#include "../pagefactory.hpp"
#include "../career.hpp"
#include "../legend.hpp"
#include "../torneo.hpp"
#include "../gameplan.hpp"
#include "../matchbridge.hpp"
#include "../uistyle.hpp"
#include "phasemenu.hpp"

namespace {
  float shownRating = 6.0f; // la nota que se muestra al final es la que se guarda (después del pitazo la cuenta seguía)
  // el jugador de la leyenda y su equipo (0 local, 1 visitante)
  Player *LegendPlayer(Match *match, int *side = 0) {
    for (int t = 0; t < 2; t++)
      for (Player *p : match->GetTeam(t)->GetAllPlayers())
        if (p->GetPlayerData()->GetDatabaseID() == Legend::PlayerID()) { if (side) *side = t; return p; }
    return 0;
  }
}
#include "../../onthepitch/drill.hpp"

using namespace blunted;

GameOverPage::GameOverPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  match = GetGameTask()->GetMatch();
  match->Pause(true);
  MatchBridge::WriteResult(); // modo partido: el resultado se guarda ya, aunque luego se cierre la ventana

  // como el entretiempo: marcador arriba, estadísticas a la derecha; a la izquierda seguir, goles y la nota de la leyenda
  bool drill = Drill::Active() != Drill::None;
  std::string clock = Tr("Final", "Full time");
  { int hp, ap; if (Shootout::Result(hp, ap)) clock = Tr("Penales ", "Penalties ") + int_to_str(hp) + " - " + int_to_str(ap); }
  if (drill) clock = Tr("Entrenamiento: ", "Training: ") + int_to_str(Drill::Score(match)) + Tr(" de ", " of ") + int_to_str(Drill::Attempts());
  MatchSummary(windowManager, this, match, drill ? Tr("ENTRENAMIENTO", "TRAINING") : match->AbandonedBy() >= 0 ? Tr("PARTIDO SUSPENDIDO", "MATCH ABANDONED") : Tr("FINAL DEL PARTIDO", "FULL TIME"),
               match->AbandonedBy() >= 0 ? match->GetTeam(match->AbandonedBy())->GetTeamData()->GetShortName() + Tr(" SE QUEDÓ SIN JUGADORES", " RAN OUT OF PLAYERS") : clock, Tr("Estadísticas", "Statistics"));

  UiStyle::Panel(windowManager, this, "gameover_panel", 8, 27, 30, 63);
  buttonOkay = new Gui2Button(windowManager, "button_gameover_ok", 10, 30, 26, 4.2f, Tr("Continuar", "Continue"));
  this->AddView(buttonOkay);
  buttonOkay->Show();
  buttonOkay->sig_OnClick.connect(boost::bind(&GameOverPage::GoMainMenu, this));

  float y = 38;
  if (Legend::MatchPending() && LegendPlayer(match)) { // Ser Leyenda: la nota de tu jugador
    char buf[16];
    shownRating = MatchRating(LegendPlayer(match));
    snprintf(buf, sizeof(buf), "%.1f", shownRating);
    UiStyle::Text(windowManager, this, "caption_gameover_legend_l", 10, y, 2.2f, Tr("Tu nota", "Your rating"), UiStyle::MUTED);
    UiStyle::Text(windowManager, this, "caption_gameover_legend", 10, y + 2.6f, 6, buf, UiStyle::GOLD);
    y += 11;
  }

  // goleadores de cada equipo, como en el resumen del FIFA/PES
  const std::vector<std::string> &MatchGoalLog(int team); // onthepitch/match.cpp
  if (!drill) {
    UiStyle::Text(windowManager, this, "caption_gameover_goals", 10, y, 2.2f, Tr("Goles", "Goals"), UiStyle::MUTED);
    y += 3.4f;
    int lines = 0;
    for (int t = 0; t < 2; t++) {
      const std::vector<std::string> &log = MatchGoalLog(t);
      for (size_t i = 0; i < log.size() && y < 86; i++, lines++, y += 3) {
        Gui2Caption *c = UiStyle::Text(windowManager, this, "caption_gameover_goal" + int_to_str(t) + "_" + int_to_str(i), 10, y, 2.3f,
                                       match->GetTeam(t)->GetTeamData()->GetShortName() + "  " + log[i], t == 0 ? UiStyle::GOLD : UiStyle::WHITE);
        c->SetMaxWidth(26);
      }
    }
    if (!lines) UiStyle::Text(windowManager, this, "caption_gameover_nogoals", 10, y, 2.3f, Tr("Sin goles", "No goals"));
  }

  UiStyle::Hints(windowManager, this, "gameover_help", Tr("Enter: continuar", "Enter: continue"));

  buttonOkay->SetFocus();

  this->Show();
}

GameOverPage::~GameOverPage() {
}

void GameOverPage::GoRematch() {
  windowManager->GetPagePath()->Clear();

  GetGameTask()->Action(e_GameTaskMessage_StopMatch);
  GetGameTask()->Action(e_GameTaskMessage_StartMatch);

  this->Exit();
  Properties properties;
  windowManager->GetPageFactory()->CreatePage((int)e_PageID_Game, properties, 0);
  delete this;
}

void GameOverPage::GoMainMenu() {
  // modo carrera: el resultado cuenta para la liga (el equipo 0 es siempre el local)
  if (Drill::Active() != Drill::None) { if (Legend::Training()) Legend::FinishTraining(Drill::Score(match)); else if (Career::IsActive()) Career::FinishDrill(Drill::Score(match)); else Drill::Stop(); }
  if (Legend::MatchPending()) {
    int goals = 0, side = 0;
    Player *legend = LegendPlayer(match, &side);
    if (legend) MatchRating(legend, &goals);
    float rating = legend ? shownRating : 6.0f;
    Legend::FinishMatch(match->GetMatchData()->GetGoalCount(side), match->GetMatchData()->GetGoalCount(1 - side), rating, goals);
  }
  if (Torneo::MatchPending()) Torneo::FinishMatch(match->GetMatchData()->GetGoalCount(0), match->GetMatchData()->GetGoalCount(1));
  if (Career::IsActive() && Career::PendingUserMatch() >= 0) Career::FinishUserMatch(match->GetMatchData()->GetGoalCount(0), match->GetMatchData()->GetGoalCount(1));
  this->Exit();
  GetMenuTask()->SetMenuAction(e_MenuAction_Menu);
  delete this;
}
