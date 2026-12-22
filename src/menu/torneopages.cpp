#include "torneopages.hpp"
#include "torneo.hpp"
#include "career.hpp"
#include "legend.hpp"
#include "pagefactory.hpp"
#include "menutask.hpp"
#include "widgets/playercard.hpp"
#include "startmatch/loadingmatch.hpp"
#include "startmatch/matchoptions.hpp"
#include "../main.hpp"
#include "../lang.hpp"
#include "utils/gui2/widgets/grid.hpp"
#include "utils/database.hpp"
#include "base/utils.hpp"
#include "managers/environmentmanager.hpp"

#include <algorithm>
#include <boost/filesystem.hpp>

namespace {

  std::string Logo(int teamID) {
    DatabaseResult *r = GetDB()->Query("select logo_url from teams where id = " + int_to_str(teamID));
    std::string url = r->data.empty() ? "" : "databases/default/" + r->data[0][0];
    delete r;
    if (!boost::filesystem::exists(url)) url = "media/textures/orange.jpg";
    return url;
  }

  std::vector<int> SquadOf(int team) {
    std::vector<int> out;
    DatabaseResult *r = GetDB()->Query("select id from players where team_id = " + int_to_str(team) + " order by formationorder");
    for (auto &row : r->data) out.push_back(atoi(row[0].c_str()));
    delete r;
    return out;
  }

  std::string PlayerName(int id) {
    DatabaseResult *r = GetDB()->Query("select firstname, lastname from players where id = " + int_to_str(id));
    std::string name = r->data.empty() ? "" : r->data[0][1].empty() ? r->data[0][0] : r->data[0][0] + " " + r->data[0][1];
    delete r;
    return name;
  }

  std::string HumanName(int human) { return Tr("Jugador ", "Player ") + int_to_str(human + 1); }

  Gui2Button *AddButton(Gui2WindowManager *wm, Gui2Grid *grid, std::vector<Gui2Button*> &list, const std::string &name, const std::string &text, float w = 40, int skipRows = 0) {
    Gui2Button *b = new Gui2Button(wm, name, 0, 0, w, 4, text);
    grid->AddView(b, list.size() + skipRows, 0); // skipRows: filas de la grilla que no son botones (pelota y árbitro)
    list.push_back(b);
    return b;
  }

  Gui2Image *Crest(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, int team, float x, float y, float h) {
    return UiStyle::Image(wm, parent, name, x, y, h / wm->GetAspectRatio(), h, Logo(team));
  }

  // media del equipo y de cada línea, como la selección de equipo del amistoso
  void TeamRatings(int team, int starters, int &top, int &att, int &mid, int &def) {
    std::vector<CardStats> cards;
    for (int id : SquadOf(team)) cards.push_back(ReadCardStats(id));
    top = att = mid = def = 0;
    if (cards.empty()) return;
    std::sort(cards.begin(), cards.end(), [](const CardStats &a, const CardStats &b) { return a.overall > b.overall; });
    int n = std::min<int>(cards.size(), starters);
    for (int i = 0; i < n; i++) top += cards[i].overall;
    top /= n;
    auto line = [&](std::vector<std::string> positions, size_t count) {
      int sum = 0; size_t k = 0;
      for (const CardStats &c : cards) if (k < count && std::find(positions.begin(), positions.end(), c.position) != positions.end()) { sum += c.overall; k++; }
      return k ? sum / (int)k : top;
    };
    att = line({ "DEL" }, 2); mid = line({ "MED" }, 3); def = line({ "DEF", "POR" }, 3);
  }

  void GoTorneoFlow(Gui2WindowManager *wm, Gui2Page *page) {
    // después de elegir: el que sigue elige, o al sorteo, o al centro del torneo
    wm->GetPagePath()->Clear();
    int human = Torneo::PickingHuman();
    Properties properties;
    if (human >= 0) { properties.Set("human", human); page->CreatePage(e_PageID_Torneo_Pick, properties); }
    else if (Torneo::GetState() == Torneo::S_Draw) page->CreatePage(e_PageID_Torneo_Draw);
    else page->CreatePage(e_PageID_Torneo);
  }
}

// ---------- inicio ----------

TorneoStartPage::TorneoStartPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  if (Career::IsActive()) Career::Close(); // una partida a la vez
  if (Legend::IsActive()) Legend::Close();
  UiStyle::Title(windowManager, this, "torneostart_top", 8, 5, Tr("Liga", "League")); // como el inicio de Carrera y Leyenda
  UiStyle::Hints(windowManager, this, "torneostart_help", Tr("Flechas: moverse  ·  Enter: elegir  ·  Esc: volver", "Arrows: move  ·  Enter: select  ·  Esc: back"));
  UiStyle::Panel(windowManager, this, "torneostart_bg", 25, 25, 50, 46);
  UiStyle::Title(windowManager, this, "torneostart_title", 28, 28, Tr("Liga", "League"));
  UiStyle::Text(windowManager, this, "torneostart_sub", 28, 34, 2.4, Tr("Armá un torneo, sorteo y final con copa", "Set up a tournament: draw, final and trophy"), UiStyle::MUTED);
  Gui2Grid *grid = new Gui2Grid(windowManager, "torneostart_grid", 28, 40, 44, 26);
  std::vector<Gui2Button*> buttons;
  if (Torneo::SaveExists()) AddButton(windowManager, grid, buttons, "torneostart_continue", Tr("Continuar torneo", "Continue tournament"), 44)->sig_OnClick.connect(boost::bind(&TorneoStartPage::Continue, this));
  AddButton(windowManager, grid, buttons, "torneostart_new", Tr("Nuevo torneo", "New tournament"), 44)->sig_OnClick.connect(boost::bind(&TorneoStartPage::NewTorneo, this));
  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();
  if (Torneo::SaveExists()) UiStyle::Text(windowManager, this, "torneostart_warn", 28, 66, 2.1, Tr("Nuevo torneo borra el que tenés guardado.", "A new tournament replaces the saved one."), UiStyle::MUTED);
  buttons[0]->SetFocus();
  this->Show();
}

void TorneoStartPage::Continue() {
  Torneo::Open();
  GoTorneoFlow(windowManager, this);
}

void TorneoStartPage::NewTorneo() { CreatePage(e_PageID_Torneo_New); }

// ---------- armar el torneo ----------

