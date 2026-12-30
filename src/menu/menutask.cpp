// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "menutask.hpp"

#include "../onthepitch/match.hpp"

#include "pagefactory.hpp"
#include "career.hpp"
#include "torneo.hpp"
#include "matchbridge.hpp"
#include "../lang.hpp"

#include "mainmenu.hpp"
#include "playerpreview.hpp"
#include "../onthepitch/drill.hpp"
#include "../onthepitch/goalcard.hpp"
#include "../onthepitch/team.hpp"
#include "../onthepitch/humangamer.hpp"
#include <algorithm>
#include "../onthepitch/ball.hpp"
#include "../onthepitch/officials.hpp"
#include "../onthepitch/player/playerofficial.hpp"
#include "../onthepitch/player/player.hpp"
#include "../data/playerdata.hpp"
#include <cmath>
#include "ingame/ingame.hpp"
#include "ingame/replaymenu.hpp"
#include "ingame/phasemenu.hpp"
#include "ingame/gameover.hpp"
#include "ingame/gamepage.hpp"

#include "gametask.hpp"

#include "main.hpp"
#include "realismo.hpp"

#include "framework/scheduler.hpp"
#include "managers/resourcemanagerpool.hpp"

#include "managers/usereventmanager.hpp"
#include "managers/environmentmanager.hpp"
#include <fstream>
#include <boost/thread/mutex.hpp>
#include "legend.hpp"
#include "legendpages.hpp"
#include "../ciudad/ciudad.hpp"

extern boost::mutex creadoresShotMutex; // systems/graphics/rendering/opengl_renderer3d.cpp
extern std::string creadoresShotPath;

using namespace blunted;
extern int forcedCpuShotType; // onthepitch/player/humanoid/humanoid_utils.cpp: orden de prueba "tirocpu"
void SetScriptCamera(const Vector3 &eye, const Vector3 &look, float fov); // match.cpp: cámara fija para las fotos de los guiones

void SetActiveController(int side, bool keyboard) {
  bool keyboardActive = true;
  const std::vector<SideSelection> sides = GetMenuTask()->GetControllerSetup();
  int menuControllerID = -1;
  for (unsigned int i = 0; i < sides.size(); i++) {
    if (sides.at(i).side == side) {
      if (GetControllers().at(sides.at(i).controllerID)->GetDeviceType() == e_HIDeviceType_Gamepad) {
        menuControllerID = static_cast<HIDGamepad*>(GetControllers().at(sides.at(i).controllerID))->GetGamepadID();
        keyboardActive = false;
      }
      break;
    }
    if (i == sides.size() - 1) menuControllerID = 0; // AI opponent, so allow choosing their team with controller
  }

  GetMenuTask()->SetActiveJoystickID(menuControllerID);
  if (keyboard) {
    if (keyboardActive) {
      GetMenuTask()->EnableKeyboard();
    } else {
      GetMenuTask()->DisableKeyboard();
    }
  } else {
    GetMenuTask()->EnableKeyboard();
  }
}

MenuTask::MenuTask(float aspectRatio, float margin, TTF_Font *defaultFont, TTF_Font *defaultOutlineFont) : Gui2Task(GetScene2D(), aspectRatio, margin) {

  Gui2Style *style = windowManager->GetStyle();

  style->SetFont(e_TextType_Default, defaultFont);
  style->SetFont(e_TextType_DefaultOutline, defaultOutlineFont);
  style->SetFont(e_TextType_Caption, defaultFont);
  style->SetFont(e_TextType_Title, defaultFont);
  style->SetFont(e_TextType_ToolTip, defaultFont);

/* previous colorset
  style->SetColor(e_DecorationType_Dark1, Vector3(0, 0, 0));
  style->SetColor(e_DecorationType_Dark2, Vector3(63, 63, 63));
  style->SetColor(e_DecorationType_Bright1, Vector3(240, 255, 210));
  style->SetColor(e_DecorationType_Bright2, Vector3(214, 194, 154));
  style->SetColor(e_DecorationType_Toggled, Vector3(255, 20, 70));
*/

  // huisstijl:
  // blauw: 0, 100, 220
  // orange: 240, 100, 0
  // paleta de ManagerCreadores_Final (scripts/ui/UITheme.gd): fondo, texto apagado, texto, oro, oro oscuro
  // fondo y texto apagado pasados al verde de los menús (tools/creadores/menu_fifa.ps1)
  style->SetColor(e_DecorationType_Dark1, Vector3(6, 16, 13));
  style->SetColor(e_DecorationType_Dark2, Vector3(110, 135, 126));
  style->SetColor(e_DecorationType_Bright1, Vector3(244, 245, 247));
  style->SetColor(e_DecorationType_Bright2, Vector3(212, 167, 58));
  style->SetColor(e_DecorationType_Toggled, Vector3(125, 95, 28));

  windowManager->SetTimeStep_ms(10);

  Gui2Root *root = windowManager->GetRoot();
  root->Show();

  PageFactory *pageFactory = new PageFactory();
  windowManager->SetPageFactory(pageFactory);

  if (!QuickStart()) {

    queuedFixture->team1KitNum = 1;
    queuedFixture->team2KitNum = 2;

    menuAction = e_MenuAction_Menu;

  } else {

    int size = GetControllers().size();
    for (int i = 0; i < size; i++) {
      SideSelection side;
      side.controllerID = i;
      if ((size > 1 && i == 1) || (size == 1 && i == 0)) {
        side.side = -1;
      } else {
        side.side = 0;
      }
      queuedFixture->sides.push_back(side);
    }

    // 1 == ajax
    // 2 == arsenal
    // 3 == barcelona
    // 4 == bayern
    // 5 == borussia
    // 6 == man utd
    // 7 == psv
    // 8 == real madrid
    queuedFixture->teamID1 = "3";
    queuedFixture->teamID2 = "8";
    queuedFixture->team1KitNum = 2;
    queuedFixture->team2KitNum = 2;

    menuAction = e_MenuAction_Menu;

  }

}

