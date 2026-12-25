#include "careerpages.hpp"

#include "pagefactory.hpp"
#include "menutask.hpp"
#include "../main.hpp"
#include "utils/gui2/widgets/image.hpp"
#include "utils/database.hpp"
#include "base/utils.hpp"
#include "../lang.hpp"
#include "../onthepitch/cinematic.hpp"
#include "uistyle.hpp"
#include "torneo.hpp"
#include "startmatch/loadingmatch.hpp"
#include "startmatch/matchoptions.hpp"

#include <algorithm>
#include <sstream>

using namespace blunted;

namespace {

  const Vector3 HIGHLIGHT(255, 210, 90);

  Gui2Caption *Text(Gui2WindowManager *wm, Gui2Page *page, const std::string &name, float x, float y, float w, float h, const std::string &text) {
    Gui2Caption *c = new Gui2Caption(wm, name, x, y, w, h, text);
    page->AddView(c);
    c->Show();
    return c;
  }

  // celular: letra un poco más grande en las pantallas de texto, e imágenes que no se estiran a lo ancho
  const float TS = UiStyle::MOBILE ? 1.25f : 1.0f;
  float IW(Gui2WindowManager *wm) { return UiStyle::MOBILE ? 1.25f / wm->GetAspectRatio() : 1.0f; }

  void Background(Gui2WindowManager *wm, Gui2Page *page, float x, float y, float w, float h) {
    Gui2Image *bg = new Gui2Image(wm, page->GetName() + "_bg", x, y, w, h);
    page->AddView(bg);
    bg->LoadImage("media/menu/backgrounds/black.png");
    bg->Show();
  }

  std::string Logo(int teamID) {
    DatabaseResult *r = GetDB()->Query("select logo_url from teams where id = " + int_to_str(teamID));
    std::string url = r->data.empty() ? "" : "databases/default/" + r->data[0][0];
    delete r;
    return url;
  }

  std::string RoleShort(const std::string &role) {
    if (role == "GK") return Tr("POR", "GK");
    if (role == "CB" || role == "LB" || role == "RB") return "DEF";
    if (role == "CF") return Tr("DEL", "FW");
    return Tr("MED", "MID");
  }

  // nombres de estilo y entrenamiento (career.cpp los guarda en español)
  std::string StyleName(int i) {
    const char *en[] = { "Defensive", "Balanced", "Attacking", "High press" };
    return LangEN() ? en[i] : Career::STYLE_NAMES[i];
  }

  std::string Pad(const std::string &s, size_t n) { return s.size() >= n ? s : s + std::string(n - s.size(), ' '); }
}

// ---------- inicio: continuar o nueva ----------

CareerStartPage::CareerStartPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  if (Torneo::IsActive()) Torneo::Close(); // una partida a la vez
  const bool m = UiStyle::MOBILE; // celular: botones grandes para tocar
  const float bw = m ? 44 : 50, bh = m ? 14 : 4;
  Background(windowManager, this, m ? 25 : 22, m ? 18 : 25, m ? 50 : 56, m ? 60 : 40);
  Text(windowManager, this, "career_start_title", m ? 28 : 25, m ? 22 : 28, 50, m ? 6 : 4, Tr("Modo carrera", "Career mode"));
  Gui2Grid *grid = new Gui2Grid(windowManager, "career_start_grid", m ? 28 : 25, m ? 33 : 36, bw, m ? 40 : 25);
  Gui2Button *first = 0;
  if (Career::SaveExists()) {
    Gui2Button *cont = new Gui2Button(windowManager, "career_button_continue", 0, 0, bw, bh, Tr("Continuar carrera", "Continue career"));
    cont->sig_OnClick.connect(boost::bind(&CareerStartPage::GoContinue, this));
    grid->AddView(cont, 0, 0);
    first = cont;
  }
  Gui2Button *fresh = new Gui2Button(windowManager, "career_button_new", 0, 0, bw, bh, Career::SaveExists() ? Tr("Nueva carrera (borra la actual)", "New career (deletes the current one)") : Tr("Nueva carrera", "New career"));
  fresh->sig_OnClick.connect(boost::bind(&CareerStartPage::GoNew, this));
  grid->AddView(fresh, 1, 0);
  if (!first) first = fresh;
  grid->UpdateLayout(m ? 1.0f : 0.5f);
  this->AddView(grid);
  grid->Show();
  if (m) { if (first != fresh) first->SetTextSize(5.5f); fresh->SetTextSize(4.5f); }
  first->SetFocus();
  this->Show();
}

void CareerStartPage::GoContinue() {
  Career::Open();
  CreatePage(e_PageID_Career);
}

void CareerStartPage::GoNew() {
  CreatePage(e_PageID_Career_New);
}

// ---------- nueva carrera: elegir club ----------

CareerNewPage::CareerNewPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  const bool m = UiStyle::MOBILE; // celular: escudos y botón grandes; se cambia de club tocando los costados
  Background(windowManager, this, m ? 15 : 25, m ? 5 : 18, m ? 70 : 50, m ? 90 : 62);
  Text(windowManager, this, "career_new_title", 28 - (m ? 10 : 0), m ? 8 : 20, 44, m ? 5 : 4, m ? Tr("Elegí tu club (tocá los costados)", "Choose your club (tap the sides)") : Tr("Elegí tu club", "Choose your club"));
  selector = new Gui2IconSelector(windowManager, "career_new_selector", 0, 0, m ? 64 : 44, m ? 46 : 26, "Club");
  DatabaseResult *r = GetDB()->Query("select id, name, logo_url from teams where league_id <> 4 order by name");
  for (auto &row : r->data) selector->AddEntry(row[0], row[1], "databases/default/" + row[2]);
  delete r;
  Gui2Button *start = new Gui2Button(windowManager, "career_new_start", 0, 0, m ? 64 : 44, m ? 13 : 4, Tr("Empezar con este club", "Start with this club"));
  start->sig_OnClick.connect(boost::bind(&CareerNewPage::GoStart, this));
  selector->sig_OnClick.connect(boost::bind(&CareerNewPage::GoStart, this));
  Gui2Grid *grid = new Gui2Grid(windowManager, "career_new_grid", m ? 18 : 28, m ? 16 : 27, m ? 64 : 44, m ? 76 : 50);
  // modalidad de toda la carrera: F8 (la de siempre) o F11 en la cancha grande
  format = new Gui2Choice(windowManager, "career_new_format", 0, 0, m ? 64 : 44, m ? 9 : 4, Tr("Modalidad", "Format"));
  format->AddOption(Tr("Fútbol 8", "8-a-side"));
  format->AddOption(Tr("Fútbol 11", "11-a-side"));
  format->SetIndex(0);
  grid->AddView(selector, 0, 0);
  grid->AddView(format, 1, 0);
  grid->AddView(start, 2, 0);
  grid->UpdateLayout(m ? 1.0f : 0.5f);
  if (m) start->SetTextSize(5.5f);
  this->AddView(grid);
  grid->Show();
  selector->SetFocus();
  this->Show();
}

static void StartingLineup();

void CareerNewPage::GoStart() {
  Career::New(format->GetIndex() == 1, atoi(selector->GetSelectedEntryID().c_str()));
  StartingLineup();
  windowManager->GetPagePath()->Clear();
  Properties properties;
  properties.Set("first", 1);
  CreatePage(e_PageID_Career_Manager, properties); // primero se arma el técnico; Listo lleva al centro de mando
}

// ---------- centro de mando ----------

namespace {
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

  std::string ResultLine(const Career::Fixture &f) {
    std::string s = Career::TeamName(f.home) + " " + int_to_str(f.homeGoals) + " - " + int_to_str(f.awayGoals) + " " + Career::TeamName(f.away);
    if (f.homePens >= 0) s += Tr("  (pen. ", "  (pens ") + int_to_str(f.homePens) + "-" + int_to_str(f.awayPens) + ")";
    return s;
  }

  std::string ShortComp(int comp) {
    const char *es[] = { "", "AP", "INT", "CL", "COPA", "SUP", "CAMP", "ANUAL", "AMIS", "FINAL" };
    return comp > 0 && comp < Career::C_Count ? es[comp] : "";
  }

  // hasta dónde llegó el club en la Copa de una temporada
  std::string CupReach(int team, int season) {
    for (const Career::Title &t : Career::Titles(team)) if (t.season == season && t.comp == Career::C_Copa) return Tr("Campeón", "Winner");
    int stage = 0;
    for (const Career::Fixture &f : Career::CompFixtures(Career::C_Copa, season)) if (f.home == team || f.away == team) stage = std::max(stage, f.stage);
    return stage ? Career::StageName(Career::C_Copa, stage) : Tr("-", "-");
  }
}

// sin partidos jugados la posición es sólo orden alfabético: no se muestra
static bool AnualPlayed(int club) {
  for (const Career::TableRow &r : Career::Table(Career::C_Anual)) if (r.team == club) return r.played > 0;
  return false;
}