TorneoNewPage::TorneoNewPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  UiStyle::Panel(windowManager, this, "torneonew_bg", 6, 8, 88, 84);
  UiStyle::Title(windowManager, this, "torneonew_title", 9, 11, Tr("Nuevo torneo", "New tournament"));
  UiStyle::Hints(windowManager, this, "torneonew_help", Tr("Arriba / abajo: elegir  ·  Izquierda / derecha: cambiar  ·  Esc: volver", "Up / down: select  ·  Left / right: change  ·  Esc: back"));
  Gui2Grid *grid = new Gui2Grid(windowManager, "torneonew_grid", 9, 19, 56, 50);
  auto choice = [&](const std::string &name, const std::string &label) { return new Gui2Choice(windowManager, name, 0, 0, 56, 4, label); }; // letra de 3,4: "Copa de Campeones" entra en el valor
  format = choice("torneonew_format", Tr("Formato", "Format"));
  format->AddOption(Tr("Grupos y llave", "Groups + KO"));
  format->AddOption(Tr("Eliminación", "Knockout"));
  teams = choice("torneonew_teams", Tr("Equipos", "Teams"));
  for (int n : { 8, 16, 32 }) teams->AddOption(int_to_str(n));
  cup = choice("torneonew_cup", Tr("Copa", "Trophy"));
  for (int c = 0; c < Torneo::CUP_COUNT; c++) cup->AddOption(Torneo::CupName(c));
  humans = choice("torneonew_humans", Tr("Jugadores", "Players"));
  for (int h = 1; h <= Torneo::MAX_HUMANS; h++) humans->AddOption(int_to_str(h));
  mode = choice("torneonew_mode", Tr("Modalidad", "Format"));
  mode->AddOption(Tr("Fútbol 8", "8-a-side"));
  mode->AddOption(Tr("Fútbol 11", "11-a-side"));
  createTeam = choice("torneonew_create", Tr("Crea tu equipo", "Build your team"));
  createTeam->AddOption(Tr("No", "No"));
  createTeam->AddOption(Tr("Sí", "Yes")); // qué es, en la ayuda de abajo
  Gui2Choice *rows[6] = { format, teams, cup, humans, mode, createTeam };
  for (int i = 0; i < 6; i++) grid->AddView(rows[i], i, 0);
  Gui2Button *go = new Gui2Button(windowManager, "torneonew_go", 0, 0, 56, 4.5, Tr("Crear torneo", "Create tournament"));
  go->sig_OnClick.connect(boost::bind(&TorneoNewPage::Create, this));
  grid->AddView(go, 6, 0);
  grid->UpdateLayout(0.8);
  this->AddView(grid);
  grid->Show();
  UiStyle::Text(windowManager, this, "torneonew_hint1", 9, 72, 2.1, Tr("Cada jugador elige su equipo con su control: el 1 con el teclado, el 2 en adelante con los mandos.", "Each player picks a team with their own controller: player 1 the keyboard, then the gamepads."), UiStyle::MUTED)->SetMaxWidth(52);
  UiStyle::Text(windowManager, this, "torneonew_hint2", 9, 75.5, 2.1, Tr("Crea tu equipo: sólo clubes de la Liga Creadores; cambiás uno del plantel por una leyenda.", "Build your team: Liga Creadores clubs only; swap one player for a legend."), UiStyle::MUTED)->SetMaxWidth(52);
  // la copa elegida, grande a la derecha
  float ch = 52, cw = ch * (2.0f / 3.0f) / windowManager->GetAspectRatio();
  cupImage = UiStyle::Image(windowManager, this, "torneonew_cupimg", 64 + (28 - cw) * 0.5f, 18, cw, ch, Torneo::CupImage(0));
  cupName = UiStyle::Text(windowManager, this, "torneonew_cupname", 64, 73, 3.6, "", UiStyle::GOLD);
  cup->sig_OnChange.connect(boost::bind(&TorneoNewPage::OnCup, this));
  OnCup();
  format->SetFocus();
  this->Show();
}

void TorneoNewPage::OnCup() {
  cupImage->LoadImage(Torneo::CupImage(cup->GetIndex()));
  cupName->SetCaption(Torneo::CupName(cup->GetIndex()));
  cupName->SetPosition(64 + (28 - cupName->GetTextWidthPercent()) * 0.5f, 73);
}

void TorneoNewPage::Create() {
  Torneo::Setup s;
  s.format = format->GetIndex();
  s.teams = teams->GetIndex() == 0 ? 8 : teams->GetIndex() == 1 ? 16 : 32;
  s.cup = cup->GetIndex();
  s.humans = humans->GetIndex() + 1;
  s.f11 = mode->GetIndex() == 1;
  s.createTeam = createTeam->GetIndex() == 1;
  Torneo::New(s);
  GoTorneoFlow(windowManager, this);
}

// ---------- cada jugador elige su equipo ----------

TorneoPickPage::TorneoPickPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  human = pageData.properties->GetInt("human", 0);
  Torneo::Setup setup = Torneo::GetSetup();
  UiStyle::Panel(windowManager, this, "torneopick_bg", 20, 8, 60, 84);
  UiStyle::Title(windowManager, this, "torneopick_title", 23, 11, HumanName(human) + Tr(": elegí tu equipo", ": pick your team"));
  UiStyle::Text(windowManager, this, "torneopick_sub", 23, 17.3, 2.3, setup.createTeam ? Tr("Crea tu equipo: un club de la Liga Creadores; después cambiás uno por una leyenda.", "Build your team: a Liga Creadores club; then swap one player for a legend.")
                                                                                      : Torneo::CupName(setup.cup) + "  ·  " + int_to_str(setup.teams) + Tr(" equipos", " teams"), UiStyle::MUTED)->SetMaxWidth(54);
  teamSelect = new Gui2IconSelector(windowManager, "torneopick_team", 23, 22, 54, 22, Tr("Equipo", "Team"));
  int mine = Torneo::HumanTeam(human), first = -1, index = 0;
  for (int t : Torneo::PickableTeams()) {
    int owner = Torneo::HumanOfTeam(t);
    if (owner >= 0 && owner != human) continue; // ya es de otro jugador
    teamSelect->AddEntry(int_to_str(t), Torneo::TeamName(t), Logo(t));
    if (t == mine || first < 0) first = index;
    index++;
  }
  if (first >= 0) teamSelect->SelectEntry(first);
  teamSelect->sig_OnChange.connect(boost::bind(&TorneoPickPage::OnTeam, this));
  teamSelect->sig_OnClick.connect(boost::bind(&TorneoPickPage::Confirm, this));
  this->AddView(teamSelect);
  teamSelect->Show();
  UiStyle::Text(windowManager, this, "torneopick_ovr_l", 25, 49, 2.4, Tr("Media", "Overall"), UiStyle::MUTED);
  overall = UiStyle::Text(windowManager, this, "torneopick_ovr", 25, 51.5f, 8, "", UiStyle::GOLD);
  const std::string lines[3] = { Tr("ATA", "ATT"), Tr("MED", "MID"), Tr("DEF", "DEF") };
  for (int l = 0; l < 3; l++) ratings[l] = UiStyle::RatingBar(windowManager, this, "torneopick_r" + int_to_str(l), 36, 49.5f + l * 6, 38, 3.4f, lines[l]);
  // los que ya eligieron
  std::string others;
  for (int h = 0; h < setup.humans; h++) if (h != human && Torneo::HumanTeam(h) >= 0) others += (others.empty() ? "" : "  ·  ") + HumanName(h) + ": " + Torneo::TeamName(Torneo::HumanTeam(h));
  if (!others.empty()) UiStyle::Text(windowManager, this, "torneopick_others", 23, 70, 2.2, others, UiStyle::MUTED)->SetMaxWidth(54);
  status = UiStyle::Text(windowManager, this, "torneopick_status", 23, 74, 2.3, "", UiStyle::GOLD);
  status->SetMaxWidth(54);
  Gui2Button *go = new Gui2Button(windowManager, "torneopick_go", 23, 79, 54, 5, setup.createTeam ? Tr("Elegir y armar el equipo", "Pick and build the team") : Tr("Elegir este equipo", "Pick this team"));
  go->sig_OnClick.connect(boost::bind(&TorneoPickPage::Confirm, this));
  this->AddView(go);
  go->Show();
  UiStyle::Hints(windowManager, this, "torneopick_help", Tr("Izquierda / derecha: cambiar  ·  Enter: elegir", "Left / right: change  ·  Enter: pick"));
  OnTeam();
  teamSelect->SetFocus();
  this->Show();
}

