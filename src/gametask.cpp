// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "gametask.hpp"

#include "main.hpp"

#include "framework/scheduler.hpp"
#include "managers/taskmanager.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "scene/resources/soundbuffer.hpp"
#include "systems/audio/resources/audio_soundbuffer.hpp"

#include "blunted.hpp"
#include "lang.hpp"
#include "managers/usereventmanager.hpp"
#include "onthepitch/intro.hpp"
#include "onthepitch/ceremony.hpp"
#include "menu/music.hpp"
#include "menu/career.hpp"
#include "menu/legend.hpp"
#include "ciudad/ciudad.hpp"
#include "onthepitch/team.hpp"

// Velocidad del partido como en ManagerCreadores_Final (MatchConfig.SPEEDS, teclas 1-5): se procesan varios pasos
// de 10 ms del partido por cada paso real. La lee match.cpp para mostrarla en el marcador.
int creadoresSpeed = 1;
extern int creadoresPadSpeed, creadoresPadCameraReset; // del mando: stick derecho a los costados y L3 (UserEventManager)

// x2 en adelante sólo en carrera o Ser Leyenda y sin un jugador tuyo en la cancha (desde el banco, o tu leyenda en el banco);
// CREADORES_VELOCIDAD_LIBRE: las pruebas con guion que aceleran partidos de CPU
static bool SpeedAllowed(Match *match) {
  if (getenv("CREADORES_VELOCIDAD_LIBRE")) return true;
  if (!Career::IsActive() && !Legend::IsActive()) return false;
  for (int t = 0; t < 2; t++) {
    Team *team = match->GetTeam(t);
    if (team->GetHumanGamerCount() == 0) continue;
    if (team->GetLockedPlayer() < 0 || match->GetPlayer(team->GetLockedPlayer())->IsActive()) return false;
  }
  return true;
}

void UploadFullbodyModel::Update() {
  for (unsigned int i = 0; i < geometryToUpload.size(); i++) {
    geometryToUpload.at(i)->OnUpdateGeometryData(false);
  }
}

GameTask::GameTask() {

  match = 0;
  menuScene = 0;
  ciudad = 0;

  // prohibits deletion of the scene before this object is dead
  scene3D = GetScene3D();
}

GameTask::~GameTask() {
  if (Verbose()) printf("exiting gametask.. ");
  Exit();
  if (Verbose()) printf("done\n");
}

void GameTask::Exit() {

  Action(e_GameTaskMessage_StopMatch);
  Action(e_GameTaskMessage_StopMenuScene);
  Action(e_GameTaskMessage_StopCity);
  Music::Shutdown();

  ResourceManagerPool::GetInstance().CleanUp();

  scene3D.reset();
}

void GameTask::Action(e_GameTaskMessage message) {

  switch (message) {

    case e_GameTaskMessage_StartMatch:
      {
        if (Verbose()) printf("*gametaskmessage: starting match\n");

        GetGraphicsSystem()->getPhaseMutex.lock();
        MatchData *matchData = GetMenuTask()->GetMatchData();
        assert(matchData);
        // los sonidos del partido anterior (nombres del relator de otros equipos) liberan su canal: OpenAL tiene 256 y
        // en una liga, partido tras partido, se acababan y el partido quedaba mudo
        ResourceManagerPool::GetInstance().GetManager<AudioSoundBuffer>(e_ResourceType_AudioSoundBuffer)->RemoveUnused();
        ResourceManagerPool::GetInstance().GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)->RemoveUnused();
        Match *tmpMatch = new Match(matchData, GetControllers());

        matchLifetimeMutex.lock();
        matchPutBufferMutex.lock();
        assert(!match);
        match = tmpMatch;
        GetScheduler()->ResetTaskSequenceTime("game");
        matchPutBufferMutex.unlock();
        matchLifetimeMutex.unlock();
        GetGraphicsSystem()->getPhaseMutex.unlock();
      }
      break;

    case e_GameTaskMessage_StopMatch:
      if (Verbose()) printf("*gametaskmessage: stopping match\n");

      GetGraphicsSystem()->getPhaseMutex.lock();
      matchLifetimeMutex.lock();
      matchPutBufferMutex.lock();
      //assert(match);
      if (match) {
        match->Exit();
        delete match;
        match = 0;
      }
      SetMatchFormat(false); // los menús (planteles, pizarra) son de F8
      matchPutBufferMutex.unlock();
      matchLifetimeMutex.unlock();
      GetGraphicsSystem()->getPhaseMutex.unlock();
      break;

    case e_GameTaskMessage_StartMenuScene:
      if (Verbose()) printf("*gametaskmessage: starting menu scene\n");

      GetGraphicsSystem()->getPhaseMutex.lock();
      menuSceneLifetimeMutex.lock();
      assert(!menuScene);
      menuScene = new MenuScene();
      GetScheduler()->ResetTaskSequenceTime("game");
      menuSceneLifetimeMutex.unlock();
      GetGraphicsSystem()->getPhaseMutex.unlock();
      break;

    case e_GameTaskMessage_StopMenuScene:
      if (Verbose()) printf("*gametaskmessage: stopping menu scene\n");

      GetGraphicsSystem()->getPhaseMutex.lock();
      menuSceneLifetimeMutex.lock();
      //assert(menuScene);
      if (menuScene) {
        delete menuScene;
        menuScene = 0;
      }
      menuSceneLifetimeMutex.unlock();
      GetGraphicsSystem()->getPhaseMutex.unlock();
      break;

    // la ciudad arma y desarma sus cosas sola (tiene su hilo de carga): los candados de dibujo los toma ella
    case e_GameTaskMessage_StartCity: {
      if (ciudad) break;
      Ciudad::Escena *nueva = new Ciudad::Escena();
      ciudadMutex.lock();
      ciudad = nueva;
      ciudadMutex.unlock();
      GetScheduler()->ResetTaskSequenceTime("game");
      break;
    }

    case e_GameTaskMessage_StopCity: {
      ciudadMutex.lock();
      Ciudad::Escena *vieja = ciudad;
      ciudad = 0;
      ciudadMutex.unlock();
      delete vieja;
      break;
    }

    default:
      break;

  }
}