// celular: arriba el club y su posición; a la izquierda el próximo partido con un botón grande para dirigirlo, y a la
// derecha las demás secciones en mosaico, como en los juegos de manager para teléfono
static void MobileHub(Gui2WindowManager *wm, CareerPage *page) {
  int club = Career::ClubID();
  Career::Matchday day = Career::Current();
  Background(wm, page, 1.5, 2.5, 97, 95);
  Gui2Image *crest = new Gui2Image(wm, "career_crest", 3, 4, 5, 12);
  page->AddView(crest); crest->LoadLogo(Logo(club)); crest->Show();
  Text(wm, page, "career_head", 9, 4.5, 50, 6.5, Career::TeamName(club))->SetColor(HIGHLIGHT);
  Text(wm, page, "career_sub", 9, 12, 50, 3.8, Tr("Temporada ", "Season ") + int_to_str(Career::Season()) + "  ·  " + (day.seasonOver ? Tr("Temporada terminada", "Season over") : Career::CompName(day.comp) + "  ·  " + Career::StageName(day.comp, day.stage, day.user.group)));

  // posición en el torneo largo que corre y en la Anual, arriba a la derecha
  int comp = day.seasonOver ? Career::C_Clausura : day.comp;
  if (comp != Career::C_Apertura && comp != Career::C_Clausura && comp != Career::C_Intermedio) comp = Career::Season() && !Career::CompFixtures(Career::C_Clausura).empty() && Career::CompFixtures(Career::C_Clausura)[0].played ? Career::C_Clausura : Career::C_Apertura;
  int group = 0;
  if (comp == Career::C_Intermedio) group = Career::TablePosition(comp, club, 1) ? 1 : 2;
  std::vector<Career::TableRow> table = Career::Table(comp, group);
  for (size_t i = 0; i < table.size(); i++) {
    if (table[i].team != club) continue;
    Text(wm, page, "career_pos", 62, 5, 34, 3.6, (comp == Career::C_Intermedio ? Tr("Intermedio ", "Intermediate ") + std::string(group == 1 ? "A" : "B") : Career::CompName(comp)) + ": " + (table[i].played ? int_to_str(i + 1) + Tr("º", "") : std::string("-")) + "  ·  " + int_to_str(table[i].points) + " pts");
    Text(wm, page, "career_pos_record", 62, 9.2, 34, 3.2, int_to_str(table[i].won) + Tr("G  ", "W  ") + int_to_str(table[i].drawn) + Tr("E  ", "D  ") + int_to_str(table[i].lost) + Tr("P", "L") + "   ·   " + Tr("Anual: ", "Annual: ") + (AnualPlayed(club) ? int_to_str(Career::TablePosition(Career::C_Anual, club)) + Tr("º", "") : std::string("-")))->SetColor(UiStyle::MUTED);
  }

  // izquierda: el partido de la fecha y sus botones
  const float x = 3.5f, w = 40.5f;
  std::vector<Gui2Button*> left;
  if (day.user.id >= 0) {
    Text(wm, page, "career_next_title", x, 19.5, w, 3.8, Tr("Próximo partido", "Next match"))->SetColor(HIGHLIGHT);
    Gui2Image *l1 = new Gui2Image(wm, "career_logo1", x + 1, 24.5, 13, 17), *l2 = new Gui2Image(wm, "career_logo2", x + w - 14, 24.5, 13, 17);
    page->AddView(l1); page->AddView(l2);
    l1->LoadLogo(Logo(day.user.home)); l2->LoadLogo(Logo(day.user.away));
    l1->Show(); l2->Show();
    Text(wm, page, "career_next_vs", x + w * 0.5f - 2.2f, 29, 6, 7, "vs")->SetColor(HIGHLIGHT);
    Text(wm, page, "career_next_home", x, 43, w, 3.8, Career::TeamName(day.user.home));
    Text(wm, page, "career_next_away", x, 47.2, w, 3.8, Tr("vs  ", "vs  ") + Career::TeamName(day.user.away))->SetColor(UiStyle::MUTED);
    left.push_back(new Gui2Button(wm, "career_b_watch", x, 53, w, 11.5, Tr("Dirigir desde el banco", "Manage from the bench")));
    left.back()->sig_OnClick.connect(boost::bind(&CareerPage::Play, page, false));
    left.push_back(new Gui2Button(wm, "career_b_play", x, 66, w * 0.5f - 0.5f, 9, Tr("Jugar partido", "Play match")));
    left.back()->sig_OnClick.connect(boost::bind(&CareerPage::Play, page, true));
    left.push_back(new Gui2Button(wm, "career_b_sim", x + w * 0.5f + 0.5f, 66, w * 0.5f - 0.5f, 9, Tr("Simular", "Simulate")));
    left.back()->sig_OnClick.connect(boost::bind(&CareerPage::Simulate, page));
  } else if (!day.seasonOver) {
    Text(wm, page, "career_next_title", x, 19.5, w, 3.8, Tr("Esta fecha no jugamos", "We don't play this round"))->SetColor(HIGHLIGHT);
    Text(wm, page, "career_next_why", x, 25, w, 3.4, Career::CompName(day.comp) + ": " + Career::StageName(day.comp, day.stage));
    left.push_back(new Gui2Button(wm, "career_b_sim", x, 53, w, 11.5, Tr("Simular fecha", "Simulate round")));
    left.back()->sig_OnClick.connect(boost::bind(&CareerPage::Simulate, page));
  } else {
    std::string champ;
    for (const Career::Title &title : Career::Titles()) if (title.season == Career::Season() && title.comp == Career::C_Definicion) champ = Career::TeamName(title.team);
    Text(wm, page, "career_champion", x, 19.5, w, 3.8, Career::CompName(Career::C_Definicion) + " " + int_to_str(Career::Season()))->SetColor(HIGHLIGHT);
    Text(wm, page, "career_champion_team", x, 25, w, 5, champ);
    left.push_back(new Gui2Button(wm, "career_b_season", x, 53, w, 11.5, Tr("Empezar la temporada ", "Start season ") + int_to_str(Career::Season() + 1)));
    left.back()->sig_OnClick.connect(boost::bind(&CareerPage::NewSeason, page));
  }
  for (size_t i = 0; i < left.size(); i++) { page->AddView(left[i]); left[i]->Show(); left[i]->SetTextSize(i == 0 ? 5.2f : 4.2f); }
  // la crónica de la última fecha, partida en renglones (los textos no se ajustan solos)
  std::vector<std::string> lines = Wrap(Career::News(), 58);
  for (size_t i = 0; i < lines.size() && i < 4; i++) Text(wm, page, "career_news" + int_to_str(i), x, 78.5f + i * 3.7f, w, 3, lines[i])->SetColor(UiStyle::MUTED);

  // derecha: secciones en mosaico (2 columnas, la cruceta también se mueve por la grilla)
  struct Link { const char *name, *es, *en; int page; };
  const Link links[] = {
    { "career_b_squad", "Táctica", "Tactics", e_PageID_Career_Squad },
    { "career_b_table", "Torneos", "Competitions", e_PageID_Career_Table },
    { "career_b_training", "Entrenamiento", "Training", e_PageID_Career_Training },
    { "career_b_manager", "Mi manager", "My manager", e_PageID_Career_Manager },
    { "career_b_stats", "Estadísticas", "Statistics", e_PageID_Career_Stats },
    { "career_b_trophies", "Vitrina", "Trophies", e_PageID_Career_Trophies },
    { "career_b_stadium", "Estadio", "Stadium", e_PageID_Career_Stadium },
  };
  Gui2Grid *grid = new Gui2Grid(wm, "career_grid", 46.5, 19.5, 50, 76);
  std::vector<Gui2Button*> tiles;
  for (const Link &l : links) {
    tiles.push_back(new Gui2Button(wm, l.name, 0, 0, 24.2f, 17, Tr(l.es, l.en)));
    tiles.back()->sig_OnClick.connect(boost::bind(static_cast<void (Gui2Page::*)(int, void*)>(&Gui2Page::CreatePage), page, l.page, (void*)0));
  }
  tiles.push_back(new Gui2Button(wm, "career_b_menu", 0, 0, 24.2f, 17, Tr("Guardar y salir", "Save and exit")));
  tiles.back()->sig_OnClick.connect(boost::bind(&CareerPage::GoMainMenu, page));
  for (size_t i = 0; i < tiles.size(); i++) grid->AddView(tiles[i], i / 2, i % 2);
  grid->UpdateLayout(0.5);
  page->AddView(grid);
  grid->Show();
  for (Gui2Button *t : tiles) t->SetTextSize(5);
  if (day.user.id >= 0 && Career::DrillAvailable()) tiles[2]->SetColor(HIGHLIGHT); // entrenamiento pendiente

  left.front()->SetFocus();
  page->Show();
}

