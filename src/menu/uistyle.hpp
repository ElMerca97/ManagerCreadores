// Estilo común de los menús, tomando como referencia el FIFA: paneles oscuros, títulos dorados con una barrita debajo,
// textos de ayuda atenuados y barras de valoración (verde / dorado / rojo según el valor).
#ifndef _HPP_MENU_UISTYLE
#define _HPP_MENU_UISTYLE

#include "utils/gui2/windowmanager.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "utils/gui2/widgets/image.hpp"

namespace blunted { class Gui2Button; }

namespace UiStyle {

  // flechas o stick en una pantalla de cartas y botones sueltos: el foco pasa al más cercano en esa dirección
  void NavigateNearest(const std::vector<blunted::Gui2Button*> &nav, const blunted::Vector3 &direction);

  const blunted::Vector3 GOLD(212, 167, 58), MUTED(150, 172, 164), WHITE(244, 245, 247);

  // celular: la pantalla entera (apaisada y ancha) con letra y botones grandes para tocar
#ifdef __ANDROID__
  const bool MOBILE = true;
#else
  const bool MOBILE = false;
#endif

  blunted::Gui2Image *Image(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, float w, float h, const std::string &file);
  blunted::Gui2Image *Panel(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, float w, float h);
  blunted::Gui2Caption *Text(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, float h, const std::string &text, const blunted::Vector3 &color = WHITE);
  // texto centrado en cx; si no entra en maxW, la letra se achica
  blunted::Gui2Caption *Centered(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float cx, float y, float h, const std::string &text, float maxW, const blunted::Vector3 &color = WHITE);
  // mosaico del Central del FC: botón grande, rótulo dorado arriba a la izquierda; lo de adentro se agrega como hijo (coordenadas del mosaico)
  blunted::Gui2Button *Tile(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, float w, float h, const std::string &label);
  // la acción del mosaico, abajo a la izquierda y grande
  blunted::Gui2Caption *TileAction(blunted::Gui2WindowManager *wm, blunted::Gui2Button *tile, const std::string &text, float h = 3.2f);
  // escudo de alto h centrado en cx (file vacío o inexistente: nada)
  blunted::Gui2Image *CrestImage(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float cx, float y, float h, const std::string &file);
  // arriba de la pantalla (y <= 8) va en la barra de título de lado a lado, con el logo a la derecha
  blunted::Gui2Caption *Title(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, const std::string &text);
  // la interfaz ocupa el centro de la ventana: x y ancho (en % de la interfaz) de toda la ventana, para fondos y barras
  void ScreenSpan(blunted::Gui2WindowManager *wm, float &x, float &w);
  // barra de arriba de lado a lado (alto bandH), con el logo del juego a la derecha
  void Header(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float bandH, bool logo = true);
  // una imagen corrida "layer" capas hacia atrás (negativo: detrás del resto de la página)
  blunted::Gui2Image *Backdrop(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, float w, float h, const std::string &file, int layer);

  // barra de ayudas abajo de todo, con las teclas dibujadas: "Izquierda / derecha: cambiar  ·  Enter: confirmar  ·  Esc: volver"
  // (cada parte "tecla: acción"; las que no tienen tecla conocida van como texto). Devuelve la barra para mostrarla u ocultarla.
  blunted::Gui2View *Hints(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, const std::string &text);

  // de 0 a 5 estrellas, de a media, según la media (0-99) del equipo
  void Stars(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, float size, std::vector<blunted::Gui2Image*> &out);
  void SetStars(std::vector<blunted::Gui2Image*> &stars, int overall);

  // etiqueta, barra y número (0-99); Set la actualiza
  struct Rating {
    blunted::Gui2Image *fill[3];
    blunted::Gui2Caption *value;
    float w, h;
    void Set(int v);
  };
  Rating RatingBar(blunted::Gui2WindowManager *wm, blunted::Gui2View *parent, const std::string &name, float x, float y, float w, float h, const std::string &label);

}

#endif
