#include "matchhud.hpp"

#include "utils/gui2/windowmanager.hpp"

#include "../../onthepitch/match.hpp"
#include "../../onthepitch/aim.hpp"
#include "../../onthepitch/humangamer.hpp"
#include "../../onthepitch/player/controller/humancontroller.hpp"
#include "../../lang.hpp"
#include "../../main.hpp"
#include "../../gamedefines.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <boost/thread/mutex.hpp>
#include "managers/environmentmanager.hpp"

namespace {
  struct SubInfo { int team; std::string outNumber, outName, inNumber, inName; };
  std::deque<SubInfo> subQueue;
  boost::mutex subMutex;
  const unsigned long SUB_IN = 350, SUB_HOLD = 3600, SUB_OUT = 350;

  // la tecla que el jugador tiene puesta (Ajustes > Controles > Teclado): la ayuda decía "D" aunque el tiro es la A
  std::string KeyName(e_ButtonFunction f) {
    std::string n = SDL_GetKeyName((SDL_Keycode)GetConfiguration()->GetInt(("input_keyboard_" + int_to_str(f)).c_str(), (SDL_Keycode)defaultKeyIDs[f]));
    std::transform(n.begin(), n.end(), n.begin(), ::toupper);
    return n;
  }
  std::string ShotKey() { return KeyName(e_ButtonFunction_Shot); }
  std::string DribbleKey() { return KeyName(e_ButtonFunction_Dribble); }

  const float boxW = 32, boxH = 7, boxY = 91;
  float boxX[2] = { 2, 100 - 2 - boxW }; // el constructor los lleva a las esquinas reales de la pantalla
  const float barH = 1.6f, barY = boxY - barH - 0.6f;

  // el que controla una persona; si no, el que la IA tiene designado para ir a la pelota
  Player *Controlled(Team *team) {
    for (HumanGamer *gamer : team->GetHumanGamers()) if (gamer->GetSelectedPlayer()) return gamer->GetSelectedPlayer();
    return team->GetDesignatedTeamPossessionPlayer();
  }
}

