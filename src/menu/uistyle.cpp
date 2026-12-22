#include "uistyle.hpp"
#include "utils/gui2/widgets/button.hpp"

#include "base/utils.hpp"
#include "managers/environmentmanager.hpp"
#include "../main.hpp"
#include "base/math/bluntmath.hpp"

#include <algorithm>
#include <cctype>
#include <SDL2/SDL.h>
#include <cmath>
#include <boost/filesystem.hpp>

using namespace blunted;

namespace UiStyle {

  void NavigateNearest(const std::vector<Gui2Button*> &nav, const Vector3 &raw) {
    // el stick y la cruceta del mando mandan la dirección en cada cuadro mientras se mantienen: como la grilla
    // (Gui2Grid, 180 ms), un paso cada tanto y sólo con la palanca bien inclinada; si no, el foco volaba de punta a punta
    static unsigned long lastMove = 0;
    unsigned long now = EnvironmentManager::GetInstance().GetTime_ms();
    Vector3 d(fabs(raw.coords[0]) > 0.5f ? (raw.coords[0] > 0 ? 1 : -1) : 0, fabs(raw.coords[1]) > 0.5f ? (raw.coords[1] > 0 ? 1 : -1) : 0, 0);
    if ((d.coords[0] == 0 && d.coords[1] == 0) || now - lastMove < 180) return;
    lastMove = now;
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

  namespace {
    class Layered : public Gui2Image {
      public:
        Layered(Gui2WindowManager *wm, const std::string &name, float x, float y, float w, float h, int layer) : Gui2Image(wm, name, x, y, w, h), layer(layer) {}
        virtual void SetZPriority(int prio) { Gui2Image::SetZPriority(prio + layer); }
      protected:
        int layer;
    };
  }

  void ScreenSpan(Gui2WindowManager *wm, float &x, float &w) {
    int cw, ch, cbpp;
    GetScene2D()->GetContextSize(cw, ch, cbpp);
    w = std::max(100.0f, 100.0f * cw / (ch * wm->GetAspectRatio()));
    x = 50 - w * 0.5f;
  }

  Gui2Image *Backdrop(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float x, float y, float w, float h, const std::string &file, int layer) {
    Gui2Image *image = new Layered(wm, name, x, y, w, h, layer);
    parent->AddView(image);
    image->LoadImage(file);
    image->Show();
    return image;
  }

  // vidrio con un borde blanco fino (el de arriba, más claro), como los paneles del FC
  Gui2Image *Panel(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float x, float y, float w, float h) {
    Gui2Image *panel = Image(wm, parent, name, x, y, w, h, "media/menu/ui/panel.png");
    float t = 0.25f, tx = t / wm->GetAspectRatio();
    Image(wm, parent, name + "_edge", x, y, w, t, "media/menu/ui/line_hi.png");
    Image(wm, parent, name + "_edgeb", x, y + h - t, w, t, "media/menu/ui/line.png");
    Image(wm, parent, name + "_edgel", x, y, tx, h, "media/menu/ui/line.png");
    Image(wm, parent, name + "_edger", x + w - tx, y, tx, h, "media/menu/ui/line.png");
    return panel;
  }

  Gui2Caption *Text(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float x, float y, float h, const std::string &text, const Vector3 &color) {
    Gui2Caption *caption = new Gui2Caption(wm, name, x, y, 1, h, text);
    caption->SetColor(color);
    parent->AddView(caption);
    caption->Show();
    return caption;
  }

  Gui2Caption *Centered(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float cx, float y, float h, const std::string &text, float maxW, const Vector3 &color) {
    Gui2Caption *c = Text(wm, parent, name, 0, y, h, text, color);
    float tw = c->GetTextWidthPercent();
    if (tw > maxW) { c->SetSize(1, h * maxW / tw); c->Redraw(); tw = c->GetTextWidthPercent(); }
    c->SetPosition(cx - tw * 0.5f, y);
    return c;
  }

  Gui2Button *Tile(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float x, float y, float w, float h, const std::string &label) {
    Gui2Button *tile = new Gui2Button(wm, name, x, y, w, h, "");
    parent->AddView(tile);
    tile->Show();
    if (!label.empty()) Text(wm, tile, name + "_label", 1.2f, 1.1f, 2.0f, label, GOLD)->SetMaxWidth(w - 2.4f);
    return tile;
  }

  Gui2Caption *TileAction(Gui2WindowManager *wm, Gui2Button *tile, const std::string &text, float h) {
    float w, th;
    tile->GetSize(w, th);
    Gui2Caption *c = Text(wm, tile, tile->GetName() + "_action", 1.2f, th - h - 1.4f, h, text, WHITE);
    float tw = c->GetTextWidthPercent();
    if (tw > w - 2.4f) { c->SetSize(1, h * (w - 2.4f) / tw); c->Redraw(); c->SetPosition(1.2f, th - h - 1.4f); }
    return c;
  }

  Gui2Image *CrestImage(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float cx, float y, float h, const std::string &file) {
    float w = h / wm->GetAspectRatio();
    Gui2Image *img = new Gui2Image(wm, name, cx - w * 0.5f, y, w, h);
    parent->AddView(img);
    if (!file.empty() && boost::filesystem::exists(file)) img->LoadLogo(file, 1.0f);
    img->Show();
    return img;
  }

  void Header(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float bandH, bool logo) {
    float sx, sw;
    ScreenSpan(wm, sx, sw);
    Backdrop(wm, parent, name + "_band", sx, 0, sw, bandH, "media/menu/ui/header.png", -1);
    Backdrop(wm, parent, name + "_line", sx, bandH, sw, 0.25f, "media/menu/ui/line.png", -1);
    if (!logo) return;
    float lw = 13, lh = lw * wm->GetAspectRatio() * 220.0f / 900.0f;
    Image(wm, parent, name + "_logo", 100 - lw - 2.5f, (bandH - lh) * 0.5f, lw, lh, "media/menu/main/title02.png");
  }

  Gui2Caption *Title(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float x, float y, const std::string &text) {
    if (y <= 8) Header(wm, parent, name, y + 6.8f); // barra de título de lado a lado, como el FC
    Gui2Caption *caption = Text(wm, parent, name, x, y, 5, text, WHITE);
    Image(wm, parent, name + "_bar", x + 0.3f, y + 5.4f, 5, 0.6f, "media/menu/ui/gold.png");
    return caption;
  }

  Gui2View *Hints(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, const std::string &text) {
    const float barY = 93.2f, barH = 100 - barY, keyH = 3.6f, keyW = keyH * (200.0f / 64.0f) / wm->GetAspectRatio(), textH = 2.4f;
    // con un mando enchufado, Enter y Esc se muestran como sus botones (A, B); si no, las teclas. Se mira al armar la página
    const bool pad = SDL_NumJoysticks() > 0;
    float sx, sw;
    ScreenSpan(wm, sx, sw);
    Gui2View *bar = new Gui2View(wm, name, 0, barY, 100, barH);
    parent->AddView(bar);
    bar->Show();
    Backdrop(wm, bar, name + "_band", sx, 0, sw, barH, "media/menu/ui/footer.png", -1);
    // las partes van separadas por "·" (el punto del medio, en UTF-8)
    std::vector<std::string> parts;
    std::string rest = text;
    for (size_t p; (p = rest.find("\xC2\xB7")) != std::string::npos; rest = rest.substr(p + 2)) parts.push_back(rest.substr(0, p));
    parts.push_back(rest);
    auto trim = [](std::string v) { size_t a = v.find_first_not_of(" "), b = v.find_last_not_of(" "); return a == std::string::npos ? std::string() : v.substr(a, b - a + 1); };
    auto lower = [](std::string v) { for (char &c : v) c = tolower((unsigned char)c); return v; };
    float x = 3;
    int n = 0;
    for (std::string part : parts) {
      part = trim(part);
      if (part.empty()) continue;
      std::string id = name + "_" + int_to_str(n++), key, label = part;
      size_t colon = part.find(":");
      if (colon != std::string::npos) {
        std::string k = lower(part.substr(0, colon));
        if (k.find("flechas") != std::string::npos || k.find("arrows") != std::string::npos) key = "dir";
        else if (k.find("izquierda") != std::string::npos || k.find("left") != std::string::npos) key = "lr";
        else if (k.find("arriba") != std::string::npos || k.find("up") != std::string::npos) key = "ud";
        else if (k.find("enter") != std::string::npos) key = "enter";
        else if (k.find("esc") != std::string::npos) key = "esc";
        if (!key.empty()) label = trim(part.substr(colon + 1));
      }
      if (!key.empty()) {
        bool button = pad && (key == "enter" || key == "esc");
        float w = button ? keyH / wm->GetAspectRatio() : keyW; // el botón del mando es redondo
        Image(wm, bar, id + "_k", x, (barH - keyH) * 0.5f, w, keyH, "media/menu/ui/key_" + key + (button ? "_pad" : "") + ".png");
        x += w + 0.7f;
      }
      Gui2Caption *c = Text(wm, bar, id, x, (barH - textH) * 0.5f, textH, label, WHITE);
      x += c->GetTextWidthPercent() + 2.6f;
    }
    return bar;
  }

  void Stars(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float x, float y, float size, std::vector<Gui2Image*> &out) {
    float w = size / wm->GetAspectRatio();
    for (int i = 0; i < 5; i++) out.push_back(Image(wm, parent, name + int_to_str(i), x + i * w * 1.05f, y, w, size, "media/menu/ui/star_off.png"));
  }

  void SetStars(std::vector<Gui2Image*> &stars, int overall) {
    int halves = overall <= 0 ? 0 : clamp((int)std::lround((overall - 60) / 2.5f), 1, 10); // 60 -> media estrella, 85 -> cinco; 0 (sin equipo): ninguna
    for (int i = 0; i < (int)stars.size(); i++) stars[i]->LoadImage(halves >= 2 * (i + 1) ? "media/menu/ui/star_on.png" : halves == 2 * i + 1 ? "media/menu/ui/star_half.png" : "media/menu/ui/star_off.png");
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
