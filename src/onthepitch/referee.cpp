// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "referee.hpp"

#include "scene/objectfactory.hpp"
#include "managers/resourcemanagerpool.hpp"

#include "match.hpp"
#include "AIsupport/AIfunctions.hpp"

#include "../main.hpp"
#include "../menu/matchbridge.hpp"
#include "../menu/career.hpp"
#include "../menu/torneo.hpp"
#include "drill.hpp"
#include "relator.hpp"
#include "estadisticas.hpp"
#include "lang.hpp"
#include "cinematic.hpp"

namespace {
  int refereeStyle = 0, lastRefereeStyle = -1;
  const float standingFoulThreshold = 0.3f, standingYellowThreshold = 0.75f; // quite de parado: desde qué gravedad es falta y amarilla
}
int RefereeStyle() { return refereeStyle; }
int ChooseRefereeStyle() {
  if (Cinematic::Enabled()) return refereeStyle = 0; // las tomas del video: el de siempre
  if (lastRefereeStyle < 0) lastRefereeStyle = GetConfiguration()->GetInt("ultimo_arbitro", -1); // tampoco repite al volver a abrir el juego
  do refereeStyle = int(random(0.0f, 3.999f)); while (refereeStyle == lastRefereeStyle); // no rand(): en Windows su semilla es por hilo y acá salía siempre el mismo
  lastRefereeStyle = refereeStyle;
  GetConfiguration()->Set("ultimo_arbitro", refereeStyle);
  GetConfiguration()->SaveFile(GetConfigFilename());
  const char *names[4] = { "normal", "todo roja", "todo amarilla", "no cobra nada" };
  Log(e_Notice, "Referee", "estilo", std::string("árbitro: ") + names[refereeStyle]);
  return refereeStyle;
}

Referee::Referee(Match *match) : match(match) {
  buffer.desiredSetPiece = e_SetPiece_KickOff;
  buffer.teamID = 0;
  buffer.stopTime = 0;
  buffer.prepareTime = 0;
  buffer.startTime = buffer.prepareTime + 2000;
  buffer.restartPos = Vector3(0);
  buffer.taker = 0;
  buffer.endPhase = true;
  buffer.active = true;

  foul.foulPlayer = 0;
  foul.foulType = 0;
  foul.advantage = false;
  foul.foulTime = 0;
  foul.hasBeenProcessed = true;

  afterSetPieceRelaxTime_ms = 0;
  Drill::Reset();
  Shootout::Reset();

  // whistle

  boost::intrusive_ptr < Resource<SoundBuffer> > soundBufferRes = ResourceManagerPool::GetInstance().GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)->Fetch("media/sounds/whistle2.wav", true, true);
  whistle[1] = boost::static_pointer_cast<Sound>(ObjectFactory::GetInstance().CreateObject("whistle1", e_ObjectType_Sound));
  GetScene3D()->CreateSystemObjects(whistle[1]);
  whistle[1]->SetSoundBuffer(soundBufferRes);
  //whistle[1]->SetGain(0.3 * GetConfiguration()->GetReal("audio_volume", 0.5));
  whistle[1]->SetLoop(false);
  GetScene3D()->AddObject(whistle[1]);

  soundBufferRes = ResourceManagerPool::GetInstance().GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)->Fetch("media/sounds/whistle3.wav", true, true);
  whistle[3] = boost::static_pointer_cast<Sound>(ObjectFactory::GetInstance().CreateObject("whistle3", e_ObjectType_Sound));
  GetScene3D()->CreateSystemObjects(whistle[3]);
  whistle[3]->SetSoundBuffer(soundBufferRes);
  //whistle[3]->SetGain(0.3 * GetConfiguration()->GetReal("audio_volume", 0.5));
  whistle[3]->SetLoop(false);
  GetScene3D()->AddObject(whistle[3]);

  // for usage in destructor
  scene3D = GetScene3D();
}

Referee::~Referee() {
  if (Verbose()) printf("exiting referee.. ");

  scene3D->DeleteObject(whistle[1]);
  scene3D->DeleteObject(whistle[3]);
  whistle[1].reset();
  whistle[3].reset();

  if (Verbose()) printf("done\n");
}