CareerPage::CareerPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  if (UiStyle::MOBILE) { MobileHub(windowManager, this); return; }
  // como el Central del modo carrera del FC: barra de título, el club debajo y todo en mosaicos
  Gui2WindowManager *wm = windowManager;
  int club = Career::ClubID();
  Career::Matchday day = Career::Current();
  UiStyle::Title(wm, this, "career_title", 8, 5, Tr("Modo carrera", "Career mode"));
  UiStyle::CrestImage(wm, this, "career_crest", 5.6f, 13.1f, 4.4f, Logo(club));
  Gui2Caption *head = UiStyle::Text(wm, this, "career_head", 8, 14, 2.8f, Career::TeamName(club), UiStyle::GOLD);
  UiStyle::Text(wm, this, "career_sub", 8 + head->GetTextWidthPercent() + 1.5f, 14.3f, 2.3f, Tr("Temporada ", "Season ") + int_to_str(Career::Season()) + "   ·   " +
                (day.seasonOver ? Tr("Temporada terminada", "Season over") : Career::CompName(day.comp) + "  ·  " + Career::StageName(day.comp, day.stage, day.user.group)), UiStyle::MUTED);

  const float top = 19.5f, rowH = 40, row2 = top + rowH + 1, row2H = 91.5f - row2;
  // el partido de la fecha: el mosaico grande
  bool match = day.user.id >= 0;
  float aw = match ? 45 : 66;
  Gui2Button *a = UiStyle::Tile(wm, this, "career_t_next", 4, top, aw, rowH, match ? Tr("Próximo partido", "Next match") + "  ·  " + Career::CompName(day.comp) :
                                day.seasonOver ? Tr("Temporada terminada", "Season over") : Tr("Esta fecha no jugamos", "We don't play this round"));
  nav.push_back(a);
  if (match) {
    for (int s = 0; s < 2; s++) {
      int team = s == 0 ? day.user.home : day.user.away;
      float cx = aw * (s == 0 ? 0.24f : 0.76f);
      UiStyle::CrestImage(wm, a, "career_next_c" + int_to_str(s), cx, 6, 15, Logo(team));
      UiStyle::Centered(wm, a, "career_next_n" + int_to_str(s), cx, 22.5f, 2.6f, Career::TeamName(team), aw * 0.44f, team == club ? UiStyle::GOLD : UiStyle::WHITE);
    }
    UiStyle::Centered(wm, a, "career_next_vs", aw * 0.5f, 11, 5, "VS", 8, UiStyle::GOLD);
    UiStyle::Centered(wm, a, "career_next_stage", aw * 0.5f, 26.5f, 2.0f, Career::StageName(day.comp, day.stage, day.user.group), aw - 4, UiStyle::MUTED);
    UiStyle::TileAction(wm, a, Tr("Jugar partido", "Play match"), 3.6f);
    a->sig_OnClick.connect(boost::bind(&CareerPage::Play, this, true));
    Gui2Button *b = UiStyle::Tile(wm, this, "career_t_watch", 50, top, 20, rowH * 0.5f - 0.5f, "");
    UiStyle::Text(wm, b, "career_watch_t", 1.2f, 5.5f, 2.8f, Tr("Dirigir desde", "Manage from"));
    UiStyle::Text(wm, b, "career_watch_t2", 1.2f, 8.8f, 2.8f, Tr("el banco", "the bench"));
    UiStyle::Text(wm, b, "career_watch_d", 1.2f, 13.6f, 1.9f, Tr("Mirás y hacés los cambios", "Watch and make the changes"), UiStyle::MUTED)->SetMaxWidth(17.6f);
    b->sig_OnClick.connect(boost::bind(&CareerPage::Play, this, false));
    nav.push_back(b);
    Gui2Button *c = UiStyle::Tile(wm, this, "career_t_sim", 50, top + rowH * 0.5f + 0.5f, 20, rowH * 0.5f - 0.5f, "");
    UiStyle::Text(wm, c, "career_sim_t", 1.2f, 5.5f, 2.8f, Tr("Simular", "Simulate"));
    UiStyle::Text(wm, c, "career_sim_t2", 1.2f, 8.8f, 2.8f, Tr("resultado", "result"));
    UiStyle::Text(wm, c, "career_sim_d", 1.2f, 13.6f, 1.9f, Tr("Se juega al instante", "Played instantly"), UiStyle::MUTED)->SetMaxWidth(17.6f);
    c->sig_OnClick.connect(boost::bind(&CareerPage::Simulate, this));
    nav.push_back(c);
  } else if (!day.seasonOver) {
    UiStyle::Centered(wm, a, "career_next_why", aw * 0.5f, 15, 3.2f, Career::CompName(day.comp) + ": " + Career::StageName(day.comp, day.stage), aw - 4);
    UiStyle::TileAction(wm, a, Tr("Simular fecha", "Simulate round"), 3.6f);
    a->sig_OnClick.connect(boost::bind(&CareerPage::Simulate, this));
  } else {
    std::string champ;
    for (const Career::Title &title : Career::Titles()) if (title.season == Career::Season() && title.comp == Career::C_Definicion) champ = Career::TeamName(title.team);
    UiStyle::Centered(wm, a, "career_champ_l", aw * 0.5f, 9, 2.4f, Career::CompName(Career::C_Definicion) + " " + int_to_str(Career::Season()), aw - 4, UiStyle::MUTED);
    UiStyle::Centered(wm, a, "career_champ", aw * 0.5f, 13.5f, 5, champ, aw - 4, UiStyle::GOLD);
    UiStyle::TileAction(wm, a, Tr("Empezar la temporada ", "Start season ") + int_to_str(Career::Season() + 1), 3.6f);
    a->sig_OnClick.connect(boost::bind(&CareerPage::NewSeason, this));
  }

  auto link = [&](Gui2Button *t, int id) { t->sig_OnClick.connect(boost::bind(static_cast<void (Gui2Page::*)(int, void*)>(&Gui2Page::CreatePage), this, id, (void*)0)); nav.push_back(t); };

  // la tabla del torneo largo que corre, alrededor del club
  int comp = day.seasonOver ? Career::C_Clausura : day.comp;
  if (comp != Career::C_Apertura && comp != Career::C_Clausura && comp != Career::C_Intermedio) comp = Career::Season() && !Career::CompFixtures(Career::C_Clausura).empty() && Career::CompFixtures(Career::C_Clausura)[0].played ? Career::C_Clausura : Career::C_Apertura;
  int group = 0;
  if (comp == Career::C_Intermedio) group = Career::TablePosition(comp, club, 1) ? 1 : 2;
  std::vector<Career::TableRow> table = Career::Table(comp, group);
  const float tw = 25;
  Gui2Button *d = UiStyle::Tile(wm, this, "career_t_table", 71, top, tw, rowH, comp == Career::C_Intermedio ? Tr("Intermedio ", "Intermediate ") + std::string(group == 1 ? "A" : "B") : Career::CompName(comp));
  int mine = 0;
  for (size_t i = 0; i < table.size(); i++) if (table[i].team == club) mine = i;
  const int rows = 7;
  int first = std::max(0, std::min<int>(mine - rows / 2, (int)table.size() - rows));
  UiStyle::Text(wm, d, "career_tab_h", tw - 5, 4.6f, 1.8f, "PTS", UiStyle::MUTED);
  for (int k = 0; k < rows && first + k < (int)table.size(); k++) {
    const Career::TableRow &r = table[first + k];
    Vector3 color = r.team == club ? UiStyle::GOLD : UiStyle::WHITE;
    float ry = 7.6f + k * 3.6f;
    UiStyle::Text(wm, d, "career_tab_n" + int_to_str(k), 1.2f, ry, 2.2f, int_to_str(first + k + 1) + ". " + r.name, color)->SetMaxWidth(tw - 8);
    UiStyle::Text(wm, d, "career_tab_p" + int_to_str(k), tw - 5, ry, 2.2f, int_to_str(r.points), color);
  }
  UiStyle::TileAction(wm, d, Tr("Torneos y tablas", "Competitions"), 2.8f);
  link(d, e_PageID_Career_Table);

  // abajo: táctica, resultados, entrenamiento, vitrina y la columna de lo demás
  Gui2Button *e = UiStyle::Tile(wm, this, "career_t_squad", 4, row2, 22, row2H, Tr("Táctica", "Tactics"));
  UiStyle::Text(wm, e, "career_squad_f", 1.2f, 6.5f, 5.5f, Career::FormationName(Career::Formation(), Career::IsF11()));
  UiStyle::Text(wm, e, "career_squad_s", 1.2f, 13.5f, 2.2f, StyleName(Career::Style()), UiStyle::MUTED)->SetMaxWidth(19.6f);
  UiStyle::Text(wm, e, "career_squad_m", 1.2f, 16.6f, 2.0f, Career::IsF11() ? Tr("Fútbol 11", "11-a-side") : Tr("Fútbol 8", "8-a-side"), UiStyle::MUTED);
  UiStyle::TileAction(wm, e, Tr("Táctica y alineación", "Tactics and line-up"), 2.8f);
  link(e, e_PageID_Career_Squad);

  Gui2Button *f = UiStyle::Tile(wm, this, "career_t_club", 27, row2, 22, row2H, Tr("Últimos resultados", "Latest results"));
  std::vector<Career::Fixture> last = Career::LastUserResults(5);
  if (last.empty()) UiStyle::Text(wm, f, "career_last_none", 1.2f, 6, 2.0f, Tr("Todavía sin partidos", "No matches yet"), UiStyle::MUTED);
  for (size_t i = 0; i < last.size(); i++) {
    const Career::Fixture &r = last[last.size() - 1 - i]; // de la más vieja a la última
    int mineG = r.home == club ? r.homeGoals : r.awayGoals, theirs = r.home == club ? r.awayGoals : r.homeGoals;
    bool won = mineG > theirs || (mineG == theirs && r.homePens >= 0 && (r.home == club ? r.homePens > r.awayPens : r.awayPens > r.homePens));
    bool lost = mineG < theirs || (mineG == theirs && r.homePens >= 0 && !won);
    UiStyle::Text(wm, f, "career_last_" + int_to_str(i), 1.2f + i * 4, 5.5f, 4, won ? Tr("G", "W") : lost ? Tr("P", "L") : Tr("E", "D"), won ? UiStyle::GOLD : lost ? UiStyle::MUTED : UiStyle::WHITE);
  }
  std::vector<std::string> news = Wrap(Career::News(), 34);
  for (size_t i = 0; i < news.size() && i < 3; i++) UiStyle::Text(wm, f, "career_news" + int_to_str(i), 1.2f, 11.5f + i * 2.7f, 1.8f, news[i], UiStyle::MUTED)->SetMaxWidth(19.6f);
  UiStyle::TileAction(wm, f, Tr("Estadísticas del club", "Club statistics"), 2.8f);
  link(f, e_PageID_Career_Stats);

  Gui2Button *g = UiStyle::Tile(wm, this, "career_t_training", 50, row2, 14.5f, row2H, Tr("Entrenamiento", "Training"));
  bool pending = match && Career::DrillAvailable();
  UiStyle::Text(wm, g, "career_tr_state", 1.2f, 7, 3.2f, !match ? Tr("Sin partido", "No match") : pending ? Tr("Pendiente", "Pending") : Tr("Hecho", "Done"),
                pending ? UiStyle::GOLD : UiStyle::MUTED)->SetMaxWidth(12.1f);
  UiStyle::Text(wm, g, "career_tr_d", 1.2f, 12, 1.8f, Tr("Uno por fecha", "One per round"), UiStyle::MUTED)->SetMaxWidth(12.1f);
  UiStyle::TileAction(wm, g, Tr("Entrenar", "Train"), 2.8f);
  link(g, e_PageID_Career_Training);

  Gui2Button *h = UiStyle::Tile(wm, this, "career_t_trophies", 65.5f, row2, 14.5f, row2H, Tr("Vitrina", "Trophies"));
  int titles = Career::Titles(club).size();
  UiStyle::Text(wm, h, "career_tro_n", 1.2f, 5.5f, 7, int_to_str(titles), titles ? UiStyle::GOLD : UiStyle::WHITE);
  UiStyle::Text(wm, h, "career_tro_d", 1.2f, 13, 1.9f, titles == 1 ? Tr("título", "title") : Tr("títulos", "titles"), UiStyle::MUTED);
  UiStyle::TileAction(wm, h, Tr("Vitrina y premios", "Trophy room"), 2.8f);
  link(h, e_PageID_Career_Trophies);

  struct Mini { const char *name, *es, *en; int page; };
  const Mini minis[] = {
    { "career_t_stadium", "Estadio", "Stadium", e_PageID_Career_Stadium },
    { "career_t_manager", "Mi manager", "My manager", e_PageID_Career_Manager },
    { "career_t_menu", "Guardar y salir", "Save and exit", -1 },
  };
  float sh = (row2H - 2) / 3;
  for (int i = 0; i < 3; i++) {
    Gui2Button *t = UiStyle::Tile(wm, this, minis[i].name, 81, row2 + i * (sh + 1), 15, sh, "");
    UiStyle::Text(wm, t, std::string(minis[i].name) + "_t", 1.2f, (sh - 2.6f) * 0.5f, 2.6f, Tr(minis[i].es, minis[i].en))->SetMaxWidth(12.6f);
    if (minis[i].page >= 0) link(t, minis[i].page);
    else { t->sig_OnClick.connect(boost::bind(&CareerPage::GoMainMenu, this)); nav.push_back(t); }
  }

  a->SetFocus();
  this->Show();
}

void CareerPage::Play(bool control) {
  Career::Matchday day = Career::Current();
  if (day.user.id < 0) return;
  Career::BeginUserMatch(day.user.id);
  nextMatchF11 = Career::IsF11(); // los entrenamientos y la visita a la cancha siguen en F8
  StartCareerMatch(windowManager, this, day.user.home, day.user.away, control, true);
}