void TorneoPickPage::OnTeam() {
  int team = atoi(teamSelect->GetSelectedEntryID().c_str()), top, att, mid, def;
  TeamRatings(team, Torneo::GetSetup().f11 ? 11 : 8, top, att, mid, def);
  overall->SetCaption(int_to_str(top));
  ratings[0].Set(att); ratings[1].Set(mid); ratings[2].Set(def);
}

void TorneoPickPage::Confirm() {
  int team = atoi(teamSelect->GetSelectedEntryID().c_str());
  if (!Torneo::PickTeam(human, team)) { status->SetCaption(Tr("Ese equipo ya lo eligió otro jugador.", "Another player already picked that team.")); return; }
  if (Torneo::GetSetup().createTeam) {
    Properties properties;
    properties.Set("human", human);
    CreatePage(e_PageID_Torneo_Create, properties);
    return;
  }
  Torneo::FinishPick(human);
  GoTorneoFlow(windowManager, this);
}

// ---------- Crea tu equipo: uno del plantel por una leyenda ----------
// Como la plantilla de la carrera: la cancha con los titulares en su puesto (cartas grandes) y los suplentes a la
// derecha. Al elegir a quién sacar, donde estaban los suplentes aparecen las leyendas, de a 9 por página.

namespace { const int LEGENDS_PER_PAGE = 9, LEGEND_COLS = 3; }

