#include "uistyle.hpp"
#include "utils/gui2/widgets/button.hpp"

#include "base/utils.hpp"
#include "base/math/bluntmath.hpp"

#include <algorithm>

using namespace blunted;

namespace UiStyle {

  void NavigateNearest(const std::vector<Gui2Button*> &nav, const Vector3 &d) {
    auto center = [](Gui2View *v, float &x, float &y) { float w, h; v->GetPosition(x, y); v->GetSize(w, h); x += w / 2; y += h / 2; };
    int current = -1;
    for (size_t i = 0; i < nav.size(); i++) if (nav[i]->IsFocussed()) current = i;
    if (current < 0) { if (!nav.empty()) nav[0]->SetFocus(); return; }
    float cx, cy, best = 1e9;
    center(nav[current], cx, cy);
    int target = -1;
    for (size_t i = 0; i < nav.size(); i++) {
      if ((int)i == current || !nav[i]->IsVisible()) continue;
      float x, y;
      center(nav[i], x, y);
      // en porcentaje de 5:4: el ancho vale 1.25 veces el alto
      float dx = (x - cx) * 1.25f, dy = y - cy;
      float along = dx * d.coords[0] + dy * d.coords[1], across = fabs(dx * d.coords[1] - dy * d.coords[0]);
      if (along < 1) continue;
      if (along + across * 2 < best) { best = along + across * 2; target = i; }
    }
    if (target >= 0) nav[target]->SetFocus();
  }

  Gui2Image *Image(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float x, float y, float w, float h, const std::string &file) {
    Gui2Image *image = new Gui2Image(wm, name, x, y, w, h);
    image->LoadImage(file);
    parent->AddView(image);
    image->Show();
    return image;
  }

  Gui2Image *Panel(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float x, float y, float w, float h) {
    Gui2Image *panel = Image(wm, parent, name, x, y, w, h, "media/menu/ui/panel.png");
    Image(wm, parent, name + "_edge", x, y, w, 0.5f, "media/menu/ui/gold.png"); // filete dorado arriba, como las pestañas del FIFA
    return panel;
  }

  Gui2Caption *Text(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float x, float y, float h, const std::string &text, const Vector3 &color) {
    Gui2Caption *caption = new Gui2Caption(wm, name, x, y, 1, h, text);
    caption->SetColor(color);
    parent->AddView(caption);
    caption->Show();
    return caption;
  }

  Gui2Caption *Title(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float x, float y, const std::string &text) {
    Gui2Caption *caption = Text(wm, parent, name, x, y, 5, text, WHITE);
    Image(wm, parent, name + "_bar", x + 0.3f, y + 5.4f, 5, 0.6f, "media/menu/ui/gold.png");
    return caption;
  }

  Rating RatingBar(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float x, float y, float w, float h, const std::string &label) {
    Rating r;
    float labelW = w * 0.22f, numberW = w * 0.14f;
    r.w = w - labelW - numberW;
    r.h = h * 0.45f;
    Text(wm, parent, name + "_l", x, y, h, label, MUTED);
    float barY = y + (h - r.h) * 0.5f;
    Image(wm, parent, name + "_back", x + labelW, barY, r.w, r.h, "media/menu/ui/grey.png");
    const char *colors[3] = { "red", "gold", "green" };
    for (int i = 0; i < 3; i++) r.fill[i] = Image(wm, parent, name + "_fill" + int_to_str(i), x + labelW, barY, r.w, r.h, std::string("media/menu/ui/") + colors[i] + ".png");
    r.value = Text(wm, parent, name + "_v", x + labelW + r.w + numberW * 0.2f, y, h, "", WHITE);
    return r;
  }

  void Rating::Set(int v) {
    v = clamp(v, 0, 99);
    int tier = v >= 75 ? 2 : v >= 60 ? 1 : 0;
    for (int i = 0; i < 3; i++) {
      if (i == tier) { fill[i]->SetSize(std::max(0.2f, w * v / 99.0f), h); fill[i]->Show(); } else fill[i]->Hide();
    }
    value->SetCaption(int_to_str(v));
  }

}
