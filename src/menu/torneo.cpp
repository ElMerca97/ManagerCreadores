#include "torneo.hpp"
#include "../lang.hpp"

#include <algorithm>
#include <random>
#include <cmath>
#include <boost/filesystem.hpp>

#include "../main.hpp"
#include "utils/database.hpp"
#include "base/utils.hpp"
#include "base/log.hpp"
#include "../onthepitch/drill.hpp"
#include "simulacion.hpp"

using namespace blunted;

namespace Torneo {

  namespace {
    const char *SAVE_FILE = "saves/torneo.sqlite";
    const char *BASE_FILE = "databases/default/database.sqlite";
    bool active = false;
    int pendingFixture = -1;
    int decidedHp = -1, decidedAp = -1; // penales ya sorteados del partido en juego (DecideWinner)
    bool justFinished = false;
    std::mt19937 rng(std::random_device{}());

    std::vector<std::vector<std::string>> Q(const std::string &sql) {
      DatabaseResult *r = GetDB()->Query(sql);
      std::vector<std::vector<std::string>> rows = r->data;
      delete r;
      return rows;
    }
    int QInt(const std::string &sql, int fallback = 0) {
      auto rows = Q(sql);
      return rows.empty() || rows[0].empty() || rows[0][0].empty() ? fallback : atoi(rows[0][0].c_str());
    }
    float QFloat(const std::string &sql) {
      auto rows = Q(sql);
      return rows.empty() || rows[0].empty() ? 0 : (float)atof(rows[0][0].c_str());
    }
    std::string S(int i) { return int_to_str(i); }
    std::string F(float f) { char b[32]; snprintf(b, sizeof(b), "%.3f", f); return b; }
    std::string Quote(const std::string &s) {
      std::string out = "'";
      for (char c : s) { if (c == '\'') out += "''"; else out += c; }
      return out + "'";
    }

