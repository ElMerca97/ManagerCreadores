// Ser Leyenda: creás un jugador y arrancás como agente libre; un club al azar te prueba unos partidos y,
// si la nota media alcanza, te ofrece contrato. Partida propia (saves/leyenda.sqlite), aparte de la carrera de DT.
// Ya firmado: temporada de liga (todos contra todos, 19 fechas). La confianza del DT (0-100) sube o baja con tus notas:
// desde CONFIANZA_TITULAR sos titular y jugás el partido; si no, vas al banco y la fecha se simula (a veces entrás).
#ifndef _HPP_MENU_LEGEND
#define _HPP_MENU_LEGEND

#include <string>
#include <vector>
#include "career.hpp" // Career::TableRow

namespace Legend {

  enum State { FreeAgent = 0, Trial = 1, Signed = 2, Offer = 3 };
  const int TRIAL_MATCHES = 3;
  const float SIGN_RATING = 6.5f; // nota media de la prueba para que te ofrezcan contrato
  const int STARTER_TRUST = 45;    // confianza del DT para ser titular
  const int FIRST_YEAR = 2027;

  struct Info {
    std::string firstName, lastName, role;
    int age = 18, state = FreeAgent, club = -1, trialPlayed = 0, matches = 0, goals = 0;
    float stat = 0, trialAverage = 0, ratingAverage = 0, lastRating = 0;
    int season = 0, trust = 50;
  };

  // la próxima fecha de tu club en la temporada
  struct Next {
    int round = 0, rounds = 0, rival = -1;
    bool home = true, starter = false, seasonOver = false;
  };
  struct SeasonStats { int matches = 0, starts = 0, goals = 0; float average = 0; };

  bool SaveExists();
  bool IsActive();
  void Open();  // carga la partida como base del juego
  void Close(); // vuelve a la base normal
  void New(const std::string &firstName, const std::string &lastName, const std::string &role, int age, int skin,
           const std::string &hairstyle, const std::string &haircolor, float height);

  Info Get();
  std::string News();            // lo último que pasó, para la pantalla de la leyenda
  std::string TeamName(int teamID);
  void CallTrial();              // agente libre: un club al azar (que no te haya probado) te llama
  int StartMatch(bool *clubHome = 0); // rival del próximo partido (en la prueba, uno al azar y tu club de local); -1 sin club
  bool MatchPending();
  void CancelMatch();            // se abandonó: no cuenta
  void FinishMatch(int goalsFor, int goalsAgainst, float rating, int goals);
  void Sign();                   // aceptar la oferta: empieza la temporada
  Next NextMatch();
  void SimulateMatch();          // la próxima fecha sin jugarla (titular o desde el banco)
  void NewSeason();              // terminada la liga, la siguiente (un año más)
  std::vector<Career::TableRow> Table();
  SeasonStats Stats(int season); // 0: toda la carrera
  void Reject();                 // rechazarla: otra vez agente libre
  int PlayerID();                // id en la base del jugador de la leyenda
  int LockedPlayerID();          // el mismo, sólo mientras se juega su partido (el control queda fijo en él); si no, -1
}

#endif