void GameTask::GetPhase() {

  // process messageQueue
  if (match) match->Get();
  if (menuScene) menuScene->Get();
}

// CREADORES_PERF=1: cuánto tarda cada parte del cuadro, en el log cada 300 cuadros (para medir en PCs flojas)
namespace {
  struct PerfSum { double ms = 0; int n = 0; };
  PerfSum perfSim, perfPut, perfSkin;
  bool PerfOn() { static bool on = getenv("CREADORES_PERF") != 0; return on; }
  double PerfNow() { return SDL_GetPerformanceCounter() * 1000.0 / SDL_GetPerformanceFrequency(); }
  void PerfAdd(PerfSum &p, double since) { p.ms += PerfNow() - since; p.n++; }
  std::string PerfAvg(PerfSum &p) { std::string r = real_to_str(p.n ? p.ms / p.n : 0); p = PerfSum(); return r; }
}

void GameTask::ProcessPhase() {
  double perfStart = PerfOn() ? PerfNow() : 0;
  struct Done { double s; ~Done() { if (PerfOn()) PerfAdd(perfSim, s); } } perfDone{perfStart};

  for (unsigned int i = 0; i < GetControllers().size(); i++) {
    GetControllers().at(i)->Process();
  }

  if (!match) creadoresPadSpeed = creadoresPadCameraReset = 0; // en los menús no se acumulan
  if (match) {
    const int speeds[5] = { 1, 2, 4, 6, 16 };
    bool speedAllowed = SpeedAllowed(match);
    if (!speedAllowed) {
      creadoresPadSpeed = 0;
      if (creadoresSpeed != 1) { creadoresSpeed = 1; match->SpamMessage(Tr("Velocidad x1", "Speed x1"), 1000); } // tu leyenda entró a la cancha
    }
    for (int i = 0; i < 5; i++) {
      if (!UserEventManager::GetInstance().GetKeyboardState(SDLK_1 + i)) continue;
      UserEventManager::GetInstance().SetKeyboardState(SDLK_1 + i, false);
      if (!speedAllowed) { if (i > 0) match->SpamMessage(Tr("Velocidad: sólo x1", "Speed: x1 only"), 1500); continue; }
      creadoresSpeed = speeds[i];
      match->SpamMessage(Tr("Velocidad x", "Speed x") + int_to_str(creadoresSpeed), 1000);
    }
    if (creadoresPadSpeed) {
      int i = 0;
      while (i < 4 && speeds[i] < creadoresSpeed) i++;
      i = clamp(i + creadoresPadSpeed, 0, 4);
      creadoresPadSpeed = 0;
      creadoresSpeed = speeds[i];
      match->SpamMessage(Tr("Velocidad x", "Speed x") + int_to_str(creadoresSpeed), 1000);
    }
    // Enter, espacio o el botón de pase saltean la presentación del partido
    if ((Intro::Active() || Ceremony::Active()) && !match->GetPause()) { // con un menú abierto (pausa, entretiempo) el Enter es del menú
      bool skip = false;
      for (int key : { SDLK_RETURN, SDLK_SPACE }) {
        if (!UserEventManager::GetInstance().GetKeyboardState(key)) continue;
        UserEventManager::GetInstance().SetKeyboardState(key, false);
        skip = true;
      }
      for (IHIDevice *c : GetControllers()) skip |= c->GetButton(e_ButtonFunction_ShortPass) && !c->GetPreviousButtonState(e_ButtonFunction_ShortPass);
      if (skip) { Intro::Skip(match); Ceremony::Skip(match); }
    }
    // en pausa (menús, repeticiones) un solo paso: el partido no avanza y no hace falta repetir
    for (int step = 0; step < creadoresSpeed; step++) {
      match->Process();
      if (match->GetPause()) break;
    }

    matchPutBufferMutex.lock();
    match->PreparePutBuffers();
    matchPutBufferMutex.unlock();
  }

  if (menuScene) {
    menuScene->Process();
  }

  // sin partido ni escena de menú es la intro (con su propio audio): música apagada
  Music::Update(match ? Music::C_None : menuScene || (ciudad && (Ciudad::Ver().manejando || !Ciudad::Ver().control)) ? Music::C_Menu : Music::C_None); // en el partido, sin música: la hinchada y el relator; en la ciudad, a pie se escucha la calle y manejando, la radio

}

