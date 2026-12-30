#include "legend.hpp"
#include "../lang.hpp"

#include <algorithm>
#include <random>
#include <cmath>

#include "simulacion.hpp"
#include <boost/filesystem.hpp>

#include "../main.hpp"
#include "utils/database.hpp"
#include "base/utils.hpp"
#include "base/log.hpp"
#include "../onthepitch/drill.hpp"
#include "../ciudad/ciudad.hpp"
#include "../data/playerdata.hpp"
#include "widgets/playercard.hpp"

using namespace blunted;

namespace Legend {

  namespace {
    const char *SAVE_FILE = "saves/leyenda.sqlite";
    const char *BASE_FILE = "databases/default/database.sqlite";
    bool active = false;
    int pendingRival = -1;
    bool training = false;
    int trainingLevel = 0;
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
    std::string Primary(const std::string &role) { return role.substr(0, role.find(',')); }
    void SetNews(const std::string &text) { Q("update leyenda set news = " + Quote(text) + ";"); }
    int Season() { return QInt("select season from leyenda"); }
    int Club() { return QInt("select club from leyenda", -1); }

    bool HasColumn(const std::string &table, const std::string &column) {
      for (auto &r : Q("pragma table_info(" + table + ")")) if (r.size() > 1 && r[1] == column) return true;
      return false;
    }

    // ---------- temporada ----------

    float Strength(int team) { // como en la carrera: los 8 titulares, con las figuras pesando más
      std::vector<float> starters;
      for (auto &r : Q("select base_stat from players where team_id = " + S(team) + " order by formationorder limit 8")) starters.push_back((float)atof(r[0].c_str()));
      return Simulacion::Strength(starters);
    }
    void QuickResult(int home, int away, int &hg, int &ag) { Simulacion::Result(Strength(home), Strength(away), rng, hg, ag); }

    // todos contra todos (método del círculo), una rueda; la localía se alterna
    void MakeFixtures(int season) {
      std::vector<int> teams;
      for (auto &r : Q("select id from teams")) teams.push_back(atoi(r[0].c_str()));
      std::shuffle(teams.begin(), teams.end(), rng);
      if (teams.size() % 2) teams.push_back(-1); // libre
      int n = teams.size();
      std::string sql;
      for (int round = 0; round < n - 1; round++) {
        for (int i = 0; i < n / 2; i++) {
          int a = teams[i], b = teams[n - 1 - i];
          if (a < 0 || b < 0) continue;
          if ((round + i) % 2) std::swap(a, b);
          sql += "insert into leyenda_fixtures values (" + S(season) + ", " + S(round + 1) + ", " + S(a) + ", " + S(b) + ", -1, -1);";
        }
        std::rotate(teams.begin() + 1, teams.end() - 1, teams.end());
      }
      Q(sql);
    }

    int CurrentRound() { return QInt("select min(round) from leyenda_fixtures where season = " + S(Season()) + " and hg < 0", 0); }

    // el resto de la fecha (los partidos que no son de tu club)
    void PlayRound(int round, int club) {
      for (auto &f : Q("select rowid, home, away from leyenda_fixtures where season = " + S(Season()) + " and round = " + S(round) +
                       " and hg < 0 and home != " + S(club) + " and away != " + S(club))) {
        int hg, ag;
        QuickResult(atoi(f[1].c_str()), atoi(f[2].c_str()), hg, ag);
        Q("update leyenda_fixtures set hg = " + S(hg) + ", ag = " + S(ag) + " where rowid = " + f[0] + ";");
      }
    }

    // tu partido de la fecha: resultado, el resto de la fecha, la confianza del DT y la noticia
    void RecordClubMatch(int goalsFor, int goalsAgainst, bool started, bool simulated, bool played, float rating, int goals) {
      int club = Club(), round = CurrentRound(), season = Season();
      auto f = Q("select rowid, home, away from leyenda_fixtures where season = " + S(season) + " and round = " + S(round) +
                 " and (home = " + S(club) + " or away = " + S(club) + ")");
      if (f.empty()) return;
      bool home = atoi(f[0][1].c_str()) == club;
      int rival = atoi(f[0][home ? 2 : 1].c_str());
      Q("update leyenda_fixtures set hg = " + S(home ? goalsFor : goalsAgainst) + ", ag = " + S(home ? goalsAgainst : goalsFor) + " where rowid = " + f[0][0] + ";");
      PlayRound(round, club);
      std::string text = Tr("Fecha ", "Round ") + S(round) + ": " + TeamName(club) + " " + S(goalsFor) + " - " + S(goalsAgainst) + " " + TeamName(rival) + ". ";
      float trust = QFloat("select trust from leyenda");
      if (played) {
        Q("insert into leyenda_partidos values (" + S(club) + ", " + S(rival) + ", " + S(goalsFor) + ", " + S(goalsAgainst) + ", " + F(rating) + ", " + S(goals) + ", 0, " +
          S(season) + ", " + S(round) + ", " + S(started) + ", " + S(simulated) + ");"
          "update leyenda set matches = matches + 1, goals = goals + " + S(goals) + ", rating_sum = rating_sum + " + F(rating) + ", last_rating = " + F(rating) + ";");
        trust += (rating - 6.0f) * (started ? 10 : 6); // 6: la nota de un partido normal de un pibe que recién empieza
        text += (started ? Tr("Titular", "Started") : Tr("Entraste desde el banco", "Came off the bench")) + Tr(", nota ", ", rating ") + F(rating).substr(0, 3) +
                (goals > 0 ? " (" + S(goals) + (goals == 1 ? Tr(" gol)", " goal)") : Tr(" goles)", " goals)")) : "") + ". ";
      } else {
        trust += 3; // entrenás y esperás tu oportunidad
        text += Tr("No entraste. ", "You didn't come on. ");
      }
      trust = std::min(100.0f, std::max(0.0f, trust));
      Q("update leyenda set trust = " + F(trust) + ";");
      std::vector<Career::TableRow> table = Table();
      int pos = 0;
      for (size_t i = 0; i < table.size(); i++) if (table[i].team == club) pos = i + 1;
      if (CurrentRound() == 0)
        text += Tr("¡Terminó la temporada! ", "The season is over! ") + TeamName(club) + Tr(" terminó ", " finished ") + S(pos) + Tr("°. Campeón: ", ". Champions: ") + table[0].name + ".";
      else
        text += TeamName(club) + Tr(" va ", " is ") + S(pos) + Tr("° en la tabla.", " in the table.");
      text += trust >= STARTER_TRUST ? Tr(" El DT te pone de titular.", " The coach picks you to start.") : Tr(" El DT te manda al banco.", " The coach puts you on the bench.");
      SetNews(text);
    }

