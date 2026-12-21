#include "choice.hpp"
#include "button.hpp"

#include "../windowmanager.hpp"

namespace blunted {

  Gui2Choice::Gui2Choice(Gui2WindowManager *windowManager, const std::string &name, float x_percent, float y_percent, float width_percent, float height_percent, const std::string &label) : Gui2View(windowManager, name, x_percent, y_percent, width_percent, height_percent), index(0) {
    isSelectable = true;
    fadeOutTime_ms = 200;
    fadeOut_ms = fadeOutTime_ms;

    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
    image = windowManager->CreateImage2D(name, w, h, true);

    float textH = height_percent - 0.6f;
    valueX = label.empty() ? 0.0f : width_percent * 0.45f;
    labelCaption = new Gui2Caption(windowManager, name + "_label", 1.2f, 0.3f, 1, textH, label.empty() ? " " : label);
    valueCaption = new Gui2Caption(windowManager, name + "_value", 0, 0.3f, 1, textH, " ");
    Gui2Caption *captions[2] = { labelCaption, valueCaption };
    for (int i = 0; i < 2; i++) {
      this->AddView(captions[i]);
      captions[i]->Show();
    }
    if (label.empty()) labelCaption->Hide();

    Redraw();
  }

  Gui2Choice::~Gui2Choice() {
  }

  void Gui2Choice::GetImages(std::vector < boost::intrusive_ptr<Image2D> > &target) {
    target.push_back(image);
    Gui2View::GetImages(target);
  }

  void Gui2Choice::Process() {
    if (fadeOut_ms <= fadeOutTime_ms) {
      fadeOut_ms += windowManager->GetTimeStep_ms();
      if (!IsFocussed()) Redraw();
    }
    Gui2View::Process();
  }

  void Gui2Choice::SetIndex(int newIndex) {
    if (options.empty()) return;
    index = clamp(newIndex, 0, (int)options.size() - 1);
    valueCaption->SetCaption(options[index]);
    Layout();
  }

  void Gui2Choice::Layout() {
    // valor centrado entre las flechas
    float left = valueX + ArrowWidth(), right = width_percent - ArrowWidth();
    valueCaption->SetMaxWidth(std::max(1.0f, right - left - 0.4f)); // que no pise las flechas ni salga del recuadro
    if (valueX > 0) labelCaption->SetMaxWidth(std::max(1.0f, valueX - 1.6f));
    valueCaption->SetPosition(std::max(left, (left + right - valueCaption->GetTextWidthPercent()) * 0.5f), 0.3f);
    valueCaption->UpdateImagePosition();
  }

  void Gui2Choice::Redraw() {
    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);

    // mismo estilo que Gui2Button, pero el relleno queda oscuro: el dorado va en el borde, las flechas y el valor
    const Vector3 surface(29, 33, 44), border(42, 47, 60), white(235, 235, 235), muted(120, 126, 140);
    Vector3 gold = windowManager->GetStyle()->GetColor(e_DecorationType_Bright2);
    float bias = IsFocussed() ? 0.0f : std::min(fadeOut_ms / (float)fadeOutTime_ms, 1.0f);
    Vector3 accent = gold * (1 - bias) + muted * bias;
    DrawMenuTile(image, w, h, 1 - bias, gold); // como los botones y las pestañas del inicio

    // flechas: triángulos hechos de columnas de 1 px (la fuente no tiene unas que se vean bien); apagadas en el extremo
    int box = int(w * ArrowWidth() / width_percent), half = std::max(2, h / 4), tip = half;
    int leftX = int(w * valueX / width_percent) + (box - tip) / 2, rightX = w - box + (box - tip) / 2;
    Vector3 leftColor = index > 0 ? accent : border, rightColor = index < (int)options.size() - 1 ? accent : border;
    for (int c = 0; c < tip; c++) {
      int hh = std::max(1, half * (c + 1) / tip);
      image->DrawRectangle(leftX + c, h / 2 - hh, 1, hh * 2, leftColor, 255);
      image->DrawRectangle(rightX + tip - 1 - c, h / 2 - hh, 1, hh * 2, rightColor, 255);
    }
    image->OnChange();

    labelCaption->SetColor(white);
    valueCaption->SetColor(bias < 0.5f ? gold : white);
  }

  void Gui2Choice::ProcessWindowingEvent(WindowingEvent *event) {
    float dx = event->GetDirection().coords[0];
    int step = 0;
    if (dx < -0.5f) step = -1;
    else if (dx > 0.5f) step = 1;
    else if (event->IsActivate()) step = index + 1 < (int)options.size() ? 1 : -index; // Enter: siguiente, y vuelve al principio
    if (step == 0 || options.empty()) { event->Ignore(); return; }
    int next = clamp(index + step, 0, (int)options.size() - 1);
    if (next == index) return; // en el borde: se queda, sin pasarle el evento a la grilla
    SetIndex(next);
    Redraw();
    sig_OnChange(this);
  }

}
