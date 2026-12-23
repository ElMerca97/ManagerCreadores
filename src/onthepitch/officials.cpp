// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "officials.hpp"

#include "scene/scene3d/scene3d.hpp"

#include "managers/resourcemanagerpool.hpp"
#include "utils/objectloader.hpp"
#include "scene/objectfactory.hpp"

#include "player/playerofficial.hpp"
#include "player/humanoid/humanoidbase.hpp"

#include "../data/playerdata.hpp"
#include "../data/matchdata.hpp"
#include "../data/teamdata.hpp"

#include "../main.hpp"
#include "../menu/career.hpp"
#include "../menu/menutask.hpp"
#include "intro.hpp"
#include <boost/filesystem.hpp>
#include "goalcard.hpp"
#include "referee.hpp"

namespace { boost::intrusive_ptr<Geometry> phone; } // el teléfono del DT para la selfie del hat-trick (goalcard.cpp)
boost::intrusive_ptr<Geometry> OfficialsPhone() { return phone; } // match.cpp lo cuelga del nodo dinámico (si no, no se dibuja y al borrarlo queda un observador: error fatal)

Officials::Officials(Match *match, boost::intrusive_ptr<Node> fullbodySourceNode, std::map<Vector3, Vector3> &colorCoords, boost::intrusive_ptr < Resource<Surface> > kit, boost::shared_ptr<AnimCollection> animCollection) : match(match) {
  ObjectLoader loader;
  boost::intrusive_ptr<Node> playerNode = loader.LoadObject(GetScene3D(), "media/objects/players/player.object");
  playerNode->SetName("player");
  playerNode->SetLocalMode(e_LocalMode_Absolute);

  // cada uno con su aspecto (antes los tres eran iguales): pelo corto o pelado, a veces barba, de 1,72 a 1,90 m
  auto officialLook = []() {
    const char *HAIRS[] = { "short01", "short02", "rapado", "bald", "degrade" };
    const char *COLORS[] = { "black", "brown", "darkblonde", "blonde", "gray" };
    const int face[4] = { 0, 0, 0, 0 };
    PlayerData *data = new PlayerData();
    data->SetLook("", "", 1 + rand() % 4, std::string(HAIRS[rand() % 5]) + (rand() % 4 == 0 ? "+barba" : ""), COLORS[rand() % 5], 1.72f + (rand() % 19) / 100.0f, face);
    return data;
  };
  // el árbitro: uno de los 4, cada uno se reconoce por la piel y el pelo (referee.cpp)
  {
    struct Look { int skin; const char *hair, *color; float height; };
    const Look LOOKS[4] = { { 2, "short01", "black", 1.80f }, { 4, "bald", "black", 1.88f }, { 1, "degrade", "blonde", 1.75f }, { 3, "rulos", "gray", 1.78f } };
    const Look &l = LOOKS[ChooseRefereeStyle()];
    const int face[4] = { 0, 0, 0, 0 };
    playerData = new PlayerData();
    playerData->SetLook("", "", l.skin, l.hair, l.color, l.height, face);
  }
  referee = new PlayerOfficial(e_OfficialType_Referee, match, playerData);
  for (int i = 0; i < 2; i++) {
    fanData.push_back(officialLook()); // fanData se borra en el destructor
    linesmen[i] = new PlayerOfficial(e_OfficialType_Linesman, match, fanData.back());
  }

  referee->Activate(playerNode, fullbodySourceNode, colorCoords, kit, match->GetAnimCollection());
  linesmen[0]->Activate(playerNode, fullbodySourceNode, colorCoords, kit, match->GetAnimCollection());
  linesmen[1]->Activate(playerNode, fullbodySourceNode, colorCoords, kit, match->GetAnimCollection());

  // el técnico del usuario (modo carrera): con su ropa y su cara; sale del túnel con el equipo y después va al banco
  if (Career::IsActive()) {
    for (int team = 0; team < 2 && !manager; team++) {
      if (match->GetMatchData()->GetTeamData(team)->GetDatabaseID() != Career::ClubID()) continue;
      Career::Manager look = Career::GetManager();
      managerData = new PlayerData();
      managerData->SetLook(look.firstName, look.lastName, look.skin, look.hairstyle, look.haircolor, look.height, look.face);
      manager = new PlayerOfficial(e_OfficialType_Manager, match, managerData);
      manager->SetTeamIndex(team);
      boost::intrusive_ptr < Resource<Surface> > outfit = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(Career::OutfitFile(look.outfit));
      manager->Activate(playerNode, fullbodySourceNode, colorCoords, outfit, match->GetAnimCollection());
      manager->CastHumanoid()->ResetPosition(Intro::BenchSpot(team), Vector3(0));
    }
  }
  // hinchas de los dos clubes que llegan a la cancha al empezar la presentación: casi todos con la camiseta, algunos de civil
  if (Intro::WillRun()) {
    const char *HAIRS[] = { "short01", "short02", "rapado", "bald", "degrade", "jopo", "medium01", "rulos", "long01" };
    const char *COLORS[] = { "black", "black", "brown", "brown", "darkblonde", "blonde" };
    const int CASUAL[] = { 1, 2, 3, 4 }; // buzo, camisa, campera, chomba
    const int face[4] = { 0, 0, 0, 0 };
    for (int team = 0; team < 2; team++) {
      std::string shirt = match->GetMatchData()->GetTeamData(team)->GetKitUrl() + "_kit_0" + int_to_str(GetMenuTask()->GetTeamKitNum(team)) + ".png";
      bool hasShirt = boost::filesystem::exists(shirt);
      for (int i = 0; i < Intro::FANS_PER_TEAM; i++) {
        PlayerData *data = new PlayerData();
        std::string hair = std::string(HAIRS[rand() % 9]) + (rand() % 3 == 0 ? "+barba" : "");
        data->SetLook("", "", 1 + rand() % 4, hair, COLORS[rand() % 6], 1.62f + (rand() % 28) / 100.0f, face);
        PlayerOfficial *fan = new PlayerOfficial(e_OfficialType_Fan, match, data);
        fan->SetTeamIndex(team);
        std::string outfit = hasShirt && rand() % 10 < 7 ? shirt : Career::OutfitFile(CASUAL[rand() % 4]);
        fan->Activate(playerNode, fullbodySourceNode, colorCoords, ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(outfit), match->GetAnimCollection());
        fan->CastHumanoid()->ResetPosition(Vector3(0, -400, 0), Vector3(0));
        fans.push_back(fan);
        fanData.push_back(data);
        if (rand() % 10 < 5) { // la mitad lleva la bandera de su club (la textura la pinta hinchada.cpp)
          boost::intrusive_ptr<Geometry> flag = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("bandera_mano", e_ObjectType_Geometry));
          GetScene3D()->CreateSystemObjects(flag);
          flag->SetGeometryData(ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch(std::string("media/objects/stadiums/hinchada/bandera_mano_") + (team == 0 ? "local" : "visita") + ".ase", true));
          flag->SetLocalMode(e_LocalMode_Absolute);
          flag->SetPosition(Vector3(0, 0, -10));
          match->GetDynamicNode()->AddObject(flag); // colgada del nodo dinámico, como el teléfono (si no, no se dibuja)
          fanFlags.push_back(flag);
          fanFlagOwners.push_back(fan);
        }
      }
    }
    fansUpdating = !fans.empty();
  }
  if (manager) {
    phone = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("phone", e_ObjectType_Geometry));
    GetScene3D()->CreateSystemObjects(phone);
    phone->SetGeometryData(ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/officials/phone.ase", true));
    phone->SetLocalMode(e_LocalMode_Absolute);
    phone->SetPosition(Vector3(0, 0, -10));
  }
  playerNode->Exit();
  playerNode.reset();

  referee->CastHumanoid()->ResetPosition(Vector3(10, -10, 0), Vector3(0));
  linesmen[0]->CastHumanoid()->ResetPosition(Vector3(25, -36.5, 0), Vector3(0));
  linesmen[1]->CastHumanoid()->ResetPosition(Vector3(-25, 36.5, 0), Vector3(0));

  boost::intrusive_ptr < Resource<GeometryData> > geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/officials/yellowcard.ase", true);
  yellowCard = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("yellowcard", e_ObjectType_Geometry));
  GetScene3D()->CreateSystemObjects(yellowCard);
  yellowCard->SetGeometryData(geometry);
  yellowCard->SetLocalMode(e_LocalMode_Absolute);
  yellowCard->SetPosition(Vector3(0, 0, -10));

  geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/officials/redcard.ase", true);
  redCard = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("redcard", e_ObjectType_Geometry));
  GetScene3D()->CreateSystemObjects(redCard);
  redCard->SetGeometryData(geometry);
  redCard->SetLocalMode(e_LocalMode_Absolute);
  redCard->SetPosition(Vector3(0, 0, -10));
}