void GameTask::PutPhase() {
  double perfStart = PerfOn() ? PerfNow() : 0, perfSkinStart = 0;
  struct Done { double s; ~Done() {
    if (!PerfOn()) return;
    PerfAdd(perfPut, s);
    if (perfPut.n >= 300) Log(e_Notice, "GameTask", "perf", "simulacion " + PerfAvg(perfSim) + " ms/paso, put " + PerfAvg(perfPut) + " ms/cuadro, de eso deformar jugadores " + PerfAvg(perfSkin) + " ms");
  } } perfDone{perfStart};

  std::vector < boost::intrusive_ptr<UpdateFullbodyModel> > updateFullbodyModels;
  std::vector < boost::intrusive_ptr<UploadFullbodyModel> > uploadFullbodyModels;
  std::vector<PlayerBase*> playersToProcess;

  matchLifetimeMutex.lock();

  if (match) {

    matchPutBufferMutex.lock();
    match->FetchPutBuffers();
    matchPutBufferMutex.unlock();

    match->Put();

    std::vector<Player*> players;
    match->GetActiveTeamPlayers(0, players);
    match->GetActiveTeamPlayers(1, players);
    std::vector<PlayerBase*> officials;
    match->GetOfficialPlayers(officials);

    for (unsigned int i = 0; i < players.size(); i++) {
      if (match->GetPause() || players.at(i)->NeedsModelUpdate()) playersToProcess.push_back(players.at(i));
    }
    for (unsigned int i = 0; i < officials.size(); i++) {
      playersToProcess.push_back(officials.at(i));
    }

    //printf("%i players, %i threads.\n", playersToProcess.size(), threadCount);
    unsigned int playersPerThread = 7;
    unsigned int playerStartIndex = 0;
    while (playerStartIndex < playersToProcess.size()) {
      std::vector<PlayerBase*> playersToProcessInThread;
      for (unsigned int p = 0; p < playersPerThread; p++) {
        if (playerStartIndex + p >= playersToProcess.size()) break;
        playersToProcessInThread.push_back(playersToProcess.at(playerStartIndex + p));
        //printf("adding player %i\n", playerStartIndex + p);
        // unthreaded version: playersToProcess.at(playerStartIndex + p)->UpdateFullbodyModel();
      }
      playerStartIndex += playersPerThread;

      boost::intrusive_ptr<UpdateFullbodyModel> updateFullbodyModel(new UpdateFullbodyModel(playersToProcessInThread));
      updateFullbodyModels.push_back(updateFullbodyModel);
      TaskManager::GetInstance().EnqueueWork(updateFullbodyModel, true);
    }

    match->UploadGoalNetting(); // won't this block the whole process thing too? (opengl busy == wait, while mutex locked == no process)

  }


  if (PerfOn()) perfSkinStart = PerfNow();
  for (unsigned int t = 0; t < updateFullbodyModels.size(); t++) {
    updateFullbodyModels.at(t)->Wait();
  }
  if (PerfOn()) PerfAdd(perfSkin, perfSkinStart);

  if (match) {

    unsigned int playersPerThread = 7;
    unsigned int playerStartIndex = 0;
    while (playerStartIndex < playersToProcess.size()) {
      std::vector < boost::intrusive_ptr<Geometry> > geometryToUploadInThread;
      for (unsigned int p = 0; p < playersPerThread; p++) {
        if (playerStartIndex + p >= playersToProcess.size()) break;
        geometryToUploadInThread.push_back(boost::static_pointer_cast<Geometry>(playersToProcess.at(playerStartIndex + p)->GetFullbodyNode()->GetObject("fullbody")));
      }
      playerStartIndex += playersPerThread;

      boost::intrusive_ptr<UploadFullbodyModel> uploadFullbodyModel(new UploadFullbodyModel(geometryToUploadInThread));
      uploadFullbodyModels.push_back(uploadFullbodyModel);
      TaskManager::GetInstance().EnqueueWork(uploadFullbodyModel, true);

      //working on: maybe we need to use the gfx system get pointer somewhere here? too tired to analyse this now :p
    }

  } // !match

  matchLifetimeMutex.unlock();

  menuSceneLifetimeMutex.lock();
  if (menuScene) menuScene->Put();
  menuSceneLifetimeMutex.unlock();

  ciudadMutex.lock();
  if (ciudad) ciudad->Put();
  ciudadMutex.unlock();

}