TorneoCreatePage::TorneoCreatePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  human = pageData.properties->GetInt("human", 0);
  selectedOwn = pageData.properties->GetInt("own", -1);
  legendPage = pageData.properties->GetInt("legendPage", 0);
  int team = Torneo::HumanTeam(human);
  const bool f11 = Torneo::GetSetup().f11;
  const size_t starters = f11 ? 11 : 8;
  squad = SquadOf(team);
  legends = Torneo::Legends();
  if (selectedOwn >= (int)squad.size()) selectedOwn = -1;
  const bool choosing = selectedOwn >= 0;

  UiStyle::Panel(windowManager, this, "torneocreate_bg", 3, 4, 94, 87.5f); // termina antes de la barra de ayudas
  UiStyle::Hints(windowManager, this, "torneocreate_hints", Tr("Flechas: moverse  ·  Enter: elegir  ·  Esc: volver", "Arrows: move  ·  Enter: select  ·  Esc: back"));
  const float px = 5, py = 6, pw = 56, ph = 84, h = f11 ? 14 : 18, rx = 64, rw = 31;
  UiStyle::Image(windowManager, this, "torneocreate_pitch", px, py, pw, ph, "media/menu/cards/pitch.png");

  UiStyle::Text(windowManager, this, "torneocreate_title", rx, 5.5f, 4.2f, Tr("Crea tu equipo", "Build your team"), UiStyle::WHITE)->SetMaxWidth(rw);
  UiStyle::Text(windowManager, this, "torneocreate_who", rx, 10.6f, 2.4f, HumanName(human) + "  ·  " + Torneo::TeamName(team), UiStyle::GOLD)->SetMaxWidth(rw);
  UiStyle::Text(windowManager, this, "torneocreate_help", rx, 13.8f, 2.0f, choosing ? Tr("Elegí la leyenda que entra (una sola)  ·  Esc: volver", "Pick the legend who comes in (just one)  ·  Esc: back")
                                                                               : Tr("Elegí quién sale: de la cancha o del banco  ·  Esc: volver", "Pick who leaves: on the pitch or on the bench  ·  Esc: back"), UiStyle::MUTED)->SetMaxWidth(rw);
  int out = Torneo::SwappedOut(human), in = Torneo::SwappedIn(human);
  std::string note = pageData.properties->Get("note");
  std::string text = !note.empty() ? note : choosing ? Tr("Sale ", "Out: ") + PlayerName(squad[selectedOwn]) + Tr(". ¿Quién entra?", ". Who comes in?")
                   : out >= 0 ? Tr("Sale ", "Out: ") + PlayerName(out) + Tr("  ·  Entra ", "  ·  In: ") + PlayerName(in) : Tr("Todavía sin cambio.", "No swap yet.");
  status = UiStyle::Text(windowManager, this, "torneocreate_status", rx, 17.4f, 2.3f, text, UiStyle::GOLD);
  status->SetMaxWidth(rw);

  // arriba a la derecha: deshacer (o cancelar la elección) y listo
  Gui2Button *undo = new Gui2Button(windowManager, "torneocreate_undo", rx, 22.5f, 15.2f, 3.2f, choosing ? Tr("Cancelar", "Cancel") : Tr("Deshacer cambio", "Undo swap"));
  undo->sig_OnClick.connect(boost::bind(&TorneoCreatePage::Undo, this));
  if (!choosing && out < 0) undo->SetActive(false);
  Gui2Button *done = new Gui2Button(windowManager, "torneocreate_done", rx + 15.8f, 22.5f, 15.2f, 3.2f, out >= 0 ? Tr("Listo", "Done") : Tr("Seguir sin leyenda", "Continue without one"));
  done->sig_OnClick.connect(boost::bind(&TorneoCreatePage::Done, this));
  for (Gui2Button *b : { undo, done }) { this->AddView(b); b->Show(); nav.push_back(b); }

  // tu plantel: titulares en la cancha (formación base de la modalidad), el resto en el banco (sólo si no se elige leyenda)
  const float cw = PlayerCard::Width(windowManager, h) * 1.06f, ch = h * 1.04f, listY = 30.5f;
  int benchCount = std::max(0, int(squad.size()) - int(starters)), benchCols = benchCount > 8 ? 3 : 2, benchRows = std::max(1, (benchCount + benchCols - 1) / benchCols);
  const float perHeight = PlayerCard::Width(windowManager, 1) * 1.06f; // ancho de la carta por cada % de alto
  float bh = std::min({ h, (90 - listY) / benchRows / 1.04f - 0.5f, ((rw + 1) / benchCols - 1) / perHeight });
  for (size_t i = 0; i < squad.size(); i++) {
    float x, y, cardH = h;
    if (i == 0) { x = px + pw / 2 - cw / 2; y = py + ph - ch - 0.3f; }
    else if (i < starters) {
      float fx, fy;
      Career::FormationSlot(0, i - 1, fx, fy, f11);
      x = px + 1 + fy * (pw - 2 - cw);
      y = (py + ph - ch * 2 - 0.6f) - (fx - 0.2f) / 0.54f * (ph - ch * 2 - 0.9f);
    } else {
      if (choosing && (int)i != selectedOwn) continue; // el banco deja lugar a las leyendas (salvo el que sale)
      int b = choosing ? 0 : i - starters;
      cardH = bh;
      x = choosing ? px + pw - PlayerCard::Width(windowManager, bh) * 1.06f - 1 : rx + (b % benchCols) * (PlayerCard::Width(windowManager, bh) * 1.06f + 1.0f);
      y = choosing ? py + 1 : listY + (b / benchCols) * (bh * 1.04f + 0.5f);
    }
    PlayerCard *card = new PlayerCard(windowManager, "torneocreate_o" + int_to_str(i), x, y, cardH, squad[i]);
    card->SetToggleable(true);
    card->SetToggled((int)i == selectedOwn);
    card->sig_OnClick.connect(boost::bind(&TorneoCreatePage::PickOwn, this, (int)i));
    if (squad[i] == in) card->SetActive(false); // la leyenda que ya entró
    this->AddView(card);
    card->Show();
    nav.push_back(card);
  }

  if (!choosing) {
    UiStyle::Text(windowManager, this, "torneocreate_benchl", rx, 27.4f, 2.2f, Tr("Suplentes", "Substitutes"), UiStyle::MUTED);
    if (benchCount == 0) UiStyle::Text(windowManager, this, "torneocreate_nobench", rx, listY, 2.4f, Tr("Sin suplentes.", "No substitutes."), UiStyle::MUTED);
  } else {
    // las leyendas (cartas de diamante) donde estaba el banco, de a 9: tamaño de carta casi como las de la cancha
    int pages = std::max(1, ((int)legends.size() + LEGENDS_PER_PAGE - 1) / LEGENDS_PER_PAGE);
    legendPage = std::max(0, std::min(legendPage, pages - 1));
    UiStyle::Text(windowManager, this, "torneocreate_legl", rx, 27.4f, 2.2f, Tr("Leyendas", "Legends") + "  ·  " + int_to_str(legendPage + 1) + " / " + int_to_str(pages), UiStyle::GOLD);
    const int rows = (LEGENDS_PER_PAGE + LEGEND_COLS - 1) / LEGEND_COLS;
    float lh = std::min((86.5f - listY) / rows / 1.04f - 0.6f, ((rw + 1) / LEGEND_COLS - 1) / perHeight), lw = PlayerCard::Width(windowManager, lh) * 1.06f;
    for (int k = 0; k < LEGENDS_PER_PAGE; k++) {
      int i = legendPage * LEGENDS_PER_PAGE + k;
      if (i >= (int)legends.size()) break;
      float x = rx + (k % LEGEND_COLS) * (lw + 1.0f), y = listY + (k / LEGEND_COLS) * (lh * 1.04f + 0.6f);
      PlayerCard *card = new PlayerCard(windowManager, "torneocreate_l" + int_to_str(i), x, y, lh, legends[i]);
      card->sig_OnClick.connect(boost::bind(&TorneoCreatePage::PickLegend, this, i));
      if (Torneo::LegendOwner(legends[i]) >= 0) card->SetActive(false); // ya la tiene otro jugador
      this->AddView(card);
      card->Show();
      nav.push_back(card);
    }
    for (int d = 0; d < 2; d++) {
      Gui2Button *b = new Gui2Button(windowManager, d == 0 ? "torneocreate_prev" : "torneocreate_next", rx + d * 15.8f, 87.2f, 15.2f, 3.2f, // arriba de la barra de ayudas
                                      d == 0 ? Tr("< Anteriores", "< Previous") : Tr("Siguientes >", "Next >"));
      b->sig_OnClick.connect(boost::bind(&TorneoCreatePage::ChangePage, this, d == 0 ? -1 : 1));
      if ((d == 0 && legendPage == 0) || (d == 1 && legendPage >= pages - 1)) b->SetActive(false);
      this->AddView(b);
      b->Show();
      nav.push_back(b);
    }
  }

  std::string focus = pageData.properties->Get("focus");
  Gui2Button *f = 0;
  for (Gui2Button *b : nav) if (b->GetName() == focus) f = b;
  if (!f) for (Gui2Button *b : nav) if (b->GetName().find(choosing ? "torneocreate_l" : "torneocreate_o") == 0 && b->IsActive()) { f = b; break; }
  (f ? f : nav[0])->SetFocus();
  this->Show();
}

void TorneoCreatePage::ProcessWindowingEvent(WindowingEvent *event) {
  Vector3 d = event->GetDirection();
  if (d.coords[0] == 0 && d.coords[1] == 0) { Gui2Page::ProcessWindowingEvent(event); return; }
  UiStyle::NavigateNearest(nav, d);
}

void TorneoCreatePage::PickOwn(int index) {
  if (index == selectedOwn) { Reload("torneocreate_o" + int_to_str(index), -1, 0); return; } // la misma: se deselecciona
  Reload("", index, 0); // aparecen las leyendas
}

void TorneoCreatePage::PickLegend(int index) {
  if (selectedOwn < 0) return;
  Torneo::SwapLegend(human, squad[selectedOwn], legends[index]);
  Reload("torneocreate_done", -1, 0);
}

void TorneoCreatePage::ChangePage(int delta) {
  Reload(delta < 0 ? "torneocreate_prev" : "torneocreate_next", selectedOwn, legendPage + delta);
}

void TorneoCreatePage::Undo() {
  if (selectedOwn >= 0) { Reload("torneocreate_o" + int_to_str(selectedOwn), -1, 0); return; } // cancelar la elección
  Torneo::UndoLegend(human);
  Reload("torneocreate_o0", -1, 0);
}

void TorneoCreatePage::Reload(const std::string &focus, int own, int page) {
  Properties properties;
  properties.Set("human", human);
  properties.Set("focus", focus);
  properties.Set("own", own);
  properties.Set("legendPage", page);
  windowManager->GetPagePath()->Pop();
  CreatePage(e_PageID_Torneo_Create, properties);
}

