// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "scoreboard.hpp"

#include "utils/gui2/windowmanager.hpp"

#include <SDL2/SDL.h>

#include "../../onthepitch/match.hpp"
#include "../widgets/playercard.hpp"
#include "lang.hpp"
#include <algorithm>

using namespace blunted;

// Cartel de tarjeta: la carta del jugador amonestado/expulsado y la tarjeta, arriba, del lado de la cancha de su equipo.
// Vive con el marcador (uno por partido); lo piden el árbitro (ShowFoulCard) y Match::Put (FoulCardTick, para ocultarlo).
namespace {
  class SurfaceImage : public Gui2Image {
    public:
      SurfaceImage(Gui2WindowManager *wm, const std::string &name, float x, float y, float w, float h) : Gui2Image(wm, name, x, y, w, h) {}
      void SetSurface(SDL_Surface *s) { // se queda con la superficie
        imageSource = windowManager->CreateImage2D(name + "source", s->w, s->h, false);
        boost::intrusive_ptr < Resource<Surface> > res = imageSource->GetImage();
        res->resourceMutex.lock();
        res->GetResource()->SetData(s);
        res->resourceMutex.unlock();
        Redraw();
      }
  };

  class OverlayPanel : public Gui2View { // por encima de la vista 2D del banco, como el marcador
    public:
      OverlayPanel(Gui2WindowManager *wm, const std::string &name, float x, float y, float w, float h) : Gui2View(wm, name, x, y, w, h) { isOverlay = true; }
  };

  Gui2View *cardPanel = 0;
  SurfaceImage *cardImage = 0;
  Gui2Image *cardColor[2] = { 0, 0 };
  Gui2Caption *cardName = 0, *cardText = 0;
  unsigned int cardHideAt = 0, flashHideAt = 0;
  Gui2View *flash = 0;
  float cardPanelW = 0;
  const float cardPanelH = 21;
}

void ShowFoulCard(int playerDatabaseID, int teamSide, bool red) {
  if (!cardPanel) return;
  SDL_Surface *s = RenderCardSurface(playerDatabaseID);
  if (!s) return;
  cardImage->SetSurface(s);
  CardStats stats = ReadCardStats(playerDatabaseID);
  cardName->SetCaption(stats.name);
  cardText->SetCaption(red ? Tr("TARJETA ROJA", "RED CARD") : Tr("TARJETA AMARILLA", "YELLOW CARD"));
  cardText->SetColor(red ? Vector3(240, 80, 70) : Vector3(250, 215, 50));
  cardColor[red ? 0 : 1]->Hide();
  cardColor[red ? 1 : 0]->Show();
  cardPanel->SetPosition(teamSide < 0 ? 1.5f : 98.5f - cardPanelW, 1.5f); // mitad izquierda o derecha, según dónde defiende
  cardPanel->Show();
  cardHideAt = SDL_GetTicks() + 6000;
}

// hat-trick (Selfie, onthepitch/goalcard.cpp): flash de la foto y el mismo cartel, centrado debajo del marcador
void ShowHatTrick(int playerDatabaseID) {
  if (!cardPanel) return;
  SDL_Surface *s = RenderCardSurface(playerDatabaseID);
  if (s) cardImage->SetSurface(s);
  cardName->SetCaption(ReadCardStats(playerDatabaseID).name);
  cardText->SetCaption(Tr("¡HAT-TRICK!", "HAT-TRICK!"));
  cardText->SetColor(Vector3(240, 205, 114));
  cardColor[0]->Hide();
  cardColor[1]->Hide();
  cardPanel->SetPosition(50.0f - cardPanelW * 0.5f, 10.0f);
  cardPanel->Show();
  cardHideAt = SDL_GetTicks() + 5000;
  if (flash) { flash->Show(); flashHideAt = SDL_GetTicks() + 140; }
}

void FoulCardTick() {
  if (cardPanel && cardHideAt && SDL_GetTicks() > cardHideAt) { cardPanel->Hide(); cardHideAt = 0; }
  if (flash && flashHideAt && SDL_GetTicks() > flashHideAt) { flash->Hide(); flashHideAt = 0; }
}

// Marcador como el de ManagerCreadores_Final (MatchScreen._build_scoreboard): panel oscuro con borde dorado arriba al
// centro; escudo y nombre de cada club a los lados, el resultado grande en el medio y el reloj debajo.
namespace {
  const float panelX = 28, panelY = 1.5f, panelW = 44, panelH = 6.5f;
  const float centerX = panelW * 0.5f;
  const float nameGap = 4.5f; // del centro del panel al nombre de cada club
}

