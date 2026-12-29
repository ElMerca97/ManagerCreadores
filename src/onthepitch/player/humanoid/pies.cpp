#include "pies.hpp"

#include <boost/thread/mutex.hpp>
#include <algorithm>
#include <map>

namespace Pies {

  namespace {
    boost::mutex guardia;
    std::map<Animation*, std::vector<Pose> > poses;

    // largos del esqueleto (media/objects/players/player.object)
    const Vector3 CUERPO(0, 0, 0.96f), PANTORRILLA(0, 0, -0.42f), TOBILLO(0, -0.04f, -0.44f);
    const char *MUSLO[2] = { "left_thigh", "right_thigh" }, *RODILLA[2] = { "left_knee", "right_knee" };

    Quaternion Arco(const Vector3 &from, const Vector3 &to) { // giro más corto entre dos direcciones
      Vector3 a = from.GetNormalized(Vector3(0, 0, -1)), b = to.GetNormalized(Vector3(0, 0, -1));
      Vector3 eje = a.GetCrossProduct(b);
      float seno = eje.GetLength(), coseno = a.GetDotProduct(b);
      Quaternion q;
      if (seno < 0.00001f) return q;
      q.SetAngleAxis(std::atan2(seno, coseno), eje / seno);
      return q;
    }
  }

  const std::vector<Pose> &Poses(Animation *anim) {
    boost::mutex::scoped_lock lock(guardia);
    auto it = poses.find(anim);
    if (it != poses.end()) return it->second; // las referencias de un map no se mueven al agregar otras
    std::vector<Pose> &v = poses[anim];
    int n = std::max(anim->GetFrameCount(), 1);
    v.resize(n);
    std::vector<Vector3> raiz(n);
    Quaternion q, cuerpo;
    Vector3 p;
    for (int f = 0; f < n; f++) {
      anim->GetKeyFrame("player", f, q, raiz[f]);
      anim->GetKeyFrame("body", f, cuerpo, p);
      for (int i = 0; i < 2; i++) {
        Quaternion muslo, rodilla;
        anim->GetKeyFrame(MUSLO[i], f, muslo, p);
        anim->GetKeyFrame(RODILLA[i], f, rodilla, p);
        Vector3 cadera(i == 0 ? 0.087f : -0.087f, 0, -0.01f);
        v[f].pie[i] = CUERPO + Vector3(0, 0, raiz[f].coords[2]) + cuerpo * (cadera + muslo * (PANTORRILLA + rodilla * TOBILLO));
      }
    }
    for (int f = 0; f < n; f++) {
      int a = std::max(f - 1, 0), b = std::min(f + 1, n - 1);
      float dt = std::max(b - a, 1) * 0.01f;
      for (int i = 0; i < 2; i++) v[f].vel[i] = ((v[b].pie[i] + raiz[b].Get2D()) - (v[a].pie[i] + raiz[a].Get2D())) / dt;
    }
    return v;
  }

  void Olvidar() {
    boost::mutex::scoped_lock lock(guardia);
    poses.clear();
  }

  int PieDelToque(Animation *anim) {
    const std::string &parte = anim->GetVariable("touch_bodypart"); // la parte del cuerpo más cercana a la pelota (animcollection.cpp)
    if (parte.find("foot") == std::string::npos && parte.find("lowerleg") == std::string::npos) return -1;
    return parte.compare(0, 4, "left") == 0 ? 0 : 1;
  }

  Vector3 VelocidadBotin(Animation *anim, int cuadro, int pie) {
    const std::vector<Pose> &v = Poses(anim);
    Vector3 best(0);
    for (int f = std::max(cuadro - 5, 0); f <= std::min(cuadro + 1, (int)v.size() - 1); f++)
      if (v[f].vel[pie].GetLength() > best.GetLength()) best = v[f].vel[pie];
    return best;
  }

