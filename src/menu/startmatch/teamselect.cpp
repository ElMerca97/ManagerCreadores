// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "teamselect.hpp"
#include "../../lang.hpp"

#include "../../main.hpp"

#include "utils/database.hpp"

#include "../pagefactory.hpp"
#include "../widgets/playercard.hpp"
#include "../../hid/gamepad.hpp"

#include <algorithm>

using namespace blunted;

void AddCompetitions(Gui2IconSelector *selector) {
  /*
  selector->AddEntry("1", "National teams", "databases/default/images_competitions/nationalteams.png");
  selector->AddEntry("2", "Premier league", "databases/default/images_competitions/premierleague.png");
  selector->AddEntry("3", "Eredivisie", "databases/default/images_competitions/eredivisie.png");
  selector->AddEntry("4", "Bundesliga", "databases/default/images_competitions/bundesliga.png");
  selector->AddEntry("5", "LFP", "databases/default/images_competitions/lfp.png");
  selector->AddEntry("6", "Serie A", "databases/default/images_competitions/serie_a.png");
  selector->AddEntry("7", "Ligue 1", "databases/default/images_competitions/ligue1.png");
  */
  DatabaseResult *result = GetDB()->Query("select id, name, logo_url from leagues");

  for (unsigned int r = 0; r < result->data.size(); r++) {
    int id = atoi(result->data.at(r).at(0).c_str());
    std::string name = result->data.at(r).at(1).c_str();
    std::string logo_url = result->data.at(r).at(2).c_str();

    std::string logoPath = "databases/default/" + logo_url;
    if (!boost::filesystem::exists(logoPath)) logoPath = "media/textures/orange.jpg";
    selector->AddEntry(int_to_str(id), name, logoPath);
  }

  delete result;
}

void AddTeams(Gui2IconSelector *selector, const std::string &competition_id) {

  DatabaseResult *result = GetDB()->Query("select id, name, logo_url, kit_url from teams where league_id = " + competition_id + " order by name");

  for (unsigned int r = 0; r < result->data.size(); r++) {
    int id = atoi(result->data.at(r).at(0).c_str());
    std::string name = result->data.at(r).at(1).c_str();
    std::string logo_url = result->data.at(r).at(2).c_str();

    std::string logoPath = "databases/default/" + logo_url;
    if (!boost::filesystem::exists(logoPath)) logoPath = "media/textures/orange.jpg";
    selector->AddEntry(int_to_str(id), name, logoPath);
  }

  if (result->data.empty()) { // liga sin equipos todavía (Otros): un aviso con el escudo de la liga, que no se puede elegir
    DatabaseResult *league = GetDB()->Query("select logo_url from leagues where id = " + competition_id);
    std::string logoPath = league->data.empty() ? "" : "databases/default/" + league->data[0][0];
    delete league;
    if (!boost::filesystem::exists(logoPath)) logoPath = "media/textures/orange.jpg";
    selector->AddEntry("0", Tr("Próximamente", "Coming soon"), logoPath);
  }

  delete result;

  selector->Show();
}

// la tarjeta del equipo con sus colores, como el FC: degradé del color 1 (oscurecido, para que se lea la letra blanca)
// y una franja arriba con el color 2. Los colores vienen de la tabla teams como "r, g, b"
static void PaintClub(Gui2WindowManager *wm, Gui2Image *img, const std::string &color1, const std::string &color2) {
  float r = 40, g = 90, b = 76, r2 = 200, g2 = 200, b2 = 200;
  sscanf(color1.c_str(), "%f, %f, %f", &r, &g, &b);
  sscanf(color2.c_str(), "%f, %f, %f", &r2, &g2, &b2);
  float x, y, wp, hp; img->GetPosition(x, y); img->GetSize(wp, hp);
  int px, py, w, h; wm->GetCoordinates(x, y, wp, hp, px, py, w, h);
  boost::intrusive_ptr<Image2D> image = img->GetImage2D();
  Vector3 top = Vector3(r, g, b) * 0.6f, bottom = Vector3(r, g, b) * 0.14f;
  for (int i = 0; i < h; i++) { float u = h > 1 ? i / (float)(h - 1) : 0; image->DrawRectangle(0, i, w, 1, top * (1 - u) + bottom * u, 215); }
  image->DrawRectangle(0, 0, w, std::max(3, h / 90), Vector3(r2, g2, b2), 255);
  image->OnChange();
}

