#include "legendpages.hpp"
#include "legend.hpp"
#include "torneo.hpp"
#include "career.hpp"
#include "careerpages.hpp"
#include "pagefactory.hpp"
#include "menutask.hpp"
#include "uistyle.hpp"
#include "startmatch/matchoptions.hpp"
#include "widgets/playercard.hpp"
#include "../main.hpp"
#include "../lang.hpp"
#include "utils/gui2/widgets/grid.hpp"
#include "utils/database.hpp"
#include "base/utils.hpp"

#include <sstream>
#include <functional>

namespace {

  const char *ROLES[3] = { "CB", "CM", "CF" }; // sin arquero: el motor no deja manejar al arquero en juego
  const char *ROLE_NAMES[3][2] = { { "Defensor", "Defender" }, { "Mediocampista", "Midfielder" }, { "Delantero", "Forward" } };
  const char *HAIRS[9] = { "bald", "rapado", "short01", "short02", "degrade", "jopo", "medium01", "rulos", "long01" };
  const char *HAIR_NAMES[9] = { "Pelado", "Rapado", "Corto", "Corto costado", "Degradé", "Jopo", "Medio", "Rulos", "Melena" };
  const char *HAIRCOLORS[5] = { "black", "brown", "darkblonde", "blonde", "red" };
  const char *HAIRCOLOR_NAMES[5] = { "Negro", "Castaño", "Rubio oscuro", "Rubio", "Pelirrojo" };

  std::string RoleName(const std::string &role) {
    for (int i = 0; i < 3; i++) if (role == ROLES[i]) return Tr(ROLE_NAMES[i][0], ROLE_NAMES[i][1]);
    return role;
  }

  std::string Logo(int teamID) {
    DatabaseResult *r = GetDB()->Query("select logo_url from teams where id = " + int_to_str(teamID));
    std::string url = r->data.empty() ? "" : "databases/default/" + r->data[0][0];
    delete r;
    return url;
  }

  std::vector<std::string> Wrap(const std::string &text, size_t width) {
    std::vector<std::string> out;
    std::string line, word;
    std::istringstream in(text);
    while (in >> word) {
      if (!line.empty() && line.size() + 1 + word.size() > width) { out.push_back(line); line.clear(); }
      line += (line.empty() ? "" : " ") + word;
    }
    if (!line.empty()) out.push_back(line);
    return out;
  }

  std::string OneDecimal(float f) { char b[16]; snprintf(b, sizeof(b), "%.1f", f); return b; }

  Gui2Button *AddButton(Gui2WindowManager *wm, Gui2Grid *grid, std::vector<Gui2Button*> &list, const std::string &name, const std::string &text) {
    Gui2Button *b = new Gui2Button(wm, name, 0, 0, 44, 4, text);
    grid->AddView(b, list.size(), 0);
    list.push_back(b);
    return b;
  }
}

// ---------- inicio ----------

LegendStartPage::LegendStartPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  if (Career::IsActive()) Career::Close(); // una partida a la vez
  if (Torneo::IsActive()) Torneo::Close();
  UiStyle::Panel(windowManager, this, "legendstart_bg", 25, 25, 50, 46);
  UiStyle::Title(windowManager, this, "legendstart_title", 28, 28, Tr("Ser Leyenda", "Become a Legend"));
  UiStyle::Text(windowManager, this, "legendstart_sub", 28, 34, 2.4, Tr("Creá tu jugador: de agente libre a la gloria", "Create your player: from free agent to glory"), UiStyle::MUTED);
  Gui2Grid *grid = new Gui2Grid(windowManager, "legendstart_grid", 28, 40, 44, 26);
  std::vector<Gui2Button*> buttons;
  if (Legend::SaveExists()) AddButton(windowManager, grid, buttons, "legendstart_continue", Tr("Continuar leyenda", "Continue legend"))->sig_OnClick.connect(boost::bind(&LegendStartPage::Continue, this));
  AddButton(windowManager, grid, buttons, "legendstart_new", Tr("Nueva leyenda", "New legend"))->sig_OnClick.connect(boost::bind(&LegendStartPage::NewLegend, this));
  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();
  if (Legend::SaveExists()) UiStyle::Text(windowManager, this, "legendstart_warn", 28, 66, 2.1, Tr("Nueva leyenda borra la que tenés guardada.", "A new legend replaces the saved one."), UiStyle::MUTED);
  buttons[0]->SetFocus();
  this->Show();
}

void LegendStartPage::Continue() {
  Legend::Open();
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_Legend);
}

