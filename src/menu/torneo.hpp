// Liga (torneo): de 8, 16 o 32 equipos, con fase de grupos (de a 4, pasan 2) y eliminación directa, o sólo eliminación.
// Uno a cuatro jugadores eligen su equipo por turno; con "Crea tu equipo" sólo de la Liga Creadores y cada uno puede
// cambiar un jugador de su plantel por una leyenda (las 30 de LEGENDS, cartas de diamante). Después, el sorteo, los
// partidos (los de la CPU se simulan) y la final, con la copa elegida y la ceremonia en la cancha (ceremony.hpp).
// Partida propia: saves/torneo.sqlite, una copia de la base del juego como la carrera y Ser Leyenda.
#ifndef _HPP_MENU_TORNEO
#define _HPP_MENU_TORNEO

#include <string>
#include <vector>
#include "career.hpp" // Career::TableRow

namespace Torneo {

  enum Format { F_Groups = 0, F_Knockout = 1 };
  enum State { S_Picking = 0, S_Draw = 1, S_Playing = 2, S_Finished = 3 };
  const int CUP_COUNT = 4;
  const int MAX_HUMANS = 4;
  const int LEGEND_MARK = -9; // players.nationalteam_id de las leyendas: carta de diamante

  std::string CupName(int cup);
  std::string CupImage(int cup);  // media/menu/torneo/copa_N.png
  std::string CupModel(int cup);  // media/objects/trophies/copa_N.ase (la de la ceremonia)

  struct Setup { int teams = 8, format = F_Groups, cup = 0, humans = 1; bool f11 = false, createTeam = false; };

  struct Fixture {
    int id = 0, stage = 0, round = 0, group = 0, slot = 0, home = -1, away = -1, hg = -1, ag = -1, hp = -1, ap = -1;
    bool Played() const { return hg >= 0; }
    int Winner() const; // -1 si no se jugó o empató en grupos
  };

  bool SaveExists();
  bool IsActive();
  void Open();
  void Close();
  void New(const Setup &setup);
  Setup GetSetup();
  int GetState();
  std::string News();

  // elección: por turno, cada jugador elige su equipo (y con Crea tu equipo, su leyenda)
  int PickingHuman();                 // el que elige ahora (0..humans-1); -1 si ya eligieron todos
  int HumanTeam(int human);           // -1 si todavía no eligió
  int HumanOfTeam(int team);          // -1 si es de la CPU
  bool PickTeam(int human, int team); // false si ya lo tiene otro
  std::vector<int> PickableTeams();   // los que se pueden elegir (con Crea tu equipo, sólo la Liga Creadores)
  std::vector<int> Legends();         // las 30 leyendas (ids), en el orden de LEGENDS
  int LegendOwner(int legendID);      // el jugador que la eligió, -1 si está libre
  void SwapLegend(int human, int playerOut, int legendIn); // deshace el cambio anterior de ese jugador
  void UndoLegend(int human);
  int SwappedOut(int human);          // el que salió (-1 si no cambió)
  int SwappedIn(int human);
  void FinishPick(int human);         // terminó de elegir: pasa el turno (o al sorteo)

  // sorteo: completa los equipos, arma los grupos o la llave y el fixture
  void Draw();
  std::vector<int> Teams();           // en el orden del sorteo (de a 4 por grupo, o por llave)
  int GroupCount();                   // 0 sin grupos
  std::vector<Career::TableRow> GroupTable(int group); // 1..
  std::string GroupName(int group);   // "Grupo A"
  std::string StageName(int stage, int round = 0);     // stage 0: grupos (round = fecha); 32/16/8/4/2: eliminación
  std::string TeamName(int team);

  std::vector<Fixture> Fixtures(int stage = -1); // -1: todos
  bool NextFixture(Fixture &out);     // el próximo sin jugar
  bool IsHumanFixture(const Fixture &f);
  void SimulateNext();                // el próximo, sin jugarlo
  void SimulateUntilHuman();          // los de la CPU hasta el próximo de un jugador (o hasta la final)
  int Champion();                     // -1 hasta que se juegue la final
  bool JustFinished();                // una vez: se acaba de jugar la final (al volver del partido, a la pantalla del campeón)

  // partido jugado en la cancha
  void BeginMatch(int fixtureID);
  bool MatchPending();
  bool PendingKnockout();
  bool PendingFinal();
  void CancelMatch();
  // el ganador del partido en juego (0 local, 1 visitante) para la ceremonia; si la llave termina empatada sortea ya los
  // penales y FinishMatch usa ese mismo resultado
  int DecideWinner(int homeGoals, int awayGoals);
  void FinishMatch(int homeGoals, int awayGoals);
  int ControllerOf(int human);        // índice en GetControllers(): 0 teclado, 1.. mandos; -1 si no hay

}

#endif