void Referee::Process() {
  //printf("%i", match->GetMatchState());

  if (match->IsInPlay() && !match->IsInSetPiece()) {

    Vector3 ballPos = match->GetBall()->Predict(0);

    // entrenamiento: si la jugada no terminó sola (atajada, rebote), pasar a la siguiente
    if (!buffer.active && (Drill::TimedOut(match->GetActualTime_ms()) || Shootout::TimedOut(match->GetActualTime_ms()))) {
      match->StopPlay();
      buffer.stopTime = match->GetActualTime_ms();
      buffer.prepareTime = match->GetActualTime_ms() + 1500;
      buffer.startTime = buffer.prepareTime + 2000;
      buffer.endPhase = false;
      buffer.active = true;
      return;
    }

    // some phase is over :[

    // se termina al cumplirse el agregado, esté donde esté la pelota (antes esperaba a que pasara por el medio y podía irse al 106')
    if (match->GetAddedMinutes() > 0 && match->PhaseEnd_ms() && match->GetMatchTime_ms() > match->PhaseEnd_ms()) {

      foul.advantage = false;
      if (!CheckFoul()) {

        match->StopPlay();
        whistle[3]->SetGain(0.3 * GetConfiguration()->GetReal("audio_volume", 0.5));
        Recorder::Event("silbato_final");
        whistle[3]->Poke(e_SystemType_Audio);

        buffer.desiredSetPiece = e_SetPiece_KickOff;
        buffer.stopTime = match->GetActualTime_ms();
        buffer.prepareTime = match->GetActualTime_ms() + 3000;
        buffer.startTime = buffer.prepareTime + 2000;
        buffer.restartPos = Vector3(0);
        buffer.active = true;
        buffer.endPhase = true;
        if (match->GetMatchPhase() == e_MatchPhase_1stHalf || match->GetMatchPhase() == e_MatchPhase_1stExtraTime) {
          buffer.teamID = 1;
        } else {
          buffer.teamID = 0;
        }

        e_MatchPhase nextPhase;
        if (match->GetMatchPhase() == e_MatchPhase_1stHalf) nextPhase = e_MatchPhase_2ndHalf;
        if (match->GetMatchPhase() == e_MatchPhase_2ndHalf) nextPhase = e_MatchPhase_1stExtraTime;
        if (match->GetMatchPhase() == e_MatchPhase_1stExtraTime) nextPhase = e_MatchPhase_2ndExtraTime;
        if (match->GetMatchPhase() == e_MatchPhase_2ndExtraTime) nextPhase = e_MatchPhase_Penalties;
        match->SetMatchPhase(nextPhase);
        Relator::Event(nextPhase == e_MatchPhase_2ndHalf ? "entretiempo" : "final");
      }
    }


    // goal kick / corner

    if (fabs(ballPos.coords[0]) > pitchHalfW + lineHalfW + 0.11) {

      foul.advantage = false;
      bool isFoul = false;
      if (!match->IsGoalScored()) isFoul = CheckFoul(); else foul.foulType = 0;
      if (isFoul == false) {

        match->StopPlay();

        // corner, goal kick or kick off?
        signed int lastSide = -1;
        Team *lastTouchTeam = match->GetLastTouchTeam();
        if (lastTouchTeam == 0) lastTouchTeam = match->GetTeam(0);
        lastSide = lastTouchTeam->GetSide();

        if (match->IsGoalScored()) {
          buffer.desiredSetPiece = e_SetPiece_KickOff;
          buffer.stopTime = match->GetActualTime_ms();
          buffer.prepareTime = match->GetActualTime_ms() + 6000;
          buffer.startTime = buffer.prepareTime + 2000;
          buffer.restartPos = Vector3(0, 0, 0);
          buffer.teamID = abs(match->GetLastGoalTeamID() - 1);

        } else if ((ballPos.coords[0] > 0 && lastSide > 0) || (ballPos.coords[0] < 0 && lastSide < 0)) {
          buffer.desiredSetPiece = e_SetPiece_Corner;
          Relator::Event("corner");
          match->GetMatchData()->AddStat(MatchData::e_Stat_Corners, buffer.teamID);
          buffer.stopTime = match->GetActualTime_ms();
          buffer.prepareTime = match->GetActualTime_ms() + 1200; // reanudación rápida, como en FIFA/PES (antes 2 s + 2 s)
          buffer.startTime = buffer.prepareTime + 1000;
          float y = ballPos.coords[1];
          if (y > 0) y = pitchHalfH; else
                     y = -pitchHalfH;
          buffer.restartPos = Vector3(pitchHalfW * lastSide, y, 0);
          buffer.teamID = abs(lastTouchTeam->GetID() - 1);

        } else {
          buffer.desiredSetPiece = e_SetPiece_GoalKick;
          Relator::Event("saque_arco");
          buffer.stopTime = match->GetActualTime_ms();
          buffer.prepareTime = match->GetActualTime_ms() + 1200;
          buffer.startTime = buffer.prepareTime + 1000;
          buffer.restartPos = Vector3(pitchHalfW * 0.92 * -lastSide, 0, 0);
          buffer.teamID = abs(lastTouchTeam->GetID() - 1);
        }

        buffer.active = true;
      }
    }


    // over sideline

    if (afterSetPieceRelaxTime_ms == 0) {
      if (fabs(ballPos.coords[1]) > pitchHalfH + lineHalfW + 0.11) {
        foul.advantage = false;
        if (!CheckFoul()) {
          match->StopPlay();
          Team *lastTouchTeam = match->GetLastTouchTeam();
          if (lastTouchTeam == 0) lastTouchTeam = match->GetTeam(0);
          buffer.teamID = abs(lastTouchTeam->GetID() - 1);
          buffer.desiredSetPiece = e_SetPiece_ThrowIn;
          buffer.stopTime = match->GetActualTime_ms();
          buffer.prepareTime = match->GetActualTime_ms() + 1200;
          buffer.startTime = buffer.prepareTime + 1000;
          buffer.restartPos.coords[0] = clamp(ballPos.coords[0], -pitchHalfW + 0.6f, pitchHalfW - 0.6f);
          if (ballPos.coords[1] >  0) buffer.restartPos.coords[1] = pitchHalfH;
          if (ballPos.coords[1] <= 0) buffer.restartPos.coords[1] = -pitchHalfH;
          buffer.restartPos.coords[2] = 0;
          buffer.active = true;
        }
      }
    }

    CheckFoul();

  } else { // not in play, maybe something needs to happen?

    if (!match->IsInPlay() && !match->IsInSetPiece() && buffer.active == true) {

      if (buffer.stopTime + 300 == match->GetActualTime_ms() && buffer.endPhase == false && buffer.desiredSetPiece != e_SetPiece_KickOff) {
        whistle[1]->SetGain(0.3 * GetConfiguration()->GetReal("audio_volume", 0.5));
        Recorder::Event("silbato");
        whistle[1]->Poke(e_SystemType_Audio);
      }

      if (buffer.prepareTime == match->GetActualTime_ms()) {

        if (buffer.endPhase == true) {
          if (match->GetMatchPhase() == e_MatchPhase_PreMatch) {
            match->SetMatchPhase(e_MatchPhase_1stHalf);
          } else {
            // game over conditions
            if (match->GetMatchPhase() == e_MatchPhase_1stExtraTime) {
              // partido de liga de ManagerCreadores_Final: el empate vale, termina al final del segundo tiempo
              // shortcut: sin prórroga ni penales en modo partido; si Final juega copas, leer la regla del MatchInput
              // como en el FIFA/PES: el empate vale en amistosos, ligas y Ser Leyenda; sólo las eliminatorias de la carrera van a prórroga
              bool needsWinner = (Career::IsActive() && Career::PendingUserMatch() >= 0 && Career::PendingKnockout()) || Torneo::PendingKnockout();
              if (match->GetScore(0) != match->GetScore(1) || MatchBridge::Active() || !needsWinner) {
                match->GameOver();
                return;
              }
            }
            if (match->GetMatchPhase() == e_MatchPhase_Penalties) {
              // sigue empatado después de la prórroga: tanda de penales en la cancha (antes se sorteaba sin jugarla)
              bool needsWinner = (Career::IsActive() && Career::PendingUserMatch() >= 0 && Career::PendingKnockout()) || Torneo::PendingKnockout();
              if (match->GetScore(0) != match->GetScore(1) || MatchBridge::Active() || !needsWinner) {
                match->GameOver();
                return;
              }
              Shootout::Start();
            } else match->sig_OnMatchPhaseChange(match);
          }
          buffer.endPhase = false;
        }

        if (Shootout::Active() && !Shootout::Next(match, buffer.desiredSetPiece, buffer.restartPos, buffer.teamID)) {
          match->GameOver();
          return;
        }
        if (Drill::Active() != Drill::None && !Drill::Next(match, buffer.desiredSetPiece, buffer.restartPos, buffer.teamID)) {
          match->GameOver();
          return;
        }
        PrepareSetPiece(buffer.desiredSetPiece);
      }

      if (buffer.startTime == match->GetActualTime_ms()) {
        // blow whistle and wait for set piece taker to touch the ball
        whistle[1]->SetGain(0.3 * GetConfiguration()->GetReal("audio_volume", 0.5));
        Recorder::Event("silbato");
        whistle[1]->Poke(e_SystemType_Audio);
        match->StartPlay();
        match->StartSetPiece();
      }
    }
  }

  if (match->IsInSetPiece()) {
    // check if set piece has been taken
    if (buffer.taker->TouchAnim() && !buffer.taker->TouchPending()) {
      buffer.active = false;
      match->StopSetPiece();
      Drill::Taken(match->GetActualTime_ms());
      Shootout::Taken(match->GetActualTime_ms());
      match->GetTeam(0)->GetController()->PrepareSetPiece(e_SetPiece_None);
      match->GetTeam(1)->GetController()->PrepareSetPiece(e_SetPiece_None);
      afterSetPieceRelaxTime_ms = 400;
      if (buffer.desiredSetPiece == e_SetPiece_Penalty) { penaltyTaken_ms = match->GetActualTime_ms(); penaltyGuessed = random(0.0f, 1.0f) < 0.4f; }
      foul.foulPlayer = 0;
      foul.foulType = 0;

      if (match->GetMatchPhase() == e_MatchPhase_PreMatch) {
        match->SetMatchPhase(e_MatchPhase_1stHalf);
      }
    }
  }

  if (afterSetPieceRelaxTime_ms > 0) afterSetPieceRelaxTime_ms -= 10;
}

