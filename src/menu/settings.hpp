// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#ifndef _HPP_MENU_SETTINGS
#define _HPP_MENU_SETTINGS

#include "utils/gui2/windowmanager.hpp"

#include "utils/gui2/page.hpp"
#include "utils/gui2/widgets/root.hpp"
#include "utils/gui2/widgets/image.hpp"
#include "utils/gui2/widgets/button.hpp"
#include "utils/gui2/widgets/slider.hpp"
#include "utils/gui2/widgets/grid.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "utils/gui2/widgets/capturekey.hpp"
#include "utils/gui2/widgets/pulldown.hpp"
#include "music.hpp"
#include "utils/gui2/widgets/choice.hpp"

#include "../hid/ihidevice.hpp"
#include "SDL2/SDL_keycode.h"

using namespace blunted;

class SettingsPage : public Gui2Page {

  public:
    SettingsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~SettingsPage();

    void GoGameplay();
    void GoController();
    void GoGraphics();
    void GoAudio();
    void GoLanguage();

  protected:

};

class GameplayPage : public Gui2Page {

  public:
    GameplayPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~GameplayPage();

    virtual void Exit();

  protected:
    Gui2Slider *slider_ShortPass_AutoDirection;
    Gui2Slider *slider_ShortPass_AutoPower;
    Gui2Slider *slider_ThroughPass_AutoDirection;
    Gui2Slider *slider_ThroughPass_AutoPower;
    Gui2Slider *slider_HighPass_AutoDirection;
    Gui2Slider *slider_HighPass_AutoPower;
    Gui2Slider *slider_Shot_AutoDirection;

    Gui2Slider *slider_Agility;
    Gui2Slider *slider_Acceleration;
    Gui2Slider *slider_Quantization;
};

class ControllerPage : public Gui2Page {

  public:
    ControllerPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~ControllerPage();

    void GoKeyboard();
    void GoGamepads();
    void GoList();

  protected:

};

// todas las acciones y combinaciones (habilidades, tiros especiales, ayudas), con la tecla configurada y el botón del mando
class ControlsListPage : public Gui2Page {

  public:
    ControlsListPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);

};

class KeyboardPage : public Gui2Page {

  public:
    KeyboardPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~KeyboardPage();

    void OnClose();

    void SetDefaults();
    void SetKey(int buttonID, const std::string &name);
    void SetKeyDone(int buttonID);

  protected:
    SDL_Keycode keyIDs[18];
    Gui2Button *keyButtons[18];

    Gui2Image *bg;
    Gui2Caption *pressKeyCaption;
    Gui2CaptureKey *captureKey;

};

class GamepadsPage : public Gui2Page {

  public:
    GamepadsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~GamepadsPage();

    void GoGamepadSetup(int controllerID);

  protected:

};

class GamepadSetupPage : public Gui2Page {

  public:
    GamepadSetupPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~GamepadSetupPage();

    void GoGamepadCalibrationPage(int controllerID);
    void GoGamepadMappingPage(int controllerID);
    void GoGamepadFunctionPage(int controllerID);

  protected:

};

class GamepadCalibrationPage : public Gui2Page {

  public:
    GamepadCalibrationPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~GamepadCalibrationPage();

    virtual void Process();
    virtual void ProcessWindowingEvent(WindowingEvent *event) { event->Accept(); }
    virtual void ProcessKeyboardEvent(KeyboardEvent *event);

  protected:
    virtual void SaveCalibration();

    int controllerID;

    float min[_JOYSTICK_MAXAXES];
    float max[_JOYSTICK_MAXAXES];

    Gui2Image *bg;
    Gui2Caption *captionExplanation[3];

};

class GamepadMappingPage : public Gui2Page {

  public:
    GamepadMappingPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~GamepadMappingPage();

    void OnClose();

    void SetGpbutton(int buttonID, const std::string &name);
    void SetGpbuttonDone(int buttonID);

  protected:
    int controllerID;

    signed int gpbuttonIDs[e_ControllerButton_Size];
    Gui2Button *gpbuttonButtons[e_ControllerButton_Size]; // lol

    Gui2Image *bg;
    Gui2Caption *pressGpbuttonCaption;
    Gui2CaptureJoy *captureGpbutton;

};

class GamepadFunctionPage : public Gui2Page {

  public:
    GamepadFunctionPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~GamepadFunctionPage();

    void OnClose();

    void SelectGpbutton(Gui2Button *button, Gui2Grid *grid, e_ControllerButton controllerButtonIDs[]);
    void SetDefaults();

  protected:
    int controllerID;

    e_ControllerButton modifierIDs[4];
    e_ControllerButton onTheBallIDs[4];
    e_ControllerButton offTheBallIDs[4];
    Gui2Button *modifierButtons[4];
    Gui2Button *onTheBallButtons[4];
    Gui2Button *offTheBallButtons[4];

};


struct Resolution {
  int x;
  int y;
  int bpp;
  bool fullscreen;
};

class GraphicsPage : public Gui2Page {

  public:
    GraphicsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~GraphicsPage();

    virtual void Process();

  protected:
    // todo se aplica al momento (ApplyVideo); la página se rehace en Process cuando cambia qué filas hay
    void OnResolution(Gui2Pulldown *pulldown);
    void OnMode(Gui2Choice *choice);
    void OnQuality(Gui2Pulldown *pulldown);
    void OnDetail(Gui2Choice *choice, int detail);
    void ApplyVideo();
    void Rebuild(int focusRow) { rebuildFocus = focusRow; }
    static std::string QualityName(int quality);

    std::vector<Resolution> resolutions;
    int rebuildFocus; // -1: nada pendiente
};

class AudioPage : public Gui2Page {

  public:
    AudioPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~AudioPage();

    virtual void Exit();

  protected:
    void OnVolume(Gui2Slider *slider, const std::string &key);
    void OnMusic(Gui2Choice *choice, const std::string &key);

    Gui2Slider *sliderVolume;
    std::vector<Music::Track> tracks;

};

// Elegir idioma: al abrir el juego por primera vez (firstrun) y desde Opciones.
class LanguagePage : public Gui2Page {

  public:
    LanguagePage(Gui2WindowManager *windowManager, const Gui2PageData &pageData);
    virtual ~LanguagePage() {}

  protected:
    void Choose(const std::string &code);
    bool firstRun;
};

#endif