  Vector3 Impulso(const Vector3 &pedido, const Vector3 &botin, const Vector3 &pelota, Vector3 &rot) {
    const float M = 1.7f, m = 0.43f, rebote = 0.6f, radio = 0.11f; // pie + parte de la pierna, pelota; coeficiente de restitución
    const float fuerza = pedido.GetLength();
    if (fuerza < 1.0f || botin.GetLength() < 1.0f) { rot = Vector3(0); return pedido; }
    const Vector3 n = pedido / fuerza; // la línea del golpe: del botín al centro de la pelota
    const float aprox = std::max((float)botin.GetDotProduct(n), botin.GetLength() * 0.5f); // lo que el pie empuja en esa línea
    const float entra = pelota.GetDotProduct(n);
    // cantidad de movimiento + restitución: resuelto para la pelota
    const float natural = (M * (1.0f + rebote) * aprox + (m - rebote * M) * entra) / (M + m);
    // el jugador le pega más fuerte o más suave que la animación, pero no cualquier cosa: una pierna lenta no saca un misil
    // y nunca menos del 85% de lo pedido: con la pierna en mal momento un remate de 30 m/s salía a 10
    const float sale = clamp(fuerza, natural * 0.6f, std::max(natural * 1.2f, fuerza * 0.85f));
    // lo que el botín cruza la línea roza la pelota (roce del cuero ~0,28) y la hace girar: w = 5/(2 r^2) * (r x dv)
    Vector3 cruza = (botin - n * botin.GetDotProduct(n)) * 0.28f;
    Vector3 w = (n * -radio).GetCrossProduct(cruza) * (2.5f / (radio * radio));
    if (w.GetLength() > 75.0f) w = w.GetNormalized(0) * 75.0f; // 12 vueltas por segundo: lo que se le mide a los mejores
    rot = Vector3(-w.coords[0], w.coords[1], w.coords[2]);
    return n * sale;
  }

  void Alcanzar(Node *muslo, Node *rodilla, Node *tobillo, const Vector3 &target) {
    const Vector3 H = muslo->GetDerivedPosition(), K = rodilla->GetDerivedPosition(), A = tobillo->GetDerivedPosition();
    const float l1 = (K - H).GetLength(), l2 = (A - K).GetLength();
    Vector3 dir = target - H;
    float d = clamp(dir.GetLength(), std::fabs(l1 - l2) + 0.02f, (l1 + l2) * 0.998f);
    dir.Normalize(Vector3(0, 0, -1));

    // la rodilla sigue doblando para el mismo lado
    Vector3 polo = (K - H) - dir * (K - H).GetDotProduct(dir);
    if (polo.GetLength() < 0.01f) polo = muslo->GetDerivedRotation() * Vector3(0, -1, 0);
    polo = polo - dir * polo.GetDotProduct(dir);
    polo.Normalize(Vector3(0, -1, 0));
    float a = (l1 * l1 - l2 * l2 + d * d) / (2.0f * d);
    float alto = std::sqrt(std::max(0.0f, l1 * l1 - a * a));
    Vector3 K2 = H + dir * a + polo * alto, A2 = H + dir * d;

    const Quaternion musloW = muslo->GetDerivedRotation(), rodillaW = rodilla->GetDerivedRotation(), tobilloW = tobillo->GetDerivedRotation();
    Quaternion q1 = Arco(K - H, K2 - H);
    Quaternion q2 = Arco(q1 * (A - K), A2 - K2);
    Quaternion musloN = q1 * musloW, rodillaN = q2 * q1 * rodillaW;
    Quaternion padre = muslo->GetParent() ? muslo->GetParent()->GetDerivedRotation() : Quaternion();
    muslo->SetRotation((padre.GetInverse() * musloN).GetNormalized(), false);
    rodilla->SetRotation((musloN.GetInverse() * rodillaN).GetNormalized(), false);
    tobillo->SetRotation((rodillaN.GetInverse() * tobilloW).GetNormalized(), false);
  }

}
