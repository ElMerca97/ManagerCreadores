// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "humancontroller.hpp"
#include "../../goalcard.hpp"
#include "../../intro.hpp"
#include "../../ceremony.hpp"

#include "../../AIsupport/AIfunctions.hpp"
#include "../../aim.hpp"
#include "../../estadisticas.hpp"
#include "managers/usereventmanager.hpp"
#include "hid/gamepad.hpp"

#include "../../../main.hpp"
#include "../../../lang.hpp"

HumanController::HumanController(Match *match, IHIDevice *hid) : PlayerController(match), hid(hid) {
  Reset();
}

HumanController::~HumanController() {
}

void HumanController::SetPlayer(PlayerBase *player) {
  lastSwitchTime_ms = match->GetActualTime_ms();

  PlayerController::SetPlayer(player);
}

void HumanController::RequestCommand(PlayerCommandQueue &commandQueue) {

  CastPlayer()->SetDesiredTimeToBall_ms(0);

  _Preprocess(); // calculate some variables
  if (Ceremony::Command(CastPlayer(), commandQueue)) return; // la final de la Liga: festejo, copa y vuelta olímpica
  if (Intro::Command(CastPlayer(), commandQueue)) return; // presentación del partido: salen del túnel y van a sus puestos
  if (!match->IsInPlay() && Selfie::PlayerCommand(CastPlayer(), commandQueue)) return; // hat-trick: selfie con el DT (goalcard.cpp)


  // human input

  Vector3 rawInputDirection;
  float rawInputVelocityFloat = 0;
  _GetHidInput(rawInputDirection, rawInputVelocityFloat);
  _SetInput(rawInputDirection, rawInputVelocityFloat);


  // clear buffer?

  e_FunctionType functionType = CastPlayer()->GetCurrentFunctionType();
  if (actionMode == 2 &&
      (functionType == e_FunctionType_ShortPass ||
       functionType == e_FunctionType_LongPass ||
       functionType == e_FunctionType_HighPass ||
       functionType == e_FunctionType_Shot) && !CastPlayer()->TouchPending()) {
    actionMode = 0;
    gauge_ms = 0;
    actionBufferTime_ms = 0;
  }

  if (actionMode == 1 &&
      (functionType == e_FunctionType_Sliding ||
       functionType == e_FunctionType_Interfere) && !CastPlayer()->TouchPending()) {
    actionMode = 0;
    gauge_ms = 0;
    actionBufferTime_ms = 0;
  }


  // cancels

  // shot cancel = amague (FC: tiro y pase corto): con la pelota, amaga el tiro y sale hacia el lado de las flechas
  if (actionMode == 2 && actionButton == e_ButtonFunction_Shot && hid->GetButton(e_ButtonFunction_ShortPass) && !match->IsInSetPiece()) {
    if (CastPlayer()->HasPossession()) {
      fakeUntil_ms = match->GetActualTime_ms() + 450;
      Vector3 dir = CastPlayer()->GetDirectionVec();
      float right = dir.GetRotated2D(0.25f * pi).GetDotProduct(inputDirection), left = dir.GetRotated2D(-0.25f * pi).GetDotProduct(inputDirection);
      fakeSide = std::fabs(right - left) < 0.05f ? (random(0, 1) < 0.5f ? 1 : -1) : (right > left ? 1 : -1);
    }
    actionMode = 0;
    gauge_ms = 0;
    actionBufferTime_ms = 0;
  }

  // high pass cancel
  if (actionMode == 2 && actionButton == e_ButtonFunction_HighPass && hid->GetButton(e_ButtonFunction_ShortPass) && !match->IsInSetPiece()) {
    actionMode = 0;
    gauge_ms = 0;
    actionBufferTime_ms = 0;
  }

  // cancel action buffer
  if (actionMode == 2 && !match->IsInSetPiece() &&
      (actionBufferTime_ms > 2000 ||
       CastPlayer()->GetTimeNeededToGetToBall_ms() > CastPlayer()->GetTimeNeededToGetToBall_previous_ms() + 700 ||
      (CastPlayer()->GetCurrentFunctionType() == e_FunctionType_Interfere))) {
    actionMode = 0;
    gauge_ms = 0;
    actionBufferTime_ms = 0;
  }

  // cancel pressure and such
  if (actionMode == 1 && actionBufferTime_ms > 1000) {
    actionMode = 0;
    gauge_ms = 0;
    actionBufferTime_ms = 0;
  }


  // execute buffer?

  if (actionMode == 2) {

    if (!hid->GetButton(actionButton) ||
        (hid->GetButton(actionButton) && gauge_ms > 500) || // allow anim to kick in before queue is complete (before button is released), it will usually touch ball after the remaining time anyway, so we still have time to add more power, yet still respond as fast as possible
        (!CastPlayer()->HasPossession() && !match->IsInSetPiece() && actionBufferTime_ms > 0)) {

      int baseTime_ms = 60; // substract a little because we can't really press a button shorter than this
      float gaugeFactor = (gauge_ms - baseTime_ms) * (1.0f / float(1000 - baseTime_ms));
      gaugeFactor = clamp(gaugeFactor, 0.0f, 1.0f);

      // action button released!

      // force set piece methods
      if (match->IsInSetPiece() && team->GetController()->GetPieceTaker() == player && team->GetController()->GetSetPieceType() == e_SetPiece_KickOff) {

        PlayerCommand command;

        command.desiredFunctionType = e_FunctionType_ShortPass;
        command.touchInfo.autoDirectionBias = 1.0f;
        command.touchInfo.autoPowerBias = 1.0f;
        command.touchInfo.inputDirection = player->GetDirectionVec(); // dud
        command.touchInfo.inputPower = 0.1f; // dud

        Vector3 desiredTargetPosition = player->GetPosition() + player->GetDirectionVec() * 1.0f;
        command.touchInfo.forcedTargetPlayer = AI_GetClosestPlayer(team, desiredTargetPosition, false, CastPlayer());

        AI_GetPass(CastPlayer(), command.desiredFunctionType, command.touchInfo.inputDirection, command.touchInfo.inputPower, command.touchInfo.autoDirectionBias, command.touchInfo.autoPowerBias, command.touchInfo.desiredDirection, command.touchInfo.desiredPower, command.touchInfo.targetPlayer, command.touchInfo.forcedTargetPlayer);

        commandQueue.push_back(command);


      } else if (actionButton == e_ButtonFunction_ShortPass) {

        PlayerCommand command;
        command.desiredFunctionType = e_FunctionType_ShortPass;
        command.useDesiredMovement = false;
        command.useDesiredLookAt = false;

        float inputPower = clamp(pow(gaugeFactor, 0.7f), 0.01f, 1.0f);
        command.touchInfo.inputDirection = inputDirection;
        command.touchInfo.inputPower = inputPower;
        command.touchInfo.autoDirectionBias = GetConfiguration()->GetReal("gameplay_shortpass_autodirection", _default_ShortPass_AutoDirection);
        command.touchInfo.autoPowerBias = GetConfiguration()->GetReal("gameplay_shortpass_autopower", _default_ShortPass_AutoPower);
        AI_GetPass(CastPlayer(), command.desiredFunctionType, command.touchInfo.inputDirection, command.touchInfo.inputPower, command.touchInfo.autoDirectionBias, command.touchInfo.autoPowerBias, command.touchInfo.desiredDirection, command.touchInfo.desiredPower, command.touchInfo.targetPlayer);
        if (Aim::For(CastPlayer()) && Aim::Ground()) { // córner / tiro libre lejano: al círculo
          command.touchInfo.desiredDirection = (Aim::Target() - CastPlayer()->GetPosition()).Get2D().GetNormalized(command.touchInfo.desiredDirection);
          Aim::Fire(CastPlayer(), 0);
        }

        // Regate + pase corto (RT + A / R2 + X): pase de lujo. Compañero atrás: taco; si no: rabona (pass/walk, specialvar1 61/62).
        // Si la anim no encaja con la pelota, sale el pase normal que sigue
        if ((heldDribble || hid->GetButton(e_ButtonFunction_Dribble)) && !match->IsInSetPiece()) {
          PlayerCommand skillPass = command;
          skillPass.useSpecialVar1 = true;
          skillPass.specialVar1 = command.touchInfo.desiredDirection.GetDotProduct(CastPlayer()->GetDirectionVec()) < -0.3f ? 61 : 62;
          commandQueue.push_back(skillPass);
        }
        commandQueue.push_back(command);


      } else if (actionButton == e_ButtonFunction_LongPass) {

        // Habilidad + pase al hueco = pase picado: por arriba de la defensa, al espacio delante del compañero
        bool lob = (heldSkill || hid->GetButton(e_ButtonFunction_Special)) && !match->IsInSetPiece();
        PlayerCommand command;
        command.desiredFunctionType = lob ? e_FunctionType_HighPass : e_FunctionType_LongPass;
        command.useDesiredMovement = false;
        command.useDesiredLookAt = false;

        float inputPower = clamp(pow(gaugeFactor, 0.65f), 0.01f, 1.0f);
        command.touchInfo.inputDirection = inputDirection;
        command.touchInfo.inputPower = inputPower;
        command.touchInfo.autoDirectionBias = GetConfiguration()->GetReal("gameplay_throughpass_autodirection", _default_ThroughPass_AutoDirection);
        command.touchInfo.autoPowerBias = GetConfiguration()->GetReal("gameplay_throughpass_autopower", _default_ThroughPass_AutoPower);
        AI_GetPass(CastPlayer(), command.desiredFunctionType, command.touchInfo.inputDirection, command.touchInfo.inputPower, command.touchInfo.autoDirectionBias, command.touchInfo.autoPowerBias, command.touchInfo.desiredDirection, command.touchInfo.desiredPower, command.touchInfo.targetPlayer, 0, lob);
        if (Aim::For(CastPlayer()) && Aim::Ground()) { // córner / tiro libre lejano: al círculo
          command.touchInfo.desiredDirection = (Aim::Target() - CastPlayer()->GetPosition()).Get2D().GetNormalized(command.touchInfo.desiredDirection);
          Aim::Fire(CastPlayer(), 1);
        }

        commandQueue.push_back(command);


      } else if (actionButton == e_ButtonFunction_HighPass) {

        PlayerCommand command;
        command.desiredFunctionType = e_FunctionType_HighPass;
        command.useDesiredMovement = false;
        command.useDesiredLookAt = false;

        float inputPower = clamp(pow(gaugeFactor, 0.55f), 0.01f, 1.0f);
        command.touchInfo.inputDirection = inputDirection;
        command.touchInfo.inputPower = inputPower;
        command.touchInfo.autoDirectionBias = GetConfiguration()->GetReal("gameplay_highpass_autodirection", _default_HighPass_AutoDirection);
        command.touchInfo.autoPowerBias = GetConfiguration()->GetReal("gameplay_highpass_autopower", _default_HighPass_AutoPower);
        AI_GetPass(CastPlayer(), command.desiredFunctionType, command.touchInfo.inputDirection, command.touchInfo.inputPower, command.touchInfo.autoDirectionBias, command.touchInfo.autoPowerBias, command.touchInfo.desiredDirection, command.touchInfo.desiredPower, command.touchInfo.targetPlayer);
        if (Aim::For(CastPlayer()) && Aim::Ground()) { // córner / tiro libre lejano: al círculo
          command.touchInfo.desiredDirection = (Aim::Target() - CastPlayer()->GetPosition()).Get2D().GetNormalized(command.touchInfo.desiredDirection);
          Aim::Fire(CastPlayer(), 2);
        }

        commandQueue.push_back(command);


      } else if (actionButton == e_ButtonFunction_Shot) {

        PlayerCommand command;
        command.desiredFunctionType = e_FunctionType_Shot;
        command.useDesiredMovement = false;
        command.useDesiredLookAt = false;
        command.desiredVelocityFloat = inputVelocityFloat; // this is so we can use sprint/dribble buttons as shot modifiers
        command.touchInfo.inputDirection = inputDirection;
        command.touchInfo.autoDirectionBias = GetConfiguration()->GetReal("gameplay_shot_autodirection", _default_Shot_AutoDirection);
        if (GetHIDevice()->GetDeviceType() == e_HIDeviceType_Keyboard) command.touchInfo.autoDirectionBias = 1.0f;
        // ayuda al arco: a menos de 32 m siempre va al arco, y las flechas sólo eligen a qué parte (medio, entre medio o poste)
        if ((Vector3(-team->GetSide() * pitchHalfW, 0, 0) - CastPlayer()->GetPosition()).Get2D().GetLength() < 32.0f) command.touchInfo.autoDirectionBias = 1.0f;
        command.touchInfo.desiredPower = clamp(pow(gaugeFactor, 0.6f), 0.01f, 1.0f);
        // tipos de tiro: D normal · Regate + D colocado · Habilidad + D picada (vaselina) · Habilidad + Correr + D rabona ·
        // Cambiar + Correr + D (Q y E juntas, la carga al menos a la mitad) potente: rasante o a media altura, puede irse afuera
        bool skill = heldSkill || hid->GetButton(e_ButtonFunction_Special), sprint = heldSprint || hid->GetButton(e_ButtonFunction_Sprint);
        bool dribble = heldDribble || hid->GetButton(e_ButtonFunction_Dribble), switchButton = heldSwitch || hid->GetButton(e_ButtonFunction_Switch);
        int shotType = 1;
        if (skill) shotType = sprint ? 6 : 4;
        else if (switchButton && sprint && gaugeFactor >= 0.45f) shotType = 3;
        else if (dribble) shotType = 2;
        command.touchInfo.shotType = shotType;
        command.touchInfo.desiredDirection = AI_GetShotDirection(CastPlayer(), command.touchInfo.inputDirection, command.touchInfo.autoDirectionBias, shotType == 3 ? potentSideScale : 0.9f);
        if (Aim::For(CastPlayer())) { // penal / tiro libre con aro: la animación sale hacia el aro
          command.touchInfo.desiredDirection = (Aim::Target() - CastPlayer()->GetPosition()).Get2D().GetNormalized(command.touchInfo.desiredDirection);
          Aim::Fire(CastPlayer(), 3, shotType == 2);
        }

        if (shotType == 6) { // rabona: primero la anim propia (specialvar1 60); si no encaja con la pelota, el tiro normal que sigue
          PlayerCommand rabona = command;
          rabona.useSpecialVar1 = true;
          rabona.specialVar1 = 60;
          commandQueue.push_back(rabona);
        }
        commandQueue.push_back(command);

      }

    }


  } else if (actionMode == 1) {

    if (hid->GetButton(actionButton)) {

      if (actionButton == e_ButtonFunction_Sliding) {

        PlayerCommand command;
        command.desiredFunctionType = e_FunctionType_Sliding;
        command.useDesiredMovement = true;
        command.desiredDirection = inputDirection;
        command.desiredVelocityFloat = inputVelocityFloat;
        command.useDesiredLookAt = true;
        command.desiredLookAt = CastPlayer()->GetPosition() + CastPlayer()->GetMovement() * 0.1f + command.desiredDirection * 10.0f;
        commandQueue.push_back(command);

      }

      if (actionButton == e_ButtonFunction_TeamPressure) {

        team->GetController()->ApplyTeamPressure();

      }

      if (actionButton == e_ButtonFunction_KeeperRush) {

        team->GetController()->ApplyKeeperRush();

      }

    } else {

      // action button released!
      actionMode = 0;

    }
  }

  // set piece?
  if ((match->IsInSetPiece() && team->GetController()->GetPieceTaker() == player && (actionMode != 2 || (actionMode == 2 && hid->GetButton(actionButton)) || match->GetBallRetainer() == player)) ||
      (match->IsInSetPiece() && team->GetController()->GetPieceTaker() != player && match->GetBallRetainer() == 0)) {
    _SetPieceCommand(commandQueue);
    //if (team->GetController()->GetPieceTaker() == player) printf("waiting to take set piece!\n");
    //if (team->GetController()->GetPieceTaker() != player) printf("waiting for teammate to take set piece!\n");
    return;
  }

  // delay direction input until we have chosen a steady direction.
  // this is because humans can only move an analog stick so fast, and we don't want requeues to happen mid-analogstick-movement.
  Vector3 inputDirectionSaveNonsteady = inputDirection;
  //SetGreenDebugPilon(player->GetPosition() + inputDirection * (inputVelocityFloat * 0.5f + 0.5f));
  inputDirection = steadyDirection;
  //SetBlueDebugPilon(player->GetPosition() + inputDirection * (inputVelocityFloat * 0.5f + 0.6f));

  if (match->IsInPlay() && !match->IsInSetPiece()) {

    bool idleTurnToOpponentGoal = false;
    bool knockOn = false;
    if (hid->GetButton(e_ButtonFunction_Dribble)) idleTurnToOpponentGoal = true;
    if (hid->GetButton(e_ButtonFunction_Dribble) && hid->GetButton(e_ButtonFunction_Sprint)) knockOn = true;

    // special adapted input for ballcontrol and trap, when we have shoot/pass buffers
    Vector3 inputDirectionSave2 = inputDirection;
    float inputVelocitySave2 = inputVelocityFloat;
    if (actionMode == 2) {
      float dot = CastPlayer()->GetDirectionVec().GetDotProduct(inputDirection) * 0.5f + 0.5f; // todo: test
      if (CastPlayer()->GetEnumVelocity() != e_Velocity_Idle) {
        inputDirection = (CastPlayer()->GetDirectionVec() * 1.0f + inputDirection * 0.0f).GetNormalized(inputDirection); // want inputdirection to be biggest, so we won't stubbornly fail to do 180s
      }
      dot = pow(dot, 1.5f); // prefer braking, even on slight angles
      dot = dot * 0.8f + 0.2f;
      dot *= 0.9f; // else, <=walk-anims may never work (backheels and such)
      inputVelocityFloat = CastPlayer()->GetFloatVelocity() * dot;
    }

    // ball control?
    bool keepCurrentBodyDirection = false;
    // sidestep dribble disabled for now, too quirky: if (hid->GetButton(e_ButtonFunction_Dribble)) keepCurrentBodyDirection = true;
    size_t ballControlIndex = commandQueue.size();
    // cubrir la pelota (L2/LT del FC): regate con un rival encima, sin apuntarle, pone el cuerpo en el medio
    Vector3 away;
    const bool shield = actionMode != 2 && _Shielding(away);
    if (shield) idleTurnToOpponentGoal = false;
    _BallControlCommand(commandQueue, idleTurnToOpponentGoal, knockOn, true, keepCurrentBodyDirection);
    if (shield && commandQueue.size() > ballControlIndex) {
      PlayerCommand &cover = commandQueue.at(ballControlIndex);
      const Vector3 stick = hid->GetDirection();
      const bool still = stick.GetLength() < 0.3f;
      cover.desiredDirection = still ? away : (stick + away * 0.7f).GetNormalized(away);
      // primero gira caminando hacia afuera; ya de espaldas al rival, se planta
      const bool turned = CastPlayer()->GetDirectionVec().GetDotProduct(away) > 0.6f;
      cover.desiredVelocityFloat = still && turned ? idleVelocity : dribbleVelocity;
      cover.useDesiredLookAt = true;
      cover.desiredLookAt = CastPlayer()->GetPosition() + cover.desiredDirection * 10.0f;
      if (Estadisticas::D().on && match->GetActualTime_ms() % 200 == 0) Log(e_Notice, "HumanController", "cubre", "espalda al rival " + real_to_str(CastPlayer()->GetDirectionVec().GetDotProduct(away)));
    }
    if (match->GetActualTime_ms() < fakeUntil_ms && commandQueue.size() > ballControlIndex) {
      // amague: la anim de skills.js con specialvar1 51 (si no encaja con la carrera, queda el control normal que sigue)
      PlayerCommand fake = commandQueue.at(ballControlIndex);
      fake.useSpecialVar1 = true;
      fake.specialVar1 = 51;
      fake.desiredDirection = CastPlayer()->GetDirectionVec().GetRotated2D(fakeSide * 0.25f * pi);
      fake.desiredVelocityFloat = walkVelocity;
      fake.useDesiredLookAt = true;
      fake.desiredLookAt = CastPlayer()->GetPosition() + fake.desiredDirection * 10.0f;
      commandQueue.insert(commandQueue.begin() + ballControlIndex, fake);
    }
    if (match->GetActualTime_ms() < spinUntil_ms && commandQueue.size() > ballControlIndex) {
      // ruleta: la anim de skills.js con specialvar1 52; sale 45° hacia el lado del giro
      PlayerCommand spin = commandQueue.at(ballControlIndex);
      spin.useSpecialVar1 = true;
      spin.specialVar1 = spinVar;
      spin.desiredDirection = CastPlayer()->GetDirectionVec().GetRotated2D(spinSide * 0.25f * pi);
      spin.desiredVelocityFloat = walkVelocity;
      spin.useDesiredLookAt = true;
      spin.desiredLookAt = CastPlayer()->GetPosition() + spin.desiredDirection * 10.0f;
      commandQueue.insert(commandQueue.begin() + ballControlIndex, spin);
    }

    // trap?
    _TrapCommand(commandQueue, idleTurnToOpponentGoal, knockOn);

    // reload original input
    if (actionMode == 2) {
      inputDirection = inputDirectionSave2;
      inputVelocityFloat = inputVelocitySave2;
    }

    // interfere?
    bool byAnyMeans = false;
    if (hid->GetButton(e_ButtonFunction_Pressure)) byAnyMeans = true;
    _InterfereCommand(commandQueue, byAnyMeans);
  }

  // movement
  bool forceMagnet = false;
  bool extraHaste = false;
  if (actionMode != 2 && hid->GetButton(e_ButtonFunction_Pressure)) {
    forceMagnet = true;
    extraHaste = true;
  }
  if (actionMode == 2) {
    forceMagnet = true;
    extraHaste = true;
  }
  Vector3 coverAway;
  const bool covering = actionMode != 2 && match->IsInPlay() && !match->IsInSetPiece() && _Shielding(coverAway);
  _MovementCommand(commandQueue, forceMagnet, extraHaste);
  if (covering && CastPlayer()->GetDirectionVec().GetDotProduct(coverAway) > 0.4f) CastPlayer()->Shield(match->GetActualTime_ms());
  if (covering && commandQueue.size() > 0) commandQueue.back().desiredLookAt = CastPlayer()->GetPosition() + coverAway * 10.0f; // entre toque y toque, también de espaldas

  if (commandQueue.size() > 0) {
    PlayerCommand &command = commandQueue.at(commandQueue.size() - 1);
    assert(command.desiredFunctionType == e_FunctionType_Movement); // make sure this is the movement command (is probably guaranteed, check out _MovementCommand)

/*
    // no magnet
    command.desiredDirection = inputDirection;
    command.desiredVelocityFloat = inputVelocityFloat;
    if (command.desiredVelocityFloat < idleDribbleSwitch) command.desiredDirection = (_mentalImage->GetBallPrediction(500).Get2D() - player->GetPosition()).GetNormalized(inputDirection);
    //command.desiredLookAt = CastPlayer()->GetPosition() + inputDirection * 10;
    command.desiredLookAt = _mentalImage->GetBallPrediction(500).Get2D();
*/

    // defender de frente (jockey): regate sin la pelota, mirando siempre la jugada; con correr, más rápido
    Player *carrier = match->GetDesignatedPossessionPlayer();
    if (hid->GetButton(e_ButtonFunction_Dribble) && actionMode != 2 && !forceMagnet && match->IsInPlay() && !match->IsInSetPiece() &&
        carrier && carrier->GetTeam() != team && !CastPlayer()->HasPossession()) {
      const Vector3 ballPos = _mentalImage->GetBallPrediction(100).Get2D();
      const bool still = hid->GetDirection().GetLength() < 0.3f;
      command.desiredDirection = still ? (ballPos - CastPlayer()->GetPosition()).GetNormalized(inputDirection) : inputDirection;
      command.desiredVelocityFloat = still ? idleVelocity : std::min(inputVelocityFloat, hid->GetButton(e_ButtonFunction_Sprint) ? walkVelocity : dribbleVelocity);
      command.desiredLookAt = ballPos;
      if (Estadisticas::D().on && match->GetActualTime_ms() % 200 == 0) Log(e_Notice, "HumanController", "de frente", "mira la pelota " + real_to_str(CastPlayer()->GetBodyDirectionVec().GetDotProduct((ballPos - CastPlayer()->GetPosition()).GetNormalized(0))) + ", va a " + real_to_str(CastPlayer()->GetMovement().GetLength()) + " m/s");
    }
    // super cancel
    else if (hid->GetButton(e_ButtonFunction_Dribble) && hid->GetButton(e_ButtonFunction_Sprint)) {
      if (!hasBestPossession) {
        command.desiredDirection = inputDirection;
        command.desiredVelocityFloat = inputVelocityFloat;
      }
    }
  }

  // reload original input
  inputDirection = inputDirectionSaveNonsteady;
}