MenuTask::~MenuTask() {
  if (Verbose()) printf("exiting menutask.. ");

  delete windowManager->GetPageFactory();

  if (Verbose()) printf("done\n");
}

extern bool forceHalftimePage; // ingame/gamepage.cpp

// Modo guion para probar sin nadie delante: CREADORES_SCRIPT=<archivo>, una orden por línea:
//   wait <ms> · key <tecla SDL: Return, Escape, Down, F2, 3...> · down/up <tecla> · type <texto> · shot <ruta.bmp> · log <texto> · quit
//   finpartido (termina el partido en el acto) · penales (termina la prórroga: si está empatado y es eliminatoria, tanda) · girar <grados|libre> · kit <0|1|2> (vista previa del editor) · drill <0 penales|1 tiros libres|2 córners> (antes de empezar el partido)
// Las teclas entran como si se pulsaran (aunque la ventana no tenga el foco) y las capturas salen del propio render.
namespace {
  struct Script {
    std::vector<std::string> lines;
    size_t next = 0;
    unsigned long waitUntil = 0;
    unsigned long cardUntil = 0; // esperarcarta: hasta que salga la carta del gol o se acabe el plazo
    unsigned long matchUntil = 0; // esperarfin: hasta que termine el partido y se vuelva al menú, o se acabe el plazo
    SDL_Keycode held = 0;
    bool loaded = false;
  } script;

  void ScriptKey(SDL_Keycode key, bool down) {
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = key;
    UserEventManager::GetInstance().InputSDLEvent(e);
  }