void TorneoCreatePage::Done() {
  Torneo::FinishPick(human);
  GoTorneoFlow(windowManager, this);
}

// ---------- el sorteo ----------

TorneoDrawPage::TorneoDrawPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Torneo::Draw();
  Torneo::Setup setup = Torneo::GetSetup();
  UiStyle::Panel(windowManager, this, "torneodraw_bg", 2, 3, 96, 94);
  UiStyle::Title(windowManager, this, "torneodraw_title", 4, 5, Tr("Sorteo", "Draw") + "  ·  " + Torneo::CupName(setup.cup));
  help = UiStyle::Hints(windowManager, this, "torneodraw_help", Tr("Enter: ver todo de una vez", "Enter: reveal all"));
  helpDone = UiStyle::Hints(windowManager, this, "torneodraw_helpdone", Tr("¡Listo el sorteo!  ·  Enter: al torneo", "Draw complete!  ·  Enter: to the tournament"));
  helpDone->Hide();
  std::vector<int> teams = Torneo::Teams();
  int groups = Torneo::GroupCount();
  // cada equipo con su lugar: casillero vacío y, al salir sorteado, su escudo y su nombre
  auto slot = [&](int i, float x, float y, float w, float h) {
    UiStyle::Image(windowManager, this, "torneodraw_s" + int_to_str(i), x, y, w, h, "media/menu/ui/inset.png");
    Gui2View *v = new Gui2View(windowManager, "torneodraw_v" + int_to_str(i), x, y, w, h);
    this->AddView(v);
    Crest(windowManager, v, "torneodraw_c" + int_to_str(i), teams[i], 0.6f, 0.4f, h - 0.8f);
    Gui2Caption *c = UiStyle::Text(windowManager, v, "torneodraw_n" + int_to_str(i), 0.6f + (h - 0.8f) / windowManager->GetAspectRatio() + 0.8f, h * 0.18f, h * 0.6f,
                                   Torneo::TeamName(teams[i]), Torneo::HumanOfTeam(teams[i]) >= 0 ? UiStyle::GOLD : UiStyle::WHITE);
    c->SetMaxWidth(w - h - 1);
    v->Hide();
    slots.push_back(v);
  };
  if (groups > 0) {
    int cols = std::min(4, groups), rows = (groups + cols - 1) / cols;
    float gw = 92.0f / cols - 1.5f, rowH = rows == 1 ? 6.5f : 4.6f, gh = rowH * 4 + 5;
    for (int g = 0; g < groups; g++) {
      float gx = 4 + (g % cols) * (gw + 1.5f), gy = 14 + (g / cols) * (gh + 3);
      UiStyle::Text(windowManager, this, "torneodraw_g" + int_to_str(g), gx, gy, 3, Torneo::GroupName(g + 1), UiStyle::GOLD);
      for (int k = 0; k < 4; k++) slot(g * 4 + k, gx, gy + 4 + k * rowH, gw, rowH - 0.6f);
    }
  } else {
    // la llave: los cruces de a dos, en una o dos columnas
    int pairs = teams.size() / 2, cols = pairs > 8 ? 2 : 1, perCol = (pairs + cols - 1) / cols;
    float colW = 92.0f / cols - 2, rowH = std::min(7.0f, 74.0f / perCol), w = (colW - 6) / 2;
    for (int p = 0; p < pairs; p++) {
      float x = 4 + (p / perCol) * (colW + 2), y = 14 + (p % perCol) * rowH;
      slot(p * 2, x, y, w, rowH - 1);
      UiStyle::Text(windowManager, this, "torneodraw_vs" + int_to_str(p), x + w + 1.2f, y + rowH * 0.15f, rowH * 0.5f, "VS", UiStyle::GOLD);
      slot(p * 2 + 1, x + w + 6, y, w, rowH - 1);
    }
  }
  start = EnvironmentManager::GetInstance().GetTime_ms();
  this->SetFocus();
  this->Show();
}

void TorneoDrawPage::Reveal(int i) { if (i < (int)slots.size()) slots[i]->Show(); }

void TorneoDrawPage::Process() {
  Gui2Page::Process();
  // un equipo cada 0,4 s (con 32, más rápido), como las bolillas
  unsigned long step = slots.size() > 16 ? 180 : 400, t = EnvironmentManager::GetInstance().GetTime_ms() - start;
  while (shown < (int)slots.size() && t > 900 + shown * step) Reveal(shown++);
  if (shown >= (int)slots.size() && help->IsVisible()) { help->Hide(); helpDone->Show(); }
}

void TorneoDrawPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsActivate() || event->IsEscape()) {
    if (shown < (int)slots.size()) { while (shown < (int)slots.size()) Reveal(shown++); return; }
    windowManager->GetPagePath()->Clear();
    CreatePage(e_PageID_Torneo);
    return;
  }
  Gui2Page::ProcessWindowingEvent(event);
}

// ---------- centro del torneo ----------

