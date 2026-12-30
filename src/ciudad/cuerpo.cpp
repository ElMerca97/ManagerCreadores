#include "cuerpo.hpp"

#include <cmath>
#include <cstring>
#include <map>

#include "../main.hpp"
#include "../gamedefines.hpp"
#include "../onthepitch/player/humanoid/animcollection.hpp" // FillNodeMap
#include "../onthepitch/player/humanoid/cara.hpp"
#include "base/geometry/trianglemeshutils.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"
#include "utils/animation.hpp"
#include "utils/objectloader.hpp"

using namespace blunted;

namespace Ciudad {

  namespace {
    int serie = 0;
    boost::intrusive_ptr< Resource<Surface> > Textura(const std::string &f) { return ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(f, true, true); }
  }

  // como PlayerPreview::BuildBody, pero guardando el ciclo de cada paso en vez de una sola pose
  Cuerpo::Cuerpo(boost::intrusive_ptr<Node> padre, const PlayerPreview::Look &look) : padre(padre) {
    ObjectLoader loader;
    boost::intrusive_ptr<Node> modelo = loader.LoadObject(GetScene3D(), "media/objects/players/fullbody.object");
    nodo = boost::intrusive_ptr<Node>(new Node(*modelo, "_ciudad" + int_to_str(++serie), GetScene3D()));
    modelo->Exit();
    nodo->SetLocalMode(e_LocalMode_Absolute);
    cuerpo = boost::static_pointer_cast<Geometry>(nodo->GetObject("fullbody"));

    boost::intrusive_ptr<Node> esqueleto = loader.LoadObject(GetScene3D(), "media/objects/players/player.object");
    esqueleto->SetName("player");
    esqueleto->SetLocalMode(e_LocalMode_Absolute);
    std::map<const std::string, boost::intrusive_ptr<Node>> mapa;
    FillNodeMap(esqueleto, mapa);
    std::vector<boost::intrusive_ptr<Node>> joints;
    esqueleto->GetNodes(joints, true);
    std::map<std::string, BiasedOffset> nada;
    auto leer = [&]() { Pose p; for (auto &j : joints) { p.pos.push_back(j->GetDerivedPosition()); p.rot.push_back(j->GetDerivedRotation()); } return p; };

    Animation base, parado;
    base.Load("media/animations/base.anim.util");
    base.Apply(mapa, 0, 0, false, 0.0f, Vector3(0), 0, nada, 0, false, true);
    for (auto &j : joints) { origen.push_back(j->GetDerivedPosition()); desgiro.push_back(j->GetDerivedRotation().GetInverse().GetNormalized()); }
    parado.Load("media/animations/straight.anim.util");
    parado.Apply(mapa, 0, 0, false, 0.0f, Vector3(0), 0, nada, 0, false, true);
    for (int s = 0; s < 2; s++) { // brazos apenas abiertos: si no, las manos entran en el muslo
      auto h = mapa.find(s ? "right_shoulder" : "left_shoulder");
      if (h == mapa.end()) continue;
      Quaternion q; q.SetAngleAxis(s ? 0.14f : -0.14f, Vector3(0, 1, 0));
      h->second->SetRotation(q * h->second->GetRotation());
    }
    esqueleto->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
    quieto = leer();

    for (int a = 0; a < 2; a++) {
      Animation anim;
      anim.Load(a ? "media/animations/templates/sprintD000.anim" : "media/animations/templates/dribbleD000.anim");
      Paso &paso = a ? pique : trote;
      const int n = anim.GetFrameCount() - 1;
      for (int mitad = 0; mitad < 2; mitad++)
        for (int f = 0; f < n; f++) {
          anim.Apply(mapa, f, 0, false, 0.0f, Vector3(0), 0, nada, 0, 10, true, true);
          if (mitad) { // la animación es medio ciclo: el otro es el mismo en espejo
            std::map<std::string, Quaternion> r;
            for (auto &m : mapa) r[m.first] = m.second->GetRotation();
            for (auto &m : mapa) {
              std::string otro = m.first;
              if (otro.compare(0, 5, "left_") == 0) otro = "right_" + otro.substr(5); else if (otro.compare(0, 6, "right_") == 0) otro = "left_" + otro.substr(6);
              Quaternion q = r.count(otro) ? r[otro] : r[m.first];
              m.second->SetRotation(Quaternion(q.elements[0], -q.elements[1], -q.elements[2], q.elements[3]), false);
            }
            esqueleto->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
          }
          paso.push_back(leer());
        }
    }
    esqueleto->Exit();

    std::map<Vector3, Vector3> colores;
    GetVertexColors(colores);
    boost::intrusive_ptr< Resource<GeometryData> > data = cuerpo->GetGeometryData();
    data->resourceMutex.lock();
    for (MaterializedTriangleMesh &m : data->GetResource()->GetTriangleMeshesRef()) {
      int n = m.verticesDataSize / GetTriangleMeshElementCount() / 3;
      crudo.push_back(std::vector<float>(m.vertices, m.vertices + m.verticesDataSize));
      std::vector<std::vector<Hueso>> h(n);
      for (int v = 0; v < n; v++) {
        auto c = colores.find(Vector3(m.vertices[v * 3], m.vertices[v * 3 + 1], m.vertices[v * 3 + 2]));
        if (c == colores.end()) continue;
        float total = 0;
        for (int k = 0; k < 3; k++) {
          int id = int(std::floor(c->second.coords[k] * 0.1f));
          float w = (c->second.coords[k] - id * 10.0f) / 9.0f;
          if (w > 0.01f && id >= 0 && id < (int)origen.size()) { h[v].push_back({ id, w }); total += w; }
        }
        for (Hueso &b : h[v]) b.peso /= total;
      }
      huesos.push_back(h);
    }
    data->resourceMutex.unlock();

    escala = look.height / defaultPlayerHeight;
    Vestir(look);
    Deformar(quieto);
    cuerpo->OnUpdateGeometryData();
    padre->AddNode(nodo);
  }

