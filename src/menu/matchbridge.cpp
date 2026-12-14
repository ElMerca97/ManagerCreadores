#include "matchbridge.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <set>

#include <boost/filesystem.hpp>
#include <nlohmann/json.hpp>

#include "../main.hpp"
#include "../gametask.hpp"
#include "../onthepitch/match.hpp"
#include "base/log.hpp"
#include "base/utils.hpp"
#include "menutask.hpp"

using namespace blunted;
using json = nlohmann::json;

namespace MatchBridge {

  namespace {
    const int TEAM_ID[2] = { 9001, 9002 };
    const char *BASE_FILE = "databases/default/database.sqlite";
    const char *MATCH_FILE = "saves/partido.sqlite";

    std::string inputPath, resultPath;
    bool control = false, active = false, started = false, written = false;
    json input;

    struct Info { int team; std::string id; int number; };
    std::map<int, Info> players;    // id en la base de datos -> jugador de Final
    std::vector<std::string> starters[2];
    json goals = json::array();
    json subs = json::array();
    std::map<std::string, int> cameOn, wentOff; // jugador de Final -> minuto
    int subsUsed[2] = { 0, 0 };

    void Q(const std::string &sql) { delete GetDB()->Query(sql); }
    std::string q(const std::string &s) {
      std::string out = "'";
      for (char c : s) { if (c == '\'') out += "''"; else out += c; }
      return out + "'";
    }
    std::string F(double v) { char b[32]; snprintf(b, sizeof(b), "%.6f", v); return b; }
    std::string rgb(const std::string &hex) {
      unsigned long n = strtoul(hex.c_str() + (hex.size() && hex[0] == '#' ? 1 : 0), 0, 16);
      return int_to_str((n >> 16) & 255) + ", " + int_to_str((n >> 8) & 255) + ", " + int_to_str(n & 255);
    }
    unsigned int Hash(const std::string &s) { unsigned int h = 7; for (unsigned char c : s) h = h * 31 + c; return h; }
    double Num(const json &j, const char *key, double fallback) { return j.contains(key) && j[key].is_number() ? j[key].get<double>() : fallback; }
    std::string Str(const json &j, const char *key, const std::string &fallback = "") { return j.contains(key) && j[key].is_string() ? j[key].get<std::string>() : fallback; }

    // Puesto de Final (POR/DEF/MED/DEL) y su lugar en la pizarra (x 0 izquierda .. 1 derecha) -> rol de GF
    std::string Role(const std::string &pos, double x) {
      if (pos == "POR") return "GK";
      if (pos == "DEF") return x < 0.28 ? "LB" : x > 0.72 ? "RB" : "CB";
      if (pos == "MED") return x < 0.28 ? "LM" : x > 0.72 ? "RM" : "CM";
      return "CF";
    }

    // pizarra de Final (x ancho; y 1 = arco propio .. 0 = arco rival) -> formación de GF (x -1 arco propio .. 1 rival; y +1 izquierda)
    std::string FormationXml(const json &team) {
      std::string xml;
      int i = 0;
      for (const json &s : team["starters"]) {
        double x = s["slot"][0].get<double>(), y = s["slot"][1].get<double>();
        std::string role = Role(Str(s, "role"), x);
        double gx = role == "GK" ? -1.0 : std::max(-0.95, std::min(0.95, -0.85 + (0.72 - y) * 3.54));
        double gy = role == "GK" ? 0.0 : (0.5 - x) * 2.0;
        char buf[160];
        snprintf(buf, sizeof(buf), "<p%d><position>%.2f, %.2f</position><role>%s</role></p%d>", i + 1, gx, gy, role.c_str(), i + 1);
        xml += buf;
        i++;
      }
      return xml;
    }

    // táctica de Final -> parámetros de la IA de GF (misma tabla que tools/creadores/import_creadores.js)
    Tactics ToTactics(const json &t) {
      Tactics out;
      for (const char *key : { "style", "pressing", "defensive_line", "tempo", "attack_width", "shooting", "mentality" }) out[key] = Str(t, key);
      return out;
    }

    std::string TacticsXml(const json &t) {
      std::string xml;
      for (auto &v : TacticParams(ToTactics(t))) xml += "<" + v.first + ">" + F(v.second) + "</" + v.first + ">\n";
      return xml;
    }