    // las 30 leyendas, en su mejor momento: media y los 6 de la carta (VEL TIR PAS REG DEF FIS)
    struct LegendDef { const char *first, *last, *role; int overall, attr[6], skin; const char *hair, *hairColor; float height; int age; };
    const LegendDef LEGENDS[] = {
      { "Pelé", "", "CF", 98, { 95, 96, 93, 96, 60, 78 }, 4, "short01", "black", 1.73f, 26 },
      { "Diego", "Maradona", "AM", 97, { 92, 93, 92, 98, 42, 76 }, 2, "medium01", "black", 1.65f, 26 },
      { "Lionel", "Messi", "CF", 97, { 90, 94, 93, 98, 38, 68 }, 1, "short02", "brown", 1.70f, 25 },
      { "Cristiano", "Ronaldo", "CF", 96, { 94, 96, 84, 91, 36, 86 }, 2, "short01", "black", 1.87f, 28 },
      { "Ronaldo", "Nazário", "CF", 96, { 97, 95, 82, 96, 40, 82 }, 3, "bald", "black", 1.83f, 22 },
      { "Johan", "Cruyff", "CF", 95, { 93, 91, 92, 95, 44, 74 }, 1, "medium01", "brown", 1.78f, 27 },
      { "Zinedine", "Zidane", "AM", 95, { 80, 88, 95, 96, 70, 85 }, 2, "bald", "black", 1.85f, 28 },
      { "Franz", "Beckenbauer", "CB", 95, { 80, 74, 90, 84, 95, 84 }, 1, "medium01", "brown", 1.81f, 27 },
      { "Gianluigi", "Buffon", "GK", 95, { 72, 40, 70, 55, 60, 90 }, 1, "medium01", "brown", 1.92f, 28 },
      { "Alfredo", "Di Stéfano", "CF", 94, { 88, 93, 90, 92, 56, 82 }, 1, "short02", "brown", 1.78f, 30 },
      { "Ronaldinho", "", "AM", 94, { 90, 89, 92, 97, 38, 78 }, 3, "long01", "black", 1.82f, 26 },
      { "Lev", "Yashin", "GK", 94, { 70, 35, 65, 50, 58, 90 }, 1, "short01", "brown", 1.89f, 33 },
      { "Ferenc", "Puskás", "CF", 94, { 82, 97, 89, 91, 40, 78 }, 1, "short01", "black", 1.72f, 27 },
      { "Paolo", "Maldini", "LB", 94, { 85, 60, 80, 76, 96, 86 }, 1, "medium01", "brown", 1.86f, 26 },
      { "Michel", "Platini", "AM", 93, { 78, 93, 94, 90, 55, 72 }, 1, "medium01", "brown", 1.78f, 29 },
      { "Eusébio", "", "CF", 93, { 94, 94, 80, 89, 40, 82 }, 4, "short01", "black", 1.75f, 24 },
      { "Marco", "van Basten", "CF", 93, { 85, 96, 82, 90, 40, 86 }, 1, "short02", "brown", 1.88f, 24 },
      { "Garrincha", "", "RM", 93, { 94, 86, 85, 97, 35, 70 }, 3, "short01", "black", 1.69f, 25 },
      { "Gerd", "Müller", "CF", 93, { 82, 97, 72, 86, 40, 80 }, 1, "short02", "black", 1.76f, 25 },
      { "Franco", "Baresi", "CB", 93, { 76, 55, 76, 72, 96, 82 }, 1, "short02", "black", 1.76f, 29 },
      { "Lothar", "Matthäus", "CM", 93, { 85, 86, 88, 85, 88, 87 }, 1, "short02", "brown", 1.74f, 29 },
      { "Thierry", "Henry", "CF", 93, { 96, 93, 84, 92, 40, 80 }, 4, "bald", "black", 1.88f, 26 },
      { "Zico", "", "AM", 93, { 86, 92, 93, 93, 40, 70 }, 2, "medium01", "black", 1.72f, 28 },
      { "Romário", "", "CF", 93, { 90, 95, 80, 93, 35, 70 }, 3, "short01", "black", 1.67f, 28 },
      { "Xavi", "Hernández", "CM", 92, { 72, 78, 97, 92, 68, 68 }, 1, "short02", "black", 1.70f, 30 },
      { "Andrés", "Iniesta", "CM", 92, { 80, 80, 93, 96, 60, 64 }, 1, "bald", "brown", 1.71f, 28 },
      { "Kaká", "", "AM", 92, { 93, 88, 88, 92, 45, 80 }, 1, "short02", "brown", 1.86f, 25 },
      { "Bobby", "Charlton", "CM", 92, { 82, 93, 90, 86, 60, 78 }, 1, "bald", "blonde", 1.73f, 29 },
      { "Cafú", "", "RB", 91, { 90, 70, 85, 86, 86, 86 }, 4, "bald", "black", 1.76f, 28 },
      { "Roberto", "Carlos", "LB", 91, { 94, 86, 84, 84, 82, 84 }, 3, "bald", "black", 1.68f, 26 },
    };
    const int LEGEND_COUNT = sizeof(LEGENDS) / sizeof(LEGENDS[0]);
    // las claves del perfil de GF de cada atributo de la carta (las mismas que CARD_SOURCES de playercard.cpp)
    const std::vector<std::vector<const char*>> SOURCES = {
      { "physical_acceleration", "physical_velocity" }, { "technical_shot" }, { "technical_shortpass" }, { "technical_dribble" },
      { "technical_standingtackle", "technical_slidingtackle", "mental_defensivepositioning" }, { "technical_header", "mental_resilience" },
    };

    std::string SetProfile(std::string xml, const std::string &key, float value) {
      std::string open = "<" + key + ">", close = "</" + key + ">";
      size_t a = xml.find(open), b = xml.find(close);
      std::string v = F(std::min(1.0f, std::max(0.0f, value)));
      if (a == std::string::npos || b == std::string::npos) return xml + open + v + close;
      return xml.substr(0, a + open.size()) + v + xml.substr(b);
    }

