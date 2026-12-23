// Jugador en 3D para el editor (menu/editor.cpp): se dibuja en la escena 3D del menú, pegado a su cámara, girando de
// a poco para verle la cara y el perfil. El cuerpo se pone de pie como en el partido (HumanoidBase::PrepareFullbodyModel:
// pose base.anim -> straight.anim), con piel, peinado (y barba), color de pelo, camiseta y altura del jugador.
#ifndef _HPP_MENU_PLAYERPREVIEW
#define _HPP_MENU_PLAYERPREVIEW

#include <string>

#include "scene/objects/camera.hpp"
#include "scene/scene3d/node.hpp"

namespace Cara { struct Scan; }

namespace PlayerPreview {

  struct Look {
    int skin = 1;
    std::string hairstyle = "short01", haircolor = "black";
    std::string kit;      // textura de la camiseta (vacío: la plantilla gris)
    float height = 1.80f; // metros
    int eyes = 0, eyeColor = 0, nose = 0, lips = 0; // cara: tipos desde 0, como PlayerData::GetFace
    const Cara::Scan *scan = 0; // cara escaneada (Cara::FindScan): su textura y forma en vez de las de arriba
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0; // zona de la pantalla, en píxeles; los pies van abajo
  };

  // capturas guionadas (órdenes "girar" y "kit" de CREADORES_SCRIPT): ángulo fijo en grados (NAN: gira solo, 180: de
  // espaldas) y camiseta forzada (0: la del rol, 1 local, 2 visitante; se lee al abrir la ficha del jugador)
  extern float fixedSpinDeg;
  extern float closeUpMeters; // orden "acercar": alto visible alrededor de la cabeza, en metros (0: el cuerpo entero)
  extern int forcedKit;

  void Show(const Look &look); // hilo del menú: pedir o cambiar el jugador
  void Hide();
  bool IsVisible();

  // MenuScene, en su hilo: arma/actualiza el modelo y lo acomoda delante de la cámara
  bool Process(boost::intrusive_ptr<blunted::Camera> camera, boost::intrusive_ptr<blunted::Node> container); // true si hay un jugador a la vista
  void Destroy(boost::intrusive_ptr<blunted::Node> container); // ~MenuScene

}

#endif
