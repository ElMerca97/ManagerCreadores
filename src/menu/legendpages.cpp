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
#include "playerpreview.hpp"
#include "../onthepitch/drill.hpp"
#include "startmatch/loadingmatch.hpp"
#include "../data/playerdata.hpp"
#include <boost/filesystem.hpp>
#include "../main.hpp"
#include "../lang.hpp"
#include "utils/gui2/widgets/grid.hpp"
#include "utils/database.hpp"
#include "base/utils.hpp"

#include <sstream>
#include <functional>

namespace {
  std::vector<std::vector<std::string>> Q(const std::string &sql) {
    DatabaseResult *r = GetDB()->Query(sql);
    std::vector<std::vector<std::string>> rows = r->data;
    delete r;
    return rows;
  }
}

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
  AddButton(windowManager, grid, buttons, "legendstart_new", Tr("Nueva leyenda (crear de cero)", "New legend (from scratch)"))->sig_OnClick.connect(boost::bind(&LegendStartPage::NewLegend, this));
  AddButton(windowManager, grid, buttons, "legendstart_existing", Tr("Nueva leyenda con un jugador existente", "New legend with an existing player"))->sig_OnClick.connect(boost::bind(&LegendStartPage::ExistingLegend, this));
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
void LegendStartPage::ExistingLegend() {
  Properties properties;
  properties.Set("existing", 1);
  CreatePage(e_PageID_Legend_New, properties);
}

// ---------- crear jugador ----------

LegendNewPage::LegendNewPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  existing = pageData.properties && pageData.properties->GetInt("existing", 0) != 0;
  auto choice = [&](const std::string &name, const std::string &label) { return new Gui2Choice(windowManager, name, 0, 0, 54, 4.6, label); };
  if (existing) {
    // un jugador que ya existe: arranca firmado en su club (sin prueba)
    UiStyle::Panel(windowManager, this, "legendnew_bg", 20, 20, 60, 50);
    UiStyle::Title(windowManager, this, "legendnew_title", 23, 23, Tr("Elegir jugador", "Pick a player"));
    UiStyle::Text(windowManager, this, "legendnew_sub", 23, 29, 2.2, Tr("Jugás en su club desde el primer partido, sin prueba.", "You play for his club from the first match, no trial."), UiStyle::MUTED);
    UiStyle::Hints(windowManager, this, "legendnew_help", Tr("Arriba / abajo: elegir  ·  Izquierda / derecha: cambiar  ·  Esc: volver", "Up / down: select  ·  Left / right: change  ·  Esc: back"));
    Gui2Grid *grid = new Gui2Grid(windowManager, "legendnew_grid", 23, 34, 54, 32);
    team = choice("legendnew_team", Tr("Equipo", "Team"));
    for (auto &r : Q("select id, name from teams where league_id <> 4 order by name")) { teamIDs.push_back(atoi(r[0].c_str())); team->AddOption(r[1]); }
    player = choice("legendnew_player", Tr("Jugador", "Player"));
    format = choice("legendnew_format", Tr("Modalidad", "Format"));
    format->AddOption(Tr("Fútbol 8", "8-a-side"));
    format->AddOption(Tr("Fútbol 11", "11-a-side"));
    team->sig_OnChange.connect(boost::bind(&LegendNewPage::FillPlayers, this));
    FillPlayers();
    grid->AddView(team, 0, 0);
    grid->AddView(player, 1, 0);
    grid->AddView(format, 2, 0);
    Gui2Button *create = new Gui2Button(windowManager, "legendnew_create", 0, 0, 54, 4.6, Tr("Empezar", "Start"));
    create->sig_OnClick.connect(boost::bind(&LegendNewPage::Create, this));
    grid->AddView(create, 3, 0);
    grid->UpdateLayout(0.4);
    this->AddView(grid);
    grid->Show();
    team->SetFocus();
    this->Show();
    return;
  }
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
  format = choice("legendnew_format", Tr("Modalidad", "Format"));
  format->AddOption(Tr("Fútbol 8", "8-a-side"));
  format->AddOption(Tr("Fútbol 11", "11-a-side"));
  Gui2Choice *rows[7] = { position, age, skin, hair, hairColor, height, format };
  for (int i = 0; i < 7; i++) grid->AddView(rows[i], i + 2, 0);
  Gui2Button *create = new Gui2Button(windowManager, "legendnew_create", 0, 0, 54, 4.6, Tr("Crear leyenda", "Create legend"));
  create->sig_OnClick.connect(boost::bind(&LegendNewPage::Create, this));
  grid->AddView(create, 9, 0);
  grid->UpdateLayout(0.4);
  this->AddView(grid);
  grid->Show();
  firstName->SetFocus();
  this->Show();
}