// el control de ese lado para el menú: -1 teclado, >= 0 el número de mando, -100 nadie (la CPU)
static int MenuSourceForSide(int side) {
  for (const SideSelection &s : GetMenuTask()->GetControllerSetup()) {
    if (s.side != side) continue;
    IHIDevice *c = GetControllers().at(s.controllerID);
    return c->GetDeviceType() == e_HIDeviceType_Gamepad ? static_cast<HIDGamepad*>(c)->GetGamepadID() : -1;
  }
  return -100;
}

// como la pantalla de amistoso del FIFA: local y visitante lado a lado, con "VS" al medio y la valoración de cada equipo
TeamSelectPage::TeamSelectPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  UiStyle::Title(windowManager, this, "teamselect_title", 8, 5, Tr("Partido amistoso", "Kick-off"));
  UiStyle::Hints(windowManager, this, "teamselect_help", Tr("Izquierda / derecha: cambiar  ·  Enter: confirmar  ·  Esc: volver", "Left / right: change  ·  Enter: confirm  ·  Esc: back"));
  UiStyle::Text(windowManager, this, "teamselect_vs", 46.6, 40, 8, "VS", UiStyle::GOLD);
  // LOCAL / VISITA grandes en vertical, en los bordes, como el FC
  float sideH = 62, sideW = sideH * 0.22f / windowManager->GetAspectRatio();
  float sx, sw;
  UiStyle::ScreenSpan(windowManager, sx, sw);
  UiStyle::Image(windowManager, this, "teamselect_lado1", sx + 0.6f, 21, sideW, sideH, "media/menu/ui/lado_local.png");
  UiStyle::Image(windowManager, this, "teamselect_lado2", sx + sw - 0.6f - sideW, 21, sideW, sideH, "media/menu/ui/lado_visita.png");

  Gui2IconSelector **competition[2] = { &competitionSelect1, &competitionSelect2 }, **team[2] = { &teamSelect1, &teamSelect2 };
  Gui2Button **start[2] = { &buttonStart1, &buttonStart2 };
  Gui2Grid *grids[2];
  for (int side = 0; side < 2; side++) {
    std::string n = int_to_str(side + 1);
    float x = side == 0 ? 8 : 56;
    Gui2Image *panel = UiStyle::Panel(windowManager, this, "teamselect_panel" + n, x, 15, 36, 74);
    tint[side] = new Gui2Image(windowManager, "teamselect_tint" + n, x + 0.3f, 15.4f, 35.4f, 73.2f); // encima del vidrio, debajo de todo lo demás
    this->AddView(tint[side]);
    tint[side]->Show();
    Gui2Caption *label = UiStyle::Text(windowManager, this, "teamselect_side" + n, x + 2, 17, 3.2, side == 0 ? Tr("Local", "Home") : Tr("Visitante", "Away"), UiStyle::GOLD);
    if (side == 1) { bg2 = panel; p2 = label; }
    float starH = 2.8f, starsW = 5 * 1.05f * starH / windowManager->GetAspectRatio();
    UiStyle::Stars(windowManager, this, "teamselect_star" + n, x + 34 - starsW, 17.4f, starH, stars[side]);

    *competition[side] = new Gui2IconSelector(windowManager, "teamselect_iconselector_competition" + n, 0, 0, 32, 17, Tr("Elegir competición", "Competition select"));
    *team[side] = new Gui2IconSelector(windowManager, "teamselect_iconselector_team" + n, 0, 0, 32, 17, Tr("Elegir equipo", "Team select"));
    *start[side] = new Gui2Button(windowManager, "teamselect_button_start" + n, 0, 0, 32, 3.4, Tr("Listo", "Ready"));
    grids[side] = new Gui2Grid(windowManager, "teamselect_grid_team" + n, x + 1.5f, 21.5f, 33, 42);
    grids[side]->AddView(*competition[side], 0, 0);
    grids[side]->AddView(*team[side], 1, 0);
    grids[side]->AddView(*start[side], 2, 0);
    grids[side]->UpdateLayout(0.5);
    this->AddView(grids[side]);
    grids[side]->Show();
    AddCompetitions(*competition[side]);
    AddTeams(*team[side], "1");

    UiStyle::Text(windowManager, this, "teamselect_ovr_l" + n, x + 2, 67, 2.4, Tr("Media", "Overall"), UiStyle::MUTED);
    overall[side] = UiStyle::Text(windowManager, this, "teamselect_ovr" + n, x + 2, 69.5f, 8, "", UiStyle::GOLD);
    const std::string lines[3] = { Tr("ATA", "ATT"), Tr("MED", "MID"), Tr("DEF", "DEF") };
    for (int l = 0; l < 3; l++) ratings[side][l] = UiStyle::RatingBar(windowManager, this, "teamselect_r" + n + int_to_str(l), x + 11, 67.5f + l * 6, 23, 3.4f, lines[l]);
  }
  grid2 = grids[1];

  competitionSelect1->sig_OnClick.connect(boost::bind(&TeamSelectPage::FocusTeamSelect1, this));
  teamSelect1->sig_OnClick.connect(boost::bind(&TeamSelectPage::FocusStart1, this));
  buttonStart1->sig_OnClick.connect(boost::bind(&TeamSelectPage::FocusCompetitionSelect2, this));
  competitionSelect2->sig_OnClick.connect(boost::bind(&TeamSelectPage::FocusTeamSelect2, this));
  teamSelect2->sig_OnClick.connect(boost::bind(&TeamSelectPage::FocusStart2, this));
  buttonStart2->sig_OnClick.connect(boost::bind(&TeamSelectPage::GoOptionsMenu, this));

  competitionSelect1->sig_OnChange.connect(boost::bind(&TeamSelectPage::SetupTeamSelect1, this));
  competitionSelect2->sig_OnChange.connect(boost::bind(&TeamSelectPage::SetupTeamSelect2, this));
  teamSelect1->sig_OnChange.connect(boost::bind(&TeamSelectPage::UpdateRatings, this, 0));
  teamSelect2->sig_OnChange.connect(boost::bind(&TeamSelectPage::UpdateRatings, this, 1));

  teamSelect2->SelectEntry(1); // no arrancar con el mismo equipo de los dos lados
  UpdateRatings(0);
  UpdateRatings(1);

  competitionSelect1->SetFocus();
  SetActiveController(-1, true);
  int source2 = MenuSourceForSide(1);
  dual = MenuSourceForSide(-1) != -100 && source2 != -100;
  if (dual) {
    windowManager->SetSecondFocus(competitionSelect2, source2);
    UiStyle::Text(windowManager, this, "teamselect_help2", 8, 89.4f, 2.4f, Tr("Dos jugadores: cada uno elige su equipo con su control. Se juega cuando los dos dan Listo.", "Two players: each picks a team with their own controller. The match starts when both are ready."), UiStyle::GOLD);
  }
  this->Show();
}