void Referee::PrepareSetPiece(e_SetPiece setPiece) {
  // position players for set piece situation

  match->ResetSituation(buffer.restartPos);

  match->GetTeam(0)->GetController()->PrepareSetPiece(setPiece, buffer.teamID);
  match->GetTeam(1)->GetController()->PrepareSetPiece(setPiece, buffer.teamID);

  buffer.taker = match->GetTeam(buffer.teamID)->GetController()->GetPieceTaker();
}

void Referee::AlterSetPiecePrepareTime(unsigned long newTime_ms) {
  if (buffer.active) {
    buffer.prepareTime = newTime_ms;
    buffer.startTime = buffer.prepareTime + 2000;
  }
}

void Referee::BallTouched() {

  // check for offside player receiving the ball

  int lastTouchTeamID = match->GetLastTouchTeamID();
  if (lastTouchTeamID == -1) return; // shouldn't happen really ;)
  if (match->IsInPlay() && !match->IsInSetPiece() && buffer.active == false && match->GetTeam(abs(lastTouchTeamID - 1))->GetActivePlayerCount() > 1) { // disable if only 1 player: that's debug mode with only keeper
    std::map<Player*, Vector3>::iterator playerIter = offsidePlayers.begin();
    while (playerIter != offsidePlayers.end()) {
      if (match->GetTeam(lastTouchTeamID)->GetLastTouchPlayer() == playerIter->first) {
        foul.advantage = false;
        if (!CheckFoul()) {
          // uooooga uooooga offside!
          match->StopPlay();
          buffer.desiredSetPiece = e_SetPiece_FreeKick;
          buffer.stopTime = match->GetActualTime_ms();
          buffer.prepareTime = match->GetActualTime_ms() + 1200;
          buffer.startTime = buffer.prepareTime + 1000;
          buffer.restartPos = playerIter->second;
          buffer.teamID = abs(lastTouchTeamID - 1);
          buffer.active = true;
          match->SpamMessage(Tr("¡Fuera de juego!", "Offside!"));
          Relator::Event("offside");
          match->GetMatchData()->AddStat(MatchData::e_Stat_Offsides, lastTouchTeamID);
          break;
        } else break;
      }
      playerIter++;
    }
  }

  offsidePlayers.clear();

  if (match->IsInPlay() &&
      (buffer.active == false ||
       (buffer.active == true && buffer.desiredSetPiece != e_SetPiece_ThrowIn && // regla 11: tampoco hay fuera de juego en saque de arco ni córner
        buffer.desiredSetPiece != e_SetPiece_GoalKick && buffer.desiredSetPiece != e_SetPiece_Corner))) {
    // check for offside players at moment of touch
    float offside = AI_GetOffsideLine(match, match->GetMentalImage(0), abs(lastTouchTeamID - 1));
    std::vector<Player*> players;
    Team *team = match->GetTeam(lastTouchTeamID);
    match->GetTeam(lastTouchTeamID)->GetActivePlayers(players);
    for (unsigned int i = 0; i < players.size(); i++) {
      if (players.at(i) != team->GetLastTouchPlayer()) {
        if (players.at(i)->GetPosition().coords[0] * team->GetSide() < offside * team->GetSide() - 0.20/*relax*/) {
          offsidePlayers.insert(std::pair<Player*, Vector3>(players.at(i), players.at(i)->GetPosition()));
        }
      }
    }
  }

}