void LegendNewPage::FillPlayers() {
  player->ClearOptions();
  playerIDs.clear();
  if (teamIDs.empty()) return;
  for (auto &r : Q("select id, firstname, lastname, role from players where team_id = " + int_to_str(teamIDs[team->GetIndex()]) + " order by formationorder")) {
    playerIDs.push_back(atoi(r[0].c_str()));
    player->AddOption((r[1].empty() ? r[2] : r[1] + " " + r[2]) + "  (" + RoleName(r[3]) + ", " + int_to_str(ReadCardStats(playerIDs.back()).overall) + ")");
  }
}

void LegendNewPage::Create() {
  if (existing) {
    if (playerIDs.empty()) return;
    Legend::NewExisting(playerIDs[player->GetIndex()], format->GetIndex() == 1);
    windowManager->GetPagePath()->Clear();
    CreatePage(e_PageID_Legend);
    return;
  }
  std::string first = firstName->GetText(), last = lastName->GetText();
  if (last.empty()) { last = first.empty() ? Tr("Leyenda", "Legend") : first; first = ""; }
  Legend::New(first, last, ROLES[position->GetIndex()], 16 + age->GetIndex(), skin->GetIndex() + 1, HAIRS[hair->GetIndex()],
              HAIRCOLORS[hairColor->GetIndex()], (165 + height->GetIndex() * 5) / 100.0f, format->GetIndex() == 1);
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
                Tr("Media ", "Overall ") + int_to_str(ReadCardStats(Legend::PlayerID()).overall), UiStyle::MUTED);

  const float top = 19.5f, rowH = 40, row2 = top + rowH + 1, row2H = 91.5f - row2;
  // izquierda: tu jugador en 3D (sin mosaico delante: se dibuja en la escena 3D del menú) y una carta chica con sus números
  Gui2View *cardTile = this;
  UiStyle::Text(wm, this, "legend_my", 4, top, 2.2f, Tr("MI JUGADOR", "MY PLAYER"), UiStyle::GOLD);
  {
    int pw, ph;
    wm->GetCoordinates(4, top + 2, 26, 50, previewRect[0], previewRect[1], pw, ph);
    previewRect[2] = previewRect[0] + pw;
    previewRect[3] = previewRect[1] + ph;
  }
  float ch = 17, cw = PlayerCard::Width(wm, ch);
  PlayerCard *card = new PlayerCard(wm, "legend_card", 4, top + 52, ch, Legend::PlayerID());
  this->AddView(card);
  card->Show();
  const float infoX = 4 + cw + 1.5f; (void)infoX;
  if (info.state == Legend::Signed) {
    UiStyle::Text(wm, cardTile, "legend_trust", 4 + cw + 1.2f, top + 54, 2.1f, Tr("Confianza del DT: ", "Coach's trust: ") + int_to_str(info.trust) + "/100", info.trust >= Legend::STARTER_TRUST ? UiStyle::GOLD : UiStyle::WHITE)->SetMaxWidth(23.6f);
    UiStyle::Text(wm, cardTile, "legend_trust2", 4 + cw + 1.2f, top + 57.5f, 1.8f, Tr("Titular desde ", "Starter from ") + int_to_str(Legend::STARTER_TRUST), UiStyle::MUTED)->SetMaxWidth(26 - cw - 1.5f);
  }
  ShowPlayer();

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
  if (info.club >= 0) acts.push_back({ Tr("Entrenamiento (", "Training (") + int_to_str(Legend::TrainingsLeft()) + "/" + int_to_str(Legend::TRAININGS) + ")", [this] { PlayerPreview::Hide(); CreatePage(e_PageID_Legend_Training); } });
  acts.push_back({ Tr("Cambiar apariencia", "Change appearance"), boost::bind(&LegendPage::Appearance, this) });
  acts.push_back({ Tr("Guardar y salir", "Save and exit"), boost::bind(&LegendPage::GoMainMenu, this) });
  float ah = (rowH - 4) / 5;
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