void LegendStartPage::NewLegend() { CreatePage(e_PageID_Legend_New); }

// ---------- crear jugador ----------

LegendNewPage::LegendNewPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  UiStyle::Panel(windowManager, this, "legendnew_bg", 20, 8, 60, 84);
  UiStyle::Title(windowManager, this, "legendnew_title", 23, 11, Tr("Crear jugador", "Create player"));
  UiStyle::Hints(windowManager, this, "legendnew_help", Tr("Arriba / abajo: elegir  ·  Izquierda / derecha: cambiar  ·  Esc: volver", "Up / down: select  ·  Left / right: change  ·  Esc: back"));
  Gui2Grid *grid = new Gui2Grid(windowManager, "legendnew_grid", 23, 19, 54, 66);
  UiStyle::Text(windowManager, this, "legendnew_l1", 23, 16.3, 2.2, Tr("Nombre y apellido (escribí y Enter)", "First and last name (type, then Enter)"), UiStyle::MUTED);
  firstName = new Gui2EditLine(windowManager, "legendnew_first", 0, 0, 26, 4.2, "");
  lastName = new Gui2EditLine(windowManager, "legendnew_last", 0, 0, 26, 4.2, "");
  firstName->SetMaxLength(14);
  lastName->SetMaxLength(16);
  grid->AddView(firstName, 0, 0);
  grid->AddView(lastName, 1, 0);
  auto choice = [&](const std::string &name, const std::string &label) { return new Gui2Choice(windowManager, name, 0, 0, 54, 4.6, label); };
  position = choice("legendnew_pos", Tr("Puesto", "Position"));
  for (int i = 0; i < 3; i++) position->AddOption(Tr(ROLE_NAMES[i][0], ROLE_NAMES[i][1]));
  position->SetIndex(2);
  age = choice("legendnew_age", Tr("Edad", "Age"));
  for (int a = 16; a <= 22; a++) age->AddOption(int_to_str(a));
  age->SetIndex(2);
  skin = choice("legendnew_skin", Tr("Piel", "Skin"));
  const char *skins[4][2] = { { "Clara", "Light" }, { "Trigueña", "Tan" }, { "Morena", "Brown" }, { "Negra", "Dark" } };
  for (int i = 0; i < 4; i++) skin->AddOption(Tr(skins[i][0], skins[i][1]));
  hair = choice("legendnew_hair", Tr("Pelo", "Hair"));
  for (int i = 0; i < 9; i++) hair->AddOption(HAIR_NAMES[i]);
  hair->SetIndex(2);
  hairColor = choice("legendnew_haircolor", Tr("Color de pelo", "Hair colour"));
  for (int i = 0; i < 5; i++) hairColor->AddOption(HAIRCOLOR_NAMES[i]);
  height = choice("legendnew_height", Tr("Altura", "Height"));
  for (int cm = 165; cm <= 195; cm += 5) height->AddOption(int_to_str(cm) + " cm");
  height->SetIndex(3);
  Gui2Choice *rows[6] = { position, age, skin, hair, hairColor, height };
  for (int i = 0; i < 6; i++) grid->AddView(rows[i], i + 2, 0);
  Gui2Button *create = new Gui2Button(windowManager, "legendnew_create", 0, 0, 54, 4.6, Tr("Crear leyenda", "Create legend"));
  create->sig_OnClick.connect(boost::bind(&LegendNewPage::Create, this));
  grid->AddView(create, 8, 0);
  grid->UpdateLayout(0.4);
  this->AddView(grid);
  grid->Show();
  firstName->SetFocus();
  this->Show();
}

void LegendNewPage::Create() {
  std::string first = firstName->GetText(), last = lastName->GetText();
  if (last.empty()) { last = first.empty() ? Tr("Leyenda", "Legend") : first; first = ""; }
  Legend::New(first, last, ROLES[position->GetIndex()], 16 + age->GetIndex(), skin->GetIndex() + 1, HAIRS[hair->GetIndex()],
              HAIRCOLORS[hairColor->GetIndex()], (165 + height->GetIndex() * 5) / 100.0f);
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_Legend);
}

// ---------- la leyenda ----------