    void StartSeason(int season) {
      Q("update leyenda set season = " + S(season) + ";");
      if (QInt("select count(*) from leyenda_fixtures where season = " + S(season)) == 0) MakeFixtures(season);
    }

    // partidas de la fase 1: columnas y tablas nuevas
    void EnsureSchema() {
      if (!HasColumn("leyenda", "season")) Q("alter table leyenda add column season INTEGER default 0; alter table leyenda add column trust REAL default 55;");
      if (!HasColumn("leyenda_partidos", "season"))
        Q("alter table leyenda_partidos add column season INTEGER default 0; alter table leyenda_partidos add column round INTEGER default 0;"
          "alter table leyenda_partidos add column started INTEGER default 1; alter table leyenda_partidos add column sim INTEGER default 0;");
      Q("create table if not exists leyenda_fixtures (season INTEGER, round INTEGER, home INTEGER, away INTEGER, hg INTEGER, ag INTEGER);");
      if (QInt("select state from leyenda") == Signed && Season() == 0) StartSeason(FIRST_YEAR);
    }

    // la leyenda entra de titular en el puesto de su línea; el que lo ocupaba pasa al banco
    void PlaceAsStarter(int club) {
      int pid = PlayerID();
      std::string role = Primary(Q("select role from players where id = " + S(pid))[0][0]);
      auto before = Q("select team_id, formationorder from players where id = " + S(pid));
      if (atoi(before[0][0].c_str()) >= 0 && atoi(before[0][0].c_str()) != club) // te vas de un club: tu lugar lo toma el último del banco
        Q("update players set formationorder = " + before[0][1] + " where id = (select id from players where team_id = " + before[0][0] + " and id != " + S(pid) + " order by formationorder desc limit 1);");
      Q("update players set team_id = " + S(club) + ", formationorder = 99 where id = " + S(pid) + ";");
      auto slots = Q("select id, formationorder, role from players where team_id = " + S(club) + " and id != " + S(pid) +
                     " and formationorder between 1 and 7 order by formationorder");
      if (slots.empty()) return;
      const std::vector<std::string> *pick = &slots.back();
      for (auto &s : slots) if (Primary(s[2]) == role) { pick = &s; break; }
      int last = QInt("select max(formationorder) from players where team_id = " + S(club) + " and id != " + S(pid)) + 1;
      Q("update players set formationorder = " + S(last) + " where id = " + (*pick)[0] + ";"
        "update players set formationorder = " + (*pick)[1] + " where id = " + S(pid) + ";");
    }

    // ---------- la ciudad ----------

    bool cityLoaded = false; // la escena tiene la hora y la energía al día (Pull); si no, vale lo guardado

    void CityTable() {
      Q("create table if not exists ciudad (day INTEGER, minute REAL, energy REAL, money INTEGER, xp INTEGER, x REAL, y REAL, heading REAL, match_day INTEGER, boots INTEGER);"
        "create table if not exists ciudad_solicitudes (club INTEGER, day INTEGER, result INTEGER);"
        "create table if not exists leyenda_prestamo (team INTEGER, other INTEGER, slot INTEGER);"
        "create table if not exists ciudad_vehiculo (kind INTEGER, x REAL, y REAL, heading REAL, driving INTEGER);");
      if (QInt("select count(*) from ciudad_vehiculo") == 0) Q("insert into ciudad_vehiculo values (0, 0, 0, 0, 0);");
      if (QInt("select count(*) from ciudad") > 0) return;
      const std::vector<Ciudad::Lugar> &l = Ciudad::Lugares();
      int home = Ciudad::Buscar("casa", 0, 0);
      Ciudad::Lugar p = home >= 0 ? l[home] : Ciudad::Lugar();
      Q("insert into ciudad values (1, " + S(WAKE) + ", 100, 800, 0, " + F(p.x) + ", " + F(p.y) + ", " + F(p.rumbo) + ", 0, 0);");
    }
    void Pull() {
      CityTable();
      if (!cityLoaded) return;
      Ciudad::Estado e = Ciudad::Ver();
      Q("update ciudad set minute = " + F(e.minuto) + ", energy = " + F(e.energia) + ", x = " + F(e.x) + ", y = " + F(e.y) + ", heading = " + F(e.rumbo) + ";"
        "update ciudad_vehiculo set kind = " + S(e.vehiculo) + ", x = " + F(e.vx) + ", y = " + F(e.vy) + ", heading = " + F(e.vrumbo) + ", driving = " + S(e.manejando) + ";");
    }
    void Push() { if (cityLoaded) Ciudad::Ajustar(QFloat("select minute from ciudad"), QFloat("select energy from ciudad")); }
    // cambia plata, experiencia, energía y minutos de una
    void Live(int money, int xp, float energy, float minutes) {
      Pull();
      Q("update ciudad set money = max(0, money + (" + S(money) + ")), xp = xp + (" + S(xp) + "), energy = min(100, max(0, energy + (" + F(energy) + "))), minute = minute + " + F(minutes) + ";");
      Push();
    }
    int Day() { CityTable(); return QInt("select day from ciudad", 1); }
    void NextMatchIn(int days) { Q("update ciudad set match_day = " + S(Day() + days) + ";"); }