TorneoPage::TorneoPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  // como el Central del FC: barra de título, la copa debajo y todo en mosaicos
  Gui2WindowManager *wm = windowManager;
  Torneo::Setup setup = Torneo::GetSetup();
  UiStyle::Title(wm, this, "torneo_title", 8, 5, Tr("Liga", "League"));
  UiStyle::Hints(wm, this, "torneo_help", Tr("Flechas: moverse  ·  Enter: elegir  ·  Esc: menú principal", "Arrows: move  ·  Enter: select  ·  Esc: main menu"));
  std::string info = int_to_str(setup.teams) + Tr(" equipos  ·  ", " teams  ·  ") + (setup.format == Torneo::F_Groups ? Tr("grupos y eliminación", "groups and knockout") : Tr("eliminación directa", "knockout")) +
                     (setup.f11 ? Tr("  ·  fútbol 11", "  ·  11-a-side") : Tr("  ·  fútbol 8", "  ·  8-a-side"));
  Gui2Caption *head = UiStyle::Text(wm, this, "torneo_head", 4, 14, 2.8f, Torneo::CupName(setup.cup), UiStyle::GOLD);
  UiStyle::Text(wm, this, "torneo_info", 4 + head->GetTextWidthPercent() + 1.5f, 14.3f, 2.3f, info, UiStyle::MUTED);

  const float top = 19.5f, rowH = 40, row2 = top + rowH + 1, row2H = 91.5f - row2;
  // izquierda: la copa y quién juega (sólo se mira; los mosaicos que no van en nav nunca toman el foco)
  Gui2Button *cupTile = UiStyle::Tile(wm, this, "torneo_t_cup", 4, top, 26, 91.5f - top, Tr("La copa", "The trophy"));
  float ch = 34, cw = ch * (2.0f / 3.0f) / wm->GetAspectRatio();
  UiStyle::Image(wm, cupTile, "torneo_cup", (26 - cw) * 0.5f, 5, cw, ch, Torneo::CupImage(setup.cup));
  UiStyle::Centered(wm, cupTile, "torneo_cupname", 13, 40.5f, 3, Torneo::CupName(setup.cup), 23.6f, UiStyle::GOLD);
  for (int h = 0; h < setup.humans; h++) {
    int team = Torneo::HumanTeam(h);
    if (team < 0) continue;
    Crest(wm, cupTile, "torneo_hc" + int_to_str(h), team, 1.2f, 47 + h * 5, 4);
    UiStyle::Text(wm, cupTile, "torneo_h" + int_to_str(h), 5.6f, 47.7f + h * 5, 2.1f, HumanName(h) + ": " + Torneo::TeamName(team) +
                  (Torneo::ControllerOf(h) < 0 ? Tr(" (sin mando)", " (no gamepad)") : ""))->SetMaxWidth(19);
  }

  // en el medio: el próximo partido o el campeón (el mosaico grande)
  const float mw = 40;
  struct Act { std::string text; void (TorneoPage::*fn)(); };
  std::vector<Act> acts;
  Torneo::Fixture next;
  Gui2Button *a = 0;
  if (Torneo::GetState() == Torneo::S_Finished) {
    int champ = Torneo::Champion();
    a = UiStyle::Tile(wm, this, "torneo_t_main", 31, top, mw, rowH, Tr("Campeón", "Champion"));
    Crest(wm, a, "torneo_champ_c", champ, mw * 0.5f - 8 / wm->GetAspectRatio(), 6, 16);
    UiStyle::Centered(wm, a, "torneo_champ_n", mw * 0.5f, 24, 3.4f, Torneo::TeamName(champ), mw - 4, UiStyle::GOLD);
    UiStyle::TileAction(wm, a, Tr("Ver al campeón", "See the champion"), 3.6f);
    a->sig_OnClick.connect(boost::bind(&TorneoPage::ShowChampion, this));
    acts.push_back({ Tr("Nuevo torneo", "New tournament"), &TorneoPage::NewTorneo });
  } else if (Torneo::NextFixture(next)) {
    bool human = Torneo::IsHumanFixture(next), final = next.stage == 2;
    a = UiStyle::Tile(wm, this, "torneo_t_main", 31, top, mw, rowH, (human ? Tr("Tu próximo partido", "Your next match") : Tr("Próximo partido", "Next match")) + "  ·  " + Torneo::StageName(next.stage, next.round));
    for (int s = 0; s < 2; s++) {
      int team = s == 0 ? next.home : next.away, h = Torneo::HumanOfTeam(team);
      float cx = mw * (s == 0 ? 0.24f : 0.76f);
      Crest(wm, a, "torneo_next_c" + int_to_str(s), team, cx - 7 / wm->GetAspectRatio(), 6, 14);
      UiStyle::Centered(wm, a, "torneo_next_n" + int_to_str(s), cx, 21.5f, 2.5f, Torneo::TeamName(team), mw * 0.44f, h >= 0 ? UiStyle::GOLD : UiStyle::WHITE);
      if (h >= 0) UiStyle::Centered(wm, a, "torneo_next_h" + int_to_str(s), cx, 24.8f, 1.9f, HumanName(h), mw * 0.44f, UiStyle::MUTED);
    }
    UiStyle::Centered(wm, a, "torneo_next_vs", mw * 0.5f, 10.5f, 5, "VS", 8, UiStyle::GOLD);
    if (human || final) {
      UiStyle::TileAction(wm, a, human ? Tr("Jugar el partido", "Play the match") : Tr("Ver la final", "Watch the final"), 3.6f);
      a->sig_OnClick.connect(boost::bind(&TorneoPage::Play, this));
      acts.push_back({ final ? Tr("Simular la final", "Simulate the final") : Tr("Simular este partido", "Simulate this match"), &TorneoPage::Simulate });
    } else {
      UiStyle::TileAction(wm, a, Tr("Simular este partido", "Simulate this match"), 3.6f);
      a->sig_OnClick.connect(boost::bind(&TorneoPage::Simulate, this));
      acts.push_back({ Tr("Simular hasta el próximo de un jugador", "Simulate to the next player match"), &TorneoPage::SimulateUntil });
    }
  }
  acts.push_back({ Torneo::GroupCount() ? Tr("Grupos y llave", "Groups and bracket") : Tr("Llave", "Bracket"), &TorneoPage::Tables });
  acts.push_back({ Tr("Menú principal (se guarda)", "Main menu (saved)"), &TorneoPage::GoMainMenu });
  if (a) nav.push_back(a);

  // derecha: las demás acciones, una debajo de la otra
  float ah = (rowH - 3) / 4;
  for (size_t i = 0; i < acts.size(); i++) {
    Gui2Button *t = UiStyle::Tile(wm, this, "torneo_t_act" + int_to_str(i), 72, top + i * (ah + 1), 24, ah, "");
    UiStyle::Text(wm, t, "torneo_act_t" + int_to_str(i), 1.2f, (ah - 2.4f) * 0.5f, 2.4f, acts[i].text)->SetMaxWidth(21.6f);
    t->sig_OnClick.connect(boost::bind(acts[i].fn, this));
    nav.push_back(t);
  }

  // abajo: los partidos de la fecha o ronda en curso, en dos columnas
  Torneo::Fixture cur;
  bool have = Torneo::NextFixture(cur);
  std::vector<Torneo::Fixture> all = Torneo::Fixtures(), round;
  int stage = have ? cur.stage : all.empty() ? 2 : all.back().stage, rnd = have ? cur.round : all.empty() ? 1 : all.back().round;
  for (const Torneo::Fixture &f : all) if (f.stage == stage && f.round == rnd) round.push_back(f);
  const float bw = 65;
  Gui2Button *b = UiStyle::Tile(wm, this, "torneo_t_round", 31, row2, bw, row2H, Torneo::StageName(stage, rnd));
  b->sig_OnClick.connect(boost::bind(&TorneoPage::Tables, this)); // abajo del partido: la llave completa
  nav.push_back(b);
  size_t perCol = std::max<size_t>(1, (round.size() + 1) / 2);
  float rowStep = std::min(4.0f, (row2H - 7) / perCol);
  for (size_t i = 0; i < round.size(); i++) {
    const Torneo::Fixture &f = round[i];
    std::string score = f.Played() ? int_to_str(f.hg) + " - " + int_to_str(f.ag) + (f.hp >= 0 ? " (" + int_to_str(f.hp) + "-" + int_to_str(f.ap) + ")" : "") : "vs";
    bool mine = Torneo::IsHumanFixture(f);
    float x = 1.2f + (i / perCol) * (bw * 0.5f), y = 5.5f + (i % perCol) * rowStep;
    UiStyle::Text(wm, b, "torneo_r" + int_to_str(i), x, y, std::min(2.3f, rowStep * 0.6f), Torneo::TeamName(f.home) + "  " + score + "  " + Torneo::TeamName(f.away),
                  mine ? UiStyle::GOLD : f.Played() ? UiStyle::WHITE : UiStyle::MUTED)->SetMaxWidth(bw * 0.5f - 2);
  }
  std::string news = Torneo::News();
  if (!news.empty()) UiStyle::Text(wm, b, "torneo_news", 1.2f, row2H - 4, 1.9f, news, UiStyle::MUTED)->SetMaxWidth(bw - 2.4f);

  nav.front()->SetFocus();
  this->Show();
}