LegendPage::LegendPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  // abierta sin pasar por "Continuar" (la base del juego no tiene la tabla leyenda: cerraba el juego con un error fatal)
  if (!Legend::IsActive() && Legend::SaveExists()) Legend::Open();
  // como el Central del FC: barra de título, el jugador debajo y todo en mosaicos
  Gui2WindowManager *wm = windowManager;
  Legend::Info info = Legend::Get();
  UiStyle::Title(wm, this, "legend_title", 8, 5, Tr("Ser Leyenda", "Become a Legend"));
  std::string name = info.firstName.empty() ? info.lastName : info.firstName + " " + info.lastName;
  Gui2Caption *head = UiStyle::Text(wm, this, "legend_name", 4, 14, 2.8f, name, UiStyle::GOLD);
  UiStyle::Text(wm, this, "legend_role", 4 + head->GetTextWidthPercent() + 1.5f, 14.3f, 2.3f, RoleName(info.role) + "   ·   " + int_to_str(info.age) + Tr(" años", " years") + "   ·   " +
                Tr("Media ", "Overall ") + int_to_str(int(info.stat * 100 + 0.5f)), UiStyle::MUTED);

  const float top = 19.5f, rowH = 40, row2 = top + rowH + 1, row2H = 91.5f - row2;
  // izquierda: la carta (sólo se mira, no se elige)
  Gui2Button *cardTile = UiStyle::Tile(wm, this, "legend_t_card", 4, top, 26, 91.5f - top, Tr("Mi jugador", "My player"));
  // los mosaicos que sólo muestran no van en nav: nunca toman el foco
  float ch = 42, cw = PlayerCard::Width(wm, ch);
  PlayerCard *card = new PlayerCard(wm, "legend_card", 4 + (26 - cw) * 0.5f, top + 5, ch, Legend::PlayerID());
  this->AddView(card);
  card->Show();
  if (info.state == Legend::Signed) {
    UiStyle::Text(wm, cardTile, "legend_trust", 1.2f, 51, 2.3f, Tr("Confianza del DT: ", "Coach's trust: ") + int_to_str(info.trust) + "/100", info.trust >= Legend::STARTER_TRUST ? UiStyle::GOLD : UiStyle::WHITE)->SetMaxWidth(23.6f);
    UiStyle::Text(wm, cardTile, "legend_trust2", 1.2f, 54.6f, 1.9f, Tr("Titular desde ", "Starter from ") + int_to_str(Legend::STARTER_TRUST), UiStyle::MUTED);
  }
  UiStyle::Text(wm, cardTile, "legend_help", 1.2f, 63.5f, 1.8f, Tr("En los partidos manejás", "In matches you control"), UiStyle::MUTED)->SetMaxWidth(23.6f);
  UiStyle::Text(wm, cardTile, "legend_help2", 1.2f, 66.2f, 1.8f, Tr("sólo a tu jugador.", "only your player."), UiStyle::MUTED)->SetMaxWidth(23.6f);

  // en el medio: lo que toca ahora (el mosaico grande)
  Legend::Next next;
  if (info.state == Legend::Signed) next = Legend::NextMatch();
  const float mw = 40;
  std::string label = info.state == Legend::FreeAgent ? Tr("Agente libre", "Free agent") : info.state == Legend::Trial ? Tr("A prueba", "On trial") :
                      info.state == Legend::Offer ? Tr("Oferta de contrato", "Contract offer") : next.seasonOver ? Tr("Temporada terminada", "Season over") :
                      Tr("Próximo partido", "Next match") + "  ·  " + Tr("Fecha ", "Round ") + int_to_str(next.round) + "/" + int_to_str(next.rounds);
  Gui2Button *a = UiStyle::Tile(wm, this, "legend_t_main", 31, top, mw, rowH, label);
  nav.push_back(a);
  if (info.state == Legend::Signed && !next.seasonOver) {
    int home = next.home ? info.club : next.rival, away = next.home ? next.rival : info.club;
    for (int s = 0; s < 2; s++) {
      int team = s == 0 ? home : away;
      float cx = mw * (s == 0 ? 0.24f : 0.76f);
      UiStyle::CrestImage(wm, a, "legend_next_c" + int_to_str(s), cx, 6, 14, Logo(team));
      UiStyle::Centered(wm, a, "legend_next_n" + int_to_str(s), cx, 21.5f, 2.5f, Legend::TeamName(team), mw * 0.44f, team == info.club ? UiStyle::GOLD : UiStyle::WHITE);
    }
    UiStyle::Centered(wm, a, "legend_next_vs", mw * 0.5f, 10.5f, 5, "VS", 8, UiStyle::GOLD);
    UiStyle::Centered(wm, a, "legend_next_role", mw * 0.5f, 26, 2.2f, next.starter ? Tr("Sos titular", "You start") : Tr("Arrancás en el banco", "You start on the bench"), mw - 4, next.starter ? UiStyle::GOLD : UiStyle::MUTED);
    UiStyle::TileAction(wm, a, next.starter ? Tr("Jugar el partido", "Play the match") : Tr("Simular la fecha", "Simulate the round"), 3.6f);
    if (next.starter) a->sig_OnClick.connect(boost::bind(&LegendPage::Play, this));
    else a->sig_OnClick.connect(boost::bind(&LegendPage::Simulate, this));
  } else {
    if (info.club >= 0) UiStyle::CrestImage(wm, a, "legend_club", mw * 0.5f, 6, 14, Logo(info.club));
    std::string what = info.state == Legend::FreeAgent ? Tr("Sin club", "No club") : info.club >= 0 ? Legend::TeamName(info.club) : "";
    UiStyle::Centered(wm, a, "legend_main_club", mw * 0.5f, info.club >= 0 ? 21.5f : 14, 3, what, mw - 4, UiStyle::GOLD);
    if (info.state == Legend::Trial)
      UiStyle::Centered(wm, a, "legend_main_d", mw * 0.5f, 26, 2.0f, Tr("Para firmar: nota media ", "To sign: average ") + OneDecimal(Legend::SIGN_RATING), mw - 4, UiStyle::MUTED);
    std::string act = info.state == Legend::FreeAgent ? Tr("Esperar el llamado de un club", "Wait for a club to call") :
                      info.state == Legend::Trial ? Tr("Jugar partido de prueba ", "Play trial match ") + int_to_str(info.trialPlayed + 1) + "/" + int_to_str(Legend::TRIAL_MATCHES) :
                      info.state == Legend::Offer ? Tr("Firmar contrato", "Sign contract") : Tr("Empezar la temporada ", "Start season ") + int_to_str(info.season + 1);
    UiStyle::TileAction(wm, a, act, 3.6f);
    if (info.state == Legend::FreeAgent) a->sig_OnClick.connect(boost::bind(&LegendPage::CallTrial, this));
    else if (info.state == Legend::Trial) a->sig_OnClick.connect(boost::bind(&LegendPage::Play, this));
    else if (info.state == Legend::Offer) a->sig_OnClick.connect(boost::bind(&LegendPage::Sign, this));
    else a->sig_OnClick.connect(boost::bind(&LegendPage::NewSeason, this));
  }

  // derecha: las demás acciones, una debajo de la otra
  struct Act { std::string text; std::function<void()> fn; };
  std::vector<Act> acts;
  if (info.state == Legend::Signed && !next.seasonOver && next.starter) acts.push_back({ Tr("Simular el partido", "Simulate the match"), boost::bind(&LegendPage::Simulate, this) });
  if (info.state == Legend::Offer) acts.push_back({ Tr("Rechazar la oferta", "Turn it down"), boost::bind(&LegendPage::Reject, this) });
  if (info.state == Legend::Signed) acts.push_back({ Tr("Tabla de posiciones", "League table"), boost::bind(&LegendPage::ShowTable, this) });
  acts.push_back({ Tr("Guardar y salir", "Save and exit"), boost::bind(&LegendPage::GoMainMenu, this) });
  float ah = (rowH - 2) / 3;
  for (size_t i = 0; i < acts.size(); i++) {
    Gui2Button *t = UiStyle::Tile(wm, this, "legend_t_act" + int_to_str(i), 72, top + i * (ah + 1), 24, ah, "");
    UiStyle::Text(wm, t, "legend_act_t" + int_to_str(i), 1.2f, (ah - 2.7f) * 0.5f, 2.7f, acts[i].text)->SetMaxWidth(21.6f);
    std::function<void()> fn = acts[i].fn;
    t->sig_OnClick.connect([fn](Gui2Button*) { fn(); });
    nav.push_back(t);
  }

  // abajo: los números (como los recuadros de estadísticas del FC) y las noticias
  Gui2Button *e = UiStyle::Tile(wm, this, "legend_t_stats", 31, row2, mw, row2H, info.state == Legend::Signed ? Tr("Temporada ", "Season ") + int_to_str(info.season) : Tr("Partidos de prueba", "Trial matches"));
  std::vector<std::pair<std::string, std::string>> nums;
  if (info.state == Legend::Signed) {
    Legend::SeasonStats st = Legend::Stats(info.season);
    nums = { { int_to_str(st.matches), Tr("Partidos", "Apps") }, { int_to_str(st.starts), Tr("Titular", "Starts") }, { int_to_str(st.goals), Tr("Goles", "Goals") },
             { st.matches > 0 ? OneDecimal(st.average) : "-", Tr("Nota", "Rating") } };
  } else {
    nums = { { int_to_str(info.trialPlayed) + "/" + int_to_str(Legend::TRIAL_MATCHES), Tr("Jugados", "Played") }, { info.trialPlayed > 0 ? OneDecimal(info.trialAverage) : "-", Tr("Nota media", "Average") },
             { OneDecimal(Legend::SIGN_RATING), Tr("Para firmar", "To sign") } };
  }
  float colW = (mw - 2.4f) / nums.size();
  for (size_t i = 0; i < nums.size(); i++) {
    float cx = 1.2f + colW * (i + 0.5f);
    UiStyle::Centered(wm, e, "legend_num" + int_to_str(i), cx, 8, 7, nums[i].first, colW - 1, i == 0 ? UiStyle::GOLD : UiStyle::WHITE);
    UiStyle::Centered(wm, e, "legend_numl" + int_to_str(i), cx, 17, 2.0f, nums[i].second, colW - 1, UiStyle::MUTED);
  }
  if (info.state == Legend::Signed)
    UiStyle::Text(wm, e, "legend_soon", 1.2f, row2H - 4, 1.8f, Tr("Próximamente: crecimiento, retiro, traspasos y la Selección.", "Coming soon: growth, retirement, transfers and the national team."), UiStyle::MUTED)->SetMaxWidth(mw - 2.4f);

  Gui2Button *f = UiStyle::Tile(wm, this, "legend_t_news", 72, row2, 24, row2H, Tr("Noticias", "News"));
  std::vector<std::string> lines = Wrap(Legend::News(), 36);
  for (size_t i = 0; i < lines.size() && i < 8; i++) UiStyle::Text(wm, f, "legend_news" + int_to_str(i), 1.2f, 5 + i * 2.8f, 1.9f, lines[i])->SetMaxWidth(21.6f);

  a->SetFocus();
  this->Show();
}