void LegendPage::ShowPlayer() {
  int id = Legend::PlayerID();
  auto look = Q("select skincolor, hairstyle, haircolor, height, coalesce(eyes, 0), coalesce(eyecolor, 0), coalesce(nose, 0), coalesce(lips, 0), role from players where id = " + int_to_str(id));
  if (look.empty()) return;
  PlayerPreview::Look preview;
  preview.skin = atoi(look[0][0].c_str());
  preview.hairstyle = look[0][1];
  preview.haircolor = look[0][2];
  preview.height = (float)atof(look[0][3].c_str());
  int face[4];
  for (int f = 0; f < 4; f++) face[f] = PlayerData::ResolveFace(f, atoi(look[0][4 + f].c_str()) % (PlayerData::faceCounts[f] + 1), id, preview.skin);
  preview.eyes = face[PlayerData::faceEyes]; preview.eyeColor = face[PlayerData::faceEyeColor];
  preview.nose = face[PlayerData::faceNose]; preview.lips = face[PlayerData::faceLips];
  int club = Legend::Get().club;
  auto kit = Q("select kit_url from teams where id = " + int_to_str(club));
  if (club >= 0 && !kit.empty()) {
    std::string file = look[0][8].compare(0, 2, "GK") == 0 ? "media/objects/players/textures/goalie_kit.png" : "databases/default/" + kit[0][0] + "_kit_01.png";
    if (boost::filesystem::exists(file)) preview.kit = file;
  }
  preview.x0 = previewRect[0]; preview.y0 = previewRect[1]; preview.x1 = previewRect[2]; preview.y1 = previewRect[3];
  PlayerPreview::Show(preview);
}

// volviendo de otra pantalla (apariencia, tabla) que apagó el jugador 3D: se lo vuelve a pedir
void LegendPage::Process() {
  if (!PlayerPreview::IsVisible() && IsVisible()) ShowPlayer();
  Gui2Page::Process();
}

void LegendPage::Appearance() {
  Properties properties;
  properties.Set("playerID", Legend::PlayerID());
  properties.Set("appearance", 1);
  CreatePage(e_PageID_EditorPlayer, properties); // el editor de jugadores, sólo la apariencia; guarda en la partida de la leyenda
}

void LegendPage::CallTrial() { Legend::CallTrial(); Reload(); }
void LegendPage::Sign() { Legend::Sign(); Reload(); }
void LegendPage::Reject() { Legend::Reject(); Reload(); }
void LegendPage::Simulate() { Legend::SimulateMatch(); Reload(); }
void LegendPage::NewSeason() { Legend::NewSeason(); Reload(); }
void LegendPage::ShowTable() { PlayerPreview::Hide(); CreatePage(e_PageID_Legend_Table); }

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
  PlayerPreview::Hide();
  nextMatchF11 = Legend::IsF11(); // fútbol 8 u 11, lo que se eligió al crear la leyenda
  OpenMatchOptions(this, [] { Legend::CancelMatch(); }); // estadio, pelota, árbitro y camisetas antes de empezar
}

void LegendPage::GoMainMenu() {
  PlayerPreview::Hide();
  Legend::Close(); // todo se guarda al momento en la partida
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_MainMenu);
}

// ---------- entrenamiento ----------