void Referee::TripNotice(Player *tripee, Player *tripper, int tackleType) {

  if (buffer.active) return;
  if (Estadisticas::D().on && tripper->GetTeam() != tripee->GetTeam()) {
    static std::map<Player*, unsigned long> visto;
    unsigned long now = match->GetActualTime_ms();
    if (now - visto[tripper] > 1500 || now < visto[tripper]) {
      visto[tripper] = now;
      Log(e_Notice, "Referee", "choque", "tipo " + int_to_str(tackleType) + " accion " + int_to_str(tripper->GetCurrentFunctionType()) + " la tenia " + int_to_str(tripee->GetTeam()->GetLastTouchPlayer() == tripee) +
          " toque victima " + int_to_str(int(now - tripee->GetLastTouchTime_ms())) + " toque autor " + int_to_str(int(now - tripper->GetLastTouchTime_ms())) +
          " pelota " + real_to_str((tripee->GetPosition() - match->GetBall()->Predict(0).Get2D()).GetLength()));
    }
  }
  if (refereeStyle == 3) return; // el que deja jugar: no cobra nada

  if (tackleType == 1 || tackleType == 2) { // de parado: patada en las piernas o choque con el cuerpo (el tropiezo leve, 1, antes no se miraba nunca)
    // llega tarde: voltea al que la tenía sin tocar la pelota después que él. Cada choque se juzga una sola vez (dura varios pasos)
    unsigned long now = match->GetActualTime_ms();
    unsigned long &judged = judgedTackles[tripper];
    if (judged > 0 && now - judged < 1500) return;
    if (tripper->GetTeam()->GetID() != tripee->GetTeam()->GetID() &&
        match->GetTeam(tripee->GetTeam()->GetID())->GetLastTouchPlayer() == tripee && now - tripee->GetLastTouchTime_ms() < 1500 &&
        tripper->GetLastTouchTime_ms() + 150 < tripee->GetLastTouchTime_ms() &&
        (tripee->GetPosition() - match->GetBall()->Predict(0).Get2D()).GetLength() < 2.6) {
      judged = now;
      // de atrás, lejos de la pelota y a qué velocidad se lo lleva puesto (cada uno 0..1)
      float behind = (tripee->GetPosition() - tripper->GetPosition()).GetNormalized(0).GetDotProduct(tripee->GetDirectionVec()) * 0.5f + 0.5f;
      float ballDist = NormalizedClamp((tripper->GetPosition() - match->GetBall()->Predict(0).Get2D()).GetLength(), 0.4f, 1.6f);
      float impact = NormalizedClamp((tripper->GetMovement() - tripee->GetMovement()).GetLength(), 0.0f, 6.0f);
      float severity = behind * 0.5f + ballDist * 0.3f + impact * 0.4f;
      if (Estadisticas::D().on) Log(e_Notice, "Referee", "quite", "severidad " + real_to_str(severity) + " atras " + real_to_str(behind) + " pelota " + real_to_str(ballDist) + " golpe " + real_to_str(impact));
      if (severity < standingFoulThreshold) return;
      // uooooga uooooga foul!
      foul.foulType = 1;
      foul.advantage = true;
      foul.foulPlayer = tripper;
      foul.foulVictim = tripee;
      foul.foulTime = match->GetActualTime_ms();
      foul.foulPosition = tripee->GetPosition();
      foul.hasBeenProcessed = false;
      if (severity > standingYellowThreshold) foul.foulType = 2;
      if (!IsReleaseVersion()) match->SpamMessage("advantage", 2000);
    }

  } else if (tackleType == 3 && (tripper != foul.foulPlayer || foul.foulType == 0)) { // sliding tackle

    if (match->GetActualTime_ms() - tripper->GetLastTouchTime_ms() > 600 &&
        tripper->GetCurrentFunctionType() == e_FunctionType_Sliding &&
        tripper->GetTeam()->GetID() != tripee->GetTeam()->GetID() && (match->GetBall()->Predict(0) - tripee->GetPosition()).GetLength() < 8.0) {
      float severity = 1.0;
      if (tripper->TouchAnim()) {
        severity = std::pow(clamp(fabs(tripper->GetTouchFrame() -
                                       tripper->GetCurrentFrame()) /
                                      tripper->GetTouchFrame(),
                                  0.0, 1.0),
                            0.7) *
                   0.5;
        severity += NormalizedClamp((match->GetBall()->Predict(0) - tripper->GetTouchPos()).GetLength(), 0.0, 2.0) * 0.5;
      }
      // from behind?
      severity += (tripee->GetPosition() - tripper->GetPosition()).GetNormalized(0).GetDotProduct(tripee->GetDirectionVec()) * 0.5 + 0.5;

      if (severity > 1.0) {
        // uooooga uooooga foul!
        //printf("sliding! %lu ms ago\n", match->GetActualTime_ms() - tripper->GetLastTouchTime_ms());
        foul.foulType = 1;
        foul.advantage = true;
        foul.foulPlayer = tripper;
        foul.foulVictim = tripee;
        foul.foulTime = match->GetActualTime_ms();
        foul.foulPosition = tripee->GetPosition();
        foul.hasBeenProcessed = false;
        if (severity > 1.4) foul.foulType = 2;
        if (severity > 2.0) {
          foul.foulType = 3;
          foul.advantage = false;
        } else {
          if (!IsReleaseVersion()) match->SpamMessage("advantage", 3000);
        }
      }
    }

  }
}