void LegendPage::Reload() {
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_Legend);
}

void LegendPage::CallTrial() { Legend::CallTrial(); Reload(); }
void LegendPage::Sign() { Legend::Sign(); Reload(); }
void LegendPage::Reject() { Legend::Reject(); Reload(); }
void LegendPage::Simulate() { Legend::SimulateMatch(); Reload(); }
void LegendPage::NewSeason() { Legend::NewSeason(); Reload(); }
void LegendPage::ShowTable() { CreatePage(e_PageID_Legend_Table); }

void LegendPage::Play() {
  bool home = true;
  int club = Legend::Get().club, rival = Legend::StartMatch(&home);
  if (rival < 0) return;
  GetMenuTask()->SetTeamIDs(int_to_str(home ? club : rival), int_to_str(home ? rival : club));
  // como la carrera: el teclado (o el segundo mando, si hay) maneja al club de la leyenda
  const std::vector<IHIDevice*> &controllers = GetControllers();
  int size = controllers.size();
  std::vector<SideSelection> sides;
  for (int i = 0; i < size; i++) {
    SideSelection side;
    side.controllerID = i;
    side.controllerImage = 0;
    side.side = ((size > 1 && i == 1) || (size == 1 && i == 0)) ? (home ? -1 : 1) : 0;
    sides.push_back(side);
  }
  GetMenuTask()->SetControllerSetup(sides);
  OpenMatchOptions(this, [] { Legend::CancelMatch(); }); // estadio, pelota, árbitro y camisetas antes de empezar
}

void LegendPage::GoMainMenu() {
  Legend::Close(); // todo se guarda al momento en la partida
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_MainMenu);
}

// ---------- tabla ----------

LegendTablePage::LegendTablePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Legend::Info info = Legend::Get();
  UiStyle::Panel(windowManager, this, "legendtable_bg", 5, 4, 90, 92);
  UiStyle::Title(windowManager, this, "legendtable_title", 8, 6, Tr("Liga Creadores ", "Creadores League ") + int_to_str(info.season));
  UiStyle::Text(windowManager, this, "legendtable_help", 8, 11.5, 2.2, Tr("Esc: volver", "Esc: back"), UiStyle::MUTED);
  CareerTableGrid(windowManager, this, "legendtable_grid", 8, 15, 84, Legend::Table(), info.club);
  this->SetFocus();
  this->Show();
}

void LegendPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape()) { GoMainMenu(); return; }
  Vector3 d = event->GetDirection();
  if (!nav.empty() && (d.coords[0] != 0 || d.coords[1] != 0)) { UiStyle::NavigateNearest(nav, d); return; } // mosaicos: al más cercano en esa dirección
  Gui2Page::ProcessWindowingEvent(event);
}
