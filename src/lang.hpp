// Idioma de la interfaz: clave "language" del football.config ("es" o "en").
// Si falta, el juego pregunta el idioma al abrirse (LanguagePage).
#ifndef _HPP_LANG
#define _HPP_LANG

#include <string>
#include "main.hpp"

inline bool LanguageChosen() { return !GetConfiguration()->Get("language", "").empty(); }
inline bool LangEN() { return GetConfiguration()->Get("language", "es") == "en"; }
inline void SetLanguage(const std::string &code) {
  GetConfiguration()->Set("language", code);
  GetConfiguration()->SaveFile(GetConfigFilename());
}
// texto en el idioma elegido
inline std::string Tr(const std::string &es, const std::string &en) { return LangEN() ? en : es; }

#endif