void StartCareerMatch(Gui2WindowManager *windowManager, Gui2Page *page, int home, int away, bool control, bool options) {
  GetMenuTask()->SetTeamIDs(int_to_str(home), int_to_str(away));
  // como el inicio rápido del juego: el teclado (o el primer mando, si hay) maneja al club del usuario
  const std::vector<IHIDevice*> &controllers = GetControllers();
  int size = controllers.size();
  std::vector<SideSelection> sides;
  for (int i = 0; i < size; i++) {
    SideSelection side;
    side.controllerID = i;
    side.controllerImage = 0;
    side.side = 0;
    if (control && ((size > 1 && i == 1) || (size == 1 && i == 0))) side.side = home == Career::ClubID() ? -1 : 1;
    sides.push_back(side);
  }
  GetMenuTask()->SetControllerSetup(sides);
  if (options) { OpenMatchOptions(page, [] { Career::CancelUserMatch(); }); return; } // los partidos (no el entrenamiento ni la visita a la cancha)
  windowManager->GetPagePath()->Clear();
  page->CreatePage(e_PageID_LoadingMatch);
}

void CareerPage::Simulate() {
  Career::SimulateMatchday();
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_Career);
}

void CareerPage::NewSeason() {
  Career::NewSeason();
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_Career);
}

void CareerPage::GoMainMenu() {
  Career::Close(); // todo se guarda al momento en la partida
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_MainMenu);
}

void CareerPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape()) { GoMainMenu(); return; }
  Vector3 d = event->GetDirection();
  if (!nav.empty() && (d.coords[0] != 0 || d.coords[1] != 0)) { UiStyle::NavigateNearest(nav, d); return; } // mosaicos: al más cercano en esa dirección
  Gui2Page::ProcessWindowingEvent(event);
}

// ---------- torneos: tablas, cuadros y goleadores ----------

int CareerTablePage::view = 0;

namespace {
  enum View { V_Apertura, V_Intermedio, V_Clausura, V_Anual, V_Copa, V_Finales, V_Goleadores, V_Count };

  std::string ViewName(int v) {
    switch (v) {
      case V_Apertura: return Career::CompName(Career::C_Apertura);
      case V_Intermedio: return Career::CompName(Career::C_Intermedio);
      case V_Clausura: return Career::CompName(Career::C_Clausura);
      case V_Anual: return Career::CompName(Career::C_Anual);
      case V_Copa: return Career::CompName(Career::C_Copa);
      case V_Finales: return Tr("Finales y amistosos", "Finals and friendlies");
      case V_Goleadores: return Tr("Goleadores", "Top scorers");
    }
    return "";
  }

  void TableGrid(Gui2WindowManager *wm, Gui2Page *page, const std::string &name, float x, float y, float w, const std::vector<Career::TableRow> &table, bool compact, int club = -1) {
    Gui2Grid *grid = new Gui2Grid(wm, name, x, y, w, 80);
    const char *headsES[] = { "#", "Club", "PJ", "G", "E", "P", "GF", "GC", "DG", "Pts" };
    const char *headsEN[] = { "#", "Club", "P", "W", "D", "L", "GF", "GA", "GD", "Pts" };
    const char **heads = LangEN() ? headsEN : headsES;
    // compacta (dos grupos lado a lado): #, club, PJ, DG, Pts
    std::vector<int> cols = compact ? std::vector<int>{ 0, 1, 2, 8, 9 } : std::vector<int>{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };
    const float widths[] = { 3.5f, compact ? 22.0f : 34.0f, 4.5f, 4.5f, 4.5f, 4.5f, 4.5f, 4.5f, 5, 5 };
    if (club < 0) club = Career::ClubID();
    // celular: renglones tan altos como entren (hasta 4.2) en lo que queda de pantalla
    const float rh = UiStyle::MOBILE ? std::max(2.4f, std::min(4.2f, (compact ? 38 : 96 - y) / (table.size() + 1) - 0.3f)) : 3.2f;
    for (size_t c = 0; c < cols.size(); c++) grid->AddView(new Gui2Caption(wm, name + "_h" + int_to_str(c), 0, 0, widths[cols[c]], rh, heads[cols[c]]), 0, c);
    for (size_t i = 0; i < table.size(); i++) {
      const Career::TableRow &t = table[i];
      std::string v[] = { int_to_str(i + 1), t.name, int_to_str(t.played), int_to_str(t.won), int_to_str(t.drawn), int_to_str(t.lost),
                          int_to_str(t.goalsFor), int_to_str(t.goalsAgainst), int_to_str(t.goalsFor - t.goalsAgainst), int_to_str(t.points) };
      for (size_t c = 0; c < cols.size(); c++) {
        Gui2Caption *cap = new Gui2Caption(wm, name + "_" + int_to_str(i) + "_" + int_to_str(c), 0, 0, widths[cols[c]], rh, v[cols[c]]);
        if (t.team == club) cap->SetColor(HIGHLIGHT);
        grid->AddView(cap, i + 1, c);
      }
    }
    grid->UpdateLayout(0.3, 0.3, 0.15, 0.15);
    page->AddView(grid);
    grid->Show();
  }

  // partidos de eliminación, por ronda: título de la ronda y un renglón por cruce
  float KnockoutList(Gui2WindowManager *wm, Gui2Page *page, const std::string &name, float x, float y, float w, int comp, const std::vector<int> &stages) {
    int club = Career::ClubID(), n = 0;
    for (int stage : stages) {
      std::vector<Career::Fixture> games;
      for (const Career::Fixture &f : Career::CompFixtures(comp)) if (f.stage == stage) games.push_back(f);
      Text(wm, page, name + int_to_str(n++), x, y, w, 2.8, Career::StageName(comp, stage) + (comp == Career::C_Supercopa ? "" : ""))->SetColor(HIGHLIGHT);
      y += 3.3f;
      if (games.empty()) { Text(wm, page, name + int_to_str(n++), x + 2, y, w - 2, 2.4, Tr("(todavía no se sorteó)", "(not drawn yet)")); y += 3.0f; }
      for (const Career::Fixture &f : games) {
        std::string line = f.played ? ResultLine(f) : Career::TeamName(f.home) + "  vs  " + Career::TeamName(f.away);
        Gui2Caption *c = Text(wm, page, name + int_to_str(n++), x + 2, y, w - 2, 2.4, line);
        if (f.home == club || f.away == club) c->SetColor(HIGHLIGHT);
        y += 3.0f;
      }
      y += 1.2f;
    }
    return y;
  }
}

CareerTablePage::CareerTablePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  view = (view % V_Count + V_Count) % V_Count;
  float top = 13;
  if (UiStyle::MOBILE) {
    // celular: una pestaña por torneo arriba, como en los manager de teléfono
    Background(windowManager, this, 2, 3, 96, 94);
    const char *tabEs[V_Count] = { "Apertura", "Intermedio", "Clausura", "Anual", "Copa", "Finales", "Goleadores" };
    const char *tabEn[V_Count] = { "Apertura", "Intermediate", "Clausura", "Annual", "Cup", "Finals", "Scorers" };
    float tw = (92 - (V_Count - 1) * 0.6f) / V_Count;
    for (int i = 0; i < V_Count; i++) {
      Gui2Button *b = new Gui2Button(windowManager, "table_tab" + int_to_str(i), 4 + i * (tw + 0.6f), 5, tw, 8, Tr(tabEs[i], tabEn[i]));
      b->SetToggleable(true);
      b->SetToggled(i == view);
      b->sig_OnClick.connect(boost::bind(&CareerTablePage::Go, this, i));
      this->AddView(b);
      b->Show();
      b->SetTextSize(4);
    }
    Text(windowManager, this, "table_title", 4, 14.5f, 90, 4, ViewName(view) + " " + int_to_str(Career::Season()))->SetColor(HIGHLIGHT);
    top = 20;
  } else {
  Background(windowManager, this, 5, 4, 90, 92);
  Text(windowManager, this, "table_title", 8, 5, 84, 4, "<  " + ViewName(view) + " " + int_to_str(Career::Season()) + "  >")->SetColor(HIGHLIGHT);
  Text(windowManager, this, "table_help", 8, 9.5, 84, 2.3, Tr("Izquierda / derecha: otro torneo   ·   Esc: volver", "Left / right: another competition   ·   Esc: back"));
  }
  switch (view) {
    case V_Apertura: TableGrid(windowManager, this, "table_ap", 8, top, 84, Career::Table(Career::C_Apertura), false); break;
    case V_Clausura: TableGrid(windowManager, this, "table_cl", 8, top, 84, Career::Table(Career::C_Clausura), false); break;
    case V_Anual: TableGrid(windowManager, this, "table_an", 8, top, 84, Career::Table(Career::C_Anual), false); break;
    case V_Intermedio: {
      if (Career::Table(Career::C_Intermedio, 1).empty()) { Text(windowManager, this, "table_none", 8, top, 84, 3, Tr("Se arma al terminar el Apertura: los impares al grupo A, los pares al B.", "It starts after the Apertura: odd positions to group A, even to group B.")); break; }
      Text(windowManager, this, "table_ga", 8, top, 40, 3, Tr("Grupo A", "Group A"));
      Text(windowManager, this, "table_gb", 51, top, 40, 3, Tr("Grupo B", "Group B"));
      TableGrid(windowManager, this, "table_g1", 8, top + 3.5f, 41, Career::Table(Career::C_Intermedio, 1), true);
      TableGrid(windowManager, this, "table_g2", 51, top + 3.5f, 41, Career::Table(Career::C_Intermedio, 2), true);
      KnockoutList(windowManager, this, "table_if", 8, top + 42, 84, Career::C_Intermedio, { 10 });
      break;
    }
    case V_Copa:
      KnockoutList(windowManager, this, "table_c1", 8, top, 41, Career::C_Copa, { 1, 2 });
      KnockoutList(windowManager, this, "table_c2", 51, top, 41, Career::C_Copa, { 3, 4, 5 });
      break;
    case V_Finales: {
      float y = KnockoutList(windowManager, this, "table_sc", 8, top, 84, Career::C_Supercopa, { 1 });
      Text(windowManager, this, "table_def", 8, y + 1, 84, 3, Career::CompName(Career::C_Definicion));
      Text(windowManager, this, "table_def2", 8, y + 4.5f, 84, 2.3, Tr("Semifinal: campeón del Apertura vs. campeón del Clausura. Final: contra el primero de la Anual.", "Semi-final: Apertura winner vs. Clausura winner. Final: against the annual table leader."));
      y = KnockoutList(windowManager, this, "table_d", 8, y + 8, 84, Career::C_Definicion, { 1, 2 });
      // los campeones de las dos ligas (Creadores vs. clubes reales) y los amistosos de pretemporada
      y = KnockoutList(windowManager, this, "table_fc", 8, y, 84, Career::C_Final, { 1 });
      KnockoutList(windowManager, this, "table_am", 8, y, 84, Career::C_Amistoso, { 1, 2, 3 });
      break;
    }
    case V_Goleadores: {
      std::vector<Career::Scorer> top15 = Career::TopScorers(Career::Season(), 0, 18);
      if (top15.empty()) Text(windowManager, this, "table_none", 8, top, 84, 3, Tr("Todavía no hay goles.", "No goals yet."));
      int club = Career::ClubID();
      for (size_t i = 0; i < top15.size(); i++) {
        float y = top + i * (UiStyle::MOBILE ? 4.1f : 4.2f);
        Gui2Caption *a = Text(windowManager, this, "table_s" + int_to_str(i) + "a", 8, y, 6, 3, int_to_str(i + 1));
        Gui2Caption *b = Text(windowManager, this, "table_s" + int_to_str(i) + "b", 14, y, 34, 3, Career::PlayerName(top15[i].player));
        Gui2Caption *c = Text(windowManager, this, "table_s" + int_to_str(i) + "c", 50, y, 34, 3, Career::TeamName(top15[i].team));
        Gui2Caption *d = Text(windowManager, this, "table_s" + int_to_str(i) + "d", 86, y, 6, 3, int_to_str(top15[i].goals));
        if (top15[i].team == club) for (Gui2Caption *x : { a, b, c, d }) x->SetColor(HIGHLIGHT);
      }
      break;
    }
  }
  this->SetFocus();
  this->Show();
}