bool HumanController::_Shielding(Vector3 &away) {
  if (!hid->GetButton(e_ButtonFunction_Dribble) || hid->GetButton(e_ButtonFunction_Sprint) || match->GetDesignatedPossessionPlayer() != player) return false;
  std::vector<Player*> rivals;
  match->GetTeam(abs(team->GetID() - 1))->GetActivePlayers(rivals);
  const Vector3 me = CastPlayer()->GetPosition();
  float nearest = 3.0f;
  for (Player *rival : rivals) {
    const Vector3 rel = me - (rival->GetPosition() + rival->GetMovement() * 0.2f);
    if (rel.GetLength() < nearest) { nearest = rel.GetLength(); away = rel.GetNormalized(CastPlayer()->GetDirectionVec()); }
  }
  if (nearest >= 3.0f) return false;
  const Vector3 stick = hid->GetDirection();
  return stick.GetLength() < 0.3f || stick.GetDotProduct(away) > -0.3f; // apuntándole al rival es para encararlo
}

void HumanController::Process() {

  // just doesn't work so well (fixes the 'humans can't change stick pos instantly' problem, but introduces too much lag). maybe revisit/update later
  bool enableSteadyDirectionSystem = false;

  PlayerController::Process();

  Vector3 currentDirection;
  float dud;
  _GetHidInput(currentDirection, dud);
  radian angle = fabs(currentDirection.GetAngle2D(previousDirection));
  previousDirection = currentDirection;

  // only set steadydirection if angle is small (= human probably reaching his intended direction)
  // or very large (= maybe the stick has been in deadzone space; humans can't move this fast)
  if (enableSteadyDirectionSystem) {
    if (angle < 0.01f * pi || angle > 0.65f * pi || (match->GetActualTime_ms() - lastSteadyDirectionSnapshotTime_ms) > 100) {
      steadyDirection = currentDirection;
      lastSteadyDirectionSnapshotTime_ms = match->GetActualTime_ms();
    }
  } else {
    steadyDirection = currentDirection;
    lastSteadyDirectionSnapshotTime_ms = match->GetActualTime_ms();
  }

  _CalculateSituation();

  // action?

  // Ser Leyenda, como en el FIFA: sin la pelota y con un compañero que la tiene, los botones le piden la jugada
  // (pase = a los pies, al hueco = filtrado, alto = centro, tiro = que patee). La hace la CPU del compañero (elizacontroller)
  Player *carrier = match->GetDesignatedPossessionPlayer();
  bool pidiendo = actionMode == 0 && team->GetLockedPlayer() == player->GetID() && carrier && carrier != player && carrier->GetTeam() == team && match->IsInPlay() && !match->IsInSetPiece();
  if (pidiendo) {
    e_FunctionType pedido = e_FunctionType_None; std::string grito;
    auto apreto = [&](e_ButtonFunction b) { return hid->GetButton(b) && !hid->GetPreviousButtonState(b); };
    if (apreto(e_ButtonFunction_ShortPass)) { pedido = e_FunctionType_ShortPass; grito = Tr("¡Pasala!", "Pass it!"); }
    if (apreto(e_ButtonFunction_LongPass)) { pedido = e_FunctionType_LongPass; grito = Tr("¡Al hueco!", "Through ball!"); }
    if (apreto(e_ButtonFunction_HighPass)) { pedido = e_FunctionType_HighPass; grito = Tr("¡Tirá el centro!", "Cross it!"); }
    if (apreto(e_ButtonFunction_Shot)) { pedido = e_FunctionType_Shot; grito = Tr("¡Patea!", "Shoot!"); }
    if (pedido != e_FunctionType_None) {
      team->SetPassRequest(pedido, match->GetActualTime_ms(), carrier->GetID());
      match->SpamMessage(CastPlayer()->GetPlayerData()->GetLastName() + ": " + grito, 1200);
      Log(e_Notice, "HumanController", "pedido", "pase pedido: " + int_to_str(pedido));
    }
  }

  if (actionMode == 0 && !pidiendo && (!match->IsInSetPiece() || team->GetController()->GetPieceTaker() == player)) {

    // todo: clean this up

    // what is the context: do we want defend buttons or pass/shot buttons?
    float possessionContext = possessionAmount - 1.0f;
    if (match->GetDesignatedPossessionPlayer() == player) {
      possessionContext = 1.0f; // new (keeper was allowed doing slidings before free kick sometimes lol, sign something was wrong)
    } else {
      // in situations where we aren't the designated player, we sometimes still want to do ball stuff, because we could try to extend our leg to pass, for example
      if (hid->GetButton(e_ButtonFunction_ShortPass)) possessionContext += 0.15f; // todo: bug: the logic of these weighings are based on the default 'pes' button settings.. need to take into account the defensive function of the buttons as well
      if (hid->GetButton(e_ButtonFunction_LongPass)) possessionContext += 0.15f;
      if (hid->GetButton(e_ButtonFunction_Shot)) possessionContext += 0.15f;

      if (hid->GetButton(e_ButtonFunction_Pressure)) possessionContext -= 0.15f;
      if (hid->GetButton(e_ButtonFunction_Sliding)) possessionContext -= 0.15f;
      if (hid->GetButton(e_ButtonFunction_TeamPressure)) possessionContext -= 0.15f;

      if (match->GetBall()->Predict(0).coords[2] > 1.5f) possessionContext += 0.2f;
    }

    if (possessionContext < 0.0f) {
      bool allowPressure = true;
      bool allowSliding = true;
      bool allowTeamPressure = true;
      bool allowKeeperRush = true;

      if (match->IsInSetPiece()) {
        allowPressure = false;
        allowSliding = false;
        allowTeamPressure = false;
        allowKeeperRush = false;
      }

      if (hid->GetButton(e_ButtonFunction_Pressure) && !hid->GetPreviousButtonState(e_ButtonFunction_Pressure) && allowPressure) {
        actionMode = 1;
        actionButton = e_ButtonFunction_Pressure;
      }

      if (hid->GetButton(e_ButtonFunction_Sliding) && !hid->GetPreviousButtonState(e_ButtonFunction_Sliding) && allowSliding) { // we don't want high passes to turn into slidings
        actionMode = 1;
        actionButton = e_ButtonFunction_Sliding;
      }

      if (hid->GetButton(e_ButtonFunction_TeamPressure) && !hid->GetPreviousButtonState(e_ButtonFunction_TeamPressure) && allowTeamPressure) {
        actionMode = 1;
        actionButton = e_ButtonFunction_TeamPressure;
      }

      if (hid->GetButton(e_ButtonFunction_KeeperRush) && !hid->GetPreviousButtonState(e_ButtonFunction_KeeperRush) && allowKeeperRush) {
        actionMode = 1;
        actionButton = e_ButtonFunction_KeeperRush;
      }

    } else {

      bool allowShortPass = true;
      bool allowLongPass = true;
      bool allowHighPass = true;
      bool allowShot = true;

      if (team->GetController()->GetPieceTaker() == player && team->GetController()->GetSetPieceType() == e_SetPiece_ThrowIn) {
        allowHighPass = false;
        allowShot = false;
      }

      // Habilidad + Regate / Pase corto / Pase alto: bicicleta, elástica, croqueta en vez del pase. Sale 45° hacia el lado de las
      // flechas; si la anim no encaja con la carrera (parado o corriendo), queda el control normal
      if (hid->GetButton(e_ButtonFunction_Special) && !match->IsInSetPiece() && match->GetDesignatedPossessionPlayer() == player) {
        int var = 0;
        if (hid->GetButton(e_ButtonFunction_Dribble) && !hid->GetPreviousButtonState(e_ButtonFunction_Dribble)) var = 53;
        if (hid->GetButton(e_ButtonFunction_ShortPass) && !hid->GetPreviousButtonState(e_ButtonFunction_ShortPass)) var = 54;
        if (hid->GetButton(e_ButtonFunction_HighPass) && !hid->GetPreviousButtonState(e_ButtonFunction_HighPass)) var = 55;
        if (var) {
          Vector3 in = hid->GetDirection();
          spinVar = var;
          spinSide = in.GetLength() > 0.5f && in.GetAngle2D(CastPlayer()->GetDirectionVec()) < 0 ? -1 : 1;
          spinUntil_ms = match->GetActualTime_ms() + 700;
          allowShortPass = allowHighPass = false;
          Log(e_Notice, "HumanController", "habilidad", "skill pedida: " + int_to_str(var));
        }
      }

      if (hid->GetButton(e_ButtonFunction_ShortPass) && !hid->GetPreviousButtonState(e_ButtonFunction_ShortPass) && allowShortPass) {
        actionMode = 2;
        actionButton = e_ButtonFunction_ShortPass;
      }

      if (hid->GetButton(e_ButtonFunction_LongPass) && !hid->GetPreviousButtonState(e_ButtonFunction_LongPass) && allowLongPass) {
        actionMode = 2;
        actionButton = e_ButtonFunction_LongPass;
      }

      if (hid->GetButton(e_ButtonFunction_HighPass) && !hid->GetPreviousButtonState(e_ButtonFunction_HighPass) && allowHighPass) {
        actionMode = 2;
        actionButton = e_ButtonFunction_HighPass;
      }

      if (hid->GetButton(e_ButtonFunction_Shot) && !hid->GetPreviousButtonState(e_ButtonFunction_Shot) && allowShot) {
        actionMode = 2;
        actionButton = e_ButtonFunction_Shot;
      }

    }

  }

  if (actionMode == 2) {
    if (hid->GetButton(actionButton)) {
      if (gauge_ms == 0) heldSkill = heldSprint = heldSwitch = heldDribble = false;
      heldSkill |= hid->GetButton(e_ButtonFunction_Special);
      heldSprint |= hid->GetButton(e_ButtonFunction_Sprint);
      heldSwitch |= hid->GetButton(e_ButtonFunction_Switch);
      heldDribble |= hid->GetButton(e_ButtonFunction_Dribble);
      gauge_ms += 10;
      gauge_ms = clamp(gauge_ms, 10, 1000);
      actionBufferTime_ms = 0;
    } else {
      // button released, stay in this actionMode until actionBufferTime_ms becomes too big
      actionBufferTime_ms += 10;
    }
  }

  if (hid->GetButton(e_ButtonFunction_Switch) && hasPossession) team->GetController()->ApplyAttackingRun();

  // ruleta: con la Habilidad apretada, las flechas en giro (abajo, derecha, arriba, izquierda, o al revés) piden la ruleta
  unsigned long now = match->GetActualTime_ms();
  Vector3 spinInput = hid->GetDirection();
  if (hid->GetButton(e_ButtonFunction_Special) && spinInput.GetLength() > 0.5f) {
    int sector = int(std::floor(std::atan2(spinInput.coords[1], spinInput.coords[0]) / (0.5f * pi) + 0.5f)) & 3; // 0 derecha, 1 arriba, 2 izquierda, 3 abajo
    if (sector != spinSector) {
      int step = (sector - spinSector) & 3;
      int sign = step == 1 ? 1 : step == 3 ? -1 : 0;
      if (spinSector < 0 || sign == 0 || sign != spinSign || now - spinLast_ms > 500) { spinSteps = 0; spinSign = sign; }
      if (spinSector >= 0 && sign != 0) spinSteps++;
      spinSector = sector;
      spinLast_ms = now;
      if (spinSteps >= 3) { // tres cuartos de vuelta seguidos
        if (hasPossession) { spinUntil_ms = now + 700; spinSide = spinSign; spinVar = 52; Log(e_Notice, "HumanController", "habilidad", "ruleta pedida"); }
        spinSteps = 0;
      }
    }
  } else if (now - spinLast_ms > 500) {
    spinSector = -1;
    spinSteps = 0;
  }

  // puntería de penales / tiros libres (onthepitch/aim.cpp): flechas mueven el aro, la carga del tiro es la potencia
  Vector3 aimInput = hid->GetDirection();
  if (aimInput.GetLength() < analogStickDeadzone) aimInput = Vector3(0);
  float aimPower = actionButton == e_ButtonFunction_Shot || Aim::Ground() ? GetCharge() : 0.0f; // córners y tiros libres lejanos: cualquier pase o tiro
  Aim::Update(match, CastPlayer(), aimInput, aimPower);
  if (hid->GetDeviceType() == e_HIDeviceType_Gamepad) { // stick derecho: el punto de golpe (efecto), como el FC
    int pad = static_cast<HIDGamepad*>(hid)->GetGamepadID();
    Vector3 stick(UserEventManager::GetInstance().GetJoystickAxis(pad, 3, true), -UserEventManager::GetInstance().GetJoystickAxis(pad, 4, true), 0);
    if (stick.GetLength() > 0.25f) Aim::Spin(CastPlayer(), stick);
  }
  // modo efecto (punto de golpe y línea del recorrido): R en el teclado, Back en el mando; se alterna al apretar
  bool spinKey = hid->GetDeviceType() == e_HIDeviceType_Keyboard ? UserEventManager::GetInstance().GetKeyboardState(SDLK_r) : hid->GetButton(e_ButtonFunction_Select);
  if (spinKey && !spinViewKey && Aim::For(CastPlayer())) Aim::ToggleSpinView();
  spinViewKey = spinKey;

}