void StartTorneoMatch(Gui2WindowManager *windowManager, Gui2Page *page, int fixtureID) {
  Torneo::Fixture f;
  for (const Torneo::Fixture &x : Torneo::Fixtures()) if (x.id == fixtureID) f = x;
  if (f.id != fixtureID) return;
  GetMenuTask()->SetTeamIDs(int_to_str(f.home), int_to_str(f.away));
  const std::vector<IHIDevice*> &controllers = GetControllers();
  int hh = Torneo::HumanOfTeam(f.home), ha = Torneo::HumanOfTeam(f.away);
  int ch = Torneo::ControllerOf(hh), ca = Torneo::ControllerOf(ha);
  if (ch >= 0 && ch == ca) ca = -1; // un solo control para los dos: juega el local
  if (getenv("CREADORES_TORNEO_CPU")) ch = ca = -1; // prueba sin nadie delante: la CPU juega los dos lados
  std::vector<SideSelection> sides;
  for (int i = 0; i < (int)controllers.size(); i++) {
    SideSelection side;
    side.controllerID = i;
    side.controllerImage = 0;
    side.side = i == ch ? -1 : i == ca ? 1 : 0;
    sides.push_back(side);
  }
  GetMenuTask()->SetControllerSetup(sides);
  nextMatchF11 = Torneo::GetSetup().f11;
  Torneo::BeginMatch(fixtureID);
  OpenMatchOptions(page, [] { Torneo::CancelMatch(); }); // estadio, pelota, árbitro y camisetas antes de empezar
}

void TorneoPage::Play() {
  Torneo::Fixture f;
  if (!Torneo::NextFixture(f)) return;
  StartTorneoMatch(windowManager, this, f.id);
}

void TorneoPage::Simulate() {
  Torneo::SimulateNext();
  windowManager->GetPagePath()->Clear();
  CreatePage(Torneo::GetState() == Torneo::S_Finished ? e_PageID_Torneo_Champion : e_PageID_Torneo);
}

void TorneoPage::SimulateUntil() {
  Torneo::SimulateUntilHuman();
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_Torneo);
}

void TorneoPage::Tables() { CreatePage(e_PageID_Torneo_Table); }
void TorneoPage::ShowChampion() { CreatePage(e_PageID_Torneo_Champion); }
void TorneoPage::NewTorneo() { windowManager->GetPagePath()->Clear(); CreatePage(e_PageID_Torneo_New); }

void TorneoPage::GoMainMenu() {
  Torneo::Close(); // todo se guarda al momento
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_MainMenu);
}

void TorneoPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape()) { GoMainMenu(); return; }
  Vector3 d = event->GetDirection();
  if (!nav.empty() && (d.coords[0] != 0 || d.coords[1] != 0)) { UiStyle::NavigateNearest(nav, d); return; } // mosaicos: al más cercano en esa dirección
  Gui2Page::ProcessWindowingEvent(event);
}

// ---------- grupos y llave ----------

TorneoTablePage::TorneoTablePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  UiStyle::Panel(windowManager, this, "torneotable_bg", 2, 3, 96, 88);
  UiStyle::Title(windowManager, this, "torneotable_title", 4, 5, Torneo::GroupCount() ? Tr("Grupos y llave", "Groups and bracket") : Tr("Llave", "Bracket"));
  UiStyle::Hints(windowManager, this, "torneotable_help", Tr("Esc: volver", "Esc: back"));
  int groups = Torneo::GroupCount();
  float y = 12;
  if (groups > 0) {
    int cols = std::min(4, groups), rows = (groups + cols - 1) / cols;
    float gw = 92.0f / cols - 1.5f, rh = rows > 1 ? 2.6f : 3.2f, gh = rh * 5 + 4;
    for (int g = 0; g < groups; g++) {
      float gx = 4 + (g % cols) * (gw + 1.5f), gy = y + (g / cols) * (gh + 1);
      UiStyle::Text(windowManager, this, "torneotable_g" + int_to_str(g), gx, gy, rh, Torneo::GroupName(g + 1), UiStyle::GOLD);
      UiStyle::Text(windowManager, this, "torneotable_gh" + int_to_str(g), gx + gw - 10, gy + 0.3f, rh * 0.75f, Tr("PJ  DG  PTS", "P  GD  PTS"), UiStyle::MUTED);
      auto table = Torneo::GroupTable(g + 1);
      for (size_t k = 0; k < table.size(); k++) {
        const Career::TableRow &r = table[k];
        Vector3 color = Torneo::HumanOfTeam(r.team) >= 0 ? UiStyle::GOLD : k < 2 ? UiStyle::WHITE : UiStyle::MUTED;
        float ry = gy + rh * 1.3f + k * rh;
        UiStyle::Text(windowManager, this, "torneotable_t" + int_to_str(g) + "_" + int_to_str(k), gx, ry, rh * 0.8f, int_to_str(k + 1) + ". " + r.name, color)->SetMaxWidth(gw - 11);
        char nums[32];
        snprintf(nums, sizeof(nums), "%d   %+d   %d", r.played, r.goalsFor - r.goalsAgainst, r.points);
        UiStyle::Text(windowManager, this, "torneotable_s" + int_to_str(g) + "_" + int_to_str(k), gx + gw - 10, ry, rh * 0.8f, nums, color);
      }
    }
    y += rows * (gh + 1) + 1;
  }
  // la llave: una columna por ronda
  std::vector<int> stages;
  for (const Torneo::Fixture &f : Torneo::Fixtures()) if (f.stage > 0 && std::find(stages.begin(), stages.end(), f.stage) == stages.end()) stages.push_back(f.stage);
  if (stages.empty()) {
    UiStyle::Text(windowManager, this, "torneotable_nok", 4, y, 2.4, Tr("La eliminación directa arranca al terminar los grupos.", "The knockout starts after the group stage."), UiStyle::MUTED);
  } else {
    float colW = 92.0f / stages.size() - 1;
    for (size_t s = 0; s < stages.size(); s++) {
      float x = 4 + s * (colW + 1);
      UiStyle::Text(windowManager, this, "torneotable_k" + int_to_str(s), x, y, 2.4, Torneo::StageName(stages[s]), UiStyle::GOLD)->SetMaxWidth(colW);
      auto list = Torneo::Fixtures(stages[s]);
      // cada partido en su recuadro, centrado entre los dos de la ronda anterior: queda la forma de la llave
      const float y0 = y + 4, y1 = 89.5f, slot = (y1 - y0) / std::max<size_t>(1, list.size()), bh = std::min(9.0f, slot - 1.2f), th = std::min(2.6f, bh * 0.34f);
      for (size_t i = 0; i < list.size(); i++) {
        const Torneo::Fixture &f = list[i];
        float by = y0 + slot * (i + 0.5f) - bh * 0.5f;
        std::string id = int_to_str(s) + "_" + int_to_str(i);
        UiStyle::Image(windowManager, this, "torneotable_box" + id, x, by, colW, bh, "media/menu/ui/inset.png");
        int w = f.Winner();
        for (int side = 0; side < 2; side++) {
          int team = side == 0 ? f.home : f.away;
          std::string goals = f.Played() ? int_to_str(side == 0 ? f.hg : f.ag) + (f.hp >= 0 ? " (" + int_to_str(side == 0 ? f.hp : f.ap) + ")" : "") : "";
          Vector3 color = Torneo::HumanOfTeam(team) >= 0 ? UiStyle::GOLD : w < 0 || w == team ? UiStyle::WHITE : UiStyle::MUTED;
          float ty = by + bh * 0.5f + (side == 0 ? -th - 0.4f : 0.4f);
          UiStyle::Text(windowManager, this, "torneotable_m" + id + "_" + int_to_str(side), x + 1, ty, th, Torneo::TeamName(team), color)->SetMaxWidth(colW - 9);
          if (!goals.empty()) UiStyle::Text(windowManager, this, "torneotable_g" + id + "_" + int_to_str(side), x + colW - 7.5f, ty, th, goals, color);
        }
      }
    }
  }
  this->SetFocus();
  this->Show();
}