    void InsertLegends() {
      for (int i = 0; i < LEGEND_COUNT; i++) {
        const LegendDef &d = LEGENDS[i];
        // el perfil (cómo juega) del mejor de su puesto, con los atributos de su carta
        std::string xml;
        auto tpl = Q("select profile_xml from players where role like " + Quote(std::string(d.role) + "%") + " order by base_stat desc limit 1");
        if (!tpl.empty()) xml = tpl[0][0];
        for (int a = 0; a < 6; a++)
          for (const char *k : SOURCES[a]) xml = SetProfile(xml, k, 0.5f + (d.attr[a] - d.overall) / 80.0f);
        // base_stat como el importador de Final: GRL = base_stat * 100 + 5
        Q("insert into players (team_id, nationalteam_id, firstname, lastname, role, age, base_stat, profile_xml, skincolor, hairstyle, haircolor, height, weight,"
          " formationorder, nationalteamformationorder) values (-1, " + S(LEGEND_MARK) + ", " + Quote(d.first) + ", " + Quote(d.last) + ", " + Quote(d.role) + ", " +
          S(d.age) + ", " + F((d.overall - 5) / 100.0f) + ", " + Quote(xml) + ", " + S(d.skin) + ", " + Quote(d.hair) + ", " + Quote(d.hairColor) + ", " +
          F(d.height) + ", " + F(d.height * 100 - 105) + ", 0, " + S(i) + ");");
      }
    }

    float Strength(int team) { // los titulares, con las figuras pesando más (simulacion.hpp)
      std::vector<float> starters;
      for (auto &r : Q("select base_stat from players where team_id = " + S(team) + " order by formationorder limit " + S(GetSetup().f11 ? 11 : 8))) starters.push_back((float)atof(r[0].c_str()));
      return Simulacion::Strength(starters);
    }
    // la racha de los últimos 5 partidos jugados
    // shortcut: el orden de los partidos es el id (los de grupos se crean todos al sortear), alcanza para la racha
    float Form(int team) {
      std::vector<int> points;
      for (auto &r : Q("select home, hg, ag from torneo_partidos where hg >= 0 and (home = " + S(team) + " or away = " + S(team) + ") order by id desc limit 5")) {
        int home = atoi(r[0].c_str()) == team, mine = atoi(r[home ? 1 : 2].c_str()), other = atoi(r[home ? 2 : 1].c_str());
        points.push_back(mine > other ? 3 : mine == other ? 1 : 0);
      }
      return Simulacion::Form(points);
    }
    void QuickResult(int home, int away, int &hg, int &ag) { Simulacion::Result(Strength(home) + Form(home), Strength(away) + Form(away), rng, hg, ag); }
    void Penalties(int home, int away, int &hp, int &ap) {
      float d = Strength(home) - Strength(away);
      std::bernoulli_distribution goalH(std::min(0.92f, std::max(0.55f, 0.75f + d))), goalA(std::min(0.92f, std::max(0.55f, 0.75f - d)));
      hp = ap = 0;
      for (int k = 0; k < 5; k++) { hp += goalH(rng); ap += goalA(rng); }
      while (hp == ap) { hp += goalH(rng); ap += goalA(rng); }
    }

    void SetNews(const std::string &text) { Q("update torneo set news = " + Quote(text) + ";"); }

    std::vector<Fixture> Rows(const std::string &where) {
      std::vector<Fixture> out;
      for (auto &r : Q("select id, stage, round, grp, slot, home, away, hg, ag, hp, ap from torneo_partidos" + (where.empty() ? "" : " where " + where) +
                       " order by case when stage = 0 then 1000 else stage end desc, round, slot, id")) {
        Fixture f;
        f.id = atoi(r[0].c_str()); f.stage = atoi(r[1].c_str()); f.round = atoi(r[2].c_str()); f.group = atoi(r[3].c_str()); f.slot = atoi(r[4].c_str());
        f.home = atoi(r[5].c_str()); f.away = atoi(r[6].c_str()); f.hg = atoi(r[7].c_str()); f.ag = atoi(r[8].c_str()); f.hp = atoi(r[9].c_str()); f.ap = atoi(r[10].c_str());
        out.push_back(f);
      }
      return out;
    }

    void AddFixture(int stage, int round, int group, int slot, int home, int away) {
      Q("insert into torneo_partidos (stage, round, grp, slot, home, away) values (" + S(stage) + ", " + S(round) + ", " + S(group) + ", " + S(slot) + ", " + S(home) + ", " + S(away) + ");");
    }

