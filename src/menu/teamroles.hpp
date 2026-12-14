// Roles del equipo (los marca el editor y los usa el partido): un jugador por rol y por club.
// Tabla team_roles(team_id, role, player_id); se crea sola, así sirve con cualquier base (data/ u out/).
#ifndef _HPP_MENU_TEAMROLES
#define _HPP_MENU_TEAMROLES

#include "main.hpp"
#include "utils/database.hpp"
#include "base/utils.hpp"

namespace TeamRoles {

  // claves guardadas en la base; el orden es el de los botones del editor
  const int COUNT = 5;
  const char *const KEYS[COUNT] = { "captain", "penalty", "freekick", "corner_left", "corner_right" };

  inline void Ensure() {
    static bool done = false;
    if (done) return;
    delete GetDB()->Query("create table if not exists team_roles(team_id INTEGER, role VARCHAR(16), player_id INTEGER, primary key (team_id, role))");
    done = true;
  }

  // jugador (id de la base) con ese rol en el club, o 0
  inline int Get(int teamID, const std::string &role) {
    Ensure();
    DatabaseResult *r = GetDB()->Query("select player_id from team_roles where team_id = " + blunted::int_to_str(teamID) + " and role = '" + role + "'");
    int id = r->data.empty() ? 0 : atoi(r->data[0][0].c_str());
    delete r;
    return id;
  }

  // playerID 0 lo quita
  inline void Set(int teamID, const std::string &role, int playerID) {
    Ensure();
    std::string t = blunted::int_to_str(teamID);
    delete GetDB()->Query("delete from team_roles where team_id = " + t + " and role = '" + role + "'");
    if (playerID > 0) delete GetDB()->Query("insert into team_roles (team_id, role, player_id) values (" + t + ", '" + role + "', " + blunted::int_to_str(playerID) + ")");
  }

}

#endif
