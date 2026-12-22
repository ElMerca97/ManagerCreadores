// Copyright 2019 Google LLC & Bastiaan Konings
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// written by bastiaan konings schuiling 2008 - 2014
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "guitask.hpp"

#include "managers/usereventmanager.hpp"
#include "managers/environmentmanager.hpp"

namespace blunted {

  Gui2Task::Gui2Task(boost::shared_ptr<Scene2D> scene2D, float aspectRatio, float margin) : scene2D(scene2D) {
    windowManager = new Gui2WindowManager(scene2D, aspectRatio, margin);
    for (int j = 0; j < _JOYSTICK_MAX; j++) {
      for (int i = 0; i < _JOYSTICK_MAXBUTTONS; i++) {
        prevButtonState[j][i] = false;
      }
    }
    for (int j = 0; j < _JOYSTICK_MAX; j++) {
      for (int i = 0; i < _JOYSTICK_MAXAXES; i++) {
        prevAxisState[j][i] = false;
      }
    }

    joyButtonActivate = 0; // A / cruz (mandos reconocidos: managers/usereventmanager.cpp)
    joyButtonEscape = 1;   // B / círculo
    activeJoystick = 0;

    keyboard = true;
  }

  Gui2Task::~Gui2Task() {
    windowManager->Exit();
    delete windowManager;
  }

  void Gui2Task::GetPhase() {
  }

  void Gui2Task::ProcessPhase() {
    windowManager->GetRoot()->SetRecursiveZPriority(0); // todo: this can probably be optimized (like, doing it every frame seems redundant?)
    //windowManager->GetRoot()->PrintTree(0);
    ProcessEvents();
    windowManager->Process();
  }

  void Gui2Task::PutPhase() {
  }