    // reloj de GF (90 minutos) -> reloj de Final (2 x 25)
    int Minute(unsigned long matchTime_ms) { return std::max(1, std::min(50, int(std::lround(matchTime_ms / 60000.0 * 50.0 / 90.0)))); }

    // atributos 0-100 -> perfil de GF (media ~0.5; base_stat da el nivel)
    std::string ProfileXml(const json &a) {
      auto g = [&](const char *k) { return Num(a, k, 50); };
      std::vector<std::pair<std::string, double>> raw = {
        { "physical_balance", g("balance") }, { "physical_reaction", g("agility") }, { "physical_acceleration", g("pace") },
        { "physical_velocity", g("pace") }, { "physical_stamina", g("stamina") }, { "physical_agility", g("agility") },
        { "physical_shotpower", (g("shooting") + g("physical")) / 2 }, { "technical_standingtackle", g("defending") },
        { "technical_slidingtackle", g("defending") }, { "technical_ballcontrol", g("ball_control") }, { "technical_dribble", g("dribbling") },
        { "technical_shortpass", g("passing") }, { "technical_highpass", (g("passing") + g("vision")) / 2 }, { "technical_header", g("physical") },
        { "technical_shot", g("shooting") }, { "technical_volley", g("shooting") - 5 }, { "mental_calmness", g("technique") },
        { "mental_workrate", g("stamina") }, { "mental_resilience", g("physical") }, { "mental_defensivepositioning", g("defending") },
        { "mental_offensivepositioning", (g("shooting") + g("vision")) / 2 }, { "mental_vision", g("vision") },
      };
      double mean = 0;
      for (auto &r : raw) mean += r.second;
      mean /= raw.size();
      std::string xml;
      for (auto &r : raw) xml += "<" + r.first + ">" + F(std::min(0.95, std::max(0.05, 0.5 + (r.second - mean) / 80))) + "</" + r.first + ">\n";
      return xml;
    }

