#ifndef _HPP_GUI2_VIEW_CHOICE
#define _HPP_GUI2_VIEW_CHOICE

#include "../view.hpp"
#include "../windowmanager.hpp"
#include "caption.hpp"

namespace blunted {

  // Selector "etiqueta   <  VALOR  >": izquierda/derecha (o Enter) cambia de opción, el valor va centrado entre las flechas.
  class Gui2Choice : public Gui2View {

    public:
      Gui2Choice(Gui2WindowManager *windowManager, const std::string &name, float x_percent, float y_percent, float width_percent, float height_percent, const std::string &label);
      virtual ~Gui2Choice();

      virtual void GetImages(std::vector < boost::intrusive_ptr<Image2D> > &target);
      virtual void Process();
      virtual void Redraw();
      virtual void ProcessWindowingEvent(WindowingEvent *event);
      virtual void OnGainFocus() { Redraw(); }
      virtual void OnLoseFocus() { fadeOut_ms = 0; }

      void AddOption(const std::string &caption) { options.push_back(caption); if (options.size() == 1) SetIndex(0); }
      void SetIndex(int newIndex);
      int GetIndex() const { return index; }
      int GetCount() const { return options.size(); }
      void ClearOptions() { options.clear(); index = 0; }

      boost::signals2::signal<void(Gui2Choice*)> sig_OnChange;

    protected:
      void Layout();
      float ArrowWidth() const { return height_percent / windowManager->GetAspectRatio(); } // flecha en un cuadrado del alto del widget

      boost::intrusive_ptr<Image2D> image;
      Gui2Caption *labelCaption, *valueCaption;
      std::vector<std::string> options;
      int index;
      float valueX; // donde empieza la zona "< valor >" (porcentaje dentro del widget)
      int fadeOut_ms, fadeOutTime_ms;

  };

}

#endif
