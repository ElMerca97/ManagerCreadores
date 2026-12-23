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

bool creadoresCameraPage = false; // la lee la cámara del partido: el zoom sólo se cambia con esta página abierta
extern int creadoresMouseWheel, creadoresPadCameraReset; // managers/usereventmanager.cpp

namespace {
  void Zoom(int steps) { creadoresMouseWheel += steps; }
  void ResetZoom() { creadoresPadCameraReset++; }
  // pulsa por el usuario la tecla F1..F10 de esa cámara: la lee Match::UpdateIngameCamera, que corre aun en pausa
  void PickCamera(int mode) {
    UserEventManager::GetInstance().SetKeyboardState(SDLK_F1 + mode, true);
  }
}

// Las cámaras FC y PES, una por botón (las mismas que F1..F10 durante el partido).
CameraPage::CameraPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  sliderZoom = sliderHeight = sliderFOV = sliderAngleFactor = 0;
  creadoresCameraPage = true;

  // como la pausa: panel con el título dorado centrado
  UiStyle::Panel(windowManager, this, "camera_panel", 28, 10, 44, 80);
  UiStyle::Centered(windowManager, this, "caption_camera", 50, 13, 5, Tr("Cámara", "Camera"), 40, UiStyle::GOLD);

  const char *names[10][2] = { { "FC Tele retransmisión", "FC Tele Broadcast" }, { "FC Cooperativa", "FC Co-op" }, { "FC Dinámica", "FC Dynamic" },
                               { "FC De fondo a fondo", "FC End to End" }, { "FC Pro (jugador)", "FC Pro" },
                               { "PES Ancha", "PES Wide" }, { "PES Larga", "PES Long" }, { "PES Dinámica ancha", "PES Dynamic Wide" },
                               { "PES Vista de aficionado", "PES Fan View" }, { "PES TV en directo", "PES Live Broadcast" } };
  Gui2Grid *grid = new Gui2Grid(windowManager, "camgrid", 30, 20, 40, 61);
  Gui2Button *first = 0;
  for (int i = 0; i < 10; i++) {
    Gui2Button *button = new Gui2Button(windowManager, "button_cam" + int_to_str(i), 0, 0, 40, 4.2, "F" + int_to_str(i + 1) + "   " + Tr(names[i][0], names[i][1]));
    button->sig_OnClick.connect(boost::bind(&PickCamera, i));
    grid->AddView(button, i, 0);
    if (!first) first = button;
  }
  const char *zoom[3][2] = { { "Acercar (+)", "Zoom in (+)" }, { "Alejar (-)", "Zoom out (-)" }, { "Restablecer zoom", "Reset zoom" } };
  for (int i = 0; i < 3; i++) {
    Gui2Button *button = new Gui2Button(windowManager, "button_camzoom" + int_to_str(i), 0, 0, 40, 4.2, Tr(zoom[i][0], zoom[i][1]));
    if (i < 2) button->sig_OnClick.connect(boost::bind(&Zoom, i == 0 ? 1 : -1));
    else button->sig_OnClick.connect(boost::bind(&ResetZoom));
    grid->AddView(button, 10 + i, 0);
  }
  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();

  UiStyle::Centered(windowManager, this, "caption_camera_hint", 50, 82, 2.3f, Tr("Zoom: + / -, rueda o stick derecho   ·   Cámara Pro: R3 o V cambia la vista (espalda, pelota, primera persona)", "Zoom: + / -, wheel or right stick   ·   Pro camera: R3 or V switches view (back, ball, first person)"), 40, UiStyle::MUTED);

  first->SetFocus();

  this->Show();
}

CameraPage::~CameraPage() {
  creadoresCameraPage = false;
}

void CameraPage::OnClose() {
}

void CameraPage::UpdateCamera() {
}
