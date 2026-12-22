// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "cameramenu.hpp"
#include "../lang.hpp"
#include "uistyle.hpp"

#include "../main.hpp"

#include "utils/gui2/widgets/caption.hpp"
#include "managers/usereventmanager.hpp"

using namespace blunted;

namespace {
  // pulsa por el usuario la tecla F1..F10 de esa cámara: la lee Match::UpdateIngameCamera, que corre aun en pausa
  void PickCamera(int mode) {
    UserEventManager::GetInstance().SetKeyboardState(SDLK_F1 + mode, true);
  }
}

// Las cámaras FC y PES, una por botón (las mismas que F1..F10 durante el partido).
CameraPage::CameraPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  sliderZoom = sliderHeight = sliderFOV = sliderAngleFactor = 0;

  // como la pausa: panel con el título dorado centrado
  UiStyle::Panel(windowManager, this, "camera_panel", 28, 10, 44, 80);
  UiStyle::Centered(windowManager, this, "caption_camera", 50, 13, 5, Tr("Cámara", "Camera"), 40, UiStyle::GOLD);

  const char *names[10][2] = { { "FC Tele retransmisión", "FC Tele Broadcast" }, { "FC Cooperativa", "FC Co-op" }, { "FC Dinámica", "FC Dynamic" },
                               { "FC De fondo a fondo", "FC End to End" }, { "FC Pro (jugador)", "FC Pro" },
                               { "PES Ancha", "PES Wide" }, { "PES Larga", "PES Long" }, { "PES Dinámica ancha", "PES Dynamic Wide" },
                               { "PES Vista de aficionado", "PES Fan View" }, { "PES TV en directo", "PES Live Broadcast" } };
  Gui2Grid *grid = new Gui2Grid(windowManager, "camgrid", 30, 21, 40, 56);
  Gui2Button *first = 0;
  for (int i = 0; i < 10; i++) {
    Gui2Button *button = new Gui2Button(windowManager, "button_cam" + int_to_str(i), 0, 0, 40, 4.2, "F" + int_to_str(i + 1) + "   " + Tr(names[i][0], names[i][1]));
    button->sig_OnClick.connect(boost::bind(&PickCamera, i));
    grid->AddView(button, i, 0);
    if (!first) first = button;
  }
  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();

  UiStyle::Centered(windowManager, this, "caption_camera_hint", 50, 82, 2.3f, Tr("+ / -  o rueda: zoom   ·   Retroceso: restablecer", "+ / -  or wheel: zoom   ·   Backspace: reset"), 40, UiStyle::MUTED);

  first->SetFocus();

  this->Show();
}

CameraPage::~CameraPage() {
}

void CameraPage::OnClose() {
}

void CameraPage::UpdateCamera() {
}
