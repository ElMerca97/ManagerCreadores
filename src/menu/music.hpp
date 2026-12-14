// Música de fondo del menú y del partido, como la banda sonora del FC: temas de media/music (mp3, wav, wma, m4a,
// flac; los decodifica Media Foundation, como la intro) que suenan en un dispositivo de SDL propio, con fundido
// al cambiar. Qué suena en cada momento y a qué volumen se elige en Opciones > Sonido (music_menu, music_match,
// music_volume_menu, music_volume_match). Va aparte porque windows.h pisa nombres como LoadImage.
#ifndef _HPP_MENU_MUSIC
#define _HPP_MENU_MUSIC

#include <string>
#include <vector>

namespace Music {

  enum Context { C_None, C_Menu, C_Match };

  struct Track { std::string file, title; }; // file: nombre en media/music; title: el que se muestra

  const std::vector<Track> &Tracks(bool rescan = false); // en orden alfabético
  // valores de music_menu / music_match: "off", "random" o el nombre de un archivo
  std::string Selection(Context context);

  void Update(Context context); // en cada paso del juego: arranca, cambia, repite o apaga según la configuración
  void Restart();               // vuelve a leer la configuración y arranca de nuevo (al cambiar en Opciones)
  std::string NowPlaying();     // título del tema que suena ("" si nada)
  void Shutdown();

}

#endif