  void Gui2Task::ProcessEvents() {

    // todo: stop making objects every process(); this is terribly inefficient. find out if they are needed in the first place.

    if (!windowManager->GetFocus()) return;
    Gui2View *currentFocus = windowManager->GetFocus();

    // some buttons need to be sent through a windowing event (escape, enter, directional controls)
    // if a view accepts a keyboard/joystick event, don't send windowing event => *disabled, now uses focus check
    bool needsWindowingEvent = false;
    WindowingEvent *wEvent = new WindowingEvent();
    // segundo jugador en el mismo menú: sus teclas o su mando arman su propio evento (SetSecondFocus)
    Gui2View *second = windowManager->GetSecondFocus();
    int secondSource = windowManager->GetSecondSource();
    bool needsSecondEvent = false;
    WindowingEvent *wEvent2 = new WindowingEvent();
    bool keyboardSecond = second && secondSource == -1;
    WindowingEvent *keyEvent = keyboardSecond ? wEvent2 : wEvent;
    bool &keyNeeds = keyboardSecond ? needsSecondEvent : needsWindowingEvent;
    bool keyboardOn = keyboard || keyboardSecond;


    // keyboard events

    KeyboardEvent *event = new KeyboardEvent();
    bool needsKeyboardEvent = false;

    auto currentKeyState = UserEventManager::GetInstance().GetKeyboardState();

    for (auto keyState : currentKeyState) {
      auto pressedKey = keyState.first;

      // continuous
      event->SetKeyContinuous(pressedKey);
      //printf("key %i pressed\n", pressedKey);

      needsKeyboardEvent = true;

      // only when pressed first time
      if (prevKeyState.count(pressedKey) == 0) {
        event->SetKeyOnce(pressedKey);

        if (keyboardOn) {
          if (pressedKey == SDLK_RETURN) {
            keyEvent->SetActivate();
            keyNeeds = true;
          }
          else if (pressedKey == SDLK_ESCAPE) {
            keyEvent->SetEscape();
            keyNeeds = true;
          }
        }
      }

      // when pressed first time, or when held for longer than some threshold
      if (prevKeyState.count(pressedKey) == 0 || UserEventManager::GetInstance().GetLastKeyPressDiff_ms(pressedKey) > 250) {
        event->SetKeyRepeated(pressedKey);

        if (keyboardOn) {
          if (pressedKey == SDLK_UP) {
            keyEvent->SetDirection(Vector3(0, -1, 0));
            keyNeeds = true;
          } else if (pressedKey == SDLK_RIGHT) {
            keyEvent->SetDirection(Vector3(1, 0, 0));
            keyNeeds = true;
          } else if (pressedKey == SDLK_DOWN) {
            keyEvent->SetDirection(Vector3(0, 1, 0));
            keyNeeds = true;
          } else if (pressedKey == SDLK_LEFT) {
            keyEvent->SetDirection(Vector3(-1, 0, 0));
            keyNeeds = true;
          }
        }
      }
    }

    prevKeyState = currentKeyState;

    if (needsKeyboardEvent) {
      if (windowManager->GetFocus() == currentFocus) windowManager->GetFocus()->ProcessEvent(event);
    }
    delete event;


    // joystick events

    for (int j = 0; j < UserEventManager::GetInstance().GetJoystickCount(); j++) {

      float axes[_JOYSTICK_MAXAXES];
      bool stick = false;
      for (int i = 0; i < _JOYSTICK_MAXAXES; i++) {
        axes[i] = UserEventManager::GetInstance().GetJoystickAxis(j, i);
        if (fabs(axes[i]) > 0.2) {
          stick = true;
          prevAxisState[j][i] = true;
        } else {
          axes[i] = 0.0;
          if (prevAxisState[j][i] == true) stick = true; // report axis back-to-middle
          prevAxisState[j][i] = false;
        }
      }

      bool buttonChanged = false;
      for (int i = 0; i < _JOYSTICK_MAXBUTTONS; i++) {
        if (UserEventManager::GetInstance().GetJoyButtonState(j, i) != prevButtonState[j][i]) {
          buttonChanged = true;
          break;
        }
      }

      if (stick || buttonChanged) {

        JoystickEvent *event = new JoystickEvent();

        for (int i = 0; i < _JOYSTICK_MAXAXES; i++) {
          event->SetAxis(j, i, axes[i]);
        }

        // needs windowing event?
        Vector3 stick1Direction = Vector3(axes[0], axes[1], 0);
        bool padSecond = second && j == secondSource;
        bool menuPad = !padSecond && (j == GetActiveJoystickID() || GetActiveJoystickID() == -2); // -2: cualquier mando (en el partido, el del jugador 1 o el 2)
        WindowingEvent *padEvent = padSecond ? wEvent2 : wEvent;
        bool &padNeeds = padSecond ? needsSecondEvent : needsWindowingEvent;
        menuPad |= padSecond;
        // la palanca se maneja como una cruceta: un paso al inclinarla bien en su eje dominante y, si se mantiene, se
        // repite a los 400 ms y después cada 170. Antes mandaba la dirección en cada cuadro con sólo 0,2 de inclinación:
        // las pantallas sin demora propia saltaban varias opciones y las diagonales movían en dos ejes
        int dx = 0, dy = 0;
        float ax = stick1Direction.coords[0], ay = stick1Direction.coords[1];
        float keep = (stickDir[j][0] || stickDir[j][1]) ? 0.4f : 0.6f; // histéresis: no titila cerca del umbral
        if (std::max(fabs(ax), fabs(ay)) > keep) { if (fabs(ax) >= fabs(ay)) dx = ax > 0 ? 1 : -1; else dy = ay > 0 ? 1 : -1; }
        unsigned long now = EnvironmentManager::GetInstance().GetTime_ms();
        bool fire = false;
        if (dx != stickDir[j][0] || dy != stickDir[j][1]) {
          stickDir[j][0] = dx; stickDir[j][1] = dy;
          if (dx || dy) { fire = true; stickRepeat[j] = now + 400; }
        } else if ((dx || dy) && now >= stickRepeat[j]) { fire = true; stickRepeat[j] = now + 170; }
        if (menuPad && fire) {
          padEvent->SetDirection(Vector3(dx, dy, 0));
          padNeeds = true;
        }

        for (int i = 0; i < _JOYSTICK_MAXBUTTONS; i++) {
          bool pressed = UserEventManager::GetInstance().GetJoyButtonState(j, i);
          if (pressed && !prevButtonState[j][i]) {
            event->SetButton(j, i);
            if (menuPad && i == joyButtonActivate) {
              padEvent->SetActivate();
              padNeeds = true;
            }
            if (menuPad && i == joyButtonEscape) {
              padEvent->SetEscape();
              padNeeds = true;
            }
          }
          prevButtonState[j][i] = pressed;
        }

        if (windowManager->GetFocus() == currentFocus) windowManager->GetFocus()->ProcessEvent(event);
        delete event;
      }
    }

    if (needsWindowingEvent)
      if (windowManager->GetFocus() == currentFocus) windowManager->GetFocus()->ProcessEvent(wEvent);

    // el del segundo jugador: su foco pasa un momento a ser el principal, así las grillas y los botones que mueven el foco
    // (SetFocus) mueven el suyo; después vuelve el del primero
    if (needsSecondEvent && second && windowManager->GetSecondFocus() == second) {
      Gui2View *first = windowManager->GetFocus();
      windowManager->SwapFocusRaw(second);
      second->ProcessEvent(wEvent2);
      Gui2View *moved = windowManager->GetFocus();
      // si el menú se cerró (el segundo foco se apagó al salir), queda el foco que puso la página nueva
      if (windowManager->GetSecondFocus() == second) {
        windowManager->SwapFocusRaw(first);
        if (moved != second) windowManager->SetSecondFocus(moved, secondSource);
      }
    }

    delete wEvent;
    delete wEvent2;

  }

  void Gui2Task::SetEventJoyButtons(int activate, int escape) {
    this->joyButtonActivate = activate;
    this->joyButtonEscape = escape;
  }

}