LegendTrainingPage::LegendTrainingPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Gui2WindowManager *wm = windowManager;
  if (!Legend::IsActive() && Legend::SaveExists()) Legend::Open();
  int left = Legend::TrainingsLeft();
  UiStyle::Panel(wm, this, "legendtrain_bg", 5, 6, 90, 86);
  UiStyle::Title(wm, this, "legendtrain_title", 8, 8, Tr("Entrenamiento", "Training"));
  UiStyle::Text(wm, this, "legendtrain_left", 8, 14, 2.4f, Tr("Sesiones antes del próximo partido: ", "Sessions before the next match: ") + int_to_str(left) + Tr(" de ", " of ") + int_to_str(Legend::TRAININGS),
                left > 0 ? UiStyle::GOLD : UiStyle::MUTED);
  UiStyle::Text(wm, this, "legendtrain_help", 8, 17.5f, 2.0f, Tr("Minijuegos en la cancha con tu jugador. Cada acierto suma puntos a esa estadística: fácil x1, normal x2, difícil x3.",
                "On-pitch minigames with your player. Every success adds points to that stat: easy x1, normal x2, hard x3."), UiStyle::MUTED)->SetMaxWidth(84);
  UiStyle::Hints(wm, this, "legendtrain_hints", Tr("Flechas: elegir  ·  Enter: entrenar  ·  Esc: volver", "Arrows: select  ·  Enter: train  ·  Esc: back"));
  // arriba la dificultad; abajo una columna por estadística, tres minijuegos en cada una
  const char *LEVELS[3][2] = { { "Fácil  x1", "Easy  x1" }, { "Normal  x2", "Normal  x2" }, { "Difícil  x3", "Hard  x3" } };
  UiStyle::Text(wm, this, "legendtrain_lvl", 8, 21.5f, 2.2f, Tr("DIFICULTAD", "DIFFICULTY"), UiStyle::GOLD);
  for (int i = 0; i < 3; i++) {
    Gui2Button *b = new Gui2Button(wm, "legendtrain_level" + int_to_str(i), 8 + i * 21.5f, 24.5f, 20.5f, 5, Tr(LEVELS[i][0], LEVELS[i][1]));
    this->AddView(b);
    b->Show();
    b->SetTextSize(2.6f);
    b->SetToggleable(true);
    b->sig_OnClick.connect(boost::bind(&LegendTrainingPage::SetLevel, this, i));
    levels.push_back(b);
    nav.push_back(b);
  }
  const int KINDS[Legend::T_Count][3] = {
    { Drill::Penalties, Drill::FreeKicks, Drill::AttackCorners },
    { Drill::Counter, Drill::WingPlay, Drill::QuickFinish },
    { Drill::BackAndForth, Drill::HighPress, Drill::Marathon },
    { Drill::DefendCorners, Drill::DefendFreeKicks, Drill::DefendCounters } };
  Gui2Button *first = 0;
  for (int s = 0; s < Legend::T_Count; s++) {
    float x = 8 + s * 21.5f;
    UiStyle::Text(wm, this, "legendtrain_stat" + int_to_str(s), x, 34, 2.4f, Legend::TrainStatName(s), UiStyle::GOLD);
    for (int i = 0; i < 3; i++) {
      int kind = KINDS[s][i];
      Gui2Button *b = new Gui2Button(wm, "legendtrain_d" + int_to_str(kind), x, 37.5f + i * 6.5f, 20.5f, 5.5f, Tr(Drill::Name(kind), Drill::Name(kind, true)));
      this->AddView(b);
      b->Show();
      b->SetTextSize(2.5f);
      b->sig_OnClick.connect(boost::bind(&LegendTrainingPage::OnDrill, this, kind));
      if (left <= 0) b->SetActive(false); else nav.push_back(b);
      if (!first) first = b;
    }
  }
  SetLevel(1);
  if (left > 0) first->SetFocus(); else levels[1]->SetFocus();
  this->Show();
}

void LegendTrainingPage::SetLevel(int index) {
  level = index;
  for (int i = 0; i < (int)levels.size(); i++) levels[i]->SetToggled(i == index);
}

void LegendTrainingPage::ProcessWindowingEvent(WindowingEvent *event) {
  Vector3 d = event->GetDirection();
  if (!event->IsEscape() && (d.coords[0] != 0 || d.coords[1] != 0)) { UiStyle::NavigateNearest(nav, d); return; }
  Gui2Page::ProcessWindowingEvent(event);
}

void LegendTrainingPage::OnDrill(int kind) {
  if (!Legend::CanTrain()) return;
  int club = Legend::Get().club;
  auto rivals = Q("select id from teams where id != " + int_to_str(club) + " order by random() limit 1");
  if (club < 0 || rivals.empty()) return;
  Legend::BeginTraining(kind, level);
  GetMenuTask()->SetTeamIDs(int_to_str(club), rivals[0][0]);
  // como los partidos: el teclado (o el segundo mando, si hay) maneja al club de la leyenda (de local)
  const std::vector<IHIDevice*> &controllers = GetControllers();
  int size = controllers.size();
  std::vector<SideSelection> sides;
  for (int i = 0; i < size; i++) {
    SideSelection side;
    side.controllerID = i;
    side.controllerImage = 0;
    side.side = ((size > 1 && i == 1) || (size == 1 && i == 0)) ? -1 : 0;
    sides.push_back(side);
  }
  GetMenuTask()->SetControllerSetup(sides);
  nextMatchF11 = Legend::IsF11();
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_LoadingMatch); // directo, como el entrenamiento de la carrera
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
