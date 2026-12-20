// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "playerdata.hpp"

#include <algorithm>

#include "utils/database.hpp"

#include "base/utils.hpp"

#include "../main.hpp"
#include "../onthepitch/player/humanoid/cara.hpp"

PlayerData::PlayerData(int playerDatabaseID) : databaseID(playerDatabaseID) {

  //std::string test = "select * from players where id = " + int_to_str(databaseID) + " limit 1";
  //printf("test: %s\n", test.c_str());

  DatabaseResult *result = GetDB()->Query("select firstname, lastname, role, base_stat, profile_xml, age, skincolor, hairstyle, haircolor, height, nickname, celebration, eyes, eyecolor, nose, lips from players where id = " + int_to_str(databaseID) + " limit 1");

  std::string roleString;
  std::string profileString;
  float baseStat = 0.0f;
  int age = 15;

  skinColor = int(round(random(1, 4)));
  hairStyle = "short01";
  celebration = 0;
  for (int i = 0; i < 4; i++) face[i] = 0;
  hairColor = "darkblonde";
  height = 1.8f;

  for (unsigned int c = 0; c < result->data.at(0).size(); c++) {
    if (result->header.at(c).compare("firstname") == 0) firstName = result->data.at(0).at(c);
    if (result->header.at(c).compare("lastname") == 0) lastName = result->data.at(0).at(c);
    if (result->header.at(c).compare("nickname") == 0) nickname = result->data.at(0).at(c);
    if (result->header.at(c).compare("role") == 0) roleString = result->data.at(0).at(c);
    if (result->header.at(c).compare("base_stat") == 0) baseStat = atof(result->data.at(0).at(c).c_str());
    if (result->header.at(c).compare("profile_xml") == 0) profileString = result->data.at(0).at(c);
    if (result->header.at(c).compare("age") == 0) age = atoi(result->data.at(0).at(c).c_str());
    if (result->header.at(c).compare("skincolor") == 0) skinColor = atoi(result->data.at(0).at(c).c_str());
    if (result->header.at(c).compare("hairstyle") == 0) hairStyle = result->data.at(0).at(c);
    if (result->header.at(c).compare("haircolor") == 0) hairColor = result->data.at(0).at(c);
    if (result->header.at(c).compare("height") == 0) height = atof(result->data.at(0).at(c).c_str());
    if (result->header.at(c).compare("celebration") == 0) celebration = atoi(result->data.at(0).at(c).c_str());
    const char *faceCols[4] = { "eyes", "eyecolor", "nose", "lips" };
    for (int i = 0; i < 4; i++) if (result->header.at(c).compare(faceCols[i]) == 0) face[i] = atoi(result->data.at(0).at(c).c_str());
  }
  if (lastName.empty()) lastName = firstName; // un solo nombre (Pelé, Ronaldinho): es el que se ve sobre el jugador, en el marcador y en los goles

  delete result;

  if (const Cara::Scan *scan = Cara::FindScan(firstName, lastName)) { // cara escaneada: manda sobre la base
    skinColor = scan->skin; hairStyle = scan->hairstyle; hairColor = scan->haircolor; face[faceEyeColor] = scan->eyeColor + 1;
  }

  std::vector<std::string> roleStrings;
  tokenize(roleString, roleStrings);

  for (int i = 0; i < (signed int)roleStrings.size(); i++) {
    roles.push_back(GetRoleFromString(roleStrings.at(i)));
  }


  // get average stat for current age

  XMLLoader loader;
  XMLTree tree = loader.Load(profileString);

  //printf("player: %s, %s (age %i)\n", lastName.c_str(), firstName.c_str(), age);
  map_XMLTree::const_iterator iter = tree.children.begin();
  while (iter != tree.children.end()) {
    float profileStat = atof((*iter).second.value.c_str()); // profile value

    float value = CalculateStat(baseStat, profileStat, age, e_DevelopmentCurveType_Normal);
    //printf("base: %f; profile: %f; result: %f\n", baseStat, profileStat, value);

    stats.Set((*iter).first.c_str(), value);
    iter++;
  }

}

PlayerData::PlayerData() : databaseID(0) {
  // officials, for example, use this constructor
  skinColor = int(round(random(1, 4)));
  hairStyle = "short01";
  celebration = 0;
  for (int i = 0; i < 4; i++) face[i] = 0;
  hairColor = "darkblonde";
  height = 1.8f;

  stats.Set("physical_balance", 0.6);
  stats.Set("physical_reaction", 0.6);
  stats.Set("physical_acceleration", 0.6);
  stats.Set("physical_velocity", 0.6);
  stats.Set("physical_stamina", 0.6);
  stats.Set("physical_agility", 0.6);
  stats.Set("physical_shotpower", 0.6);
  stats.Set("technical_standingtackle", 0.6);
  stats.Set("technical_slidingtackle", 0.6);
  stats.Set("technical_ballcontrol", 0.6);
  stats.Set("technical_dribble", 0.6);
  stats.Set("technical_shortpass", 0.6);
  stats.Set("technical_highpass", 0.6);
  stats.Set("technical_header", 0.6);
  stats.Set("technical_shot", 0.6);
  stats.Set("technical_volley", 0.6);
  stats.Set("mental_calmness", 0.6);
  stats.Set("mental_workrate", 0.6);
  stats.Set("mental_resilience", 0.6);
  stats.Set("mental_defensivepositioning", 0.6);
  stats.Set("mental_offensivepositioning", 0.6);
  stats.Set("mental_vision", 0.6);
}

PlayerData::~PlayerData() {
}

const std::vector<e_PlayerRole> &PlayerData::GetRoles() const {
  return roles;
}

float PlayerData::GetStat(const char *name) {
  bool exists = stats.Exists(name);
  if (!exists) printf("Stat named '%s' does not exist!\n", name);
  assert(exists);
  return stats.GetReal(name, 1.0f);
}

const int PlayerData::faceCounts[4] = { 20, 8, 10, 12 }; // como OJOS, COLORES, LABIOS de tools/creadores/cuerpo/cara.js y NOSES de cara.cpp

int PlayerData::ResolveFace(int part, int stored, int id, int skin) {
  if (part < 0 || part > 3) return 0;
  if (stored > 0) return std::min(stored, faceCounts[part]) - 1;
  // automático: siempre igual para el mismo jugador
  unsigned int h = (unsigned int)id * 2654435761u + (unsigned int)part * 40503u;
  h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
  if (part == faceEyeColor) {
    static const int light[20] = { 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 3, 4, 4, 5, 6 }; // mayoría marrones
    static const int dark[5] = { 0, 0, 0, 1, 7 };
    return skin >= 3 ? dark[h % 5] : light[h % 20];
  }
  return int(h % faceCounts[part]);
}