    bool AddTeam(int side, const json &tIn) {
      json t = tIn; // Final juega F7: si manda un titular menos, el primer suplente entra de volante central
      if (t["starters"].size() + 1 == playerNum && !t.value("bench", json::array()).empty()) {
        t["starters"].push_back({ { "player_id", t["bench"][0] }, { "role", "MED" }, { "slot", { 0.5, 0.55 } } });
        t["bench"].erase(0);
      }
      const char *HAIR[] = { "short01", "short02", "medium01", "medium02", "long01", "bald" };
      const char *HAIRCOL[] = { "black", "darkblonde", "blonde", "black" };
      std::string club = Str(t, "club_id"), base = "images_teams/creadores/" + club + "/" + club;
      json kit = t.value("kit", json::object());
      Q("insert into teams (id, league_id, name, logo_url, kit_url, formation_xml, formation_factory_xml, tactics_xml, tactics_factory_xml, shortname, color1, color2) values (" +
        int_to_str(TEAM_ID[side]) + ", 1, " + q(Str(t, "name", club)) + ", " + q(base + "_logo.png") + ", " + q(base) + ", " +
        q(FormationXml(t)) + ", " + q(FormationXml(t)) + ", " + q(TacticsXml(t.value("tactics", json::object()))) + ", " + q(TacticsXml(t.value("tactics", json::object()))) + ", " +
        q(Str(t, "short_name", club.substr(0, 3))) + ", " + q(rgb(Str(kit, "primary", "#808080"))) + ", " + q(rgb(Str(kit, "secondary", "#ffffff"))) + ");");

      std::vector<std::string> order;
      std::map<std::string, std::string> slotRole;
      for (const json &s : t["starters"]) {
        order.push_back(Str(s, "player_id"));
        slotRole[order.back()] = Role(Str(s, "role"), s["slot"][0].get<double>());
        starters[side].push_back(order.back());
      }
      for (const json &b : t.value("bench", json::array())) order.push_back(b.get<std::string>());
      if (starters[side].size() != playerNum) { Log(e_Error, "MatchBridge", "AddTeam", club + ": hacen falta " + int_to_str(playerNum) + " titulares"); return false; }

      for (unsigned int i = 0; i < order.size(); i++) {
        const std::string &id = order[i];
        if (!t["players"].contains(id)) { Log(e_Error, "MatchBridge", "AddTeam", "falta la ficha de " + id); return false; }
        const json &p = t["players"][id];
        std::string name = Str(p, "name", id);
        size_t space = name.find(' ');
        std::string first = space == std::string::npos ? "" : name.substr(0, space), last = space == std::string::npos ? name : name.substr(space + 1);
        // rol del puesto que ocupa (titulares) y luego sus puestos natural y secundarios
        std::vector<std::string> roles;
        if (slotRole.count(id)) roles.push_back(slotRole[id]);
        roles.push_back(Role(Str(p, "position"), 0.5));
        for (const json &s : p.value("secondary_positions", json::array())) roles.push_back(Role(s.get<std::string>(), 0.5));
        std::string roleList;
        std::set<std::string> seen;
        for (auto &r : roles) if (seen.insert(r).second) roleList += (roleList.empty() ? "" : ", ") + r;
        unsigned int h = Hash(id);
        int dbID = TEAM_ID[side] * 100 + i;
        // aspecto: el del mismo jugador en la base (nombre y club), si está; si no, uno fijo por su id
        std::string skin = int_to_str(1 + h % 4), hair = q(HAIR[(h >> 3) % 6]), hairColor = q(HAIRCOL[(h >> 6) % 4]), height = F(Num(p, "height_cm", 175) / 100.0);
        DatabaseResult *look = GetDB()->Query("select skincolor, hairstyle, haircolor, height from players where trim(firstname || ' ' || lastname) = " + q(name) +
          " and team_id = (select id from teams where name = " + q(Str(t, "name", club)) + " and id < " + int_to_str(TEAM_ID[0]) + " limit 1) limit 1");
        if (!look->data.empty()) { skin = look->data[0][0]; hair = q(look->data[0][1]); hairColor = q(look->data[0][2]); height = look->data[0][3]; }
        delete look;
        Q("insert into players (id, team_id, nationalteam_id, firstname, lastname, role, age, base_stat, profile_xml, skincolor, hairstyle, haircolor, height, weight, formationorder, nationalteamformationorder) values (" +
          int_to_str(dbID) + ", " + int_to_str(TEAM_ID[side]) + ", -1, " + q(first) + ", " + q(last) + ", " + q(roleList) + ", " + int_to_str(int(Num(p, "age", 25))) + ", " +
          F(0.45 + (Num(p, "overall", 60) - 50) * 0.01) + ", " + q(ProfileXml(p.value("attributes", json::object()))) + ", " + skin + ", " +
          hair + ", " + hairColor + ", " + height + ", " + F(Num(p, "weight_kg", 72)) + ", " +
          int_to_str(i) + ", -1);");
        players[dbID] = { side, id, int(Num(p, "number", 0)) };
      }
      return true;
    }
  }