void CareerTablePage::ProcessWindowingEvent(WindowingEvent *event) {
  Vector3 d = event->GetDirection();
  if (d.coords[0] != 0 && !event->IsEscape()) {
    view += d.coords[0] > 0 ? 1 : -1;
    windowManager->GetPagePath()->Pop(); // se reemplaza a sí misma: Esc sigue volviendo al centro de mando
    CreatePage(e_PageID_Career_Table);
    return;
  }
  Gui2Page::ProcessWindowingEvent(event);
}

void CareerTablePage::Go(int newView) {
  if (newView == view) return;
  view = newView;
  windowManager->GetPagePath()->Pop();
  CreatePage(e_PageID_Career_Table);
}

void CareerTableGrid(Gui2WindowManager *wm, Gui2Page *page, const std::string &name, float x, float y, float w, const std::vector<Career::TableRow> &table, int highlightTeam) {
  TableGrid(wm, page, name, x, y, w, table, false, highlightTeam);
}

// ---------- la cancha del club ----------

CareerStadiumPage::CareerStadiumPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  int stage = Career::StadiumStage();
  Background(windowManager, this, 3, 4, 94, 92);
  Text(windowManager, this, "stadium_title", 6, 5, 88, 4, Tr("Cancha de ", "Home ground: ") + Career::TeamName(Career::ClubID()))->SetColor(HIGHLIGHT);

  auto picture = [&](const std::string &name, int s, float x, float y, float w, float h) {
    Gui2Image *img = new Gui2Image(windowManager, name, x, y, w, h);
    this->AddView(img);
    img->LoadImage(Career::StadiumImage(s));
    img->Show();
  };
  auto lines = [&](const std::string &name, const std::string &text, float x, float y, size_t width) {
    std::vector<std::string> l = Wrap(text, width);
    for (size_t i = 0; i < l.size() && i < 3; i++) Text(windowManager, this, name + int_to_str(i), x, y + i * 3.2f, 44, 2.5f * TS, l[i]);
  };

  // la de ahora
  Text(windowManager, this, "stadium_now", 6, 11, 44, 3 * TS, Tr("Etapa ", "Stage ") + int_to_str(stage) + Tr(" de ", " of ") + int_to_str(Career::STADIUM_STAGES) + "  ·  " + Career::StadiumStageName(stage));
  picture("stadium_img", stage, 6, 15.5f, 44 * IW(windowManager), 41);
  lines("stadium_desc", Career::StadiumStageDesc(stage), 6, 58, 44);
  Text(windowManager, this, "stadium_away", 6, 70, 44, 2.4f * TS, Tr("De visitante se juega en la cancha del rival:", "Away matches are played at the rival's ground:"));
  Text(windowManager, this, "stadium_away2", 6, 73.2f, 44, 2.4f * TS, Tr("La Torre, La Estación o El Faro.", "La Torre, La Estación or El Faro."));

  // la siguiente y los objetivos
  float x = 54;
  if (stage >= Career::STADIUM_STAGES) {
    Text(windowManager, this, "stadium_max", x, 11, 40, 3 * TS, Tr("¡Llegamos al Súper Estadio!", "We made it to the Super Stadium!"))->SetColor(HIGHLIGHT);
    Text(windowManager, this, "stadium_max2", x, 15, 40, 2.5f * TS, Tr("No hay más mejoras: es la mejor cancha de la liga.", "No more upgrades: it's the best ground in the league."));
    this->SetFocus(); // sin botones: la página toma el Esc
    this->Show();
    return;
  }
  Text(windowManager, this, "stadium_next", x, 11, 40, 3 * TS, Tr("Próxima etapa: ", "Next stage: ") + Career::StadiumStageName(stage + 1));
  picture("stadium_next_img", stage + 1, x, 15.5f, 26 * IW(windowManager), 24);
  lines("stadium_next_desc", Career::StadiumStageDesc(stage + 1), x, 41, 40);
  Text(windowManager, this, "stadium_goals", x, 51, 40, 3 * TS, Tr("Para desbloquearla", "To unlock it"));
  std::vector<Career::StadiumGoal> goals = Career::StadiumGoals();
  for (size_t i = 0; i < goals.size(); i++) {
    float y = 55.5f + i * 4.2f;
    Gui2Caption *t = Text(windowManager, this, "stadium_goal" + int_to_str(i), x, y, 33, 2.6f * TS, goals[i].text);
    Gui2Caption *n = Text(windowManager, this, "stadium_goal_n" + int_to_str(i), x + 34, y, 7, 2.6f * TS, int_to_str(goals[i].have) + " / " + int_to_str(goals[i].need));
    if (goals[i].Done()) { t->SetColor(HIGHLIGHT); n->SetColor(HIGHLIGHT); }
  }
  // recorrer la cancha actual en 3D (Cinematic::RequestTour, onthepitch/cinematic.cpp)
  Gui2Button *tour = new Gui2Button(windowManager, "stadium_tour", 6, 78, 32, UiStyle::MOBILE ? 8 : 4.5f, Tr("Recorrer el estadio", "Tour the stadium"));
  tour->sig_OnClick.connect(boost::bind(&CareerStadiumPage::Tour, this));
  this->AddView(tour);
  tour->Show();
  if (Career::CanUpgradeStadium()) {
    Gui2Button *b = new Gui2Button(windowManager, "stadium_upgrade", x, UiStyle::MOBILE ? 84 : 82, 32, UiStyle::MOBILE ? 8 : 4.5f, Tr("Mejorar la cancha", "Upgrade the ground"));
    b->sig_OnClick.connect(boost::bind(&CareerStadiumPage::Upgrade, this));
    this->AddView(b);
    b->Show();
    b->SetFocus();
  } else {
    Text(windowManager, this, "stadium_locked", x, 82, 40, 2.5f * TS, Tr("Cumplí todos los objetivos para poder mejorarla.", "Meet every goal to unlock the upgrade."));
    tour->SetFocus();
  }
  this->Show();
}

void CareerStadiumPage::Tour() {
  // la cancha propia (sin partido pendiente, Career::MatchStadium da la de local) con un rival cualquiera, sólo para cargarla
  int club = Career::ClubID(), rival = 0;
  for (const Career::TableRow &r : Career::Table(Career::C_Anual)) if (r.team != club) { rival = r.team; break; }
  if (!rival) return;
  Cinematic::RequestTour();
  StartCareerMatch(windowManager, this, club, rival, false);
}

void CareerStadiumPage::Upgrade() {
  Career::UpgradeStadium();
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_Career);
}

// ---------- vitrina y premios ----------

CareerTrophiesPage::CareerTrophiesPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  int club = Career::ClubID();
  Background(windowManager, this, 3, 4, 94, 92);
  Text(windowManager, this, "trophy_title", 6, 5, 88, 4, Tr("Vitrina de ", "Trophy room: ") + Career::TeamName(club))->SetColor(HIGHLIGHT);

  // títulos del club: una copa por título, en estantes
  std::vector<Career::Title> titles = Career::Titles(club);
  if (titles.empty()) Text(windowManager, this, "trophy_none", 6, 12, 50, 3 * TS, Tr("Todavía no hay copas. ¡A ganar algo!", "No trophies yet. Go win something!"));
  for (size_t i = 0; i < titles.size() && i < 12; i++) {
    float x = 6 + (i % 4) * 12.5f, y = 11 + (i / 4) * 17.5f;
    Gui2Image *cup = new Gui2Image(windowManager, "trophy_cup" + int_to_str(i), x + 3, y, 6.5f * IW(windowManager), 9.5f);
    this->AddView(cup);
    cup->LoadImage(titles[i].comp == Career::C_Definicion || titles[i].comp == Career::C_Final ? "media/menu/career/copa_campeon.png" : titles[i].comp == Career::C_Copa || titles[i].comp == Career::C_Supercopa ? "media/menu/career/copa_plata.png" : "media/menu/career/copa.png");
    cup->Show();
    Text(windowManager, this, "trophy_t" + int_to_str(i), x, y + 10, 12, 2.2f * TS, Career::CompName(titles[i].comp));
    Text(windowManager, this, "trophy_s" + int_to_str(i), x, y + 12.6f, 12, 2.2f * TS, int_to_str(titles[i].season))->SetColor(HIGHLIGHT);
  }

  // premios individuales del club (y el de técnico)
  std::vector<Career::Award> all = Career::Awards();
  std::vector<Career::Award> mine;
  for (const Career::Award &a : all) if (a.team == club) mine.push_back(a);
  Text(windowManager, this, "trophy_awards", 6, 64, 50, 3 * TS, Tr("Premios del club", "Club awards"));
  if (mine.empty()) Text(windowManager, this, "trophy_awards_none", 6, 68, 50, 2.4f * TS, Tr("Ninguno todavía: se entregan al terminar cada temporada.", "None yet: they are handed out at the end of each season."));
  for (size_t i = 0; i < mine.size() && i < 6; i++) {
    float x = 6 + (i % 2) * 25, y = 68 + (i / 2) * 8.5f;
    Gui2Image *medal = new Gui2Image(windowManager, "trophy_medal" + int_to_str(i), x, y, 4.5f * IW(windowManager), 6.5f);
    this->AddView(medal);
    medal->LoadImage("media/menu/career/medalla.png");
    medal->Show();
    std::string who = mine[i].player > 0 ? Career::PlayerName(mine[i].player) : Tr("Nuestro DT (¡vos!)", "Our manager (you!)");
    Text(windowManager, this, "trophy_a" + int_to_str(i), x + 5, y + 0.3f, 20, 2.6f * TS, Career::AwardName(mine[i].kind) + " " + int_to_str(mine[i].season))->SetColor(HIGHLIGHT);
    Text(windowManager, this, "trophy_b" + int_to_str(i), x + 5, y + 3.4f, 20, 2.3f * TS, who);
  }

  // premios y campeones de la última temporada terminada (de todos los clubes)
  float x = 58;
  int season = all.empty() ? 0 : all.front().season;
  Text(windowManager, this, "trophy_season", x, 11, 37, 3 * TS, season ? Tr("Premios ", "Awards ") + int_to_str(season) : Tr("Premios de la temporada", "Season awards"));
  if (!season) Text(windowManager, this, "trophy_season_none", x, 15, 37, 2.3f * TS, Tr("Se entregan después del Campeonato Creadores.", "Handed out after the Creadores Championship."));
  int n = 0;
  for (const Career::Award &a : Career::Awards(season)) {
    if (!season) break;
    float y = 15 + n * 6.2f;
    Gui2Caption *t = Text(windowManager, this, "trophy_w" + int_to_str(n) + "a", x, y, 37, 2.6f * TS, Career::AwardName(a.kind));
    std::string who = (a.player > 0 ? Career::PlayerName(a.player) + " (" + Career::TeamName(a.team) + ")" : Tr("DT de ", "Manager of ") + Career::TeamName(a.team)) + "  ·  " + a.value;
    Gui2Caption *w = Text(windowManager, this, "trophy_w" + int_to_str(n) + "b", x + 1, y + 2.8f, 36, 2.2f * TS, who);
    t->SetColor(HIGHLIGHT);
    if (a.team == club) w->SetColor(HIGHLIGHT);
    n++;
  }
  // campeones de la temporada en curso (o la última)
  int cs = Career::Season();
  Text(windowManager, this, "trophy_champs", x, 54, 37, 3 * TS, Tr("Campeones ", "Champions ") + int_to_str(cs));
  n = 0;
  for (const Career::Title &t : Career::Titles()) {
    if (t.season != cs) continue;
    Gui2Caption *c = Text(windowManager, this, "trophy_c" + int_to_str(n), x + 1, 58 + n * 3.4f, 36, 2.4f * TS, Career::CompName(t.comp) + ": " + Career::TeamName(t.team));
    if (t.team == club) c->SetColor(HIGHLIGHT);
    n++;
  }
  if (!n) Text(windowManager, this, "trophy_c_none", x + 1, 58, 36, 2.4f * TS, Tr("Todavía no hay campeones.", "No champions yet."));
  this->SetFocus();
  this->Show();
}

