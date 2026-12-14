// Modo partido: ManagerCreadores_Final (Godot) gestiona la carrera y abre este juego solo para jugar el partido.
//   ManagerCreadores.exe [config] --match <MatchInput.json> --result <MatchResult.json> [--control]
// Lee los dos equipos del MatchInput (contrato v1 de Final: titulares, posiciones, dorsales, táctica),
// los mete en una copia de la base de datos (saves/partido.sqlite), juega el partido y escribe el
// MatchResult al llegar al final. Si el partido se abandona o se cierra la ventana no escribe nada.
#ifndef _HPP_MENU_MATCHBRIDGE
#define _HPP_MENU_MATCHBRIDGE

#include <string>
#include <map>
#include <vector>

namespace MatchBridge {

  // lee los argumentos; devuelve false si no hay --match
  bool ParseArgs(int argc, char **argv);
  bool Active();
  bool UserControls(); // --control: el usuario maneja a su equipo (si no, mira desde el banco)
  // crea los equipos en la base de datos; false si el MatchInput no sirve (lo explica en el log)
  bool Load();
  // pone los equipos y los mandos y abre la pantalla de carga; solo la primera vez
  bool StartIfPending();

  void OnGoal(int team, int scorerDatabaseID, bool ownGoal, unsigned long matchTime_ms);
  void OnSubstitution(int team, int outDatabaseID, int inDatabaseID, unsigned long matchTime_ms);
  int SubstitutionsLeft(int team); // del máximo del contrato (3 si se juega sin Final)
  int UserTeam(); // 0 local, 1 visitante: el club del usuario en Final

  // Táctica de Final: clave (style, pressing, defensive_line, tempo, attack_width) -> valor (possession, high...)
  typedef std::map<std::string, std::string> Tactics;
  Tactics TeamTactics(int team); // la que mandó Final, o la de por defecto
  // parámetros de la IA de GF para esa táctica (la misma tabla al cargar el partido y al cambiarla en él)
  std::vector<std::pair<std::string, double>> TacticParams(const Tactics &tactics);
  void WriteResult();

  int ShirtNumber(int playerDatabaseID); // 0 si no tiene

}

#endif
