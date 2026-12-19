// Carta de jugador al estilo de ManagerCreadores_Final (scripts/ui/components/PlayerCard.gd):
// fondo por rareza (media/menu/cards, de tools/creadores/ui_final.ps1) y encima la media, la posición,
// el nombre y los 6 atributos de Final, calculados con las estadísticas de GF (PlayerData::GetStat).
#ifndef _HPP_MENU_WIDGETS_PLAYERCARD
#define _HPP_MENU_WIDGETS_PLAYERCARD

#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/image.hpp"

struct CardStats {
  int overall = 0;
  int attributes[6] = { 0, 0, 0, 0, 0, 0 }; // VEL TIR PAS REG DEF FIS
  std::string name, position; // POR DEF MED DEL
  std::string photo; // "" si no tiene
  bool diamond = false; // leyenda de la Liga (Torneo::LEGEND_MARK)
};

CardStats ReadCardStats(int playerDatabaseID);
struct SDL_Surface;
SDL_Surface *RenderCardSurface(int playerDatabaseID); // 480 x 680 RGBA, la libera quien la pide; 0 si no hay datos
extern const char *CARD_LABELS[6];
extern const std::vector<std::vector<const char*>> CARD_SOURCES; // estadísticas de GF de cada atributo

namespace blunted {

  // un botón: se enfoca y se pulsa como los demás; enfocada o marcada se rodea de dorado
  class PlayerCard : public Gui2Button {

    public:
      // alto en % de la pantalla; el ancho sale de la proporción de la carta (240x340)
      PlayerCard(Gui2WindowManager *windowManager, const std::string &name, float x_percent, float y_percent, float height_percent, int playerDatabaseID, int shirtNumber = 0);
      static float Width(Gui2WindowManager *windowManager, float height_percent);

      int GetPlayerID() const { return playerID; }
      void Refresh(); // vuelve a leer al jugador (el editor lo cambia)
      void SetPlayer(int playerDatabaseID) { playerID = playerDatabaseID; Refresh(); }
      virtual void Redraw();

    protected:
      void Build();
      Gui2Caption *Text(const std::string &text, float x, float y, float w, float size, const Vector3 &color, int align); // en unidades de la carta; align -1 izq, 0 centro, 1 der

      int playerID, shirtNumber, generation = 0;
      float cardW, cardH, pad;
      Gui2Image *background = 0, *photo = 0;
      std::vector<Gui2View*> parts;
  };

}

#endif