  // "piloto <ms>" (videos de muestra): maneja al jugador del teclado del local con las mismas teclas que una persona.
  // Sin la pelota va a buscarla; con la pelota corre al arco rival, de vez en cuando hace una elástica y cerca del área
  // tira. Los goles salen jugando, nada se mueve a mano
  struct Pilot { unsigned long until = 0, next = 0, shotUntil = 0, skillAt = 0, menuSince = 0, pedidoAt = 0, pedidoNext = 0, salio = 0; int pedidoIdx = 0, pedido = 0, pedidos[8] = {}, cumplidos[8] = {}; std::vector<SDL_Keycode> held; } pilot;
  SDL_Keycode PilotKey(int function, int fallback) { return (SDL_Keycode)GetConfiguration()->GetInt(("input_keyboard_" + int_to_str(function)).c_str(), fallback); }
  void PilotHold(const std::vector<SDL_Keycode> &want) {
    for (SDL_Keycode k : pilot.held) if (std::find(want.begin(), want.end(), k) == want.end()) ScriptKey(k, false);
    for (SDL_Keycode k : want) if (std::find(pilot.held.begin(), pilot.held.end(), k) == pilot.held.end()) ScriptKey(k, true);
    pilot.held = want;
  }
  void PilotTick(unsigned long now) {
    Match *m = GetGameTask()->GetMatch();
    if (!m || now >= pilot.until) { PilotHold({}); pilot.until = 0; return; }
    if (now < pilot.next) return;
    pilot.next = now + 50;
    Gui2Page *top = 0;
    std::vector<Gui2View*> children = GetMenuTask()->GetWindowManager()->GetRoot()->GetChildren();
    for (int i = (int)children.size() - 1; i >= 0 && !top; i--) top = dynamic_cast<Gui2Page*>(children[i]);
    if (!dynamic_cast<GamePage*>(top)) { // menús: la pausa y los cambios los maneja el guion; el entretiempo y el resultado final, Enter a los 4 s (para que se vean)
      bool phase = dynamic_cast<MatchPhasePage*>(top) || dynamic_cast<GameOverPage*>(top);
      if (!phase) { pilot.menuSince = 0; PilotHold({}); return; }
      if (!pilot.menuSince) pilot.menuSince = now;
      PilotHold(now - pilot.menuSince > 4000 && (now / 300) % 4 == 0 ? std::vector<SDL_Keycode>{ SDLK_RETURN } : std::vector<SDL_Keycode>{});
      return;
    }
    pilot.menuSince = 0;
    Team *team = m->GetTeam(0);
    Player *p = team->GetHumanGamers().empty() ? 0 : team->GetHumanGamers()[0]->GetSelectedPlayer();
    if (!p) { PilotHold({}); return; }
    if (!m->IsInPlay()) { // saque, lateral, córner, tiro libre: si lo saca el teclado espera un pase, como con una persona
      PilotHold((now / 700) % 3 == 0 ? std::vector<SDL_Keycode>{ PilotKey(6, SDLK_s) } : std::vector<SDL_Keycode>{});
      return;
    }
    Vector3 pos = p->GetPosition().Get2D(), ball = m->GetBall()->Predict(0).Get2D();
    Vector3 goal(m->GetTeam(1)->GetSide() * pitchHalfW, 0, 0);
    bool hasBall = p->HasPossession() && (ball - pos).GetLength() < 2.0f;
    Vector3 target = hasBall ? goal : ball;
    // Ser Leyenda: con la pelota en un compañero, se desmarca hacia el arco y le pide la jugada (pase, filtrado, centro, que patee);
    // anota si el compañero la hizo (prueba del pedido de pase, humancontroller + elizacontroller)
    Player *carrier = m->GetDesignatedPossessionPlayer();
    bool mateHasIt = carrier && carrier != p && carrier->GetTeam() == team;
    int pedirTecla = 0;
    if (team->GetLockedPlayer() == p->GetID()) {
      if (pilot.pedidoAt) {
        Vector3 bm = m->GetBall()->GetMovement();
        if (!pilot.salio && !mateHasIt) pilot.salio = now; // el compañero ya le pegó (o se la sacaron)
        bool hecho = pilot.pedido == e_ButtonFunction_Shot ? bm.GetLength() > 12.0f && bm.coords[0] * goal.coords[0] > 0 && !mateHasIt : carrier == p;
        if (hecho || now - pilot.pedidoAt > 4000) {
          pilot.cumplidos[pilot.pedido] += hecho ? 1 : 0;
          Log(e_Notice, "piloto", "pedido", std::string(hecho ? "cumplido " : "sin respuesta ") + int_to_str(pilot.pedido) + " en " + int_to_str(now - pilot.pedidoAt) + " ms (salió " + (pilot.salio ? int_to_str(pilot.salio - pilot.pedidoAt) : std::string("nunca")) + ", a " + int_to_str((int)(m->GetBall()->Predict(0).Get2D() - pos).GetLength()) + " m) · pase " + int_to_str(pilot.cumplidos[6]) + "/" + int_to_str(pilot.pedidos[6]) + " filtrado " + int_to_str(pilot.cumplidos[4]) + "/" + int_to_str(pilot.pedidos[4]) + " centro " + int_to_str(pilot.cumplidos[5]) + "/" + int_to_str(pilot.pedidos[5]) + " tiro " + int_to_str(pilot.cumplidos[7]) + "/" + int_to_str(pilot.pedidos[7]));
          pilot.pedidoAt = 0;
        }
      }
      if (mateHasIt) {
        target = Vector3(goal.coords[0] * 0.75f, pos.coords[1] * 0.5f, 0);
        if (!pilot.pedidoAt && now > pilot.pedidoNext && carrier->HasPossession()) {
          const int orden[4] = { e_ButtonFunction_ShortPass, e_ButtonFunction_LongPass, e_ButtonFunction_HighPass, e_ButtonFunction_Shot };
          const SDL_Keycode def[4] = { SDLK_s, SDLK_w, SDLK_d, SDLK_a };
          int i = pilot.pedidoIdx++ % 4;
          pilot.pedido = orden[i]; pilot.pedidos[pilot.pedido]++; pilot.pedidoAt = now; pilot.pedidoNext = now + 4000; pilot.salio = 0;
          pedirTecla = PilotKey(orden[i], def[i]);
        }
      }
    }
    Vector3 d = target - pos;
    float len = std::max(0.01f, (float)d.GetLength());
    std::vector<SDL_Keycode> keys;
    if (d.coords[0] > 0.35f * len) keys.push_back(PilotKey(1, SDLK_RIGHT));
    if (d.coords[0] < -0.35f * len) keys.push_back(PilotKey(3, SDLK_LEFT));
    if (d.coords[1] > 0.35f * len) keys.push_back(PilotKey(0, SDLK_UP));
    if (d.coords[1] < -0.35f * len) keys.push_back(PilotKey(2, SDLK_DOWN));
    if (m->GetBall()->GetMovement().GetLength() < 0.3f && (ball - pos).GetLength() < 3.0f) { // pelota quieta al pie: el saque del medio espera el pase
      PilotHold((now / 400) % 2 == 0 ? std::vector<SDL_Keycode>{ PilotKey(6, SDLK_s) } : std::vector<SDL_Keycode>{});
      return;
    }
    if (hasBall && len < 17.0f * AIPitchScale() + 6.0f && now > pilot.shotUntil + 1500) pilot.shotUntil = now + 380; // tiro cargado
    if (now < pilot.shotUntil) keys.push_back(PilotKey(7, SDLK_a));
    else if (hasBall && now > pilot.skillAt) { // elástica cada tanto
      keys.push_back(PilotKey(13, SDLK_z));
      keys.push_back(PilotKey(6, SDLK_s));
      pilot.skillAt = now + 4500;
    } else if (!hasBall && m->GetBall()->GetMovement().GetLength() < 0.3f) { if ((now / 400) % 2 == 0) keys.push_back(PilotKey(6, SDLK_s)); } // pelota quieta (el saque del medio espera el pase del que saca)
    else if (len > 6.0f) keys.push_back(PilotKey(14, SDLK_e)); // correr
    if (pedirTecla) keys.push_back(pedirTecla);
    PilotHold(keys);
  }