    // el equipo prestado del que entrena sin club vuelve a quedar como estaba
    void ReturnLoan() {
      CityTable();
      auto l = Q("select other, slot from leyenda_prestamo");
      if (l.empty()) return;
      Q("update players set formationorder = " + l[0][1] + " where id = " + l[0][0] + ";"
        "update players set team_id = -1, formationorder = 0 where id = " + S(PlayerID()) + ";delete from leyenda_prestamo;");
    }

    // sin club: fuera de todo plantel (y se olvidan los clubes que ya te probaron si te probaron todos)
    void ToFreeAgent(int lastClub) {
      Q("update players set team_id = -1, formationorder = 0 where id = " + S(PlayerID()) + ";"
        "insert into leyenda_pruebas values (" + S(lastClub) + ");"
        "update leyenda set state = " + S(FreeAgent) + ", club = -1, trial_played = 0, trial_sum = 0;");
      if (QInt("select count(*) from teams where id not in (select club from leyenda_pruebas)") == 0) Q("delete from leyenda_pruebas;");
    }
  }

  bool SaveExists() { return boost::filesystem::exists(SAVE_FILE); }
  bool IsActive() { return active; }

  void Open() {
    if (!GetDB()->Load(SAVE_FILE)) Log(e_FatalError, "Legend", "Open", "No se pudo abrir la partida de Ser Leyenda");
    active = true;
    pendingRival = -1;
    cityLoaded = false;
    if (QInt("select count(*) from sqlite_master where name = 'leyenda'")) { EnsureSchema(); ReturnLoan(); } // por si se cerró el juego en pleno entrenamiento
  }

  void Close() {
    if (!active) return;
    SaveCity();
    cityLoaded = false;
    GetDB()->Load(BASE_FILE);
    active = false;
    pendingRival = -1;
  }

  static void CreateSave(bool f11, int playerID = -1) {
    Close();
    boost::filesystem::create_directories("saves");
    boost::filesystem::copy_file(BASE_FILE, SAVE_FILE, boost::filesystem::copy_options::overwrite_existing);
    Open();
    Career::TrimLeagues(QInt("select team_id from players where id = " + S(playerID), -1));
    Q("create table leyenda (player_id INTEGER, state INTEGER, club INTEGER, trial_played INTEGER, trial_sum REAL,"
      " matches INTEGER, goals INTEGER, rating_sum REAL, last_rating REAL, news TEXT, season INTEGER, trust REAL);"
      "create table leyenda_pruebas (club INTEGER);"
      "create table leyenda_formato (f11 INTEGER);"
      "create table leyenda_partidos (club INTEGER, rival INTEGER, gf INTEGER, ga INTEGER, rating REAL, goals INTEGER, trial INTEGER,"
      " season INTEGER, round INTEGER, started INTEGER, sim INTEGER);"
      "create table leyenda_fixtures (season INTEGER, round INTEGER, home INTEGER, away INTEGER, hg INTEGER, ag INTEGER);");
    Q("insert into leyenda_formato values (" + S(f11 ? 1 : 0) + ");");
  }

  void NewExisting(int playerID, bool f11) {
    CreateSave(f11, playerID); // la copia de la base mantiene los ids: el elegido en el menú es el mismo jugador
    int club = QInt("select team_id from players where id = " + S(playerID), -1);
    Q("insert into leyenda values (" + S(playerID) + ", " + S(Offer) + ", " + S(club) + ", 0, 0, 0, 0, 0, 0, '', 0, 55);");
    Sign();
  }