    // la ronda siguiente de la llave cuando termina la actual; al terminar los grupos, los cruces (1º A - 2º B, 1º B - 2º A, ...)
    void Advance() {
      auto all = Rows("");
      for (const Fixture &f : all) if (!f.Played()) return;
      if (all.empty()) return;
      const Fixture &last = all.back();
      if (last.stage == 0) {
        std::vector<int> knock;
        int groups = GroupCount();
        for (int g = 1; g <= groups; g += 2) {
          auto a = GroupTable(g), b = GroupTable(g + 1);
          knock.push_back(a[0].team); knock.push_back(b[1].team);
          knock.push_back(b[0].team); knock.push_back(a[1].team);
        }
        int stage = knock.size();
        for (size_t i = 0; i + 1 < knock.size(); i += 2) AddFixture(stage, 1, 0, i / 2, knock[i], knock[i + 1]);
        SetNews(Tr("Terminó la fase de grupos. Empiezan los ", "The group stage is over. Next: ") + StageName(stage) + ".");
        return;
      }
      if (last.stage == 2) { // la final
        int champ = last.Winner();
        Q("update torneo set state = " + S(S_Finished) + ", champion = " + S(champ) + ";");
        justFinished = true;
        SetNews(Tr("¡", "") + TeamName(champ) + Tr(" es el campeón de la ", " won the ") + CupName(GetSetup().cup) + "!");
        return;
      }
      auto round = Rows("stage = " + S(last.stage));
      std::sort(round.begin(), round.end(), [](const Fixture &a, const Fixture &b) { return a.slot < b.slot; });
      int stage = last.stage / 2;
      for (size_t i = 0; i + 1 < round.size(); i += 2) AddFixture(stage, 1, 0, i / 2, round[i].Winner(), round[i + 1].Winner());
      SetNews(Tr("Siguen los ", "Next: ") + StageName(stage) + ".");
    }

    void Record(const Fixture &f, int hg, int ag) {
      int hp = -1, ap = -1;
      if (f.stage > 0 && hg == ag) {
        if (f.id == pendingFixture && decidedHp >= 0) { hp = decidedHp; ap = decidedAp; }
        else Penalties(f.home, f.away, hp, ap);
      }
      Q("update torneo_partidos set hg = " + S(hg) + ", ag = " + S(ag) + ", hp = " + S(hp) + ", ap = " + S(ap) + " where id = " + S(f.id) + ";");
      std::string text = StageName(f.stage, f.round) + ": " + TeamName(f.home) + " " + S(hg) + " - " + S(ag) + " " + TeamName(f.away) +
                         (hp >= 0 ? Tr(" (penales ", " (penalties ") + S(hp) + "-" + S(ap) + ")" : "") + ".";
      SetNews(text);
      Advance();
    }
  }

  int Fixture::Winner() const {
    if (!Played()) return -1;
    if (hg != ag) return hg > ag ? home : away;
    if (hp >= 0) return hp > ap ? home : away;
    return -1;
  }

  std::string CupName(int cup) {
    switch (cup) {
      case 0: return Tr("Copa Creadores", "Creadores Cup");
      case 1: return Tr("Copa de Campeones", "Champions Cup");
      case 2: return Tr("Copa Continental", "Continental Cup");
      default: return Tr("Copa Diamante", "Diamond Cup");
    }
  }
  std::string CupImage(int cup) { return "media/menu/torneo/copa_" + S(cup) + ".png"; }
  std::string CupModel(int cup) { return "media/objects/trophies/copa_" + S(cup) + ".ase"; }

  bool SaveExists() { return boost::filesystem::exists(SAVE_FILE); }
  bool IsActive() { return active; }

  void Open() {
    if (!GetDB()->Load(SAVE_FILE)) Log(e_FatalError, "Torneo", "Open", "No se pudo abrir el torneo");
    active = true;
    if (!Simulacion::SelfCheck()) Log(e_Error, "Torneo", "Open", "simulacion.hpp: el autocontrol falló");
    pendingFixture = -1;
  }

  void Close() {
    if (!active) return;
    GetDB()->Load(BASE_FILE);
    active = false;
    pendingFixture = -1;
  }

