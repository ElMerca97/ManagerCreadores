#ifndef _HPP_MENU_INTROVIDEO
#define _HPP_MENU_INTROVIDEO

#include <SDL2/SDL.h>
#include <string>

// Reproduce un mp4 con Media Foundation (viene con Windows): decodifica y escala en un hilo aparte,
// el audio va por SDL. Va aparte de mainmenu.cpp porque windows.h pisa nombres como LoadImage.
class IntroVideo {

  public:
    explicit IntroVideo(const std::string &path);
    ~IntroVideo();

    bool Ok() const;
    // Copia a dst el último cuadro (ya escalado a su tamaño, con bandas negras); true si cambió.
    // La primera llamada arranca el reloj y el audio.
    bool CopyTo(SDL_Surface *dst);
    bool Done() const;

  private:
    struct Impl;
    Impl *d;

};

#endif