  void New(const std::string &firstName, const std::string &lastName, const std::string &role, int age, int skin,
           const std::string &hairstyle, const std::string &haircolor, float height, bool f11) {
    CreateSave(f11);
    // perfil (cómo juega) de un jugador del mismo puesto, con la media de un pibe que recién empieza
    int tpl = QInt("select id from players where role like " + Quote(role + "%") + " order by abs(base_stat - 0.62) limit 1", 1);
    Q("insert into players (team_id, nationalteam_id, firstname, lastname, role, age, base_stat, profile_xml, skincolor, hairstyle, haircolor, height, weight,"
      " formationorder, nationalteamformationorder) select -1, -1, " + Quote(firstName) + ", " + Quote(lastName) + ", " + Quote(role) + ", " + S(age) +
      ", 0.58, profile_xml, " + S(skin) + ", " + Quote(hairstyle) + ", " + Quote(haircolor) + ", " + F(height) + ", " + F(height * 100 - 105) +
      ", 0, 0 from players where id = " + S(tpl) + ";");
    int pid = QInt("select max(id) from players");
    Q("insert into leyenda values (" + S(pid) + ", " + S(FreeAgent) + ", -1, 0, 0, 0, 0, 0, 0, " +
      Quote(Tr("Sos agente libre. Andá a la sede de un club y presentá tu solicitud.", "You're a free agent. Go to a club's headquarters and apply.")) + ", 0, 55);");
  }

  // las partidas de antes no tienen la tabla: fútbol 8
  bool IsF11() { return QInt("select count(*) from sqlite_master where name = 'leyenda_formato'") && QInt("select f11 from leyenda_formato") == 1; }

  int PlayerID() { return QInt("select player_id from leyenda", -1); }
  int LockedPlayerID() { return active && (pendingRival >= 0 || training) ? PlayerID() : -1; }

  // ---------- entrenamiento ----------

  namespace {
    // perfil de GF: <clave>valor</clave>; suma delta a la clave (si falta, la agrega desde 0.5)
    std::string AdjustProfile(std::string xml, const std::string &key, float delta) {
      std::string open = "<" + key + ">", close = "</" + key + ">";
      size_t a = xml.find(open), b = a == std::string::npos ? a : xml.find(close, a);
      float v = 0.5f;
      if (b != std::string::npos) v = (float)atof(xml.substr(a + open.size(), b - a - open.size()).c_str());
      v = std::min(0.95f, std::max(0.05f, v + delta));
      char buf[16]; snprintf(buf, sizeof(buf), "%.6f", v);
      if (b == std::string::npos) return xml + open + buf + close + "\n";
      return xml.substr(0, a + open.size()) + buf + xml.substr(b);
    }
  }

  int TrainingsLeft() { return active ? int(Today().energy / TRAIN_ENERGY) : 0; }
  bool CanTrain() { return active && TrainingsLeft() > 0; }
  int TrainingTeam() { int club = Club(); return club >= 0 ? club : QInt("select team from leyenda_prestamo", -1); }
  bool Training() { return active && training; }

  int TrainStatOf(int k) {
    switch (k) {
      case Drill::Penalties: case Drill::FreeKicks: case Drill::AttackCorners: return T_Attack;
      case Drill::Counter: case Drill::WingPlay: case Drill::QuickFinish: return T_Movement;
      case Drill::BackAndForth: case Drill::HighPress: case Drill::Marathon: return T_Stamina;
      default: return T_Defense;
    }
  }

  std::string TrainStatName(int stat) {
    const char *n[T_Count][2] = { { "Ataque", "Attack" }, { "Movimiento", "Movement" }, { "Resistencia", "Stamina" }, { "Defensa", "Defense" } };
    return stat >= 0 && stat < T_Count ? Tr(n[stat][0], n[stat][1]) : "";
  }

  void BeginTraining(int kind, int level) {
    if (!CanTrain()) return;
    Live(0, 0, -TRAIN_ENERGY, 60);
    if (Club() < 0) { // sin club: unos pibes de la cancha te hacen lugar
      int pid = PlayerID(), team = QInt("select id from teams order by random() limit 1", 1);
      PlaceAsStarter(team);
      int other = QInt("select id from players where team_id = " + S(team) + " and id != " + S(pid) + " order by formationorder desc limit 1");
      Q("insert into leyenda_prestamo values (" + S(team) + ", " + S(other) + ", " + S(QInt("select formationorder from players where id = " + S(pid))) + ");");
    }
    training = true;
    trainingLevel = std::max(0, std::min(2, level));
    Drill::Start((Drill::Kind)kind, trainingLevel);
    Drill::SetTaker(PlayerID());
  }

  void FinishTraining(int score) {
    int kind = Drill::Active();
    Drill::Stop();
    ReturnLoan();
    if (!training || kind < 0) { training = false; return; }
    training = false;
    int points = score * (trainingLevel + 1) * 10; // fácil x1, normal x2, difícil x3
    Live(0, points, 0, 0);
    const char *levels[3][2] = { { "fácil", "easy" }, { "normal", "normal" }, { "difícil", "hard" } };
    SetNews(Tr("Entrenamiento: ", "Training: ") + Tr(Drill::Name(kind), Drill::Name(kind, true)) + " (" + Tr(levels[trainingLevel][0], levels[trainingLevel][1]) + "): " +
            S(score) + Tr(" de ", " of ") + S(Drill::Attempts()) + ". " +
            (points > 0 ? "+" + S(points) + Tr(" de experiencia. Usala en Mi carrera para subir tus atributos.", " experience. Spend it in My career to raise your attributes.") : Tr("Esta vez no sumaste.", "No progress this time.")));
  }

  std::string TeamName(int teamID) {
    auto rows = Q("select name from teams where id = " + S(teamID));
    return rows.empty() ? "" : rows[0][0];
  }