  void New(const Setup &setup) {
    Close();
    boost::filesystem::create_directories("saves");
    boost::filesystem::copy_file(BASE_FILE, SAVE_FILE, boost::filesystem::copy_options::overwrite_existing);
    Open();
    Q("create table torneo (teams INTEGER, format INTEGER, cup INTEGER, humans INTEGER, f11 INTEGER, crea INTEGER, state INTEGER, picking INTEGER, champion INTEGER, news TEXT);"
      "create table torneo_humanos (idx INTEGER, team INTEGER, player_out INTEGER, legend_in INTEGER);"
      "create table torneo_equipos (pos INTEGER, team INTEGER);"
      "create table torneo_partidos (id INTEGER PRIMARY KEY AUTOINCREMENT, stage INTEGER, round INTEGER, grp INTEGER, slot INTEGER, home INTEGER, away INTEGER,"
      " hg INTEGER DEFAULT -1, ag INTEGER DEFAULT -1, hp INTEGER DEFAULT -1, ap INTEGER DEFAULT -1);");
    int humans = std::max(1, std::min(MAX_HUMANS, setup.humans));
    Q("insert into torneo values (" + S(setup.teams) + ", " + S(setup.format) + ", " + S(setup.cup) + ", " + S(humans) + ", " + S(setup.f11) + ", " + S(setup.createTeam) + ", " +
      S(S_Picking) + ", 0, -1, " + Quote(Tr("Elegí tu equipo.", "Pick your team.")) + ");");
    for (int h = 0; h < humans; h++) Q("insert into torneo_humanos values (" + S(h) + ", -1, -1, -1);");
    if (setup.createTeam) InsertLegends();
  }

  Setup GetSetup() {
    Setup s;
    auto r = Q("select teams, format, cup, humans, f11, crea from torneo");
    if (r.empty()) return s;
    s.teams = atoi(r[0][0].c_str()); s.format = atoi(r[0][1].c_str()); s.cup = atoi(r[0][2].c_str()); s.humans = atoi(r[0][3].c_str());
    s.f11 = r[0][4] == "1"; s.createTeam = r[0][5] == "1";
    return s;
  }

  int GetState() { return QInt("select state from torneo"); }
  std::string News() { auto r = Q("select news from torneo"); return r.empty() ? "" : r[0][0]; }

  // ---------- elección ----------

  int PickingHuman() { return GetState() == S_Picking ? QInt("select picking from torneo") : -1; }
  int HumanTeam(int human) { return QInt("select team from torneo_humanos where idx = " + S(human), -1); }
  int HumanOfTeam(int team) { return team < 0 ? -1 : QInt("select idx from torneo_humanos where team = " + S(team), -1); }

  std::vector<int> PickableTeams() {
    std::vector<int> out;
    for (auto &r : Q(std::string("select id from teams") + (GetSetup().createTeam ? " where league_id = 1" : " where league_id in (1, 3, 4)") + " order by league_id, id"))
      out.push_back(atoi(r[0].c_str()));
    return out;
  }

  bool PickTeam(int human, int team) {
    int owner = HumanOfTeam(team);
    if (owner >= 0 && owner != human) return false;
    UndoLegend(human);
    Q("update torneo_humanos set team = " + S(team) + " where idx = " + S(human) + ";");
    return true;
  }

  std::vector<int> Legends() {
    std::vector<int> out;
    for (auto &r : Q("select id from players where nationalteam_id = " + S(LEGEND_MARK) + " order by nationalteamformationorder")) out.push_back(atoi(r[0].c_str()));
    return out;
  }
  int LegendOwner(int legendID) { return QInt("select idx from torneo_humanos where legend_in = " + S(legendID), -1); }
  int SwappedOut(int human) { return QInt("select player_out from torneo_humanos where idx = " + S(human), -1); }
  int SwappedIn(int human) { return QInt("select legend_in from torneo_humanos where idx = " + S(human), -1); }

  void UndoLegend(int human) {
    int out = SwappedOut(human), in = SwappedIn(human), team = HumanTeam(human);
    if (out < 0 || in < 0) return;
    int order = QInt("select formationorder from players where id = " + S(in));
    Q("update players set team_id = " + S(team) + ", formationorder = " + S(order) + " where id = " + S(out) + ";"
      "update players set team_id = -1, formationorder = 0 where id = " + S(in) + ";"
      "update torneo_humanos set player_out = -1, legend_in = -1 where idx = " + S(human) + ";");
  }

  void SwapLegend(int human, int playerOut, int legendIn) {
    int team = HumanTeam(human);
    if (team < 0 || LegendOwner(legendIn) >= 0) return;
    UndoLegend(human);
    if (QInt("select team_id from players where id = " + S(playerOut), -1) != team) return;
    // la leyenda toma el lugar (titular o suplente) del que sale
    int order = QInt("select formationorder from players where id = " + S(playerOut));
    Q("update players set team_id = " + S(team) + ", formationorder = " + S(order) + " where id = " + S(legendIn) + ";"
      "update players set team_id = -1 where id = " + S(playerOut) + ";"
      "update torneo_humanos set player_out = " + S(playerOut) + ", legend_in = " + S(legendIn) + " where idx = " + S(human) + ";");
  }