Officials::~Officials() {
  if (Verbose()) printf("exiting officials.. ");
  delete referee;
  delete linesmen[0];
  delete linesmen[1];
  delete manager;
  delete playerData;
  delete managerData;
  for (PlayerOfficial *f : fans) delete f;
  for (PlayerData *d : fanData) delete d;

  redCard.reset();
  yellowCard.reset();
  phone.reset();
  fanFlags.clear();
  if (Verbose()) printf("done\n");
}

void Officials::GetPlayers(std::vector<PlayerBase*> &players) {
  players.push_back(referee);
  players.push_back(linesmen[0]);
  players.push_back(linesmen[1]);
  if (manager) players.push_back(manager);
  if (fansUpdating) for (PlayerOfficial *f : fans) players.push_back(f); // así se les actualiza el cuerpo (gametask.cpp)
}

void Officials::Process() {
  referee->Process();
  linesmen[0]->Process();
  linesmen[1]->Process();
  if (manager) manager->Process();
  if (fans.empty()) return;
  if (Intro::FansActive()) { fansUpdating = true; fansHideSteps = 0; for (PlayerOfficial *f : fans) f->Process(); }
  else if (fansUpdating && fansHideSteps == 0) { // terminó su parte: lejos, fuera de cuadro, y se dejan de procesar
    for (PlayerOfficial *f : fans) f->CastHumanoid()->ResetPosition(Vector3(0, -400, 0), Vector3(0));
    fansHideSteps = 30;
  } else if (fansHideSteps > 0 && --fansHideSteps == 0) fansUpdating = false;
}