  Info Get() {
    Info info;
    auto p = Q("select firstname, lastname, role, age, base_stat from players where id = " + S(PlayerID()));
    if (!p.empty()) { info.firstName = p[0][0]; info.lastName = p[0][1]; info.role = Primary(p[0][2]); info.age = atoi(p[0][3].c_str()); info.stat = (float)atof(p[0][4].c_str()); }
    auto l = Q("select state, club, trial_played, trial_sum, matches, goals, rating_sum, last_rating, season, trust from leyenda");
    if (l.empty()) return info;
    info.state = atoi(l[0][0].c_str()); info.club = atoi(l[0][1].c_str()); info.trialPlayed = atoi(l[0][2].c_str());
    info.trialAverage = info.trialPlayed > 0 ? (float)atof(l[0][3].c_str()) / info.trialPlayed : 0;
    info.matches = atoi(l[0][4].c_str()); info.goals = atoi(l[0][5].c_str());
    info.ratingAverage = info.matches > 0 ? (float)atof(l[0][6].c_str()) / info.matches : 0;
    info.lastRating = (float)atof(l[0][7].c_str());
    info.season = atoi(l[0][8].c_str());
    info.trust = int((float)atof(l[0][9].c_str()) + 0.5f);
    return info;
  }

  std::string News() { auto r = Q("select news from leyenda"); return r.empty() ? "" : r[0][0]; }

  // te toman a prueba: entrás al equipo y el primer partido es mañana
  static void StartTrial(int club) {
    Q("update leyenda set state = " + S(Trial) + ", club = " + S(club) + ", trial_played = 0, trial_sum = 0;");
    PlaceAsStarter(club);
    NextMatchIn(1);
    SetNews(TeamName(club) + Tr(" te toma a prueba: " + S(TRIAL_MATCHES) + " partidos. Con nota media de " + F(SIGN_RATING).substr(0, 3) + " o más, te ofrecen contrato. El primero es mañana.",
            " takes you on trial: " + S(TRIAL_MATCHES) + " matches. Average rating " + F(SIGN_RATING).substr(0, 3) + " or more gets you a contract. The first one is tomorrow."));
  }

  int StartMatch(bool *clubHome) {
    int club = Club();
    if (club < 0) return -1;
    if (QInt("select state from leyenda") == Signed) {
      Next next = NextMatch();
      if (next.seasonOver || next.rival < 0) return -1;

      if (clubHome) *clubHome = next.home;
      return pendingRival = next.rival;
    }
    if (clubHome) *clubHome = true;
    auto rivals = Q("select id from teams where id != " + S(club));
    pendingRival = atoi(rivals[std::uniform_int_distribution<int>(0, rivals.size() - 1)(rng)][0].c_str());
    return pendingRival;
  }

  bool MatchPending() { return active && pendingRival >= 0; }
  void CancelMatch() { pendingRival = -1; if (training) { training = false; Drill::Stop(); ReturnLoan(); } }

  void FinishMatch(int goalsFor, int goalsAgainst, float rating, int goals) {
    if (!MatchPending()) return;
    Info info = Get();
    int xp = std::max(20, int((rating - 4) * 35)) + goals * 30;
    Live(info.state == Trial ? 0 : WIN_PAY + goals * GOAL_PAY, xp, -40, 120);
    NextMatchIn(info.state == Trial ? 1 : 3);
    bool trial = info.state == Trial;
    std::string gain = Tr(" +", " +") + S(xp) + Tr(" de experiencia", " experience") + (trial ? "." : ", +$" + S(WIN_PAY + goals * GOAL_PAY) + ".");
    if (!trial) { pendingRival = -1; RecordClubMatch(goalsFor, goalsAgainst, true, false, true, rating, goals); SetNews(News() + gain); return; }
    Q("insert into leyenda_partidos values (" + S(info.club) + ", " + S(pendingRival) + ", " + S(goalsFor) + ", " + S(goalsAgainst) + ", " + F(rating) + ", " + S(goals) + ", 1, 0, 0, 1, 0);"
      "update leyenda set last_rating = " + F(rating) + ";");
    std::string result = TeamName(info.club) + " " + S(goalsFor) + " - " + S(goalsAgainst) + " " + TeamName(pendingRival) + Tr(". Tu nota: ", ". Your rating: ") + F(rating).substr(0, 3) +
                         (goals > 0 ? Tr(" (", " (") + S(goals) + (goals == 1 ? Tr(" gol)", " goal)") : Tr(" goles)", " goals)")) : "") + ". ";
    pendingRival = -1;
    {
      Q("update leyenda set trial_played = trial_played + 1, trial_sum = trial_sum + " + F(rating) + ";");
      info = Get();
      if (info.trialPlayed < TRIAL_MATCHES) {
        SetNews(result + Tr("Prueba: ", "Trial: ") + S(info.trialPlayed) + "/" + S(TRIAL_MATCHES) + Tr(", nota media ", ", average ") + F(info.trialAverage).substr(0, 3) + ".");
      } else if (info.trialAverage >= SIGN_RATING) {
        Q("update leyenda set state = " + S(Offer) + ";");
        SetNews(result + Tr("¡Pasaste la prueba con ", "You passed the trial with ") + F(info.trialAverage).substr(0, 3) + Tr(" de media! ", " average! ") + TeamName(info.club) +
                Tr(" te ofrece contrato.", " offers you a contract."));
      } else {
        ToFreeAgent(info.club);
        Q("insert into ciudad_solicitudes values (" + S(info.club) + ", " + S(Day()) + ", " + S(A_Rejected) + ");"); // en unos días podés volver a intentar
        SetNews(result + TeamName(info.club) + Tr(" no te ofreció contrato (media ", " didn't offer you a contract (average ") + F(info.trialAverage).substr(0, 3) +
                Tr("; hace falta ", "; you need ") + F(SIGN_RATING).substr(0, 3) + Tr("). Volvés a ser agente libre.", "). You're a free agent again."));
      }
      SetNews(News() + gain);
    }
  }