  void FinishPick(int human) {
    if (HumanTeam(human) < 0) return;
    int next = human + 1;
    if (next >= GetSetup().humans) Q("update torneo set state = " + S(S_Draw) + ", picking = -1, news = " + Quote(Tr("Todos eligieron: ¡al sorteo!", "Everyone picked: on to the draw!")) + ";");
    else Q("update torneo set picking = " + S(next) + ";");
  }

  // ---------- sorteo y fixture ----------

  void Draw() {
    if (GetState() != S_Draw) return;
    Setup setup = GetSetup();
    std::vector<int> teams;
    for (auto &r : Q("select team from torneo_humanos where team >= 0 order by idx")) teams.push_back(atoi(r[0].c_str()));
    // el resto: primero la Liga Creadores, después los clubes del mundo (con 32 no alcanzan los de una sola liga);
    // si el primero eligió una selección, es un mundial: primero las selecciones
    bool national = !teams.empty() && QInt("select league_id from teams where id = " + S(teams[0])) == 4;
    for (int league : national ? std::vector<int>{ 4, 3, 1 } : std::vector<int>{ 1, 3 }) {
      std::vector<int> pool;
      for (auto &r : Q("select id from teams where league_id = " + S(league))) {
        int id = atoi(r[0].c_str());
        if (std::find(teams.begin(), teams.end(), id) == teams.end()) pool.push_back(id);
      }
      std::shuffle(pool.begin(), pool.end(), rng);
      for (int id : pool) if ((int)teams.size() < setup.teams) teams.push_back(id);
    }
    std::shuffle(teams.begin(), teams.end(), rng);
    std::string sql = "delete from torneo_equipos; delete from torneo_partidos;";
    for (size_t i = 0; i < teams.size(); i++) sql += "insert into torneo_equipos values (" + S(i) + ", " + S(teams[i]) + ");";
    Q(sql);
    if (setup.format == F_Groups) {
      // grupos de 4, una rueda: (1-2, 3-4), (1-3, 2-4), (1-4, 2-3)
      const int pairs[3][2][2] = { { { 0, 1 }, { 2, 3 } }, { { 0, 2 }, { 1, 3 } }, { { 0, 3 }, { 1, 2 } } };
      for (int g = 0; g < (int)teams.size() / 4; g++)
        for (int round = 0; round < 3; round++)
          for (int m = 0; m < 2; m++) {
            int a = teams[g * 4 + pairs[round][m][0]], b = teams[g * 4 + pairs[round][m][1]];
            if (round == 1) std::swap(a, b);
            AddFixture(0, round + 1, g + 1, m, a, b);
          }
    } else {
      for (size_t i = 0; i + 1 < teams.size(); i += 2) AddFixture(teams.size(), 1, 0, i / 2, teams[i], teams[i + 1]);
    }
    Q("update torneo set state = " + S(S_Playing) + ";");
    SetNews(Tr("¡Ya está el sorteo! Arranca la ", "The draw is done! The ") + CupName(setup.cup) + Tr(".", " begins."));
  }

  std::vector<int> Teams() {
    std::vector<int> out;
    for (auto &r : Q("select team from torneo_equipos order by pos")) out.push_back(atoi(r[0].c_str()));
    return out;
  }

  int GroupCount() { return GetSetup().format == F_Groups ? GetSetup().teams / 4 : 0; }
  std::string GroupName(int group) { return Tr("Grupo ", "Group ") + std::string(1, char('A' + group - 1)); }