Gui2MatchHud::Gui2MatchHud(Gui2WindowManager *windowManager, Match *match) : Gui2View(windowManager, "game_matchhud", 0, 0, 100, 100), match(match) {
  const Vector3 text(244, 245, 247), gold(240, 205, 114), outline(10, 11, 15);
  // la interfaz es un área 5:4 centrada (0-100 %); en pantallas más anchas lo que sobra a cada lado queda fuera de ese 0-100
  int px, py, pw, ph;
  windowManager->GetCoordinates(0, 0, 100, 100, px, py, pw, ph);
  float side = pw > 0 ? px * 100.0f / pw : 0;
  boxX[0] = 1.5f - side;
  boxX[1] = 100 + side - 1.5f - boxW;
  float logoH = boxH - 1.6f, logoW = logoH / windowManager->GetAspectRatio();

  for (int t = 0; t < 2; t++) {
    shown[t] = 0;
    std::string id = "game_hud" + int_to_str(t);
    Gui2Image *bg = new Gui2Image(windowManager, id + "_bg", boxX[t], boxY, boxW, boxH);
    bg->LoadImage("media/menu/scoreboard_bg.png");
    AddView(bg);
    bg->Show();

    Gui2Image *logo = new Gui2Image(windowManager, id + "_logo", boxX[t] + 0.9f, boxY + 0.8f, logoW, logoH);
    logo->LoadLogo(match->GetTeam(t)->GetTeamData()->GetLogoUrl(), 1.0f); // la barra no da para más alto
    AddView(logo);
    logo->Show();

    number[t] = new Gui2Caption(windowManager, id + "_num", boxX[t] + logoW + 1.6f, boxY + 1.2f, 6, 4.6f, "");
    number[t]->SetColor(gold);
    number[t]->SetOutlineColor(outline);
    AddView(number[t]);
    number[t]->Show();

    name[t] = new Gui2Caption(windowManager, id + "_name", boxX[t] + logoW + 8.0f, boxY + 2.1f, boxW - logoW - 9, 2.8f, "");
    name[t]->SetColor(text);
    name[t]->SetOutlineColor(outline);
    name[t]->SetMaxWidth(boxW - logoW - 9.5f); // nombres largos (Guillermo Mercadal): se achica, no se sale del cuadro
    AddView(name[t]);
    name[t]->Show();

    // energía, debajo del nombre (como el FIFA bajo el indicador del jugador)
    float sx = boxX[t] + logoW + 8.0f, sy = boxY + boxH - 1.7f, sw = boxW - logoW - 10.0f;
    Gui2Image *back = new Gui2Image(windowManager, id + "_stamina_back", sx, sy, sw, 0.7f);
    back->LoadImage("media/menu/ui/grey.png");
    AddView(back);
    back->Show();
    const char *colors[3] = { "red", "gold", "green" };
    for (int c = 0; c < 3; c++) {
      stamina[t][c] = new Gui2Image(windowManager, id + "_stamina" + int_to_str(c), sx, sy, sw, 0.7f);
      stamina[t][c]->LoadImage(std::string("media/menu/ui/") + colors[c] + ".png");
      AddView(stamina[t][c]);
    }
    staminaShown[t] = -1;
  }

  barBack = new Gui2Image(windowManager, "game_hud_barback", boxX[0], barY, boxW, barH);
  barBack->LoadImage("media/menu/scoreboard_bg.png");
  AddView(barBack);
  barFill = new Gui2Image(windowManager, "game_hud_barfill", boxX[0] + 0.4f, barY + 0.35f, boxW - 0.8f, barH - 0.7f);
  barFill->LoadImage("media/objects/helpers/yellow.png");
  AddView(barFill);
  // zonas de la barra: verde = buena potencia; roja = de más, la pelota se va arriba (Aim::ShotVector, desde 0.85)
  zoneGood = new Gui2Image(windowManager, "game_hud_zonegood", 0, 0, (boxW - 0.8f) * 0.35f, 0.5f);
  zoneGood->LoadImage("media/menu/ui/green.png");
  AddView(zoneGood);
  zoneOver = new Gui2Image(windowManager, "game_hud_zoneover", 0, 0, (boxW - 0.8f) * 0.15f, 0.5f);
  zoneOver->LoadImage("media/menu/ui/red.png");
  AddView(zoneOver);
  curveText = new Gui2Caption(windowManager, "game_hud_curve", 0, 0, 30, 2.6f, "");
  curveText->SetColor(gold);
  curveText->SetOutlineColor(outline);
  AddView(curveText);
  curveShown = -9;
  freeKickShown = false;
  const float ballH = 7.0f, ballW = ballH / windowManager->GetAspectRatio();
  spinBall = new Gui2Image(windowManager, "game_hud_spinball", 0, 0, ballW, ballH);
  spinBall->LoadImage("media/menu/ui/aim_ball.png");
  AddView(spinBall);
  spinDot = new Gui2Image(windowManager, "game_hud_spindot", 0, 0, ballW * 0.25f, ballH * 0.25f);
  spinDot->LoadImage("media/menu/ui/aim_dot.png");
  AddView(spinDot);
  spinShown = -1;
  aimHelp = new Gui2Caption(windowManager, "game_hud_aimhelp", boxX[0], barY - 3.0f, 60, 2.6f, Tr("Flechas: apuntar  ·  Mantené " + ShotKey() + ": potencia", "Arrows: aim  ·  Hold " + ShotKey() + ": power"));
  aimHelp->SetColor(text);
  aimHelp->SetOutlineColor(outline);
  AddView(aimHelp);
  barPercent = -1;
  barTeam = -1;

  Show();
  barBack->Hide();
  barFill->Hide();
  aimHelp->Hide();
  zoneGood->Hide();
  zoneOver->Hide();
  curveText->Hide();
  spinBall->Hide();
  spinDot->Hide();
  for (int t = 0; t < 2; t++) for (int c = 0; c < 3; c++) stamina[t][c]->Hide();

  // cuadro del cambio (arriba a la izquierda, debajo del marcador)
  {
    const float cx = boxX[0], cy = 14, cw = 30, ch = 12.6f, aw = 3.4f / windowManager->GetAspectRatio();
    auto part = [&](Gui2View *v) { AddView(v); float px, py; v->GetPosition(px, py); subParts.push_back(std::make_pair(v, Vector3(px, py, 0))); v->Hide(); };
    Gui2Image *bg = new Gui2Image(windowManager, "game_hud_sub_bg", cx, cy, cw, ch);
    bg->LoadImage("media/menu/scoreboard_bg.png");
    part(bg);
    Gui2Caption *title = new Gui2Caption(windowManager, "game_hud_sub_title", cx + 1.2f, cy + 0.7f, cw - 8, 2.4f, Tr("CAMBIO", "SUBSTITUTION"));
    title->SetColor(gold);
    title->SetOutlineColor(outline);
    part(title);
    for (int t = 0; t < 2; t++) {
      subLogo[t] = new Gui2Image(windowManager, "game_hud_sub_logo" + int_to_str(t), cx + cw - 1.0f - 3.2f / windowManager->GetAspectRatio(), cy + 0.5f, 3.2f / windowManager->GetAspectRatio(), 3.2f);
      subLogo[t]->LoadLogo(match->GetTeam(t)->GetTeamData()->GetLogoUrl(), 1.0f);
      part(subLogo[t]);
    }
    for (int r = 0; r < 2; r++) { // 0 sale, 1 entra
      float ry = cy + 4.3f + r * 4.1f;
      Gui2Image *arrow = new Gui2Image(windowManager, "game_hud_sub_arrow" + int_to_str(r), cx + 1.2f, ry, aw, 3.4f);
      arrow->LoadImage(r == 0 ? "media/menu/ui/flecha_sale.png" : "media/menu/ui/flecha_entra.png");
      part(arrow);
      subNum[r] = new Gui2Caption(windowManager, "game_hud_sub_num" + int_to_str(r), cx + 2.4f + aw, ry + 0.2f, 5, 3.0f, "");
      subNum[r]->SetColor(gold);
      subNum[r]->SetOutlineColor(outline);
      part(subNum[r]);
      subName[r] = new Gui2Caption(windowManager, "game_hud_sub_name" + int_to_str(r), cx + 7.6f + aw, ry + 0.5f, cw - 9.0f - aw, 2.6f, "");
      subName[r]->SetColor(text);
      subName[r]->SetOutlineColor(outline);
      subName[r]->SetMaxWidth(cw - 9.0f - aw);
      part(subName[r]);
    }
    subStart = 0;
  }
}