// ---------- estadísticas del club ----------

CareerStatsPage::CareerStatsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  int club = Career::ClubID();
  Background(windowManager, this, 3, 4, 94, 92);
  Text(windowManager, this, "stats_title", 6, 5, 88, 4, Tr("Estadísticas de ", "Statistics: ") + Career::TeamName(club))->SetColor(HIGHLIGHT);

  // récord por torneo, de local y de visitante (todas las temporadas)
  Gui2Grid *grid = new Gui2Grid(windowManager, "stats_grid", 6, 11, 52, 50);
  const char *headsES[] = { "", "PJ", "G", "E", "P", "GF", "GC" }, *headsEN[] = { "", "P", "W", "D", "L", "GF", "GA" };
  const float widths[] = { 21, 4.5f, 4.5f, 4.5f, 4.5f, 4.5f, 4.5f };
  for (int c = 0; c < 7; c++) grid->AddView(new Gui2Caption(windowManager, "stats_h" + int_to_str(c), 0, 0, widths[c], 3 * TS, LangEN() ? headsEN[c] : headsES[c]), 0, c);
  struct Row { std::string name; Career::Record r; bool strong; };
  std::vector<Row> rows;
  for (int comp : { Career::C_Apertura, Career::C_Intermedio, Career::C_Clausura, Career::C_Copa, Career::C_Supercopa, Career::C_Definicion, Career::C_Final, Career::C_Amistoso })
    rows.push_back({ Career::CompName(comp), Career::ClubRecord(club, comp), false });
  rows.push_back({ Tr("Total", "Total"), Career::ClubRecord(club), true });
  rows.push_back({ Tr("De local", "Home"), Career::ClubRecord(club, 0, 1), false });
  rows.push_back({ Tr("De visitante", "Away"), Career::ClubRecord(club, 0, 2), false });
  for (size_t i = 0; i < rows.size(); i++) {
    const Career::Record &r = rows[i].r;
    std::string v[] = { rows[i].name, int_to_str(r.played), int_to_str(r.won), int_to_str(r.drawn), int_to_str(r.lost), int_to_str(r.goalsFor), int_to_str(r.goalsAgainst) };
    for (int c = 0; c < 7; c++) {
      Gui2Caption *cap = new Gui2Caption(windowManager, "stats_" + int_to_str(i) + "_" + int_to_str(c), 0, 0, widths[c], 3 * TS, v[c]);
      if (rows[i].strong) cap->SetColor(HIGHLIGHT);
      grid->AddView(cap, i + 1, c);
    }
  }
  grid->UpdateLayout(0.3, 0.3, 0.15, 0.15);
  this->AddView(grid);
  grid->Show();

  Career::Record total = Career::ClubRecord(club);
  // las líneas van debajo de la tabla (pisaban "De visitante") y entran antes de "Seguidores"
  float gridW, gridH;
  grid->GetSize(gridW, gridH);
  float y = std::max(50.0f, 11 + gridH + 0.8f), lineStep = std::min(3.4f, (68.5f - y) / 5), lineH = std::min(2.5f * TS, lineStep * 0.9f);
  auto line = [&](const std::string &name, const std::string &text) { Text(windowManager, this, name, 6, y, 52, lineH, text); y += lineStep; };
  Career::Fixture win = Career::BiggestWin(club, true), loss = Career::BiggestWin(club, false);
  line("stats_eff", Tr("Efectividad: ", "Points won: ") + (total.played ? int_to_str((total.won * 3 + total.drawn) * 100 / (total.played * 3)) : std::string("0")) + "%   ·   " +
       Tr("Promedio de gol: ", "Goals per game: ") + (total.played ? real_to_str(total.goalsFor / (float)total.played).substr(0, 4) : std::string("0")));
  line("stats_streak", Tr("Racha: ", "Streak: ") + Career::Streak(club));
  line("stats_win", Tr("Mayor goleada: ", "Biggest win: ") + (win.id >= 0 ? ResultLine(win) + " (" + int_to_str(win.season) + ")" : std::string("-")));
  line("stats_loss", Tr("Peor derrota: ", "Worst defeat: ") + (loss.id >= 0 ? ResultLine(loss) + " (" + int_to_str(loss.season) + ")" : std::string("-")));
  line("stats_titles", Tr("Títulos: ", "Trophies: ") + int_to_str(Career::Titles(club).size()));

  // seguidores del plantel (lo del último partido entre paréntesis) y quién va primero en el bimestre
  Text(windowManager, this, "stats_fol", 6, 69, 52, 3 * TS, Tr("Seguidores", "Followers"))->SetColor(HIGHLIGHT);
  std::vector<Career::Follower> fol = Career::SquadFollowers();
  for (size_t i = 0; i < fol.size() && i < 10; i++) {
    std::string last = fol[i].last ? "  (" + std::string(fol[i].last > 0 ? "+" : "") + Career::FollowersText(fol[i].last) + ")" : "";
    Gui2Caption *c = Text(windowManager, this, "stats_fol" + int_to_str(i), 7 + (i % 2) * 26, 72.6f + (i / 2) * 3.0f, 25, 2.2f * TS, Career::FollowersText(fol[i].total) + "  " + Career::PlayerName(fol[i].player) + last);
    if (fol[i].last > 0) c->SetColor(Vector3(120, 220, 120)); else if (fol[i].last < 0) c->SetColor(Vector3(235, 110, 110));
  }
  Career::Follower lead = Career::PeriodLeader();
  if (lead.player > 0 && lead.period > 0)
    Text(windowManager, this, "stats_fol_lead", 7, 88.2f, 51, 2.2f * TS, Tr("Va ganando el Creador del Bimestre: ", "Leading Creator of the Bimester: ") + Career::PlayerName(lead.player) + " (" + Career::TeamName(lead.team) + ") +" + Career::FollowersText(lead.period));

  // goleadores del club: temporada e históricos
  float x = 66; // la tabla de la izquierda llega hasta ~63
  Text(windowManager, this, "stats_sc", x, 11, 29, 3 * TS, Tr("Goleadores ", "Top scorers ") + int_to_str(Career::Season()));
  std::vector<Career::Scorer> season = Career::TopScorers(Career::Season(), club, 6), ever = Career::TopScorers(0, club, 5);
  if (season.empty()) Text(windowManager, this, "stats_sc_none", x + 1, 15, 28, 2.4f * TS, Tr("Sin goles todavía.", "No goals yet."));
  for (size_t i = 0; i < season.size(); i++) Text(windowManager, this, "stats_sc" + int_to_str(i), x + 1, 15 + i * 3.2f, 28, 2.4f * TS, int_to_str(season[i].goals) + "   " + Career::PlayerName(season[i].player));
  Text(windowManager, this, "stats_ev", x, 36, 29, 3 * TS, Tr("Goleadores históricos", "All-time top scorers"));
  for (size_t i = 0; i < ever.size(); i++) Text(windowManager, this, "stats_ev" + int_to_str(i), x + 1, 40 + i * 3.2f, 28, 2.4f * TS, int_to_str(ever[i].goals) + "   " + Career::PlayerName(ever[i].player));

  // historial por temporada
  Text(windowManager, this, "stats_hist", x, 58, 29, 3 * TS, Tr("Temporada por temporada", "Season by season"));
  std::vector<int> seasons = Career::Seasons();
  for (size_t i = 0; i < seasons.size() && i < 6; i++) {
    int s = seasons[i];
    auto pos = [&](int comp) {
      std::vector<Career::Fixture> f = Career::CompFixtures(comp, s);
      bool started = false;
      for (const Career::Fixture &x : f) started |= x.played;
      if (!started) return std::string("-");
      // la tabla de otra temporada se arma con los partidos de esa temporada
      int p = Career::TablePosition(comp, club, 0, s);
      return p ? int_to_str(p) + Tr("º", "") : std::string("-");
    };
    std::string titles;
    for (const Career::Title &t : Career::Titles(club)) if (t.season == s) titles += (titles.empty() ? "" : ", ") + ShortComp(t.comp);
    std::string text = int_to_str(s) + ":  AP " + pos(Career::C_Apertura) + "  CL " + pos(Career::C_Clausura) + "  " + Tr("Copa: ", "Cup: ") + CupReach(club, s) + (titles.empty() ? "" : "  ·  " + titles);
    Text(windowManager, this, "stats_h" + int_to_str(i) + "s", x + 1, 62 + i * 3.4f, 28, 2.3f * TS, text);
  }
  this->SetFocus();
  this->Show();
}

