// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#ifndef _HPP_PLAYERDATA
#define _HPP_PLAYERDATA

#include "defines.hpp"

#include "../gamedefines.hpp"
#include "../utils.hpp"

#include "base/properties.hpp"

class PlayerData {

  public:
    PlayerData(int playerDatabaseID);
    PlayerData();
    virtual ~PlayerData();

    std::string GetFirstName() const { return firstName; }
    std::string GetLastName() const { return lastName; }
    std::string GetNickname() const { return nickname; } // apodo (vacío si no tiene)
    std::string GetCallName() const { return nickname.empty() ? lastName : nickname; } // cómo lo nombra la narración
    int GetDatabaseID() const { return databaseID; }
    const std::vector<e_PlayerRole> &GetRoles() const;

    float GetStat(const char *name);

    int GetSkinColor() { return skinColor; }
    std::string GetHairStyle() { return hairStyle; }
    std::string GetHairColor() { return hairColor; }
    float GetHeight() { return height; }
    int GetCelebration() const { return celebration; } // festejo propio del editor (0 = al azar)
    static const int celebrationCount = 10; // media/animations/celebration/creadores (tools/creadores/cuerpo/festejos.js)
    // cara (onthepitch/player/humanoid/cara.cpp): 0 ojos, 1 color de ojos, 2 nariz, 3 labios. Devuelve el tipo desde 0;
    // en la base 0 es "automático" (sale del id del jugador) y 1..N el tipo elegido en el editor
    enum { faceEyes, faceEyeColor, faceNose, faceLips };
    static const int faceCounts[4];
    int GetFace(int part) const { return ResolveFace(part, face[part], databaseID, skinColor); }
    static int ResolveFace(int part, int stored, int id, int skin);
    // apariencia armada a mano (el manager de la carrera, que no está en la tabla players)
    void SetLook(const std::string &first, const std::string &last, int skin, const std::string &style, const std::string &color, float h, const int faceTypes[4]) {
      firstName = first; lastName = last; skinColor = skin; hairStyle = style; hairColor = color; height = h;
      for (int i = 0; i < 4; i++) face[i] = faceTypes[i];
    }

  protected:
    int databaseID;
    std::string firstName;
    std::string lastName;
    std::string nickname;
    std::vector<e_PlayerRole> roles;

    Properties stats;

    int skinColor;
    std::string hairStyle;
    std::string hairColor;
    float height;
    int celebration;
    int face[4];

};

#endif