void Officials::PreparePutBuffers(unsigned long snapshotTime_ms) {
  referee->PreparePutBuffers(snapshotTime_ms);
  linesmen[0]->PreparePutBuffers(snapshotTime_ms);
  linesmen[1]->PreparePutBuffers(snapshotTime_ms);
  if (manager) manager->PreparePutBuffers(snapshotTime_ms);
  if (fansUpdating) for (PlayerOfficial *f : fans) f->PreparePutBuffers(snapshotTime_ms);
}

void Officials::FetchPutBuffers(unsigned long putTime_ms) {
  referee->FetchPutBuffers(putTime_ms);
  linesmen[0]->FetchPutBuffers(putTime_ms);
  linesmen[1]->FetchPutBuffers(putTime_ms);
  if (manager) manager->FetchPutBuffers(putTime_ms);
  if (fansUpdating) for (PlayerOfficial *f : fans) f->FetchPutBuffers(putTime_ms);
}

void Officials::Put() {
  referee->Put();
  linesmen[0]->Put();
  linesmen[1]->Put();
  if (manager) manager->Put();
  if (fansUpdating) for (PlayerOfficial *f : fans) f->Put();
  if (fansUpdating || fanFlagsShown) { // la bandera en la mano derecha, el palo siempre parado
    for (unsigned int i = 0; i < fanFlags.size(); i++) {
      const NodeMap &nodeMap = fanFlagOwners[i]->GetNodeMap();
      std::map < const std::string, boost::intrusive_ptr<Node> >::const_iterator hand = nodeMap.find("right_elbow");
      if (fansUpdating && hand != nodeMap.end()) {
        boost::intrusive_ptr<Spatial> bodyPart = hand->second;
        fanFlags[i]->SetPosition(bodyPart->GetDerivedPosition() + bodyPart->GetDerivedRotation() * Vector3(0.04, 0, -0.27));
      } else fanFlags[i]->SetPosition(Vector3(0, 0, -10));
    }
    fanFlagsShown = fansUpdating;
  }

  if (manager && phone) { // en la mano derecha del DT mientras posa (como la tarjeta del árbitro)
    const NodeMap &nodeMap = manager->GetNodeMap();
    std::map < const std::string, boost::intrusive_ptr<Node> >::const_iterator hand = nodeMap.find("right_elbow");
    if (Selfie::PhoneInHand(manager) && hand != nodeMap.end()) {
      boost::intrusive_ptr<Spatial> bodyPart = hand->second;
      phone->SetPosition(bodyPart->GetDerivedPosition() + bodyPart->GetDerivedRotation() * Vector3(0.04, 0, -0.27));
      phone->SetRotation(bodyPart->GetDerivedRotation());
    } else phone->SetPosition(Vector3(0, 0, -10));
  }

  // todo: I don't think it's legal to use all those unbuffered (unmutex'ed) Getters here
  if (referee->GetCurrentFunctionType() == e_FunctionType_Special && (match->GetReferee()->GetCurrentFoulType() == 2 || match->GetReferee()->GetCurrentFoulType() == 3)) {
    std::string bodyPartName = "right_elbow";
    if (referee->GetCurrentAnim()->anim->GetName().find("mirror") != std::string::npos) bodyPartName = "left_elbow";

    const NodeMap &nodeMap = referee->GetNodeMap();
    std::map < const std::string, boost::intrusive_ptr<Node> >::const_iterator bodyPartIter = nodeMap.find(bodyPartName);
    if (bodyPartIter != nodeMap.end()) {
      boost::intrusive_ptr<Spatial> bodyPart = bodyPartIter->second;
      Vector3 position = bodyPart->GetDerivedPosition() + bodyPart->GetDerivedRotation() * Vector3(0.04, 0, -0.25); // -0.4
      if (match->GetReferee()->GetCurrentFoulType() == 2) {
        yellowCard->SetPosition(position);
        yellowCard->SetRotation(bodyPart->GetDerivedRotation());
      } else {
        redCard->SetPosition(position);
        redCard->SetRotation(bodyPart->GetDerivedRotation());
      }
    }
  } else if (referee->GetPreviousFunctionType() == e_FunctionType_Special) {
    yellowCard->SetPosition(Vector3(0, 0, -10));
    redCard->SetPosition(Vector3(0, 0, -10));
  }
}