// ---------- plantilla y alineación ----------

namespace {
  // línea que pide un puesto de GF: 0 arquero, 1 defensa, 2 medio, 3 delantero
  int Line(const std::string &role) {
    if (role == "GK") return 0;
    if (role == "CB" || role == "LB" || role == "RB") return 1;
    if (role == "CF") return 3;
    return 2;
  }
  std::string SlotRole(int formation, int slot) { return slot == 0 ? "GK" : Career::FormationRole(formation, slot - 1, Career::IsF11()); }
  // qué tan bien juega en ese puesto: la media de la carta, menos si es de otra línea (y mucho menos un arquero afuera o al revés)
  float Fit(const Career::SquadPlayer &p, int overall, const std::string &slotRole) {
    if (p.role == slotRole) return overall + 1.0f;
    int a = Line(p.role), b = Line(slotRole);
    if (a == b) return overall;
    if (a == 0 || b == 0) return overall - 40.0f;
    return overall - 8.0f;
  }

  // el mejor once para la formación: de mejor a peor media, cada uno al primer puesto libre de su posición exacta,
  // después de su línea y al final cualquiera (el arco sólo para arqueros, salvo que no haya)
  std::vector<int> BestLineup(const std::vector<Career::SquadPlayer> &squad, const std::vector<int> &overall, int formation, size_t starters) {
    std::vector<int> slotOf(starters, -1), order(squad.size());
    std::vector<bool> used(squad.size(), false);
    for (size_t i = 0; i < order.size(); i++) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return overall[a] > overall[b]; });
    for (int pass = 0; pass < 4; pass++) {
      for (int i : order) {
        if (used[i]) continue;
        for (size_t s = 0; s < starters; s++) {
          if (slotOf[s] >= 0) continue;
          std::string role = SlotRole(formation, s);
          bool ok = pass == 0 ? squad[i].role == role : pass == 1 ? Line(squad[i].role) == Line(role)
                  : pass == 2 ? (Line(squad[i].role) == 0) == (Line(role) == 0) : true;
          if (ok) { slotOf[s] = i; used[i] = true; break; }
        }
      }
    }
    return slotOf;
  }
}

CareerSquadPage::CareerSquadPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Background(windowManager, this, 3, 4, 94, 92);
  // cancha vertical (arco propio abajo) con los titulares (8 u 11) en su puesto; suplentes a la derecha
  // celular: la cancha conserva su forma (la pantalla es más ancha) y a la derecha sobra lugar para botones grandes
  const bool m = UiStyle::MOBILE;
  const float px = 5, py = 6, pw = m ? 56 * 1.25f / windowManager->GetAspectRatio() : 56, ph = 88, h = Career::IsF11() ? 14 : 18; // F11: cartas más chicas para que entren 4 o 5 por línea
  const bool f11 = Career::IsF11();
  const size_t starters = Career::Starters();
  const float rx = m ? px + pw + 3 : 64, rw = m ? 96 - rx : 31;
  Gui2Image *pitch = new Gui2Image(windowManager, "squad_pitch", px, py, pw, ph);
  pitch->LoadImage("media/menu/cards/pitch.png");
  this->AddView(pitch);
  pitch->Show();
  int formation = Career::Formation();
  // táctica y alineación en la misma pantalla (como la gestión de equipo del FIFA/PES): formación y estilo arriba a la derecha
  Text(windowManager, this, "squad_title", rx, 5.5, rw, m ? 5.5f : 4.2f, Tr("Táctica y alineación", "Tactics and line-up"));
  Text(windowManager, this, "squad_flabel", rx, m ? 12 : 10.3f, rw, m ? 3.4f : 2.3f, f11 ? Tr("Formación (arquero + 10)", "Formation (keeper + 10)") : Tr("Formación (arquero + 7)", "Formation (keeper + 7)"))->SetColor(UiStyle::MUTED);
  for (int i = 0; i < Career::FORMATION_COUNT; i++) {
    float fw = m ? (rw - (Career::FORMATION_COUNT - 1) * 0.8f) / Career::FORMATION_COUNT : 5.8f;
    Gui2Button *b = new Gui2Button(windowManager, "squad_f" + int_to_str(i), rx + i * (fw + (m ? 0.8f : 0.4f)), m ? 16 : 13, fw, m ? 8 : 3, Career::FormationName(i, f11));
    b->SetToggleable(true);
    b->SetToggled(i == formation);
    b->sig_OnClick.connect(boost::bind(&CareerSquadPage::OnFormation, this, i));
    this->AddView(b);
    b->Show();
    if (m) b->SetTextSize(4.4f);
    nav.push_back(b);
  }
  Text(windowManager, this, "squad_slabel", rx, m ? 26 : 16.8f, rw, m ? 3.4f : 2.3f, Tr("Estilo de juego", "Playing style"))->SetColor(UiStyle::MUTED);
  for (int i = 0; i < Career::STYLE_COUNT; i++) {
    float sw = m ? (rw - (Career::STYLE_COUNT - 1) * 0.8f) / Career::STYLE_COUNT : 15.2f;
    Gui2Button *b = m ? new Gui2Button(windowManager, "squad_s" + int_to_str(i), rx + i * (sw + 0.8f), 30, sw, 8, StyleName(i))
                      : new Gui2Button(windowManager, "squad_s" + int_to_str(i), 64 + (i % 2) * 15.6f, 19.5f + (i / 2) * 3.4f, 15.2, 3, StyleName(i));
    b->SetToggleable(true);
    b->SetToggled(i == Career::Style());
    b->sig_OnClick.connect(boost::bind(&CareerSquadPage::OnStyle, this, i));
    this->AddView(b);
    b->Show();
    if (m) b->SetTextSize(4.2f);
    nav.push_back(b);
    styleButtons.push_back(b);
  }
  // asignar automáticamente (el mejor once para la formación) y cambios recomendados (sólo los del banco que mejoran claro)
  for (int i = 0; i < 2; i++) {
    float bw = m ? (rw - 0.8f) / 2 : 15.2f;
    Gui2Button *b = new Gui2Button(windowManager, "squad_auto" + int_to_str(i), rx + i * (bw + (m ? 0.8f : 0.4f)), m ? 39 : 26.6f, bw, m ? 6.5f : 3,
                                   i == 0 ? Tr("Asignar automáticamente", "Auto-assign") : Tr("Cambios recomendados", "Recommended changes"));
    b->sig_OnClick.connect(boost::bind(i == 0 ? &CareerSquadPage::OnAutoAssign : &CareerSquadPage::OnRecommended, this));
    this->AddView(b);
    b->Show();
    if (m) b->SetTextSize(3.8f);
    nav.push_back(b);
  }
  const float benchY = m ? 50 : 34;
  std::string note = pageData.properties->Get("note");
  Gui2Caption *help = Text(windowManager, this, "squad_help", rx, m ? 46.3f : 30.3f, rw, m ? 3.2f : 2.1f, !note.empty() ? note : m ? Tr("Tocá dos cartas para cambiarlas", "Tap two cards to swap them") : Tr("Elegí dos cartas para cambiarlas  ·  Esc: volver", "Pick two cards to swap them  ·  Esc: back"));
  help->SetColor(note.empty() ? UiStyle::MUTED : HIGHLIGHT);
  help->SetMaxWidth(rw);
  squad = Career::Squad();
  float cw = PlayerCard::Width(windowManager, h) * 1.06f, ch = h * 1.04f;
  // suplentes en 2 columnas (3 si son más de 8, como los 15 de Garra Fútbol); las cartas se achican para caber
  int benchCount = std::max(0, int(squad.size()) - int(starters)), benchCols = m ? (benchCount > 8 ? 5 : 4) : benchCount > 8 ? 3 : 2, benchRows = std::max(1, (benchCount + benchCols - 1) / benchCols);
  float bh = std::min(std::min(h, (96 - benchY) / benchRows / 1.04f - 0.5f), ((rw + 1) / benchCols - 1) / (PlayerCard::Width(windowManager, 1) * 1.06f));
  for (size_t i = 0; i < squad.size(); i++) {
    float x, y;
    if (i == 0) { x = px + pw / 2 - cw / 2; y = py + ph - ch - 0.3f; }
    else if (i < starters) {
      float fx, fy;
      Career::FormationSlot(formation, i - 1, fx, fy, f11);
      // defensas (x .2) justo encima del arquero, delanteros (x .74) arriba de todo
      x = px + 1 + fy * (pw - 2 - cw);
      y = (py + ph - ch * 2 - 0.6f) - (fx - 0.2f) / 0.54f * (ph - ch * 2 - 0.9f);
    } else {
      int b = i - starters;
      x = rx + (b % benchCols) * (PlayerCard::Width(windowManager, bh) * 1.06f + 1.0f);
      y = benchY + (b / benchCols) * (bh * 1.04f + 0.5f);
    }
    PlayerCard *card = new PlayerCard(windowManager, "squad_p" + int_to_str(i), x, y, i < starters ? h : bh, squad[i].id);
    card->SetToggleable(true);
    card->sig_OnClick.connect(boost::bind(&CareerSquadPage::OnClick, this, _1));
    cards.push_back(card);
    nav.push_back(card);
    this->AddView(card);
    card->Show();
  }
  if (squad.size() <= starters) Text(windowManager, this, "squad_nobench", rx, benchY, rw, m ? 3.6f : 2.6f, Tr("Sin suplentes.", "No substitutes."));
  int refocus = pageData.properties->GetInt("focusFormation"); // al cambiar la formación (o asignar) la página se rehace: el foco vuelve al botón
  if (refocus > 0 && refocus <= (int)nav.size()) nav[refocus - 1]->SetFocus();
  else if (!cards.empty()) cards[0]->SetFocus();
  this->Show();
}

void CareerSquadPage::OnFormation(int index) {
  Career::SetFormation(index);
  Properties properties;
  properties.Set("focusFormation", index + 1);
  windowManager->GetPagePath()->Pop(); // se reemplaza a sí misma con las cartas en sus nuevos puestos; Esc sigue volviendo al centro de mando
  CreatePage(e_PageID_Career_Squad, properties, 0);
}