  void Sign() {
    int club = QInt("select club from leyenda", -1);
    Q("update leyenda set state = " + S(Signed) + ", trust = 55;");
    int season = std::max(FIRST_YEAR, Season()); // un pase en plena temporada: la liga sigue por donde iba
    StartSeason(season);
    NextMatchIn(2);
    SetNews(Tr("¡Firmaste con ", "You signed with ") + TeamName(club) + Tr("! Liga Creadores " + S(season) + ": el DT te pone de titular y el próximo partido es pasado mañana. Si jugás mal, vas al banco.",
            "! Creadores League " + S(season) + ": the coach picks you to start and the next match is the day after tomorrow. Play badly and you'll be benched."));
  }

  Next NextMatch() {
    Next next;
    int club = Club(), season = Season();
    next.rounds = QInt("select max(round) from leyenda_fixtures where season = " + S(season));
    next.round = CurrentRound();
    next.seasonOver = next.round == 0;
    next.starter = QFloat("select trust from leyenda") >= STARTER_TRUST;
    if (next.seasonOver) return next;
    auto f = Q("select home, away from leyenda_fixtures where season = " + S(season) + " and round = " + S(next.round) + " and (home = " + S(club) + " or away = " + S(club) + ")");
    if (f.empty()) return next;
    next.home = atoi(f[0][0].c_str()) == club;
    next.rival = atoi(f[0][next.home ? 1 : 0].c_str());
    return next;
  }

  void SimulateMatch(bool absent) {
    Next next = NextMatch();
    if (next.seasonOver || next.rival < 0) return;
    int club = Club(), hg, ag;
    QuickResult(next.home ? club : next.rival, next.home ? next.rival : club, hg, ag);
    int gf = next.home ? hg : ag, ga = next.home ? ag : hg;
    Info info = Get();
    // desde el banco entrás más seguido cuanto más confía el DT
    bool played = !absent && (next.starter || std::bernoulli_distribution(0.25 + info.trust / 200.0)(rng));
    float rating = 0;
    int goals = 0;
    if (played) {
      float mean = 6.1f + (info.stat - 0.6f) * 5 + (gf - ga) * 0.15f;
      rating = std::min(9.5f, std::max(4.0f, std::normal_distribution<float>(mean, next.starter ? 0.6f : 0.4f)(rng)));
      float share = (info.role == "CF" ? 0.3f : info.role == "CB" ? 0.06f : 0.15f) * (next.starter ? 1.0f : 0.4f);
      for (int g = 0; g < gf; g++) goals += std::bernoulli_distribution(share)(rng);
      rating = std::min(10.0f, rating + goals * 0.8f);
    }
    RecordClubMatch(gf, ga, next.starter, true, played, rating, goals);
    NextMatchIn(3);
    if (absent) { // no fuiste: el DT se enoja
      Q("update leyenda set trust = max(0, trust - 18);");
      SetNews(Tr("Te perdiste el partido y el DT está enojado. ", "You missed the match and the coach is angry. ") + News());
      return;
    }
    int xp = played ? std::max(10, int((rating - 4) * 20)) + goals * 15 : 5, pay = (played ? WIN_PAY : BENCH_PAY) + goals * GOAL_PAY;
    Live(pay, xp, played ? -25 : -5, 120);
    SetNews(News() + " +" + S(xp) + Tr(" de experiencia", " experience") + ", +$" + S(pay) + ".");
  }

  void NewSeason() {
    if (!NextMatch().seasonOver) return;
    int season = Season() + 1;
    Q("update players set age = age + 1 where id = " + S(PlayerID()) + ";");
    StartSeason(season);
    NextMatchIn(2);
    SetNews(Tr("Arranca la Liga Creadores ", "The Creadores League ") + S(season) + Tr(". Cumpliste un año más.", " starts. You're a year older."));
  }

