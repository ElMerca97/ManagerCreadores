// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "controllerselect.hpp"
#include "../lang.hpp"

#include "../main.hpp"

#include "mainmenu.hpp"

#include "startmatch/teamselect.hpp"

#include "pagefactory.hpp"
#include "uistyle.hpp"

using namespace blunted;

ControllerSelectPage::ControllerSelectPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {

  inGame = pageData.properties->GetBool("isInGame");

  // como el FIFA: cada control se mueve a la columna del equipo que maneja; al medio, la CPU
  UiStyle::Title(windowManager, this, "controllerselect_title", 8, 5, Tr("Elegir lado", "Choose side"));
  UiStyle::Text(windowManager, this, "controllerselect_help", 8, 92, 2.6, Tr("Izquierda / derecha: mover el control  ·  Enter: seguir  ·  Esc: volver", "Left / right: move controller  ·  Enter: continue  ·  Esc: back"), UiStyle::MUTED);
  UiStyle::Panel(windowManager, this, "controllerselect_panel", 8, 15, 84, 72);
  const std::string columns[3] = { Tr("Local", "Home"), "CPU", Tr("Visitante", "Away") };
  for (int c = 0; c < 3; c++) {
    Gui2Caption *caption = UiStyle::Text(windowManager, this, "caption_controllerselect_t" + int_to_str(c), 0, 18, 3.6, columns[c], c == 1 ? UiStyle::MUTED : UiStyle::GOLD);
    caption->SetPosition(25 + c * 25 - caption->GetTextWidthPercent() * 0.5f, 18);
  }
  for (int c = 0; c < 2; c++) UiStyle::Image(windowManager, this, "controllerselect_sep" + int_to_str(c), 37.5f + c * 25, 18, 0.25f, 66, "media/menu/ui/grey.png");

  this->SetFocus();

  const std::vector<IHIDevice*> &controllers = GetControllers();
  if (inGame) {
    sides = GetMenuTask()->GetControllerSetup();
    assert(sides.size() == controllers.size());
  }
  for (unsigned int i = 0; i < controllers.size(); i++) {
    SideSelection side;
    side.controllerID = i;
    if (inGame) {
      side.side = sides.at(i).side;
    } else {
      side.side = 0;
      if (i == 0 && controllers.size() < 2) side.side = -1; // autoselect 1st player == team 0 (side -1)
      else if (i == 1) side.side = -1; // if more than 1 controller, we're likely to have a gamepad on id > 0, so pick this one as auto p1 instead
    }
    side.controllerImage = new Gui2Image(windowManager, "image_controller" + int_to_str(i), 0, 0, 14, 10);
    this->AddView(side.controllerImage);
    if (controllers.at(i)->GetDeviceType() == e_HIDeviceType_Gamepad) {
      side.controllerImage->LoadImage("media/menu/controller/controller_small.png");
    } else {
      side.controllerImage->LoadImage("media/menu/controller/keyboard_small.png");
    }
    side.controllerImage->Show();
    if (!inGame) sides.push_back(side); else sides.at(i) = side;
    delay.push_back(0);
  }

  SetImagePositions();

  this->Show();
}

ControllerSelectPage::~ControllerSelectPage() {
}

void ControllerSelectPage::SetImagePositions() {
  for (unsigned int i = 0; i < sides.size(); i++) {
    int x = 43 + sides.at(i).side * 25;
    sides.at(i).controllerImage->SetPosition(x, 26 + i * 15);
  }
}

void ControllerSelectPage::Process() {
  Gui2View::Process();
}

void ControllerSelectPage::ProcessKeyboardEvent(KeyboardEvent *event) {
  HIDKeyboard *keyboard = static_cast<HIDKeyboard*>(GetControllers().at(0));
  if (event->GetKeyOnce(keyboard->GetFunctionMapping(e_ButtonFunction_Left))) {
    sides.at(0).side -= 1;
  }
  if (event->GetKeyOnce(keyboard->GetFunctionMapping(e_ButtonFunction_Right))) {
    sides.at(0).side += 1;
  }
  sides.at(0).side = clamp(sides.at(0).side, -1, 1);

  SetImagePositions();
}

void ControllerSelectPage::ProcessJoystickEvent(JoystickEvent *event) {
  const std::vector<IHIDevice*> &controllers = GetControllers();
  for (unsigned int i = 1; i < controllers.size(); i++) {
    if (delay.at(i) < EnvironmentManager::GetInstance().GetTime_ms() - 250) {
      HIDGamepad *gamepad = static_cast<HIDGamepad*>(controllers.at(i));
      if (gamepad->GetButtonValue(e_ButtonFunction_Left) > 0.5) {
        sides.at(i).side -= 1;
        delay.at(i) = EnvironmentManager::GetInstance().GetTime_ms();
      }
      if (gamepad->GetButtonValue(e_ButtonFunction_Right) > 0.5) {
        sides.at(i).side += 1;
        delay.at(i) = EnvironmentManager::GetInstance().GetTime_ms();
      }
      sides.at(i).side = clamp(sides.at(i).side, -1, 1);
    }
  }

  SetImagePositions();
}

void ControllerSelectPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsActivate()) {
    if (!inGame) {
      GetMenuTask()->SetControllerSetup(sides);

      CreatePage(e_PageID_TeamSelect);
      return;
    }
    Gui2Page::ProcessWindowingEvent(event);
  }
  if (event->IsEscape()) {
    if (inGame) {
      GetMenuTask()->SetControllerSetup(sides);
      GetGameTask()->GetMatch()->UpdateControllerSetup();
    }
    Gui2Page::ProcessWindowingEvent(event);
  }
}