  bool ParseArgs(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
      std::string a = argv[i];
      if (a == "--match" && i + 1 < argc) inputPath = argv[++i];
      else if (a == "--result" && i + 1 < argc) resultPath = argv[++i];
      else if (a == "--control") control = true;
    }
    active = !inputPath.empty() && !resultPath.empty();
    return active;
  }

  bool Active() { return active; }
  bool UserControls() { return active && control; }

  bool Load() {
    try {
      std::ifstream file(inputPath);
      input = json::parse(file);
      if (input.value("contract_version", 0) != 1) throw std::runtime_error("versión de contrato distinta de 1");
      boost::filesystem::create_directories("saves");
      boost::filesystem::copy_file(BASE_FILE, MATCH_FILE, boost::filesystem::copy_options::overwrite_existing);
      if (!GetDB()->Load(MATCH_FILE)) throw std::runtime_error("no se pudo abrir saves/partido.sqlite");
      Q("delete from players where team_id in (9001, 9002); delete from teams where id in (9001, 9002);");
      Q("begin transaction;");
      bool ok = AddTeam(0, input["home"]) && AddTeam(1, input["away"]);
      Q("commit;");
      return ok;
    } catch (const std::exception &e) {
      Log(e_Error, "MatchBridge", "Load", std::string("MatchInput no válido: ") + e.what());
      return false;
    }
  }

  bool StartIfPending() {
    if (!active || started) return false;
    started = true;
    GetMenuTask()->SetTeamIDs(int_to_str(TEAM_ID[0]), int_to_str(TEAM_ID[1]));
    // con --control, el teclado (o el primer mando) maneja al equipo del usuario; si no, se mira desde el banco
    int userSide = input["away"].value("is_user", false) ? 1 : -1;
    const std::vector<IHIDevice*> &controllers = GetControllers();
    int size = controllers.size();
    std::vector<SideSelection> sides;
    for (int i = 0; i < size; i++) {
      SideSelection side;
      side.controllerID = i;
      side.controllerImage = 0;
      side.side = (control && ((size > 1 && i == 1) || (size == 1 && i == 0))) ? userSide : 0;
      sides.push_back(side);
    }
    GetMenuTask()->SetControllerSetup(sides);
    return true;
  }

  void OnGoal(int team, int scorerDatabaseID, bool ownGoal, unsigned long matchTime_ms) {
    if (!active) return;
    int minute = Minute(matchTime_ms);
    std::string id = players.count(scorerDatabaseID) ? players[scorerDatabaseID].id : "";
    std::string name = "";
    if (!id.empty()) name = Str(input[players[scorerDatabaseID].team == 0 ? "home" : "away"]["players"][id], "name", id);
    goals.push_back({ { "team", team }, { "minute", minute }, { "player_id", id }, { "assist_id", "" }, { "own_goal", ownGoal },
                      { "how", "tiro" }, { "text", name.empty() ? "¡GOL!" : ownGoal ? "Gol en propia puerta de " + name + "." : "¡GOL de " + name + "!" } });
  }

  void OnSubstitution(int team, int outDatabaseID, int inDatabaseID, unsigned long matchTime_ms) {
    subsUsed[team]++;
    if (!active || !players.count(outDatabaseID) || !players.count(inDatabaseID)) return;
    int minute = Minute(matchTime_ms);
    const std::string &out = players[outDatabaseID].id, &in = players[inDatabaseID].id;
    wentOff[out] = minute;
    cameOn[in] = minute;
    subs.push_back({ { "team", team }, { "minute", minute }, { "in", in }, { "out", out } });
  }

  int SubstitutionsLeft(int team) {
    int max = active ? int(Num(input.value("rules", json::object()), "max_substitutions", 3)) : 3;
    return std::max(0, max - subsUsed[team]);
  }

  int UserTeam() {
    return active && input["away"].value("is_user", false) ? 1 : 0;
  }

  Tactics TeamTactics(int team) {
    Tactics t = { { "style", "balanced" }, { "pressing", "medium" }, { "defensive_line", "medium" }, { "tempo", "normal" }, { "attack_width", "both" },
                  { "shooting", "any" }, { "mentality", "balanced" } };
    if (active) {
      for (auto &kv : ToTactics(input[team == 0 ? "home" : "away"].value("tactics", json::object())))
        if (!kv.second.empty()) t[kv.first] = kv.second;
    }
    return t;
  }

  std::vector<std::pair<std::string, double>> TacticParams(const Tactics &tactics) {
    auto get = [&](const char *key) { auto it = tactics.find(key); return it == tactics.end() ? std::string() : it->second; };
    auto lv = [](const std::string &v, double lo, double mid, double hi) {
      return (v == "high" || v == "fast") ? hi : (v == "low" || v == "slow") ? lo : mid;
    };
    std::string style = get("style"), width = get("attack_width"), shooting = get("shooting"), mind = get("mentality");
    // aventureros: más regate y suben más; disciplinados: guardan la posición (elizacontroller lee shoot_zone y mentality)
    double mentality = mind == "adventurous" ? 1.0 : mind == "disciplined" ? 0.0 : 0.5, push = (mentality - 0.5) * 0.2;
    return {
      { "shoot_zone", shooting == "outside" ? 0.0 : shooting == "inside" ? 1.0 : 0.5 },
      { "mentality", mentality },
      { "dribble_centermagnet", 0.5 },
      { "dribble_offensiveness", (style == "direct" ? 0.8 : style == "counter" ? 0.72 : style == "possession" ? 0.5 : 0.65) + push },
      { "position_defense_depth_factor", lv(get("defensive_line"), 0.4, 0.55, 0.7) },
      { "position_defense_microfocus_strength", lv(get("pressing"), 0.35, 0.55, 0.8) },
      { "position_defense_midfieldfocus", 0.6 },
      { "position_defense_sidefocus_strength", 0.5 },
      { "position_defense_width_factor", 0.55 },
      { "position_offense_depth_factor", lv(get("tempo"), 0.5, 0.6, 0.7) + push },
      { "position_offense_microfocus_strength", 0.6 },
      { "position_offense_midfieldfocus", 0.7 },
      { "position_offense_sidefocus_strength", 0.4 },
      { "position_offense_width_factor", width == "wings" ? 0.8 : width == "center" ? 0.5 : 0.65 },
    };
  }

  void WriteResult() {
    if (!active || written) return;
    written = true;
    Match *match = GetGameTask()->GetMatch();
    int score[2] = { match->GetMatchData()->GetGoalCount(0), match->GetMatchData()->GetGoalCount(1) };
    // el contrato exige un gol por cada tanto del marcador
    int counted[2] = { 0, 0 };
    for (auto &g : goals) counted[g["team"].get<int>()]++;
    for (int t = 0; t < 2; t++)
      for (; counted[t] < score[t]; counted[t]++)
        goals.push_back({ { "team", t }, { "minute", 50 }, { "player_id", "" }, { "assist_id", "" }, { "own_goal", false }, { "how", "tiro" }, { "text", "¡GOL!" } });

    json teamStats = json::array(), playerStats = json::object();
    for (int t = 0; t < 2; t++) {
      teamStats.push_back({ { "shots", match->GetMatchData()->GetShots(t) }, { "on_target", 0 }, { "passes", 0 }, { "passes_completed", 0 },
                            { "fouls", 0 }, { "corners", 0 }, { "offsides", 0 }, { "possession", match->GetMatchData()->GetPossessionTime_ms(t) / 1000.0 },
                            { "yellow_cards", 0 }, { "red_cards", 0 } });
      // titulares y los que entraron de cambio, con los minutos que estuvieron en la cancha
      std::vector<std::string> played = starters[t];
      for (auto &kv : cameOn) if (std::find(played.begin(), played.end(), kv.first) == played.end()) played.push_back(kv.first);
      for (auto &id : played) {
        bool starter = std::find(starters[t].begin(), starters[t].end(), id) != starters[t].end();
        if (!starter && !input[t == 0 ? "home" : "away"]["players"].contains(id)) continue; // entró en el otro equipo
        int minutes = std::max(0, (wentOff.count(id) ? wentOff[id] : 50) - (starter ? 0 : cameOn[id]));
        int scored = 0;
        for (auto &g : goals) if (g["player_id"] == id && !g["own_goal"].get<bool>()) scored++;
        playerStats[id] = { { "team", t }, { "minutes", minutes }, { "goals", scored }, { "assists", 0 }, { "shots", 0 }, { "passes", 0 },
                            { "passes_completed", 0 }, { "tackles_won", 0 }, { "saves", 0 }, { "yellow_cards", 0 }, { "red_cards", 0 } };
      }
    }
    json result = {
      { "contract_version", 1 }, { "engine", "gf" }, { "finished", true },
      { "score", { score[0], score[1] } },
      { "club_ids", { Str(input["home"], "club_id"), Str(input["away"], "club_id") } },
      { "goals", goals }, { "cards", json::array() }, { "substitutions", subs },
      { "team_stats", teamStats }, { "player_stats", playerStats },
    };
    // se escribe en un temporal y se renombra: Final nunca lee un archivo a medias
    std::string tmp = resultPath + ".tmp";
    { std::ofstream out(tmp); out << result.dump(2); }
    boost::system::error_code ec;
    boost::filesystem::rename(tmp, resultPath, ec);
    if (ec) Log(e_Error, "MatchBridge", "WriteResult", "no se pudo escribir " + resultPath);
  }

  int ShirtNumber(int playerDatabaseID) {
    auto it = players.find(playerDatabaseID);
    return it == players.end() ? 0 : it->second.number;
  }

}