  float followCam[2] = { 0, 0 };

  void RunScript() {
    if (!script.loaded) {
      script.loaded = true;
      const char *path = getenv("CREADORES_SCRIPT");
      if (!path) return;
      std::ifstream f(path);
      for (std::string line; std::getline(f, line);) if (!line.empty() && line[0] != '#') script.lines.push_back(line);
      Log(e_Notice, "script", "load", std::string(path) + ": " + int_to_str(script.lines.size()) + " órdenes");
    }
    unsigned long now = EnvironmentManager::GetInstance().GetTime_ms();
    if (pilot.until) PilotTick(now);
    if (followCam[0] > 0 && GetGameTask()->GetMatch()) {
      static Vector3 at;
      Vector3 p = GetGameTask()->GetMatch()->GetDesignatedPossessionPlayer()->GetPosition().Get2D();
      at = (p - at).GetLength() > 15.0f ? p : at * 0.93f + p * 0.07f;
      SetScriptCamera(at + Vector3(0, -followCam[0], 0.75f), at + Vector3(0, 0, 0.55f), followCam[1]);
    }
    if (now < script.waitUntil) return;
    if (script.cardUntil) { if (now < script.cardUntil && !GoalCard::Showing()) return; script.cardUntil = 0; }
    if (script.matchUntil) { if (now < script.matchUntil && GetGameTask()->GetMatch()) return; script.matchUntil = 0; }
    if (script.held) { ScriptKey(script.held, false); script.held = 0; script.waitUntil = now + 150; return; } // soltar y dejar un respiro
    if (script.next >= script.lines.size()) return;
    std::string line = script.lines[script.next++];
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    size_t space = line.find(' ');
    std::string cmd = line.substr(0, space), arg = space == std::string::npos ? "" : line.substr(space + 1);
    if (cmd == "wait") script.waitUntil = now + atoi(arg.c_str());
    else if (cmd == "vista2d") { void BenchPanelToggle2D(); BenchPanelToggle2D(); } // menu/gameplan.cpp
    else if (cmd == "esperarcarta") script.cardUntil = now + atoi(arg.c_str()); // esperarcarta <ms máx>
    else if (cmd == "esperarfin") script.matchUntil = now + atoi(arg.c_str()); // esperarfin <ms máx>
    else if (cmd == "key") {
      SDL_Keycode key = SDL_GetKeyFromName(arg.c_str());
      if (key == SDLK_UNKNOWN) { Log(e_Warning, "script", "key", "tecla desconocida: " + arg); return; }
      ScriptKey(key, true); script.held = key; script.waitUntil = now + 120; // sostenida unos fotogramas para que el menú la vea
    } else if (cmd == "down" || cmd == "up") { // mantener una tecla (carga del tiro): down d · wait 600 · up d
      SDL_Keycode key = SDL_GetKeyFromName(arg.c_str());
      if (key != SDLK_UNKNOWN) ScriptKey(key, cmd == "down");
    } else if (cmd == "type") {
      // una letra por vuelta: se reinyecta como "key" para cada carácter
      std::vector<std::string> keys;
      for (char c : arg) keys.push_back(c == ' ' ? "key Space" : std::string("key ") + c);
      script.lines.insert(script.lines.begin() + script.next, keys.begin(), keys.end());
    } else if (cmd == "shot") {
      creadoresShotMutex.lock(); creadoresShotPath = arg; creadoresShotMutex.unlock();
      script.waitUntil = now + 300;
    } else if (cmd == "girar") PlayerPreview::fixedSpinDeg = arg == "libre" ? NAN : (float)atof(arg.c_str());
    else if (cmd == "kit") PlayerPreview::forcedKit = atoi(arg.c_str());
    else if (cmd == "acercar") PlayerPreview::closeUpMeters = (float)atof(arg.c_str());
    else if (cmd == "camara") { // camara ojo_x ojo_y ojo_z mira_x mira_y mira_z fov (fov 0: la cámara normal)
      float v[7] = { 0 };
      sscanf(arg.c_str(), "%f %f %f %f %f %f %f", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6);
      SetScriptCamera(Vector3(v[0], v[1], v[2]), Vector3(v[3], v[4], v[5]), v[6]);
    }
    else if (cmd == "drill") { int k = 0, lv = -1; sscanf(arg.c_str(), "%d %d", &k, &lv); Drill::Start((Drill::Kind)k, lv); } // drill <tipo> [nivel 0-2]
    else if (cmd == "finpartido" && GetGameTask()->GetMatch()) GetGameTask()->GetMatch()->GameOver(); // pitazo final ya (prueba de la ceremonia de la Liga)
    else if (cmd == "penales" && GetGameTask()->GetMatch()) GetGameTask()->GetMatch()->SkipToPenalties(); // fin de la prórroga ya (prueba de la tanda)
    else if (cmd == "tirocpu") forcedCpuShotType = atoi(arg.c_str()); // tirocpu 2: la CPU tira colocado (humanoid_utils.cpp)
    else if (cmd == "golcarta" && GetGameTask()->GetMatch()) { // golcarta <0|1>: la carta 3D del gol de un jugador de ese equipo, sin esperar un gol
      Match *m = GetGameTask()->GetMatch();
      std::vector<Player*> players;
      m->GetTeam(atoi(arg.c_str()) & 1)->GetActivePlayers(players);
      if (!players.empty()) { GoalCard::Scored(players.back()->GetPlayerData()->GetDatabaseID(), atoi(arg.c_str()) & 1); GoalCard::Kickoff(m); }
    }
    else if (cmd == "golforzado" && GetGameTask()->GetMatch()) { // golforzado <0|1>: gol de su último jugador activo (prueba de la selfie del hat-trick)
      Match *m = GetGameTask()->GetMatch();
      int t = atoi(arg.c_str()) & 1;
      if (arg.compare(0, 2, "dt") == 0 && m->GetOfficials()->GetManager()) t = m->GetOfficials()->GetManager()->GetTeamIndex(); // el equipo del DT (carrera)
      int cap = arg.size() > 3 ? atoi(arg.c_str() + 3) : 99; // "dt 3": no pasar de 3 goles (se puede repetir la orden hasta que entre)
      std::vector<Player*> players;
      m->GetTeam(t)->GetActivePlayers(players);
      if (!players.empty() && m->IsInPlay() && m->GetScore(t) < cap) {
        float side = m->GetTeam(1 - t)->GetSide();
        m->GetTeam(t)->SetLastTouchPlayer(players.back());
        m->GetBall()->SetPosition(Vector3(side * (pitchHalfW - 0.4f), 0, 0.5f));
        m->GetBall()->SetMomentum(Vector3(side * 20.0f, 0, 0));
      }
    }
    else if (cmd == "velocidad") Recorder::SetSpeed(atof(arg.c_str())); // velocidad 0.25: cámara lenta mientras se graba
    else if (cmd == "realismo") Realismo::mask = atoi(arg.c_str()); // realismo <máscara de realismo.hpp>: 0 = como la 1.19
    else if (cmd == "penal" && GetGameTask()->GetMatch()) { // penal para el equipo 0
      Match *m = GetGameTask()->GetMatch();
      m->GetReferee()->ForceSetPiece(e_SetPiece_Penalty, Vector3(m->GetTeam(1)->GetSide() * (pitchHalfW - penaltySpotDist), 0, 0), 0, 1500);
    }
    else if (cmd == "seguir") { followCam[0] = followCam[1] = 0; sscanf(arg.c_str(), "%f %f", followCam, followCam + 1); if (followCam[0] <= 0) SetScriptCamera(Vector3(0), Vector3(0), 0); } // seguir <metros> <fov>: cámara baja a los pies del que lleva la pelota
    else if (cmd == "tirolibre" && GetGameTask()->GetMatch()) { // tirolibre <metros al arco> <y>: falta para el equipo 0
      float d = 20, y = 0;
      sscanf(arg.c_str(), "%f %f", &d, &y);
      Match *m = GetGameTask()->GetMatch();
      m->GetReferee()->ForceSetPiece(e_SetPiece_FreeKick, Vector3(m->GetTeam(1)->GetSide() * (pitchHalfW - d), y, 0), 0, 1500);
    }
    else if (cmd == "pelota" && GetGameTask()->GetMatch()) { // pelota <metros al arco del equipo 1> <y> <z> <vx hacia el arco> <vy> <vz> <giro>
      float v[7] = { 0 };
      sscanf(arg.c_str(), "%f %f %f %f %f %f %f", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6);
      Match *m = GetGameTask()->GetMatch();
      float side = m->GetTeam(1)->GetSide();
      std::vector<Player*> players;
      m->GetTeam(0)->GetActivePlayers(players);
      if (!players.empty()) m->GetTeam(0)->SetLastTouchPlayer(players.back());
      m->GetBall()->SetPosition(Vector3(side * (pitchHalfW - v[0]), v[1], v[2]));
      m->GetBall()->SetRotation(0, 0, v[6], 1.0f);
      m->GetBall()->Touch(Vector3(side * v[3], v[4], v[5]));
    }
    else if (cmd == "inclinacion") IHIDevice::TestTilt() = atof(arg.c_str()); // cuánto se inclina el "stick" del teclado, 0..1
    else if (cmd == "encima" && GetGameTask()->GetMatch()) { // encima <metros>: la pelota a los pies del que maneja la persona y un rival a esa distancia, del lado del arco
      Match *m = GetGameTask()->GetMatch();
      Player *mine = m->GetTeam(0)->GetPlayer(m->GetTeam(0)->GetHumanGamers().empty() ? -1 : m->GetTeam(0)->GetHumanGamers().at(0)->GetSelectedPlayerID());
      if (mine) {
        const Vector3 toGoal(-m->GetTeam(0)->GetSide(), 0, 0);
        mine->ResetPosition(Vector3(0, 0, 0), toGoal * 20);
        std::vector<Player*> rivals;
        m->GetTeam(1)->GetActivePlayers(rivals);
        for (Player *r : rivals) if (r->GetFormationEntry().role != e_PlayerRole_GK) { r->ResetPosition(toGoal * atof(arg.c_str()), Vector3(0)); break; }
        m->GetBall()->SetPosition(toGoal * 0.6f + Vector3(0, 0, 0.11f));
        m->GetBall()->Touch(Vector3(0));
        m->GetTeam(0)->SetLastTouchPlayer(mine);
      }
    }
    else if (cmd == "expulsar" && GetGameTask()->GetMatch()) { // expulsar <equipo> <cuántos>: para probar el partido suspendido
      int t = 0, n = 1;
      sscanf(arg.c_str(), "%i %i", &t, &n);
      Match *m = GetGameTask()->GetMatch();
      if (n == 0) { // 0: al que está más cerca de la pelota (el que maneja la persona)
        m->GetTeam(t & 1)->GetDesignatedTeamPossessionPlayer()->SendOff();
        Log(e_Notice, "script", "expulsar", "al de la pelota");
      }
      for (; n > 0; n--) {
        std::vector<Player*> players;
        m->GetTeam(t & 1)->GetActivePlayers(players);
        if (!players.empty()) players.back()->SendOff();
        Log(e_Notice, "script", "expulsar", "quedan " + int_to_str((int)players.size() - 1) + ", " + int_to_str(m->GetScore(0)) + "-" + int_to_str(m->GetScore(1)));
      }
    }
    else if (cmd == "cartel" && GetGameTask()->GetMatch()) { // cartel <0|1>[r]: el cartel de tarjeta de un jugador de ese equipo (amarilla, o roja con r)
      Match *m = GetGameTask()->GetMatch();
      int t = atoi(arg.c_str()) & 1;
      std::vector<Player*> players;
      m->GetTeam(t)->GetActivePlayers(players);
      void ShowFoulCard(int, int, bool);
      if (!players.empty()) ShowFoulCard(players.front()->GetPlayerData()->GetDatabaseID(), m->GetTeam(t)->GetSide(), arg.find('r') != std::string::npos);
    }
    else if (cmd == "simular") { // simular N fechas de la carrera abierta (la pantalla se actualiza al volver a ella)
      for (int i = atoi(arg.c_str()); i > 0 && Career::IsActive() && !Career::SeasonOver(); i--) Career::SimulateMatchday();
    }
    else if (cmd == "temporada" && Career::IsActive()) Career::NewSeason();
    else if (cmd == "entretiempo") forceHalftimePage = true; // ingame/gamepage.cpp
    else if (cmd == "f11") GetConfiguration()->Set("match_format", 11); // las opciones del partido arrancan en Fútbol 11
    else if (cmd == "log") { Log(e_Notice, "script", "log", arg + (GetGameTask()->GetMatch() ? " (" + int_to_str(GetGameTask()->GetMatch()->GetScore(0)) + ")" : "")); Recorder::Event("MARCA " + arg); }
    else if (cmd == "piloto") { pilot.until = now + atoi(arg.c_str()); pilot.skillAt = now + 3000; }
    else if (cmd == "grabar") Recorder::Start(); // video de muestra: con CREADORES_RECORD=<ruta sin .mp4> (managers/environmentmanager.cpp)
    else if (cmd == "fingrabar") Recorder::Stop();
    else if (cmd == "pagina") { // pagina <id de e_PageID>: abre esa pantalla en lugar de la de ahora (capturas de prueba)
      std::vector<Gui2View*> children = GetMenuTask()->GetWindowManager()->GetRoot()->GetChildren();
      for (int i = (int)children.size() - 1; i >= 0; i--) if (Gui2Page *p = dynamic_cast<Gui2Page*>(children[i])) { p->CreatePage(atoi(arg.c_str())); break; }
    }
    else if (cmd == "leyenda") { // leyenda nueva | leyenda seguir: a la ciudad sin pasar por los menús
      if (arg == "nueva") Legend::New("Prueba", "Ciudad", "CF", 18, 2, "short01", "brown", 1.78f); else Legend::Open();
      std::vector<Gui2View*> children = GetMenuTask()->GetWindowManager()->GetRoot()->GetChildren();
      for (int i = (int)children.size() - 1; i >= 0; i--) if (Gui2Page *p = dynamic_cast<Gui2Page*>(children[i])) { p->Exit(); delete p; break; }
      GetMenuTask()->SetMenuAction(e_MenuAction_City);
    } else if (cmd == "ciudad") { // ciudad <x> <y> <rumbo en grados> <hora> | ciudad <tipo de lugar> [club] | ciudad vehiculo: aparecer ahí
      Ciudad::Estado e = Ciudad::Ver();
      char tipo[32] = ""; int club = 0; float g = 0, h = -1;
      if (sscanf(arg.c_str(), "%f %f %f %f", &e.x, &e.y, &g, &h) >= 2) e.rumbo = g * pi / 180;
      else if (arg == "vehiculo") { e.x = e.vx + std::cos(e.vrumbo) * 1.6f; e.y = e.vy + std::sin(e.vrumbo) * 1.6f; e.rumbo = e.vrumbo; } // al lado, por la vereda
      else if (sscanf(arg.c_str(), "%31s %d", tipo, &club) >= 1) {
        int i = club ? Ciudad::Sede(club) : Ciudad::Buscar(tipo, e.x, e.y);
        if (i >= 0) { const Ciudad::Lugar &l = Ciudad::Lugares()[i]; e.x = l.x; e.y = l.y; e.rumbo = l.rumbo; }
      }
      if (h >= 0) e.minuto = h * 60;
      e.camara = e.rumbo;
      Ciudad::Poner(e);
    } else if (cmd == "dondeestoy") { Ciudad::Estado e = Ciudad::Ver(); Log(e_Notice, "Ciudad", "estado", real_to_str(e.x) + " " + real_to_str(e.y) + " rumbo " + real_to_str(e.rumbo) + " min " + real_to_str(e.minuto) + " energia " + real_to_str(e.energia) + " lista " + int_to_str(e.lista) + " cerca " + (e.cerca >= 0 ? Ciudad::Lugares()[e.cerca].nombre : "-") + " calle " + e.calle + " vehiculo " + int_to_str(e.vehiculo) + (e.manejando ? " arriba a " + real_to_str(e.velocidad * 3.6f) + " km/h" : e.alVehiculo ? " al lado" : "") + " en " + real_to_str(e.vx) + " " + real_to_str(e.vy)); }
    else if (cmd == "quit") EnvironmentManager::GetInstance().SignalQuit();
    else Log(e_Warning, "script", "run", "orden desconocida: " + line);
  }
}