void TeamSelectPage::SetReady(int side, bool onOff) {
  if (ready[side] == onOff) return;
  if (onOff && (side == 0 ? teamSelect1 : teamSelect2)->GetSelectedEntryID() == "0") return; // "Próximamente" no es un equipo
  ready[side] = onOff;
  (side == 0 ? buttonStart1 : buttonStart2)->SetCaption(onOff ? Tr("¡Listo! Esperando al otro", "Ready! Waiting for the other") : Tr("Listo", "Ready"));
  if (ready[0] && ready[1]) GoOptionsMenu();
}

void TeamSelectPage::Process() {
  Gui2Page::Process();
  // el que estaba listo y se movió de su botón ya no lo está
  if (dual && ready[0] && windowManager->GetFocus() != buttonStart1) SetReady(0, false);
  if (dual && ready[1] && windowManager->GetSecondFocus() != buttonStart2) SetReady(1, false);
}

void TeamSelectPage::UpdateRatings(int side) {
  std::string teamID = (side == 0 ? teamSelect1 : teamSelect2)->GetSelectedEntryID();
  if (teamID.empty()) return;
  DatabaseResult *colors = GetDB()->Query("select color1, color2 from teams where id = " + teamID);
  if (tint[side]) { // "Próximamente" no tiene club: sin color, no el del equipo anterior
    if (colors->data.empty()) tint[side]->Hide(); else { PaintClub(windowManager, tint[side], colors->data[0][0], colors->data[0][1]); tint[side]->Show(); }
  }
  delete colors;
  DatabaseResult *result = GetDB()->Query("select id from players where team_id = " + teamID);
  std::vector<CardStats> cards;
  for (auto &row : result->data) cards.push_back(ReadCardStats(atoi(row[0].c_str())));
  delete result;
  if (cards.empty()) { overall[side]->SetCaption("-"); for (int l = 0; l < 3; l++) ratings[side][l].Set(0); UiStyle::SetStars(stars[side], 0); return; }
  std::sort(cards.begin(), cards.end(), [](const CardStats &a, const CardStats &b) { return a.overall > b.overall; });

  int top = 0, n = (int)std::min<size_t>(cards.size(), playerNum);
  for (int i = 0; i < n; i++) top += cards[i].overall;
  top /= n;

  // como el FIFA: cada línea con sus mejores titulares (2 delanteros, 3 volantes, 3 del fondo con el arquero)
  auto line = [&](std::vector<std::string> positions, size_t count) {
    int sum = 0; size_t n = 0;
    for (const CardStats &c : cards) if (n < count && std::find(positions.begin(), positions.end(), c.position) != positions.end()) { sum += c.overall; n++; }
    return n ? sum / (int)n : top;
  };
  overall[side]->SetCaption(int_to_str(top));
  UiStyle::SetStars(stars[side], top);
  ratings[side][0].Set(line({ "DEL" }, 2));
  ratings[side][1].Set(line({ "MED" }, 3));
  ratings[side][2].Set(line({ "DEF", "POR" }, 3));
}