// ---------- el campeón ----------

TorneoChampionPage::TorneoChampionPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Torneo::Setup setup = Torneo::GetSetup();
  int champ = Torneo::Champion();
  UiStyle::Image(windowManager, this, "torneochamp_bg", 0, 0, 100, 100, "media/menu/backgrounds/black.png");
  // papelitos de colores que caen (detrás de todo lo demás)
  const char *colors[] = { "gold", "green", "red", "grey", "gold" };
  srand(EnvironmentManager::GetInstance().GetTime_ms());
  for (int i = 0; i < 90; i++) {
    Bit b;
    b.x = rand() % 100; b.y = -(rand() % 100); b.vy = 0.012f + (rand() % 100) * 0.00025f; b.vx = ((rand() % 100) - 50) * 0.00008f;
    float s = 0.5f + (rand() % 10) * 0.08f;
    b.image = UiStyle::Image(windowManager, this, "torneochamp_k" + int_to_str(i), b.x, b.y, s, s * windowManager->GetAspectRatio() * (rand() % 2 ? 0.5f : 1.0f), std::string("media/menu/ui/") + colors[i % 5] + ".png");
    confetti.push_back(b);
  }
  cupH = 56; cupW = cupH * (2.0f / 3.0f) / windowManager->GetAspectRatio();
  cupX = 50 - cupW * 0.5f; cupY = 14;
  cup = UiStyle::Image(windowManager, this, "torneochamp_cup", cupX, cupY, cupW, cupH, Torneo::CupImage(setup.cup));
  Gui2Caption *title = UiStyle::Text(windowManager, this, "torneochamp_title", 0, 3, 7, Tr("¡CAMPEÓN!", "CHAMPIONS!"), UiStyle::GOLD);
  title->SetPosition(50 - title->GetTextWidthPercent() * 0.5f, 3);
  Gui2Caption *cupName = UiStyle::Text(windowManager, this, "torneochamp_cupname", 0, 71, 3, Torneo::CupName(setup.cup), UiStyle::MUTED);
  cupName->SetPosition(50 - cupName->GetTextWidthPercent() * 0.5f, 71);
  float crest = 9;
  Gui2Caption *name = UiStyle::Text(windowManager, this, "torneochamp_name", 0, 75.5f, 5, Torneo::TeamName(champ));
  float total = crest / windowManager->GetAspectRatio() + 1.5f + name->GetTextWidthPercent();
  Crest(windowManager, this, "torneochamp_crest", champ, 50 - total * 0.5f, 74.5f, crest);
  name->SetPosition(50 - total * 0.5f + crest / windowManager->GetAspectRatio() + 1.5f, 75.5f);
  int h = Torneo::HumanOfTeam(champ);
  if (h >= 0) {
    Gui2Caption *who = UiStyle::Text(windowManager, this, "torneochamp_who", 0, 83.5f, 2.6, Tr("¡Ganó el ", "") + HumanName(h) + Tr("!", " wins!"), UiStyle::GOLD);
    who->SetPosition(50 - who->GetTextWidthPercent() * 0.5f, 83.5f);
  }
  Gui2Button *again = new Gui2Button(windowManager, "torneochamp_new", 28, 89, 21, 4.5, Tr("Nuevo torneo", "New tournament"));
  Gui2Button *back = new Gui2Button(windowManager, "torneochamp_back", 51, 89, 21, 4.5, Tr("Volver al torneo", "Back to the tournament"));
  again->sig_OnClick.connect(boost::bind(&TorneoChampionPage::NewTorneo, this));
  back->sig_OnClick.connect(boost::bind(&TorneoChampionPage::Back, this));
  for (Gui2Button *b : { again, back }) { this->AddView(b); b->Show(); }
  back->SetFocus();
  start = EnvironmentManager::GetInstance().GetTime_ms();
  this->Show();
}

void TorneoChampionPage::Process() {
  Gui2Page::Process();
  float t = (EnvironmentManager::GetInstance().GetTime_ms() - start) * 0.001f;
  // la copa sube desde abajo y después flota, con un latido
  float rise = std::min(1.0f, t / 1.2f), ease = 1 - (1 - rise) * (1 - rise) * (1 - rise);
  float pulse = 1 + 0.025f * sinf(t * 3.2f) * rise;
  float w = cupW * pulse, h = cupH * pulse;
  cup->SetSize(w, h);
  cup->SetPosition(50 - w * 0.5f, cupY + (1 - ease) * 60 + sinf(t * 1.6f) * 0.8f * rise - (h - cupH) * 0.5f);
  for (Bit &b : confetti) {
    b.y += b.vy * 16; b.x += b.vx * 16 + sinf(t * 2 + b.x) * 0.02f;
    if (b.y > 100) { b.y = -2; b.x = rand() % 100; }
    b.image->SetPosition(b.x, b.y);
  }
}

void TorneoChampionPage::NewTorneo() { windowManager->GetPagePath()->Clear(); CreatePage(e_PageID_Torneo_New); }
void TorneoChampionPage::Back() { windowManager->GetPagePath()->Clear(); CreatePage(e_PageID_Torneo); }