Vector3 HumanController::GetDirection() {
  Vector3 direction = CastPlayer()->GetDirectionVec();
  return hid->GetDirection().GetNormalized(direction);
}

float HumanController::GetFloatVelocity() {
  Vector3 rawInputDirection;
  float rawInputVelocityFloat = 0;
  _GetHidInput(rawInputDirection, rawInputVelocityFloat);
  return rawInputVelocityFloat;
}

int HumanController::GetReactionTime_ms() {
  return IController::GetReactionTime_ms(); // already have human reaction time to contend with
}

void HumanController::Reset() {
  actionMode = 0;
  gauge_ms = 0;
  actionButton = e_ButtonFunction_ShortPass;
  actionBufferTime_ms = 0;
  fakeUntil_ms = 0;
  fakeSide = 1;
  spinSector = -1;
  spinSteps = 0;
  spinSign = 0;
  spinSide = 1;
  spinLast_ms = 0;
  spinUntil_ms = 0;
  spinVar = 52;
  heldSkill = heldSprint = heldSwitch = heldDribble = false;
  spinViewKey = false;

  lastSwitchTime_ms = -10000;
  lastSwitchTimeDuration_ms = 300;

  lastSteadyDirectionSnapshotTime_ms = 0;
  steadyDirection = Vector3(0, -1, 0);
  previousDirection = Vector3(0, -1, 0);

  fadingTeamPossessionAmount = 1.0;
}