Gui2ScoreBoard::Gui2ScoreBoard(Gui2WindowManager *windowManager, Match *match) : Gui2View(windowManager, "scoreboard", panelX, panelY, panelW, panelH), match(match) {
  isOverlay = true; // por encima de la vista 2D del banco (BenchPanel), que se crea después
  x_percent = panelX;
  y_percent = panelY;
  width_percent = panelW;
  height_percent = panelH;

  const Vector3 text(244, 245, 247), gold(240, 205, 114), outline(10, 11, 15);

  goalCount[0] = 0;
  goalCount[1] = 0;
  content_yOffset = 0;
  leagueLogo = 0;
  tvLogo = 0;

  Gui2Image *bg = new Gui2Image(windowManager, "image_scoreboard_bg", 0, 0, panelW, panelH);
  bg->LoadImage("media/menu/scoreboard_bg.png");
  this->AddView(bg);
  bg->Show();

  float logoH = panelH - 1.5f;
  float logoW = logoH / windowManager->GetAspectRatio();
  for (int t = 0; t < 2; t++) {
    teamLogo[t] = new Gui2Image(windowManager, "game_scoreboard_team" + int_to_str(t + 1) + "logo", t == 0 ? 1.0f : panelW - 1.0f - logoW, 0.75f, logoW, logoH);
    this->AddView(teamLogo[t]);
    teamLogo[t]->LoadLogo(match->GetTeam(t)->GetTeamData()->GetLogoUrl(), 1.0f); // la barra no da para más alto
    teamLogo[t]->Show();

    teamNameCaption[t] = new Gui2Caption(windowManager, "game_scoreboard_team" + int_to_str(t + 1) + "name", 0, 1.9f, 12, 2.7f, match->GetTeam(t)->GetTeamData()->GetShortName());
    teamNameCaption[t]->SetColor(text);
    teamNameCaption[t]->SetOutlineColor(outline);
    float w = teamNameCaption[t]->GetTextWidthPercent();
    teamNameCaption[t]->SetPosition(t == 0 ? centerX - nameGap - w : centerX + nameGap, 1.9f);
    this->AddView(teamNameCaption[t]);
    teamNameCaption[t]->Show();
  }

  // un solo texto "1 - 0" centrado; goalCountCaption[1] queda sin usar
  goalCountCaption[0] = new Gui2Caption(windowManager, "game_scoreboard_score", 0, 0.3f, 8, 4.1f, "0 - 0");
  goalCountCaption[0]->SetColor(text);
  goalCountCaption[0]->SetOutlineColor(outline);
  this->AddView(goalCountCaption[0]);
  goalCountCaption[0]->Show();
  goalCountCaption[1] = 0;

  timeCaption = new Gui2Caption(windowManager, "game_scoreboard_timecaption", 0, 4.4f, 8, 1.8f, "0:00");
  timeCaption->SetColor(gold);
  timeCaption->SetOutlineColor(outline);
  this->AddView(timeCaption);
  timeCaption->Show();

  // la tanda: franja oscura debajo del marcador con 5 puntos por equipo (ocultos hasta que empieza)
  float dotH = 1.7f, dotW = dotH / windowManager->GetAspectRatio(), step = dotW * 1.45f, rowY = panelH + 0.55f;
  penStrip = new Gui2Image(windowManager, "game_scoreboard_penstrip", centerX - 6 * step - 1.2f, panelH, 12 * step + 2.4f, dotH + 1.1f);
  penStrip->LoadImage("media/menu/ui/footer.png");
  this->AddView(penStrip);
  for (int t = 0; t < 2; t++) for (int i = 0; i < 5; i++) {
    float x = t == 0 ? centerX - 1.0f - (5 - i) * step : centerX + 1.0f + i * step + (step - dotW);
    penDot[t][i] = new Gui2Image(windowManager, "game_scoreboard_pen" + int_to_str(t) + int_to_str(i), x, rowY, dotW, dotH);
    penDot[t][i]->LoadImage("media/menu/ui/pen_vacio.png");
    this->AddView(penDot[t][i]);
  }

  SetGoalCount(0, 0);
  SetTimeStr("0:00");

  this->Show();
  penStrip->Hide();
  for (int t = 0; t < 2; t++) for (int i = 0; i < 5; i++) penDot[t][i]->Hide();

  // cartel de tarjeta (oculto hasta la primera amonestación)
  float cardH = cardPanelH - 2, cardW = cardH * (240.0f / 340.0f) / windowManager->GetAspectRatio();
  float iconH = 6.5f, iconW = iconH * 0.7f / windowManager->GetAspectRatio();
  cardPanelW = cardW + 2.5f + 15.0f;
  cardPanel = new OverlayPanel(windowManager, "game_cardpanel", 1.5f, 1.5f, cardPanelW, cardPanelH);
  windowManager->GetRoot()->AddView(cardPanel);
  Gui2Image *cbg = new Gui2Image(windowManager, "game_cardpanel_bg", 0, 0, cardPanelW, cardPanelH);
  cbg->LoadImage("media/menu/scoreboard_bg.png");
  cardPanel->AddView(cbg);
  cbg->Show();
  cardImage = new SurfaceImage(windowManager, "game_cardpanel_card", 1, 1, cardW, cardH);
  cardPanel->AddView(cardImage);
  cardImage->Show();
  for (int c = 0; c < 2; c++) {
    cardColor[c] = new Gui2Image(windowManager, "game_cardpanel_icon" + int_to_str(c), cardW + 2.5f + 7.5f - iconW * 0.5f, 2.5f, iconW, iconH);
    cardColor[c]->LoadImage(c ? "media/menu/tarjeta_roja.png" : "media/menu/tarjeta_amarilla.png");
    cardPanel->AddView(cardColor[c]);
  }
  cardName = new Gui2Caption(windowManager, "game_cardpanel_name", cardW + 2.0f, 10.5f, 15.0f, 2.6f, "");
  cardName->SetColor(text);
  cardName->SetOutlineColor(outline);
  cardPanel->AddView(cardName);
  cardName->Show();
  cardText = new Gui2Caption(windowManager, "game_cardpanel_text", cardW + 2.0f, 14.0f, 15.0f, 2.2f, "");
  cardText->SetOutlineColor(outline);
  cardPanel->AddView(cardText);
  cardText->Show();
  cardPanel->Hide();
  cardHideAt = 0;

  // flash blanco de la foto (pantalla completa)
  flash = new OverlayPanel(windowManager, "game_flash", 0, 0, 100, 100);
  Gui2Image *white = new Gui2Image(windowManager, "game_flash_img", 0, 0, 100, 100);
  white->LoadImage("media/menu/flash.png");
  flash->AddView(white);
  white->Show();
  windowManager->GetRoot()->AddView(flash);
  flash->Hide();
  flashHideAt = 0;
}