void MatchHudQueueSub(int team, const std::string &outNumber, const std::string &outName, const std::string &inNumber, const std::string &inName) {
  boost::mutex::scoped_lock lock(subMutex);
  subQueue.push_back(SubInfo{ team, outNumber, outName, inNumber, inName });
}

void Gui2MatchHud::PutSubCard() {
  unsigned long now = EnvironmentManager::GetInstance().GetTime_ms();
  if (!subStart) {
    if (match->GetPause()) return; // se ve al volver al partido
    SubInfo s;
    {
      boost::mutex::scoped_lock lock(subMutex);
      if (subQueue.empty()) return;
      s = subQueue.front();
      subQueue.pop_front();
    }
    subNum[0]->SetCaption(s.outNumber); subName[0]->SetCaption(s.outName);
    subNum[1]->SetCaption(s.inNumber); subName[1]->SetCaption(s.inName);
    for (auto &p : subParts) p.first->Show();
    subLogo[1 - (s.team & 1)]->Hide();
    subStart = now;
  }
  unsigned long t = now - subStart;
  if (t >= SUB_IN + SUB_HOLD + SUB_OUT) { for (auto &p : subParts) p.first->Hide(); subStart = 0; return; }
  // entra deslizándose desde la izquierda, se queda y se va por donde vino
  float u = t < SUB_IN ? t / (float)SUB_IN : t < SUB_IN + SUB_HOLD ? 1.0f : 1.0f - (t - SUB_IN - SUB_HOLD) / (float)SUB_OUT;
  float e = 1.0f - std::pow(1.0f - clamp(u, 0.0f, 1.0f), 3.0f);
  float dx = -(36.0f + std::max(0.0f, -boxX[0])) * (1.0f - e);
  for (auto &p : subParts) p.first->SetPosition(p.second.coords[0] + dx, p.second.coords[1]);
}