void HumanController::_GetHidInput(Vector3 &rawInputDirection, float &rawInputVelocityFloat) {
  rawInputDirection = hid->GetDirection();

  if (rawInputDirection.GetLength() < analogStickDeadzone) {
    rawInputDirection = CastPlayer()->GetDirectionVec();
    rawInputVelocityFloat = idleVelocity;
  } else {
    // la inclinación del stick regula la velocidad: caminar, trotar o, con correr, la carrera controlada
    const float tilt = hid->GetTilt();
    if (hid->GetButton(e_ButtonFunction_Sprint)) rawInputVelocityFloat = 6.3f + (sprintVelocity - 6.3f) * tilt;
    else if (hid->GetButton(e_ButtonFunction_Dribble)) rawInputVelocityFloat = dribbleVelocity * (0.65f + 0.35f * tilt);
    else if (hid->GetButton(e_ButtonFunction_Switch) && match->GetDesignatedPossessionPlayer() == CastPlayer()) rawInputVelocityFloat = idleVelocity;
    else rawInputVelocityFloat = 2.2f + (walkVelocity - 2.2f) * tilt;
    assert(rawInputDirection.GetLength() > 0.001f);
    rawInputDirection.Normalize(); // hid should do this, but still
  }

  if (Estadisticas::D().on && match->GetActualTime_ms() % 200 == 0 && hid->GetDirection().GetLength() > 0.3f)
    Log(e_Notice, "HumanController", "marcha", "inclinado " + real_to_str(hid->GetTilt()) + " pide " + real_to_str(rawInputVelocityFloat) + " va a " + real_to_str(player->GetMovement().GetLength()));

  if (GetLastSwitchBias() > 0.0f) {
    float switchInfluence = 0.5f;
    float switchBias = pow(GetLastSwitchBias(), 0.7f);
    Vector3 currentMovement = player->GetDirectionVec() * player->GetFloatVelocity();
    Vector3 manualMovement = rawInputDirection * rawInputVelocityFloat;
    Vector3 resultMovement = currentMovement * switchBias * switchInfluence +
                             manualMovement * (1.0f - switchBias * switchInfluence);
    rawInputDirection = resultMovement.GetNormalized(rawInputDirection);
    rawInputVelocityFloat = resultMovement.GetLength();
  }

}