void MenuTask::ProcessPhase() {

  Gui2Task::ProcessPhase();
  RunScript();
  SyncGamepads();

  if (menuAction == e_MenuAction_Menu && Legend::IsActive() && !Torneo::IsActive() && !MatchBridge::Active()) {
    // Ser Leyenda, después de un partido o un entrenamiento: otra vez a la ciudad; si se abandonó, no cuenta
    Legend::CancelMatch();
    menuAction = e_MenuAction_City;
  }

  if (menuAction == e_MenuAction_City) {

    windowManager->GetPagePath()->Clear();
    bool fromMatch = GetGameTask()->GetMatch() != 0;
    GetGameTask()->Action(e_GameTaskMessage_StopMatch);
    GetGameTask()->Action(e_GameTaskMessage_StopMenuScene);
    Legend::EnterCity();
    Ciudad::Aspecto(LegendLook());
    GetGameTask()->Action(e_GameTaskMessage_StartCity);
    Properties properties;
    properties.Set("news", fromMatch ? 1 : 0);
    windowManager->GetPageFactory()->CreatePage((int)e_PageID_Ciudad, properties, 0);

  } else if (menuAction == e_MenuAction_MainMenu) {

    windowManager->GetPagePath()->Clear();
    GetGameTask()->Action(e_GameTaskMessage_StopCity);
    GetGameTask()->Action(e_GameTaskMessage_StartMenuScene);
    Properties properties;
    windowManager->GetPageFactory()->CreatePage((int)e_PageID_MainMenu, properties, 0);

  } else if (menuAction == e_MenuAction_Menu) {

    windowManager->GetPagePath()->Clear();

    GetGameTask()->Action(e_GameTaskMessage_StopMatch);
    GetGameTask()->Action(e_GameTaskMessage_StartMenuScene);

    Properties properties;
    if (MatchBridge::Active()) {
      // modo partido (lo abre ManagerCreadores_Final): directo a la carga; al volver, el partido ya terminó o se abandonó
      if (MatchBridge::StartIfPending()) {
        windowManager->GetPageFactory()->CreatePage((int)e_PageID_LoadingMatch, properties, 0);
      } else {
        QuitGame();
      }
    } else if (Torneo::IsActive()) {
      // Liga: al centro del torneo (o al campeón, si fue la final); si el partido se abandonó, no cuenta
      Torneo::CancelMatch();
      windowManager->GetPageFactory()->CreatePage((int)(Torneo::GetState() == Torneo::S_Finished && Torneo::JustFinished() ? e_PageID_Torneo_Champion : e_PageID_Torneo), properties, 0);
    } else if (Career::IsActive()) {
      // volver al centro de mando; si el partido se abandonó antes del final, no cuenta
      Career::CancelUserMatch();
      windowManager->GetPageFactory()->CreatePage((int)e_PageID_Career, properties, 0);
    } else if (!LanguageChosen()) {
      // primera vez: elegir idioma antes del menú
      properties.SetBool("firstrun", true);
      windowManager->GetPageFactory()->CreatePage((int)e_PageID_Language, properties, 0);
    } else if (!QuickStart()) {
      if (!IsReleaseVersion()) {
        windowManager->GetPageFactory()->CreatePage((int)e_PageID_MainMenu, properties, 0);
      } else {
        windowManager->GetPageFactory()->CreatePage((int)e_PageID_Intro, properties, 0);
      }
    } else {
      windowManager->GetPageFactory()->CreatePage((int)e_PageID_LoadingMatch, properties, 0);
    }

  } else if (menuAction == e_MenuAction_Game) {

    GetGameTask()->Action(e_GameTaskMessage_StopMenuScene);
    GetGameTask()->Action(e_GameTaskMessage_StopCity);
    GetGameTask()->Action(e_GameTaskMessage_StartMatch);

  }

  menuAction = e_MenuAction_None;
}

bool MenuTask::QuickStart() {
  return !IsReleaseVersion() && EnvironmentManager::GetInstance().GetTime_ms() < 10000; // after 5 seconds, quickstart disabled (== after > 0 matches have been played)
}

void MenuTask::QuitGame() {
  EnvironmentManager::GetInstance().SignalQuit();
}

void MenuTask::ReleaseAllButtons() {
  // when going back to game, depress all buttons, so we don't go around doing passes we don't want
  for (int joyID = 0; joyID < UserEventManager::GetInstance().GetJoystickCount(); joyID++) {
    for (unsigned int buttonID = 0; buttonID < blunted::_JOYSTICK_MAXBUTTONS; buttonID++) {
      UserEventManager::GetInstance().SetJoyButtonState(joyID, buttonID, false);
    }
  }
  UserEventManager::GetInstance().SetKeyboardState(SDLK_ESCAPE, false);
}