  Cuerpo::~Cuerpo() { padre->DeleteNode(nodo); }

  void Cuerpo::Vestir(const PlayerPreview::Look &look) {
    const std::string T = "media/objects/players/textures/";
    boost::intrusive_ptr< Resource<GeometryData> > data = cuerpo->GetGeometryData();
    boost::intrusive_ptr< Resource<Surface> > cara = Cara::Texture(int(clamp(look.skin, 1, 4)), look.eyes, look.eyeColor, look.lips);
    data->resourceMutex.lock();
    std::vector<MaterializedTriangleMesh> &mallas = data->GetResource()->GetTriangleMeshesRef();
    for (size_t m = 0; m < mallas.size(); m++) {
      boost::intrusive_ptr< Resource<Surface> > &t = mallas[m].material.diffuseTexture;
      std::string nombre = t ? t->GetIdentString() : "";
      int n = mallas[m].verticesDataSize / GetTriangleMeshElementCount() / 3;
      if (nombre == "skin.jpg") t = Textura(T + "skin0" + int_to_str(clamp(look.skin, 1, 4)) + ".png");
      else if (nombre == "kit_template.png") t = Textura(look.kit.empty() ? T + "kit_template.png" : look.kit);
      else if (nombre == "face.png") t = cara;
      else if (nombre == "nose.png") { t = cara; Cara::ShapeNose(crudo[m].data(), n, look.nose); }
      else if (nombre == "qhead.png") {
        if (look.scan) Cara::ShapeScan(crudo[m].data(), n, *look.scan); else Cara::ShapeHead(crudo[m].data(), n, look.eyes, look.nose, look.lips, false);
        t = Textura(look.scan ? look.scan->texture : T + "qhead0" + int_to_str(clamp(look.skin, 1, 4)) + ".png");
      } else if (nombre == "qeye.png") {
        if (!look.scan) Cara::ShapeHead(crudo[m].data(), n, look.eyes, look.nose, look.lips, true);
        t = Textura(T + "qeye0" + int_to_str(clamp(look.eyeColor, 0, 7) + 1) + ".png");
      }
    }
    data->resourceMutex.unlock();

    Cara::HairStyle(look.hairstyle); // con barba, la combinación tiene que existir antes de copiarla
    boost::intrusive_ptr< Resource<GeometryData> > d = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->FetchCopy("media/objects/players/hairstyles/" + look.hairstyle + ".ase", "ciudad_pelo_" + int_to_str(++serie));
    d->resourceMutex.lock();
    for (MaterializedTriangleMesh &m : d->GetResource()->GetTriangleMeshesRef()) {
      for (int i = 0; i < m.verticesDataSize / GetTriangleMeshElementCount(); i++) m.vertices[i] *= escala;
      if (m.material.diffuseTexture) { m.material.diffuseTexture = Textura(T + "hair/" + look.haircolor + ".png"); m.material.specular_amount = 0.01f; m.material.shininess = 0.05f; }
    }
    d->GetResource()->InvalidateAABB();
    d->resourceMutex.unlock();
    pelo = boost::static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("ciudad_pelo", e_ObjectType_Geometry));
    GetScene3D()->CreateSystemObjects(pelo);
    pelo->SetGeometryData(d);
    nodo->AddObject(pelo);
  }

  // la misma cuenta que HumanoidBase::UpdateFullbodyModel
  void Cuerpo::Deformar(const Pose &p) {
    std::vector<float> jm(origen.size() * 12);
    for (size_t j = 0; j < origen.size(); j++) {
      Quaternion q = p.rot[j] * desgiro[j];
      Vector3 e[3] = { Vector3(1, 0, 0), Vector3(0, 1, 0), Vector3(0, 0, 1) }, o = origen[j];
      for (Vector3 &v : e) v.Rotate(q);
      o.Rotate(q);
      Vector3 t = (p.pos[j] - o) * escala;
      for (int k = 0; k < 3; k++) { for (int a = 0; a < 3; a++) jm[j * 12 + a * 3 + k] = e[a].coords[k]; jm[j * 12 + 9 + k] = t.coords[k]; }
    }
    boost::intrusive_ptr< Resource<GeometryData> > data = cuerpo->GetGeometryData();
    data->resourceMutex.lock();
    std::vector<MaterializedTriangleMesh> &mallas = data->GetResource()->GetTriangleMeshesRef();
    for (size_t m = 0; m < mallas.size() && m < crudo.size(); m++) {
      const float *in = crudo[m].data();
      float *out = mallas[m].vertices;
      int bloque = mallas[m].verticesDataSize / GetTriangleMeshElementCount();
      const int dir[3] = { 1, 3, 4 }; // normal, tangente, bitangente
      for (int v = 0; v < bloque / 3; v++) {
        const std::vector<Hueso> &h = huesos[m][v];
        if (h.empty()) continue;
        float t[12] = {};
        for (const Hueso &b : h) for (int k = 0; k < 12; k++) t[k] += jm[b.joint * 12 + k] * b.peso;
        const float *s = in + v * 3;
        for (int k = 0; k < 3; k++) out[v * 3 + k] = (t[k] * s[0] + t[3 + k] * s[1] + t[6 + k] * s[2]) * escala + t[9 + k];
        for (int a : dir) {
          s = in + a * bloque + v * 3;
          Vector3 n(t[0] * s[0] + t[3] * s[1] + t[6] * s[2], t[1] * s[0] + t[4] * s[1] + t[7] * s[2], t[2] * s[0] + t[5] * s[1] + t[8] * s[2]);
          if (h.size() > 1) n.FastNormalize();
          memcpy(out + a * bloque + v * 3, n.coords, 12);
        }
      }
    }
    data->GetResource()->InvalidateAABB();
    data->resourceMutex.unlock();
    if (pelo && p.pos.size() > 2) { pelo->SetRotation(p.rot[2], false); pelo->SetPosition(p.pos[2] * escala, false); }
  }

  void Cuerpo::Poner(const Vector3 &p, float rumbo, float vel, float dt) {
    // metros por ciclo de cada animación: trote 1,72, pique 3,36; caminando, el trote más corto y mezclado con la pose de pie
    const float t = clamp((vel - 3.6f) / 2.6f, 0.0f, 1.0f), metros = (1.72f * (1 - t) + 3.36f * t) * clamp(vel / 3.0f, 0.62f, 1.0f);
    fase += vel * dt / metros;
    fase -= std::floor(fase);
    mezcla += (clamp(vel / 2.8f, 0.0f, 1.0f) - mezcla) * std::min(1.0f, dt * 10);
    float f = fase * trote.size();
    size_t i = size_t(f) % trote.size(), j = (i + 1) % trote.size();
    float b = f - std::floor(f);
    Pose r;
    auto unir = [](const Quaternion &a, Quaternion c, float w) { c.MakeSameNeighborhood(a); return a.GetLerped(w, c).GetNormalized(); };
    for (size_t k = 0; k < origen.size(); k++) {
      Vector3 pt = trote[i].pos[k] * (1 - b) + trote[j].pos[k] * b;
      Quaternion q = unir(trote[i].rot[k], trote[j].rot[k], b);
      if (t > 0) { pt = pt * (1 - t) + (pique[i].pos[k] * (1 - b) + pique[j].pos[k] * b) * t; q = unir(q, unir(pique[i].rot[k], pique[j].rot[k], b), t); }
      r.pos.push_back(quieto.pos[k] * (1 - mezcla) + pt * mezcla);
      r.rot.push_back(unir(quieto.rot[k], q, mezcla));
    }
    Deformar(r);
    cuerpo->OnUpdateGeometryData(false);
    Quaternion q; q.SetAngleAxis(rumbo + pi, Vector3(0, 0, 1)); // el modelo mira a -y
    nodo->SetRotation(q, false);
    nodo->SetPosition(p, false);
    nodo->RecursiveUpdateSpatialData(e_SpatialDataType_Both);
  }

}