  std::vector<Career::TableRow> GroupTable(int group) {
    std::vector<Career::TableRow> rows;
    std::vector<int> teams = Teams();
    for (int i = (group - 1) * 4; i < group * 4 && i < (int)teams.size(); i++) { Career::TableRow r; r.team = teams[i]; r.name = TeamName(teams[i]); rows.push_back(r); }
    for (const Fixture &f : Rows("stage = 0 and grp = " + S(group) + " and hg >= 0")) {
      for (auto &r : rows) {
        if (r.team != f.home && r.team != f.away) continue;
        int mine = r.team == f.home ? f.hg : f.ag, theirs = r.team == f.home ? f.ag : f.hg;
        r.played++; r.goalsFor += mine; r.goalsAgainst += theirs;
        if (mine > theirs) { r.won++; r.points += 3; } else if (mine == theirs) { r.drawn++; r.points++; } else r.lost++;
      }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Career::TableRow &a, const Career::TableRow &b) {
      if (a.points != b.points) return a.points > b.points;
      int da = a.goalsFor - a.goalsAgainst, db = b.goalsFor - b.goalsAgainst;
      if (da != db) return da > db;
      if (a.goalsFor != b.goalsFor) return a.goalsFor > b.goalsFor;
      return a.name < b.name;
    });
    return rows;
  }

  std::string StageName(int stage, int round) {
    switch (stage) {
      case 0: return Tr("Fase de grupos · Fecha ", "Group stage · Round ") + S(round);
      case 32: return Tr("Dieciseisavos de final", "Round of 32");
      case 16: return Tr("Octavos de final", "Round of 16");
      case 8: return Tr("Cuartos de final", "Quarter-finals");
      case 4: return Tr("Semifinales", "Semi-finals");
      default: return Tr("Final", "Final");
    }
  }

  std::string TeamName(int team) {
    auto rows = Q("select name from teams where id = " + S(team));
    return rows.empty() ? "?" : rows[0][0];
  }

  std::vector<Fixture> Fixtures(int stage) { return Rows(stage < 0 ? "" : "stage = " + S(stage)); }

  bool NextFixture(Fixture &out) {
    if (GetState() != S_Playing) return false;
    auto rows = Rows("hg < 0");
    if (rows.empty()) return false;
    out = rows[0];
    return true;
  }

  bool IsHumanFixture(const Fixture &f) { return HumanOfTeam(f.home) >= 0 || HumanOfTeam(f.away) >= 0; }

  void SimulateNext() {
    Fixture f;
    if (!NextFixture(f)) return;
    int hg, ag;
    QuickResult(f.home, f.away, hg, ag);
    Record(f, hg, ag);
  }

  void SimulateUntilHuman() {
    Fixture f;
    while (NextFixture(f) && !IsHumanFixture(f) && f.stage != 2) SimulateNext();
  }

  bool JustFinished() { bool r = justFinished; justFinished = false; return r; }

  int Champion() { return GetState() == S_Finished ? QInt("select champion from torneo", -1) : -1; }

  // ---------- partido en la cancha ----------

  void BeginMatch(int fixtureID) { pendingFixture = fixtureID; decidedHp = decidedAp = -1; }
  bool MatchPending() { return active && pendingFixture >= 0; }
  bool PendingKnockout() { return MatchPending() && QInt("select stage from torneo_partidos where id = " + S(pendingFixture)) > 0; }
  bool PendingFinal() { return MatchPending() && QInt("select stage from torneo_partidos where id = " + S(pendingFixture)) == 2; }
  void CancelMatch() { pendingFixture = -1; decidedHp = decidedAp = -1; }

  int DecideWinner(int homeGoals, int awayGoals) {
    if (homeGoals != awayGoals) return homeGoals > awayGoals ? 0 : 1;
    auto f = Rows("id = " + S(pendingFixture));
    if (f.empty()) return 0;
    if (decidedHp < 0 && !Shootout::Result(decidedHp, decidedAp)) Penalties(f[0].home, f[0].away, decidedHp, decidedAp); // la tanda jugada, si hubo
    return decidedHp > decidedAp ? 0 : 1;
  }

  void FinishMatch(int homeGoals, int awayGoals) {
    if (!MatchPending()) return;
    auto f = Rows("id = " + S(pendingFixture));
    if (homeGoals == awayGoals && decidedHp < 0) Shootout::Result(decidedHp, decidedAp); // la tanda jugada en la cancha
    if (!f.empty() && !f[0].Played()) Record(f[0], homeGoals, awayGoals); // Record todavía ve el partido en juego (los penales ya sorteados)
    pendingFixture = -1;
    decidedHp = decidedAp = -1;
  }

  int ControllerOf(int human) {
    if (human < 0) return -1;
    return human < (int)GetControllers().size() ? human : -1; // 0 el teclado, 1.. los mandos
  }

}