// modo efecto (Aim::SpinView): la pelota con el punto de golpe al costado de la barra; arriba de todo, qué hacen las flechas
void Gui2MatchHud::PutSpin(int team) {
  bool on = Aim::SpinView(), editing = Aim::EditingSpin();
  float dx = -Aim::Curve(), dy = Aim::Topspin(); // pegarle a la derecha curva a la izquierda
  int state = on ? 1 + int(std::round((dx + 1) * 20)) * 100 + int(std::round((dy + 1) * 20)) + (editing ? 100000 : 0) : 0;
  if (state == spinShown) return;
  bool modeChanged = spinShown < 0 || (spinShown >= 100000) != editing;
  spinShown = state;
  if (modeChanged) {
    // la ayuda nombra los controles de quien patea: teclado o mando (con dos jugadores pueden ser distintos)
    bool pad = false;
    for (HumanGamer *gamer : match->GetTeam(team)->GetHumanGamers()) pad |= gamer->GetHIDevice()->GetDeviceType() == e_HIDeviceType_Gamepad;
    std::string power = Aim::Ground() ? Tr("Mantené un pase o tiro: comba", "Hold pass/shot: loft") : Tr("Mantené ", "Hold ") + (pad ? std::string("B") : ShotKey()) + Tr(": potencia", ": power");
    if (pad) aimHelp->SetCaption(Tr("Stick izq.: apuntar  ·  Stick der.: efecto (costados: curva, arriba: cae, abajo: flota)  ·  ", "Left stick: aim  ·  Right stick: spin (sides: curve, top: dip, bottom: float)  ·  ") + power);
    else if (editing) aimHelp->SetCaption(Tr("EFECTO  ·  Flechas: dónde le pegás (costados: curva, arriba: cae, abajo: flota)  ·  R: apuntar  ·  ", "SPIN  ·  Arrows: contact point (sides: curve, top: dip, bottom: float)  ·  R: aim  ·  ") + power);
    else aimHelp->SetCaption(Tr("Flechas: apuntar la línea  ·  R: efecto  ·  ", "Arrows: aim the line  ·  R: spin  ·  ") + power);
    aimHelp->SetPosition(team == 0 ? boxX[0] : boxX[1] + boxW - aimHelp->GetTextWidthPercent(), barY - 3.0f);
  }
  if (!on) { spinBall->Hide(); spinDot->Hide(); return; }
  float bh = 7.0f, bw = bh / windowManager->GetAspectRatio(); // la pelota, arriba de la barra del lado del que patea
  float bx = team == 0 ? boxX[0] + boxW - bw : boxX[1], by = barY - 3.6f - bh;
  spinBall->SetPosition(bx, by);
  spinBall->Show();
  float dw = bw * 0.25f, dh = bh * 0.25f, r = 0.36f;
  spinDot->SetPosition(bx + bw * (0.5f + dx * r) - dw * 0.5f, by + bh * (0.5f - dy * r) - dh * 0.5f);
  spinDot->Show();
}

