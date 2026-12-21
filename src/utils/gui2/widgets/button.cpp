// written by bastiaan konings schuiling 2008 - 2014
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "button.hpp"

#include "SDL2/SDL2_rotozoom.h"

namespace blunted {

  Gui2Button::Gui2Button(Gui2WindowManager *windowManager, const std::string &name, float x_percent, float y_percent, float width_percent, float height_percent, const std::string &caption) : Gui2View(windowManager, name, x_percent, y_percent, width_percent, height_percent) {

    isSelectable = true;

    color = windowManager->GetStyle()->GetColor(e_DecorationType_Bright1);

    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
    image = windowManager->CreateImage2D(name, w, h, true);

    captionView = new Gui2Caption(windowManager, name + "caption", 1.2, 0.3, width_percent, height_percent - 0.6, caption);
    captionView->SetMaxWidth(width_percent - 2.4f); // que el texto no se salga del botón
    this->AddView(captionView);
    captionView->Show();

    fadeOutTime_ms = 200;
    fadeOut_ms = fadeOutTime_ms;

    toggleable = false;
    toggled = false;
    active = true;

    Redraw();
  }

  Gui2Button::~Gui2Button() {
  }

  void Gui2Button::GetImages(std::vector < boost::intrusive_ptr<Image2D> > &target) {
    target.push_back(image);
    Gui2View::GetImages(target);
  }

  void Gui2Button::Process() {
    //printf("gui2button %s :: processing\n", name.c_str());
    if (fadeOut_ms <= fadeOutTime_ms) {
      fadeOut_ms += windowManager->GetTimeStep_ms();
      if (!IsFocussed() && fadeOut_ms <= fadeOutTime_ms) { // cool fadeout effect!
        Redraw();
      }
    }

    Gui2View::Process();
  }

  void Gui2Button::SetColor(const Vector3 &color) {
    this->color = color;
    captionView->SetColor(color);
    Redraw();
  }

  void Gui2Button::Redraw() {
    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
    float x_ratio = w / width_percent; // 1% width
    float y_ratio = h / height_percent; // 1% width
    int x_margin = int(round(x_ratio * 0.5));
    int y_margin = int(round(y_ratio * 0.5));

    // estilo del inicio: azul oscuro; enfocado, más claro con borde y letra dorados
    Vector3 gold = windowManager->GetStyle()->GetColor(e_DecorationType_Bright2);
    float bias = IsFocussed() ? 0.0f : std::min(fadeOut_ms / (float)fadeOutTime_ms, 1.0f);
    DrawMenuTile(image, w, h, 1 - bias, gold, toggleable && toggled);
    captionView->SetColor(!active ? windowManager->GetStyle()->GetColor(e_DecorationType_Dark2) : (bias < 0.5f && !(toggleable && toggled) ? gold : color)); // sobre el dorado, letra clara
    captionView->SetOutlineColor(windowManager->GetStyle()->GetColor(e_DecorationType_Dark1));

    image->OnChange();
  }

  // vidrio verde, como los menús del FC (tools/creadores/menu_fifa.ps1): más claro arriba, borde blanco tenue; con el foco, más luz y borde dorado
  void DrawMenuTile(boost::intrusive_ptr<Image2D> image, int w, int h, float lit, const Vector3 &gold, bool toggled) {
    const Vector3 restTop(40, 88, 76), restBottom(8, 32, 27), litTop(70, 150, 126), litBottom(18, 64, 52), toggledTop(96, 76, 26), toggledBottom(46, 36, 12);
    // elegido y con el foco: sigue dorado (más claro), así lo que se eligió se distingue aunque el cursor esté encima
    const Vector3 toggledLitTop(150, 118, 40), toggledLitBottom(70, 55, 18);
    Vector3 top = toggled ? toggledTop * (1 - lit) + toggledLitTop * lit : restTop * (1 - lit) + litTop * lit;
    Vector3 bottom = toggled ? toggledBottom * (1 - lit) + toggledLitBottom * lit : restBottom * (1 - lit) + litBottom * lit;
    int alpha = int(200 + 30 * lit);
    for (int y = 0; y < h; y++) {
      float u = h > 1 ? y / (float)(h - 1) : 0;
      image->DrawRectangle(0, y, w, 1, top * (1 - u) + bottom * u, alpha);
    }
    int b = lit > 0.5f ? std::max(2, std::min(4, h / 14)) : 1;
    bool strong = lit > 0.5f || toggled;
    Vector3 edge = lit > 0.5f ? gold : (toggled ? gold * 0.7f : Vector3(150, 205, 190));
    int edgeAlpha = strong ? 255 : 120;
    image->DrawRectangle(0, 0, w, b, edge, edgeAlpha);
    image->DrawRectangle(0, h - b, w, b, edge, edgeAlpha);
    image->DrawRectangle(0, 0, b, h, edge, edgeAlpha);
    image->DrawRectangle(w - b, 0, b, h, edge, edgeAlpha);
    if (!strong && h > 6) image->DrawRectangle(b, b, w - 2 * b, 1, Vector3(220, 255, 240), 70); // el brillo del vidrio, arriba
  }

  void Gui2Button::ProcessWindowingEvent(WindowingEvent *event) {
    if (event->IsActivate() && active) {
      if (toggleable) {
        if (toggled) { toggled = false; } else { toggled = true; }
        Redraw();
      }
      sig_OnClick(this);
    } else {
      event->Ignore();
    }
  }

  void Gui2Button::OnGainFocus() {
    Redraw();
    sig_OnGainFocus(this);
  }

  void Gui2Button::OnLoseFocus() {
    fadeOut_ms = 0;
    sig_OnLoseFocus(this);
  }

}