TeamSelectPage::~TeamSelectPage() {
  // al cerrar el juego con esta pantalla abierta, el menú ya se borró (main.cpp: menuTask.reset()) y se cerraba de golpe
  if (!GetMenuTask()) return;
  if (dual) windowManager->SetSecondFocus(0, -100);
  GetMenuTask()->SetActiveJoystickID(0);
  GetMenuTask()->EnableKeyboard();
}

void TeamSelectPage::FocusTeamSelect1() {
  teamSelect1->SetFocus();
}

void TeamSelectPage::FocusStart1() {
  if (teamSelect1->GetSelectedEntryID() == "0") return; // "Próximamente" no es un equipo
  buttonStart1->SetFocus();
}

void TeamSelectPage::FocusCompetitionSelect2() {
  if (dual) { SetReady(0, true); return; } // Listo del local
  competitionSelect2->SetFocus();

  SetActiveController(1, true);
}

void TeamSelectPage::FocusTeamSelect2() {
  teamSelect2->SetFocus();
}

void TeamSelectPage::FocusStart2() {
  if (teamSelect2->GetSelectedEntryID() == "0") return;
  buttonStart2->SetFocus();
}

void TeamSelectPage::SetupTeamSelect1() {
  teamSelect1->ClearEntries();
  AddTeams(teamSelect1, competitionSelect1->GetSelectedEntryID());
  UpdateRatings(0);
}

void TeamSelectPage::SetupTeamSelect2() {
  teamSelect2->ClearEntries();
  AddTeams(teamSelect2, competitionSelect2->GetSelectedEntryID());
  if (competitionSelect2->GetSelectedEntryID() == competitionSelect1->GetSelectedEntryID()) teamSelect2->SelectEntry(1); // no arrancar con el mismo rival
  UpdateRatings(1);

  // hax lol, well doesn't seem to work :(
  /*
  teamSelect2->Process();
  WindowingEvent *right = new WindowingEvent();
  right->SetDirection(Vector3(1, 0, 0));
  teamSelect2->ProcessWindowingEvent(right);
  delete right;
  */
}

void TeamSelectPage::GoOptionsMenu() {
  if (teamSelect1->GetSelectedEntryID() == "0" || teamSelect2->GetSelectedEntryID() == "0") return; // se podía llegar a Listo con la flecha y arrancar sin rival
  if (dual && !(ready[0] && ready[1])) { SetReady(1, true); return; } // Listo del visitante (SetReady sigue si ya están los dos)
  if (dual) windowManager->SetSecondFocus(0, -100);
  GetMenuTask()->SetTeamIDs(teamSelect1->GetSelectedEntryID(), teamSelect2->GetSelectedEntryID());
  //printf("teams: %i vs %i\n", atoi(teamSelect1->GetSelectedEntryID().c_str()), atoi(teamSelect2->GetSelectedEntryID().c_str()));

  this->Exit();

  Properties properties;
  windowManager->GetPageFactory()->CreatePage((int)e_PageID_MatchOptions, properties, 0);

  delete this;
}

void TeamSelectPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape()) {
    if (windowManager->GetFocus() == competitionSelect1) {
      Gui2Page::ProcessWindowingEvent(event);
    } else if (windowManager->GetFocus() == teamSelect1) {
      windowManager->SetFocus(competitionSelect1);
    } else if (windowManager->GetFocus() == buttonStart1) {
      windowManager->SetFocus(teamSelect1);
    } else if (windowManager->GetFocus() == competitionSelect2) {
      if (dual) return; // el visitante no vuelve al lado del local
      windowManager->SetFocus(buttonStart1);

      SetActiveController(-1, true);

    } else if (windowManager->GetFocus() == teamSelect2) {
      windowManager->SetFocus(competitionSelect2);
    } else if (windowManager->GetFocus() == buttonStart2) {
      windowManager->SetFocus(teamSelect2);
    }

  }

}