void Gui2MatchHud::Put() {
  PutSubCard();
  for (int t = 0; t < 2; t++) {
    Player *p = Controlled(match->GetTeam(t));
    if (p == shown[t]) continue;
    shown[t] = p;
    if (!p) { number[t]->SetCaption(""); name[t]->SetCaption(""); continue; }
    PlayerData *data = p->GetPlayerData();
    std::string full = data->GetFirstName();
    if (full == data->GetLastName()) full.clear(); // un solo nombre (Pelé)
    full += (full.empty() ? "" : " ") + data->GetLastName();
    number[t]->SetCaption(match->GetTeam(t)->GetShirtNumberText(p));
    name[t]->SetCaption(full);
  }
  for (int t = 0; t < 2; t++) {
    Player *p = shown[t];
    int percent = p ? int(clamp(p->GetFatigueFactorInv(), 0.0f, 1.0f) * 50) * 2 : -1;
    if (percent == staminaShown[t]) continue;
    staminaShown[t] = percent;
    int tier = percent >= 60 ? 2 : percent >= 35 ? 1 : 0;
    for (int c = 0; c < 3; c++) {
      if (percent < 0 || c != tier) { stamina[t][c]->Hide(); continue; }
      stamina[t][c]->SetSize(std::max(0.2f, (boxW - (boxH - 1.6f) / windowManager->GetAspectRatio() - 10.0f) * percent / 100.0f), 0.7f);
      stamina[t][c]->Show();
    }
  }

  // barra de potencia sobre el recuadro del equipo que patea: puntería de pelota parada o, si no, cualquier pase o tiro que
  // una persona esté cargando (la fuerza elige a quién va el pase y cuán alto sale el tiro)
  int team = Aim::TeamID();
  float charge = Aim::Power();
  bool aiming = team >= 0;
  for (int t = 0; t < 2 && !aiming; t++) {
    for (HumanGamer *gamer : match->GetTeam(t)->GetHumanGamers()) {
      Player *p = gamer->GetSelectedPlayer();
      HumanController *hc = p ? dynamic_cast<HumanController*>(p->GetExternalController()) : 0;
      if (hc && hc->GetCharge() > 0) { team = t; charge = hc->GetCharge(); }
    }
  }
  if (team != barTeam || (team >= 0 && aiming != (aimHelp->IsVisible()))) {
    barTeam = team;
    if (team < 0) { barBack->Hide(); barFill->Hide(); aimHelp->Hide(); zoneGood->Hide(); zoneOver->Hide(); curveText->Hide(); spinBall->Hide(); spinDot->Hide(); spinShown = -1; return; }
    barBack->SetPosition(boxX[team], barY);
    barFill->SetPosition(boxX[team] + 0.4f, barY + 0.35f);
    zoneGood->SetPosition(boxX[team] + 0.4f + (boxW - 0.8f) * 0.5f, barY + barH);
    zoneOver->SetPosition(boxX[team] + 0.4f + (boxW - 0.8f) * 0.85f, barY + barH);
    zoneGood->Show();
    zoneOver->Show();
    freeKickShown = aiming; // el efecto se ve en todas: penales, tiros libres y córners
    spinShown = -1; // PutSpin pone la ayuda de los controles
    curveShown = -9;
    aimHelp->SetPosition(team == 0 ? boxX[0] : boxX[1] + boxW - aimHelp->GetTextWidthPercent(), barY - 3.0f);
    barBack->Show();
    if (aiming) aimHelp->Show(); else { aimHelp->Hide(); zoneGood->Hide(); zoneOver->Hide(); curveText->Hide(); freeKickShown = false; }
    barPercent = -1;
  }
  if (team < 0) return;
  PutSpin(team);
  float curve = std::round(Aim::Curve() * 10) / 10, top = Aim::SpinView() ? std::round(Aim::Topspin() * 10) / 10 : 0;
  if (freeKickShown && curve * 100 + top != curveShown) {
    curveShown = curve * 100 + top;
    int amount = int(std::fabs(curve) * 100), topAmount = int(std::fabs(top) * 100);
    std::string caption = amount == 0 ? Tr("Sin efecto", "No curve") : (curve < 0 ? Tr("Efecto a la izquierda ", "Curve left ") : Tr("Efecto a la derecha ", "Curve right ")) + int_to_str(amount) + "%";
    if (topAmount > 0) caption += (top > 0 ? Tr("  ·  cae ", "  ·  dip ") : Tr("  ·  flota ", "  ·  float ")) + int_to_str(topAmount) + "%";
    curveText->SetCaption(caption);
    curveText->SetPosition(team == 0 ? boxX[0] + boxW + 1.5f : boxX[1] - 1.5f - curveText->GetTextWidthPercent(), barY - 0.6f);
    curveText->Show();
  }
  int percent = int(charge * 50) * 2;
  if (percent == barPercent) return;
  barPercent = percent;
  if (percent <= 0) { barFill->Hide(); return; }
  barFill->SetSize((boxW - 0.8f) * percent / 100.0f, barH - 0.7f);
  barFill->Show();
}