  std::vector<Career::TableRow> Table() {
    std::vector<Career::TableRow> rows;
    for (auto &t : Q("select id, name from teams")) { Career::TableRow r; r.team = atoi(t[0].c_str()); r.name = t[1]; rows.push_back(r); }
    for (auto &f : Q("select home, away, hg, ag from leyenda_fixtures where season = " + S(Season()) + " and hg >= 0")) {
      int h = atoi(f[0].c_str()), a = atoi(f[1].c_str()), hg = atoi(f[2].c_str()), ag = atoi(f[3].c_str());
      for (auto &r : rows) {
        if (r.team != h && r.team != a) continue;
        int mine = r.team == h ? hg : ag, theirs = r.team == h ? ag : hg;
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

  SeasonStats Stats(int season) {
    SeasonStats s;
    auto r = Q("select count(*), sum(started), sum(goals), avg(rating) from leyenda_partidos where trial = 0" + (season ? " and season = " + S(season) : std::string()));
    if (r.empty()) return s;
    s.matches = atoi(r[0][0].c_str()); s.starts = atoi(r[0][1].c_str()); s.goals = atoi(r[0][2].c_str()); s.average = (float)atof(r[0][3].c_str());
    return s;
  }

  void Reject() {
    int club = QInt("select club from leyenda", -1);
    ToFreeAgent(club);
    SetNews(Tr("Rechazaste la oferta de ", "You turned down ") + TeamName(club) + Tr(". Sos agente libre otra vez.", "'s offer. You're a free agent again."));
  }

  // ---------- la ciudad ----------

  Life Today() {
    Life l;
    if (!active) return l;
    Pull();
    auto r = Q("select day, minute, energy, money, xp, match_day, boots from ciudad");
    l.day = atoi(r[0][0].c_str()); l.minute = (float)atof(r[0][1].c_str()); l.energy = (float)atof(r[0][2].c_str());
    l.money = atoi(r[0][3].c_str()); l.xp = atoi(r[0][4].c_str()); l.boots = atoi(r[0][6].c_str());
    l.vehicle = QInt("select kind from ciudad_vehiculo");
    int state = QInt("select state from leyenda");
    if (state == Trial || (state == Signed && CurrentRound() > 0)) {
      l.matchDay = atoi(r[0][5].c_str());
      if (l.matchDay <= 0) { NextMatchIn(1); l.matchDay = l.day + 1; } // partidas de antes de la ciudad
    }
    return l;
  }

  void EnterCity() {
    cityLoaded = false;
    CityTable();
    auto r = Q("select x, y, heading, minute, energy from ciudad");
    Ciudad::Estado e;
    e.x = (float)atof(r[0][0].c_str()); e.y = (float)atof(r[0][1].c_str()); e.rumbo = e.camara = (float)atof(r[0][2].c_str());
    e.minuto = (float)atof(r[0][3].c_str()); e.energia = (float)atof(r[0][4].c_str());
    e.destino = Ciudad::Ver().destino;
    auto v = Q("select kind, x, y, heading, driving from ciudad_vehiculo");
    e.vehiculo = atoi(v[0][0].c_str()); e.vx = (float)atof(v[0][1].c_str()); e.vy = (float)atof(v[0][2].c_str()); e.vrumbo = (float)atof(v[0][3].c_str());
    e.manejando = e.vehiculo > 0 && v[0][4] == "1";
    Ciudad::Poner(e);
    cityLoaded = true;
  }

  void SaveCity() { if (active && cityLoaded) Pull(); }

  int MatchPlace() {
    int state = QInt("select state from leyenda");
    if (state == Trial) return Ciudad::CanchaDe(Club());
    return state == Signed && CurrentRound() > 0 ? Ciudad::Buscar("estadio", 0, 0) : -1;
  }

  std::string Goal() {
    Life l = Today();
    int state = QInt("select state from leyenda"), place = MatchPlace();
    if (state == Offer) return TeamName(Club()) + Tr(" te ofrece contrato: andá a la sede a firmar", " offers you a contract: go to the club to sign");
    if (l.matchToday() && place >= 0) return Tr("¡Hoy jugás! Andá a: ", "Match day! Go to: ") + Ciudad::Lugares()[place].nombre;
    if (l.energy < TRAIN_ENERGY) return Tr("Estás cansado: comé algo o andá a dormir a tu casa", "You're tired: eat something or go home to sleep");
    if (state == FreeAgent) return Tr("Entrená en una cancha y presentate en la sede de un club", "Train at a pitch and apply at a club's headquarters");
    if (state == Signed && place < 0) return Tr("Terminó la temporada: abrí Mi carrera para empezar la próxima", "Season over: open My career to start the next one");
    int days = l.matchDay - l.day;
    return (days == 1 ? Tr("Mañana hay partido", "There's a match tomorrow") : Tr("Faltan ", "") + S(days) + Tr(" días para el partido", " days to the match")) + Tr(": entrená o descansá", ": train or rest");
  }

  void Sleep(bool passedOut) {
    Life l = Today();
    std::string news;
    if (l.matchToday()) {
      if (QInt("select state from leyenda") == Trial) {
        int club = Club();
        ToFreeAgent(club);
        Q("insert into ciudad_solicitudes values (" + S(club) + ", " + S(l.day) + ", " + S(A_Rejected) + ");");
        news = Tr("No fuiste al partido de prueba: ", "You missed the trial match: ") + TeamName(club) + Tr(" no te quiere más. Sos agente libre.", " is no longer interested. You're a free agent.");
      } else { SimulateMatch(true); news = News(); }
    } else if (passedOut) news = Tr("Te quedaste dormido en la calle: un taxi te llevó a tu casa (-$", "You fell asleep on the street: a taxi took you home (-$") + S(TAXI_PRICE) + ").";
    int home = Ciudad::Buscar("casa", 0, 0);
    Ciudad::Lugar p = home >= 0 ? Ciudad::Lugares()[home] : Ciudad::Lugar();
    Q("update ciudad set day = day + 1, minute = " + S(WAKE) + ", energy = " + S(passedOut ? 60 : 100) + ", money = max(0, money - " + S(passedOut ? TAXI_PRICE : 0) + "), x = " + F(p.x) + ", y = " + F(p.y) + ", heading = " + F(p.rumbo) + "; update ciudad_vehiculo set driving = 0;"); // el vehículo queda donde estaba
    if (!news.empty()) SetNews(news);
    if (cityLoaded) EnterCity();
  }

  bool Eat() {
    Life l = Today();
    if (l.money < FOOD_PRICE || l.energy >= 100) return false;
    Live(-FOOD_PRICE, 0, FOOD_ENERGY, 20);
    return true;
  }

  bool Gym() {
    Life l = Today();
    if (l.money < GYM_PRICE || l.energy < TRAIN_ENERGY) return false;
    Live(-GYM_PRICE, GYM_XP, -TRAIN_ENERGY, 60);
    return true;
  }

  int VehiclePrice(int vehicle) { return std::max(0, Ciudad::Datos(vehicle).precio - Ciudad::Datos(Today().vehicle).precio / 2); }

  bool BuyVehicle(int vehicle) {
    Life l = Today();
    int price = VehiclePrice(vehicle);
    if (vehicle == l.vehicle || l.money < price) return false;
    Live(-price, 0, 0, 20);
    Ciudad::Entregar(vehicle);
    return true;
  }

  int BootsPrice() { const int PRICES[4] = { 1200, 3500, 9000, 0 }; return PRICES[std::min(3, Today().boots)]; }

  bool BuyBoots() {
    int price = BootsPrice();
    if (price == 0 || Today().money < price) return false;
    Live(-price, 0, 0, 10);
    Q("update ciudad set boots = boots + 1;");
    std::string id = S(PlayerID()), xml = Q("select profile_xml from players where id = " + id)[0][0];
    for (const char *k : { "physical_acceleration", "physical_velocity", "technical_shot", "technical_dribble" }) xml = AdjustProfile(xml, k, 0.02f);
    Q("update players set profile_xml = " + Quote(xml) + " where id = " + id + ";");
    return true;
  }

  int ClubLevel(int club) { return int(QFloat("select avg(base_stat) from (select base_stat from players where team_id = " + S(club) + " and id != " + S(PlayerID()) + " order by base_stat desc limit 11)") * 100 + 5.5f); }

  Answer LastAnswer(int club, int *daysLeft) {
    CityTable();
    auto r = Q("select day, result from ciudad_solicitudes where club = " + S(club) + " order by rowid desc limit 1");
    int left = r.empty() ? 0 : atoi(r[0][0].c_str()) + APPLY_DAYS - Day();
    if (daysLeft) *daysLeft = std::max(0, left);
    return left > 0 ? (Answer)atoi(r[0][1].c_str()) : A_None;
  }

  Answer Apply(int club) {
    int state = QInt("select state from leyenda");
    if (state == Trial || club == Club() || LastAnswer(club, 0) != A_None) return A_None;
    Live(0, 0, 0, 30);
    // cuánto te falta (o te sobra) contra el plantel; el puntito es de "me gustó cómo entrena": jugar bien también cuenta
    float diff = Get().stat - QFloat("select avg(base_stat) from (select base_stat from players where team_id = " + S(club) + " order by base_stat desc limit 11)");
    float last = QFloat("select last_rating from leyenda");
    if (last >= 7) diff += 0.02f;
    Answer a = A_Rejected;
    if (diff > -0.03f) a = A_Contract;
    else if (state == FreeAgent && std::bernoulli_distribution(std::min(0.9f, std::max(0.1f, 0.35f + (diff + 0.16f) * 3)))(rng)) a = A_Trial;
    Q("insert into ciudad_solicitudes values (" + S(club) + ", " + S(Day()) + ", " + S(a) + ");");
    if (a == A_Trial) StartTrial(club);
    return a;
  }

  void SignWith(int club) {
    if (club != Club()) {
      if (LastAnswer(club, 0) != A_Contract) return;
      PlaceAsStarter(club);
      Q("update leyenda set club = " + S(club) + ";");
    }
    Sign();
  }

  int UpgradeCost(int a) {
    if (a < 0 || a >= (int)CARD_SOURCES.size()) return 0;
    CardStats s = ReadCardStats(PlayerID());
    return s.attributes[a] >= 99 || s.overall >= 99 ? 0 : 50 + std::max(0, s.attributes[a] - 50) * 4;
  }

  bool Upgrade(int a) {
    int cost = UpgradeCost(a);
    if (cost == 0 || Today().xp < cost) return false;
    Live(0, -cost, 0, 0);
    std::string id = S(PlayerID()), xml = Q("select profile_xml from players where id = " + id)[0][0];
    for (const char *k : CARD_SOURCES[a]) xml = AdjustProfile(xml, k, 0.02f);
    // lo que no está en la carta sube con su grupo: resistencia, pegada, pases largos, control, reacción
    const std::vector<std::vector<const char*>> MORE = { { "physical_agility" }, { "physical_shotpower", "technical_volley", "mental_offensivepositioning" }, { "technical_highpass", "mental_vision" },
                                                         { "technical_ballcontrol", "physical_balance" }, { "physical_reaction" }, { "physical_stamina", "mental_workrate" } };
    for (const char *k : MORE[a]) xml = AdjustProfile(xml, k, 0.02f);
    Q("update players set profile_xml = " + Quote(xml) + ", base_stat = min(0.95, base_stat + 0.0034) where id = " + id + ";");
    return true;
  }
}