// la página se rehace con las cartas en su lugar nuevo; el foco vuelve al botón que se apretó y abajo queda qué se hizo
void CareerSquadPage::Reload(int focusNav, const std::string &note) {
  Properties properties;
  properties.Set("focusFormation", focusNav + 1);
  properties.Set("note", note);
  windowManager->GetPagePath()->Pop();
  CreatePage(e_PageID_Career_Squad, properties, 0);
}

int CareerSquadPage::NavIndex(const std::string &name) {
  for (size_t i = 0; i < nav.size(); i++) if (nav[i]->GetName() == name) return i;
  return 0;
}

// ordena el plantel para que el que va en cada puesto quede en ese lugar (los demás, al banco en el orden que estaban)
static void ApplyLineup(std::vector<Career::SquadPlayer> &squad, const std::vector<int> &slotOf) {
  std::vector<int> target;
  for (int i : slotOf) if (i >= 0) target.push_back(squad[i].id);
  for (const Career::SquadPlayer &p : squad) if (std::find(target.begin(), target.end(), p.id) == target.end()) target.push_back(p.id);
  for (size_t i = 0; i < target.size() && i < squad.size(); i++) {
    if (squad[i].id == target[i]) continue;
    size_t j = i + 1;
    while (j < squad.size() && squad[j].id != target[i]) j++;
    if (j >= squad.size()) continue;
    Career::SwapPlayers(squad[i].id, squad[j].id);
    std::swap(squad[i], squad[j]);
  }
}

// carrera nueva: los clubes del mundo vienen ordenados por nivel (podía quedar un volante al arco); los de la Liga Creadores ya traen su equipo armado
static void StartingLineup() {
  std::vector<Career::SquadPlayer> squad = Career::Squad();
  if (squad.empty() || Career::UserLeague() == 1) return;
  std::vector<int> overall;
  for (const Career::SquadPlayer &p : squad) overall.push_back(ReadCardStats(p.id).overall);
  ApplyLineup(squad, BestLineup(squad, overall, Career::Formation(), std::min<size_t>(Career::Starters(), squad.size())));
}

void CareerSquadPage::OnAutoAssign() {
  size_t starters = std::min<size_t>(Career::Starters(), squad.size());
  std::vector<int> overall;
  for (const Career::SquadPlayer &p : squad) overall.push_back(ReadCardStats(p.id).overall);
  std::vector<int> best = BestLineup(squad, overall, Career::Formation(), starters);
  ApplyLineup(squad, best);
  int sum = 0, n = 0;
  for (int i : best) if (i >= 0) { sum += overall[i]; n++; }
  Reload(NavIndex("squad_auto0"), Tr("Listo: el mejor once para esta formación (media ", "Done: the best XI for this formation (overall ") + int_to_str(n ? sum / n : 0) + ").");
}

void CareerSquadPage::OnRecommended() {
  size_t starters = std::min<size_t>(Career::Starters(), squad.size());
  int formation = Career::Formation();
  std::vector<int> overall;
  for (const Career::SquadPlayer &p : squad) overall.push_back(ReadCardStats(p.id).overall);
  // cada suplente contra cada titular en su puesto: se hacen los que suben al menos 3 puntos, de mayor a menor mejora
  struct Change { size_t slot, bench; float gain; };
  std::vector<Change> changes;
  for (size_t s = 0; s < starters; s++)
    for (size_t b = starters; b < squad.size(); b++) {
      std::string role = SlotRole(formation, s);
      float gain = Fit(squad[b], overall[b], role) - Fit(squad[s], overall[s], role);
      if (gain >= 3) changes.push_back({ s, b, gain });
    }
  std::stable_sort(changes.begin(), changes.end(), [](const Change &a, const Change &b) { return a.gain > b.gain; });
  std::vector<bool> slotDone(squad.size(), false), benchDone(squad.size(), false);
  std::string text;
  int count = 0;
  for (const Change &c : changes) {
    if (slotDone[c.slot] || benchDone[c.bench]) continue;
    slotDone[c.slot] = benchDone[c.bench] = true;
    if (count < 3) text += (count ? "  ·  " : "") + squad[c.bench].name + Tr(" por ", " for ") + squad[c.slot].name;
    count++;
    Career::SwapPlayers(squad[c.slot].id, squad[c.bench].id);
  }
  if (count > 3) text += Tr("  y ", "  and ") + int_to_str(count - 3) + Tr(" más", " more");
  Reload(NavIndex("squad_auto1"), count ? Tr("Entra ", "In: ") + text : Tr("No hay cambios recomendados: el once ya es el mejor del plantel.", "No recommended changes: your XI is already the best."));
}

void CareerSquadPage::OnStyle(int index) {
  Career::SetStyle(index);
  for (size_t i = 0; i < styleButtons.size(); i++) styleButtons[i]->SetToggled((int)i == index);
}

void CareerSquadPage::OnClick(Gui2Button *button) {
  int index = std::find(cards.begin(), cards.end(), button) - cards.begin();
  if (selected < 0) { selected = index; return; } // queda marcada (toggle) hasta elegir la segunda
  if (selected != index) {
    Career::SwapPlayers(squad[selected].id, squad[index].id);
    std::swap(squad[selected], squad[index]);
    cards[selected]->SetPlayer(squad[selected].id);
    cards[index]->SetPlayer(squad[index].id);
  }
  cards[selected]->SetToggled(false);
  cards[index]->SetToggled(false);
  selected = -1;
}

void CareerSquadPage::ProcessWindowingEvent(WindowingEvent *event) {
  Vector3 d = event->GetDirection();
  if (d.coords[0] == 0 && d.coords[1] == 0) { Gui2Page::ProcessWindowingEvent(event); return; }
  UiStyle::NavigateNearest(nav, d);
}

// ---------- entrenamiento: minijuegos en la cancha ----------

CareerTrainingPage::CareerTrainingPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  if (UiStyle::MOBILE) { // celular: los tres ejercicios como tarjetas grandes, lado a lado
    bool available = Career::DrillAvailable();
    Background(windowManager, this, 3, 4, 94, 92);
    Text(windowManager, this, "training_title", 6, 7, 88, 5.5, Tr("Entrenamiento", "Training"))->SetColor(HIGHLIGHT);
    Text(windowManager, this, "training_help", 6, 14.5, 88, 3.2, Tr("Un ejercicio por fecha, en la cancha, contra tu próximo rival: 5 intentos.", "One drill per round, on the pitch, against your next opponent: 5 attempts."));
    Text(windowManager, this, "training_help2", 6, 18.7, 88, 3.2, Tr("Cada acierto mejora al grupo que entrena. Se juega con la cruceta: botón de abajo a la izquierda.", "Every success improves the group that trains. Use the d-pad: bottom-left button."));
    Text(windowManager, this, "training_status", 6, 25, 88, 4, available ? Tr("Elegí el ejercicio de esta fecha:", "Pick this round's drill:") : Tr("Ya entrenaste en esta fecha: jugá el próximo partido.", "You already trained this round: play the next match."))->SetColor(HIGHLIGHT);
    struct Drill { const char *es, *en, *subEs, *subEn; };
    const Drill drills[] = {
      { "Penales", "Penalties", "Mejora a los delanteros", "Improves forwards" },
      { "Tiros libres", "Free kicks", "Mejora a los mediocampistas", "Improves midfielders" },
      { "Defender córners", "Defending corners", "Mejora a defensas y arquero", "Improves defenders and keeper" },
    };
    const float w = 28.4f, y = 33, h = 52;
    Gui2Button *first = 0;
    for (int i = 0; i < 3; i++) {
      float x = 6 + i * (w + 1.6f);
      Gui2Button *b = new Gui2Button(windowManager, "training_d" + int_to_str(i), x, y, w, h, Tr(drills[i].es, drills[i].en));
      b->sig_OnClick.connect(boost::bind(&CareerTrainingPage::OnDrill, this, i));
      this->AddView(b);
      b->Show();
      b->SetTextSize(6);
      if (!available) b->SetActive(false);
      Text(windowManager, this, "training_s" + int_to_str(i), x + 1.5f, y + h * 0.72f, w - 3, 3.4, Tr(drills[i].subEs, drills[i].subEn))->SetColor(UiStyle::MUTED);
      if (!first) first = b;
    }
    if (available) first->SetFocus(); else this->SetFocus();
    this->Show();
    return;
  }
  Background(windowManager, this, 10, 12, 80, 76); // más ancho: los textos largos se salían del panel
  Text(windowManager, this, "training_title", 13, 14, 74, 4, Tr("Entrenamiento", "Training"));
  Text(windowManager, this, "training_help", 13, 20, 74, 2.3, Tr("Un ejercicio por fecha, en la cancha, contra tu próximo rival: 5 intentos.", "One drill per round, on the pitch, against your next opponent: 5 attempts."));
  Text(windowManager, this, "training_help2", 13, 23.2, 74, 2.3, Tr("Cada acierto mejora al grupo que entrena. Se juega con los controles del partido.", "Every success improves the group that trains. Use the match controls."));
  bool available = Career::DrillAvailable();
  Gui2Caption *status = Text(windowManager, this, "training_status", 13, 28, 74, 3,
    available ? Tr("Elegí el ejercicio de esta fecha:", "Pick this round's drill:") : Tr("Ya entrenaste en esta fecha: jugá el próximo partido.", "You already trained this round: play the next match."));
  status->SetColor(HIGHLIGHT);
  struct Option { const char *es, *en; };
  const Option options[] = {
    { "Penales  -  mejora a los delanteros", "Penalties  -  improves forwards" },
    { "Tiros libres  -  mejora a los mediocampistas", "Free kicks  -  improves midfielders" },
    { "Defender córners  -  mejora a defensas y arquero", "Defending corners  -  improves defenders and keeper" },
  };
  Gui2Grid *grid = new Gui2Grid(windowManager, "training_grid", 13, 34, 74, 40);
  Gui2Button *first = 0;
  for (int i = 0; i < 3; i++) {
    Gui2Button *b = new Gui2Button(windowManager, "training_d" + int_to_str(i), 0, 0, 74, 4.2, Tr(options[i].es, options[i].en));
    b->sig_OnClick.connect(boost::bind(&CareerTrainingPage::OnDrill, this, i));
    if (!available) b->SetActive(false);
    grid->AddView(b, i, 0);
    if (!first) first = b;
  }
  grid->UpdateLayout(0.8);
  this->AddView(grid);
  grid->Show();
  if (available) first->SetFocus(); else this->SetFocus();
  this->Show();
}

void CareerTrainingPage::OnDrill(int kind) {
  if (!Career::DrillAvailable()) return;
  Career::BeginDrill(kind);
  StartCareerMatch(windowManager, this, Career::ClubID(), Career::DrillOpponent(), true);
}
