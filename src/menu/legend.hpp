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
           const std::string &hairstyle, const std::string &haircolor, float height, bool f11 = false);
  bool IsF11();                  // la leyenda juega en fútbol 11 (si no, fútbol 8)

  void NewExisting(int playerID, bool f11); // con un jugador de la base: ya firmado en su club, sin prueba

  Info Get();
  std::string News();            // lo último que pasó, para la pantalla de la leyenda
  std::string TeamName(int teamID);
  int StartMatch(bool *clubHome = 0); // rival del próximo partido (en la prueba, uno al azar y tu club de local); -1 sin club
  bool MatchPending();
  void CancelMatch();            // se abandonó: no cuenta
  void FinishMatch(int goalsFor, int goalsAgainst, float rating, int goals);
  void Sign();                   // aceptar la oferta: empieza la temporada
  Next NextMatch();
  void SimulateMatch(bool absent = false); // la próxima fecha sin jugarla (titular o desde el banco); absent: no fuiste
  void NewSeason();              // terminada la liga, la siguiente (un año más)
  std::vector<Career::TableRow> Table();
  SeasonStats Stats(int season); // 0: toda la carrera
  void Reject();                 // rechazarla: otra vez agente libre
  int PlayerID();                // id en la base del jugador de la leyenda
  int LockedPlayerID();

  // entrenamiento: minijuegos en la cancha (onthepitch/drill.cpp); level 0-2 (más difícil, más experiencia)
  const int TRAIN_ENERGY = 20; // lo que cansa cada sesión (y una hora del día)
  enum TrainStat { T_Attack, T_Movement, T_Stamina, T_Defense, T_Count };
  int TrainingsLeft();
  bool CanTrain();               // te alcanza la energía; sin club se juega con un equipo prestado
  int TrainingTeam();            // con qué equipo se entrena
  int TrainStatOf(int drillKind);
  std::string TrainStatName(int stat);
  void BeginTraining(int drillKind, int level); // gasta la energía al empezar (abandonar no la devuelve)
  bool Training();
  void FinishTraining(int score);          // el mismo, sólo mientras se juega su partido (el control queda fijo en él); si no, -1

  // ---------- mundo abierto (src/ciudad): el día a día de la leyenda, tabla "ciudad" de la partida
  const int WAKE = 480, PASS_OUT = 1560; // minutos del día: te levantás a las 8; a las 2 de la mañana te dormís donde estés
  const int FOOD_PRICE = 250, FOOD_ENERGY = 25, GYM_PRICE = 150, GYM_XP = 25, WIN_PAY = 1500, BENCH_PAY = 700, GOAL_PAY = 500, TAXI_PRICE = 200, APPLY_DAYS = 3;
  struct Life {
    int day = 1, money = 0, xp = 0, matchDay = 0, boots = 0, vehicle = 0; // matchDay: día del próximo partido, 0 si no hay
    float minute = WAKE, energy = 100;
    bool matchToday() const { return matchDay > 0 && matchDay <= day; }
  };
  Life Today();
  void EnterCity();              // pasa lo guardado a la escena (antes de armarla)
  void SaveCity();               // y al revés: hora, energía y dónde estás
  int MatchPlace();              // dónde se juega el próximo partido (Ciudad::Lugares), -1 si no hay
  std::string Goal();            // qué te conviene hacer ahora
  void Sleep(bool passedOut = false); // al otro día, en tu casa; si te perdiste el partido, se nota
  bool Eat();
  bool Gym();
  int BootsPrice();              // el próximo par; 0: ya tenés los mejores
  bool BuyBoots();
  int VehiclePrice(int vehicle); // Ciudad::Datos; te toman el que tenés a mitad de precio
  bool BuyVehicle(int vehicle);

  // solicitudes en las sedes
  enum Answer { A_None = 0, A_Rejected = 1, A_Trial = 2, A_Contract = 3 };
  int ClubLevel(int club);       // media del plantel
  Answer LastAnswer(int club, int *daysLeft); // lo que te contestaron en los últimos APPLY_DAYS días
  Answer Apply(int club);
  void SignWith(int club);       // con contrato ofrecido: te vas a ese club

  // experiencia: sube los 6 atributos de la carta (CARD_LABELS)
  int UpgradeCost(int attribute); // 0: ya no sube más
  bool Upgrade(int attribute);
}

#endif