Gui2ScoreBoard::~Gui2ScoreBoard() {
  cardPanel = 0; // lo borra el árbol de gui2
  flash = 0;
  // los hijos se borran con el árbol de gui2
}

void Gui2ScoreBoard::GetImages(std::vector < boost::intrusive_ptr<Image2D> > &target) {
  Gui2View::GetImages(target);
}

void Gui2ScoreBoard::Redraw() {
}

void Gui2ScoreBoard::SetTimeStr(const std::string &timeStr) {
  if (timeStr == this->timeStr) return;
  this->timeStr = timeStr;
  timeCaption->SetCaption(timeStr);
  timeCaption->SetPosition(centerX - timeCaption->GetTextWidthPercent() * 0.5f, 4.4f);
}

void Gui2ScoreBoard::SetShootout(const std::string &home, const std::string &away) {
  std::string key = home + "|" + away;
  if (key == penShown) return;
  penShown = key;
  bool on = !home.empty() || !away.empty();
  if (on) penStrip->Show(); else penStrip->Hide();
  const std::string *rec[2] = { &home, &away };
  int start = std::max(0, (int)std::max(home.size(), away.size()) - 1) / 5 * 5; // muerte súbita: del sexto en adelante
  for (int t = 0; t < 2; t++) for (int i = 0; i < 5; i++) {
    if (!on) { penDot[t][i]->Hide(); continue; }
    int k = start + i;
    penDot[t][i]->LoadImage(k < (int)rec[t]->size() ? ((*rec[t])[k] == 0x31 ? "media/menu/ui/pen_gol.png" : "media/menu/ui/pen_errado.png") : "media/menu/ui/pen_vacio.png");
    penDot[t][i]->Show();
  }
}

void Gui2ScoreBoard::SetGoalCount(int teamID, int goalCount) {
  this->goalCount[teamID] = goalCount;
  goalCountCaption[0]->SetCaption(int_to_str(this->goalCount[0]) + " - " + int_to_str(this->goalCount[1]));
  goalCountCaption[0]->SetPosition(centerX - goalCountCaption[0]->GetTextWidthPercent() * 0.5f, 0.3f);
}