bool Referee::CheckFoul() {

  bool penalty = false;
  if (foul.foulType != 0) {
    if (fabs(foul.foulPosition.coords[1]) < penaltyBoxHalfH - lineHalfW && foul.foulPosition.coords[0] * -foul.foulVictim->GetTeam()->GetSide() > pitchHalfW - penaltyBoxDepth + lineHalfW) penalty = true;
  }

  if (foul.advantage && foul.foulType != 0) {
    if (penalty || (foul.foulType == 2 && refereeStyle != 2 && foul.foulPlayer->GetCards() >= 1)) { // penal o segunda amarilla: se para
      foul.advantage = false;
    } else {
      if (match->GetActualTime_ms() - 600 > foul.foulTime) {
        if (match->GetActualTime_ms() - 3000 > foul.foulTime) {
          // la ventaja ya duró bastante: sigue el juego, pero la falta se anota y la amarilla se muestra igual
          const int foulTeam = foul.foulPlayer->GetTeam()->GetID();
          match->GetMatchData()->AddStat(MatchData::e_Stat_Fouls, foulTeam);
          if (Estadisticas::D().on) Log(e_Notice, "Referee", "falta", "ventaja, equipo " + int_to_str(foulTeam) + " tipo " + int_to_str(foul.foulType));
          if (foul.foulType == 2) {
            if (foul.foulPlayer->GetCards() == 0) foul.foulPlayer->GiveYellowCard(match->GetActualTime_ms());
            match->GetMatchData()->AddStat(MatchData::e_Stat_Yellow, foulTeam);
            void ShowFoulCard(int, int, bool);
            ShowFoulCard(foul.foulPlayer->GetPlayerData()->GetDatabaseID(), foul.foulPlayer->GetTeam()->GetSide(), false);
          }
          foul.foulPlayer = 0;
          foul.foulType = 0;
          foul.advantage = false;
        } else {
          // calculate if there's advantage still
          if (foul.foulVictim->GetTeam()->GetFadingTeamPossessionAmount() < 1.0) {
            foul.advantage = false;
          }
        }
      }
    }
  }

  if (foul.foulType != 0 && !foul.hasBeenProcessed) {
    if (refereeStyle == 1) { foul.foulType = 3; foul.advantage = false; } // toda falta, roja directa
    else if (refereeStyle == 2) foul.foulType = 2; // toda falta, amarilla
  }

  if (foul.foulType != 0 && foul.advantage == false && !foul.hasBeenProcessed) {

    match->StopPlay();
    if (!penalty) {
      buffer.desiredSetPiece = e_SetPiece_FreeKick;
      buffer.stopTime = match->GetActualTime_ms();
      buffer.prepareTime = match->GetActualTime_ms() + 1200;
      if (foul.foulType >= 2) buffer.prepareTime += 10000;
      buffer.startTime = buffer.prepareTime + 1000;
      buffer.restartPos = foul.foulPosition;
    } else {
      buffer.desiredSetPiece = e_SetPiece_Penalty;
      buffer.stopTime = match->GetActualTime_ms();
      buffer.prepareTime = match->GetActualTime_ms() + 2000;
      if (foul.foulType >= 2) buffer.prepareTime += 10000;
      buffer.startTime = buffer.prepareTime + 2000;
      buffer.restartPos = Vector3((pitchHalfW - penaltySpotDist) * foul.foulPlayer->GetTeam()->GetSide(), 0, 0);
    }
    buffer.teamID = foul.foulVictim->GetTeam()->GetID();
    buffer.active = true;
    if (foul.foulType == 2) {
      if (!(refereeStyle == 2 && foul.foulPlayer->GetCards() >= 1)) foul.foulPlayer->GiveYellowCard(match->GetActualTime_ms() + 6000); // el de las amarillas nunca echa por doble amarilla
    }
    if (foul.foulType == 3) {
      foul.foulPlayer->GiveRedCard(match->GetActualTime_ms() + 6000); // need to find out proper moment
    }
    // sin textos de falta: con tarjeta sale el cartel con la carta del jugador (menu/ingame/scoreboard.cpp)
    if (foul.foulType >= 2) { void ShowFoulCard(int, int, bool); ShowFoulCard(foul.foulPlayer->GetPlayerData()->GetDatabaseID(), foul.foulPlayer->GetTeam()->GetSide(), foul.foulType == 3); }
    else if (buffer.desiredSetPiece == e_SetPiece_Penalty) match->SpamMessage(Tr("¡Penal!", "Penalty!"));

    Relator::Event(buffer.desiredSetPiece == e_SetPiece_Penalty ? "penal" : foul.foulType == 3 ? "roja" : foul.foulType == 2 ? "amarilla" : "falta");
    int foulTeam = foul.foulPlayer->GetTeam()->GetID();
    if (Estadisticas::D().on) Log(e_Notice, "Referee", "falta", "equipo " + int_to_str(foulTeam) + " tipo " + int_to_str(foul.foulType) + (penalty ? " penal" : ""));
    match->GetMatchData()->AddStat(MatchData::e_Stat_Fouls, foulTeam);
    if (foul.foulType == 2) match->GetMatchData()->AddStat(MatchData::e_Stat_Yellow, foulTeam);
    if (foul.foulType == 3) match->GetMatchData()->AddStat(MatchData::e_Stat_Red, foulTeam);
    foul.hasBeenProcessed = true;

    return true;
  }

  return false;
}

void Referee::ForceSetPiece(e_SetPiece setPiece, const Vector3 &restartPos, int teamID, int prepareDelay_ms) {
  if (match->IsInSetPiece()) match->StopSetPiece();
  if (match->IsInPlay()) match->StopPlay();
  foul.foulPlayer = 0;
  foul.foulType = 0;
  foul.advantage = false;
  offsidePlayers.clear();
  unsigned long now = match->GetActualTime_ms();
  buffer.desiredSetPiece = setPiece;
  buffer.stopTime = now;
  buffer.prepareTime = now + std::max(10, prepareDelay_ms / 10 * 10); // Process compara con ==, en pasos de 10 ms
  buffer.startTime = buffer.prepareTime + 2000;
  buffer.restartPos = restartPos;
  buffer.teamID = teamID;
  buffer.endPhase = false;
  buffer.active = true;
}
