#include "aim.hpp"

#include "match.hpp"
#include "../realismo.hpp"
#include "team.hpp"
#include "teamAIcontroller.hpp"
#include "AIsupport/AIfunctions.hpp"
#include "player/player.hpp"
#include "../main.hpp"
#include "base/math/bluntmath.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"
#include "scene/objects/geometry.hpp"
#include "managers/environmentmanager.hpp"

#include <algorithm>

using namespace blunted;

Vector3 CreadoresCameraEye(); // match.cpp
extern bool creadoresAimSpin; // managers/usereventmanager.cpp

namespace Aim {

  namespace { Vector3 GroundVelocity(const Vector3 &ballPos, const Vector3 &aim, float charge, int how, radian &zRot); } // más abajo
  void DrawPath(const Vector3 &ballPos); // más abajo: la línea del recorrido del modo efecto

  namespace {
    Player *taker = 0;
    bool fired = false;
    unsigned long firedTime_ms = 0;
    float power = 0;
    float curve = 0;      // tiros libres: -1 (curva a la izquierda) a 1 (a la derecha), con las flechas mientras se carga
    bool freeKick = false;
    bool ground = false;  // córner / tiro libre lejano: círculo en el pasto
    int kind = 3;         // con qué se soltó (Fire)
    bool placed = false;  // colocado (Regate + tiro)
    bool spinView = false; // modo efecto (queda prendido de un tiro libre al otro)
    float topspin = 0;    // -1 golpe abajo (flota) a 1 golpe arriba (cae)
    const float TOP_MAX = 25.0f; // rad/s del giro de arriba con el golpe al 100 %
    const int DOTS = 110; // puntos de la línea del recorrido
    std::vector< boost::intrusive_ptr<Geometry> > dots;
    Vector3 target;       // donde apunta la persona
    Vector3 firedAim;     // donde estaba el aro (con el temblor) al soltar el tiro
    boost::intrusive_ptr<Geometry> ring, groundRing;

    const Vector3 HIDDEN(0, 0, -10);
    const float FREEKICK_RANGE = 28; // tiro libre con aro: a menos de esta distancia del arco (m)

    // compostura, como el FIFA: el aro tiembla más cuanto peor rematador es el que patea (y un poco más en los penales)
    Vector3 Drift() {
      if (!taker || ground) return Vector3(0);
      float skill = clamp(taker->GetStat("technical_shot") * 0.6f + taker->GetStat("mental_calmness") * 0.4f, 0.0f, 1.0f);
      float amp = 0.05f + (1.0f - skill) * 0.4f + (freeKick ? 0.0f : 0.06f);
      float t = EnvironmentManager::GetInstance().GetTime_ms() * 0.001f;
      return Vector3(0, std::sin(t * 1.7f) * 0.6f + std::sin(t * 3.1f + 1.3f) * 0.4f, (std::sin(t * 2.3f + 0.7f) * 0.6f + std::sin(t * 3.7f) * 0.4f) * 0.5f) * amp;
    }

    Vector3 Shown() { return fired ? firedAim : target + Drift(); }

    void Show() {
      if (!ring || !groundRing) return;
      creadoresAimSpin = taker != 0;
      // como el tiro libre del FC26: sin aro ni círculo, apunta la línea del recorrido (DrawPath)
      groundRing->SetPosition(HIDDEN, false);
      ring->SetPosition(HIDDEN, false);
    }

    void HideDots(int from = 0) { for (int i = from; i < (int)dots.size(); i++) dots[i]->SetPosition(HIDDEN, false); }

    void Stop() { taker = 0; fired = false; placed = false; power = 0; curve = 0; topspin = 0; HideDots(); Show(); }

    float GoalX(Player *p) { return -p->GetTeam()->GetSide() * pitchHalfW; }

    // 0 nada, 1 aro en el arco (penal, tiro libre cerca), 2 círculo en el pasto (córner, tiro libre lejos)
    int Mode(Match *match, Player *p) {
      Team *team = p->GetTeam();
      if (!match->IsInSetPiece() || team->GetController()->GetPieceTaker() != p) return 0;
      e_SetPiece sp = team->GetController()->GetSetPieceType();
      if (sp == e_SetPiece_Penalty) return 1;
      if (sp == e_SetPiece_Corner) return 2;
      if (sp == e_SetPiece_FreeKick) return (p->GetPosition() - Vector3(GoalX(p), 0, 0)).GetLength() < FREEKICK_RANGE ? 1 : 2;
      return 0;
    }

    // dónde pica la pelota (distancia horizontal) con la misma física que HeightAtGoal
    float LandingDistance(float startZ, float speed, float vz, float spin, float *lateral) {
      const float dt = 0.01f, gravity = -9.81f, drag = 0.015f;
      float vx = speed, vy = 0, x = 0, y = 0, z = startZ;
      for (int i = 0; i < 600; i++) {
        vz += gravity * dt;
        float v = std::sqrt(vx * vx + vy * vy + vz * vz), k = std::max(0.0f, v - drag * v * v * dt) / std::max(v, 0.001f);
        vx *= k; vy *= k; vz *= k;
        float swerve = Realismo::MagnusK(v, spin) * spin;
        vx -= vy * swerve * dt; vy += vx * swerve * dt;
        x += vx * dt; y += vy * dt; z += vz * dt;
        if (z < 0.11f && vz < 0) break;
      }
      *lateral = y;
      return x;
    }

    // vuelo hasta la línea de gol con la misma gravedad, roce del aire y efecto Magnus que Ball (sin piques):
    // devuelve la altura al llegar; lateral = cuánto se corre hacia la izquierda de la dirección por el efecto
    // (spin = el valor que Ball calcula de SetRotation: rad/s * 0.7 de la mezcla / 100)
    // top = giro de arriba (mismas unidades que spin; positivo: golpe arriba, la pelota cae)
    float HeightAtGoal(float startZ, float speed, float vz, float dist, float spin = 0, float *lateral = 0, float top = 0) {
      const float dt = 0.01f, gravity = -9.81f, drag = 0.015f;
      float vx = speed, vy = 0, x = 0, y = 0, z = startZ;
      for (int i = 0; i < 500 && x < dist; i++) {
        vz += gravity * dt;
        float v = std::sqrt(vx * vx + vy * vy + vz * vz), k = std::max(0.0f, v - drag * v * v * dt) / std::max(v, 0.001f);
        vx *= k; vy *= k; vz *= k;
        // Magnus como Ball: v x (-giro), con el giro (0, top, spin) en ejes (adelante, izquierda, arriba)
        float c = Realismo::MagnusK(v, std::sqrt(spin * spin + top * top));
        float ax = -(vy * spin - vz * top) * c, ay = vx * spin * c, az = -vx * top * c;
        vx += ax * dt; vy += ay * dt; vz += az * dt;
        x += vx * dt; y += vy * dt; z += vz * dt;
      }
      if (lateral) *lateral = y;
      return z;
    }
  }

  void Attach(Match *match) {
    if (dots.empty()) {
      boost::intrusive_ptr < Resource<GeometryData> > geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/helpers/aim_dot.ase", true);
      for (int i = 0; i < DOTS; i++) {
        boost::intrusive_ptr<Geometry> d = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("aimDot", e_ObjectType_Geometry));
        GetScene3D()->CreateSystemObjects(d);
        d->SetGeometryData(geometry);
        d->SetLocalMode(e_LocalMode_Absolute);
        dots.push_back(d);
      }
    }
    for (auto &d : dots) { d->SetPosition(HIDDEN, false); match->GetDynamicNode()->AddObject(d); }
    if (!groundRing) {
      boost::intrusive_ptr < Resource<GeometryData> > geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/helpers/aim_ring_ground.ase", true);
      groundRing = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("aimRingGround", e_ObjectType_Geometry));
      GetScene3D()->CreateSystemObjects(groundRing);
      groundRing->SetGeometryData(geometry);
      groundRing->SetLocalMode(e_LocalMode_Absolute);
    }
    if (!ring) {
      boost::intrusive_ptr < Resource<GeometryData> > geometry = ResourceManagerPool::GetInstance().GetManager<GeometryData>(e_ResourceType_GeometryData)->Fetch("media/objects/helpers/aim_ring.ase", true);
      ring = static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject("aimRing", e_ObjectType_Geometry));
      GetScene3D()->CreateSystemObjects(ring);
      ring->SetGeometryData(geometry);
      ring->SetLocalMode(e_LocalMode_Absolute);
    }
    taker = 0; fired = false;
    ring->SetPosition(HIDDEN, false);
    groundRing->SetPosition(HIDDEN, false);
    match->GetDynamicNode()->AddObject(ring);
    match->GetDynamicNode()->AddObject(groundRing);
  }

  void Detach(Match *match) {
    Stop();
    if (ring) match->GetDynamicNode()->RemoveObject(ring);
    if (groundRing) match->GetDynamicNode()->RemoveObject(groundRing);
    for (auto &d : dots) match->GetDynamicNode()->RemoveObject(d);
  }

  void Shutdown() {
    if (ring) { ring->Exit(); ring.reset(); }
    if (groundRing) { groundRing->Exit(); groundRing.reset(); }
    for (auto &d : dots) d->Exit();
    dots.clear();
  }

  void Update(Match *match, Player *player, const Vector3 &input, float newPower) {
    if (fired) { if (taker == player) power = std::max(power, newPower); return; } // la carga sigue hasta el toque
    int mode = Mode(match, player);
    if (!mode) { if (taker == player) Stop(); return; }
    if (taker != player) {
      taker = player;
      ground = mode == 2;
      freeKick = ground || player->GetTeam()->GetController()->GetSetPieceType() == e_SetPiece_FreeKick;
      float toGoal = GoalX(player) > 0 ? 1 : -1;
      target = ground ? Vector3(GoalX(player) - toGoal * 7.0f, 0, 0) : Vector3(GoalX(player), 0, freeKick ? 1.4f : 0.9f); // córner: al punto penal
      curve = 0;
    }
    // las flechas son de la pantalla (x derecha, y arriba): la que apunta a lo ancho del arco, tal como se lo ve desde la
    // cámara, lo recorre; la otra sube o baja el aro (arriba o, con la cámara de costado, hacia el arco = más alto)
    Vector3 forward = (target - CreadoresCameraEye()).Get2D().GetNormalized(Vector3(GoalX(player) > 0 ? 1 : -1, 0, 0));
    Vector3 right(forward.coords[1], -forward.coords[0], 0);
    auto onScreen = [&](const Vector3 &w) { return Vector3(w.GetDotProduct(right), w.GetDotProduct(forward), 0); };
    Vector3 across = onScreen(Vector3(0, 1, 0)).GetNormalized(Vector3(1, 0, 0));
    Vector3 up(-across.coords[1], across.coords[0], 0);
    Vector3 upish = Vector3(0, 1, 0) + onScreen(Vector3(GoalX(player) > 0 ? 1 : -1, 0, 0));
    if (up.GetDotProduct(upish) < 0) up = -up;
    const float dt = 0.01f;
    if (ground) {
      if (spinView) curve = clamp(curve - input.coords[0] * 1.2f * dt, -1.0f, 1.0f);
      else if (newPower > 0) curve = clamp(curve + input.coords[0] * 1.4f * dt, -1.0f, 1.0f);
      else { // el círculo se mueve por el pasto tal como se ve en pantalla
        target += (right * input.coords[0] + forward * input.coords[1]) * 14.0f * dt;
        target.coords[0] = clamp(target.coords[0], -pitchHalfW, pitchHalfW);
        target.coords[1] = clamp(target.coords[1], -pitchHalfH, pitchHalfH);
        target.coords[2] = 0;
      }
      power = newPower;
      Show();
      DrawPath(match->GetBall()->Predict(0));
      return;
    }
    target.coords[0] = GoalX(player);
    if (spinView) {
      // modo efecto: el punto de golpe sigue a las flechas; pegarle a la derecha la curva a la izquierda (y al revés)
      curve = clamp(curve - input.coords[0] * 1.2f * dt, -1.0f, 1.0f);
      topspin = clamp(topspin + input.coords[1] * 1.2f * dt, -1.0f, 1.0f);
    } else if (freeKick && newPower > 0) {
      // cargando el tiro libre: izquierda / derecha (como se ven) le dan efecto; el aro queda quieto
      curve = clamp(curve + input.coords[0] * 1.4f * dt, -1.0f, 1.0f); // input es de la pantalla: x a la derecha
    } else {
      target.coords[1] = clamp(target.coords[1] + input.GetDotProduct(across) * 3.0f * dt, -goalHalfWidth - 0.8f, goalHalfWidth + 0.8f);
      target.coords[2] = clamp(target.coords[2] + input.GetDotProduct(up) * 1.6f * dt, 0.25f, goalHeight + 0.8f);
    }
    power = newPower;
    Show();
    DrawPath(match->GetBall()->Predict(0));
  }

  void ToggleSpinView() { spinView = !spinView; }
  bool SpinView() { return taker && !fired; }
  bool EditingSpin() { return spinView && taker; }

  void Spin(Player *player, const Vector3 &stick) {
    if (taker != player || fired || stick.GetLength() < 0.01f) return;
    const float dt = 0.01f; // cada 10 ms; pegarle a la derecha la curva a la izquierda, arriba la hace caer
    curve = clamp(curve - stick.coords[0] * 1.2f * dt, -1.0f, 1.0f);
    if (!ground) topspin = clamp(topspin + stick.coords[1] * 1.2f * dt, -1.0f, 1.0f);
  }
  float Topspin() { return topspin; }

  void Tick(Match *match) {
    if (!taker) return;
    if (fired ? match->GetActualTime_ms() > firedTime_ms + 3000 : !match->IsInSetPiece()) Stop();
  }

  float InwardCurve(const Vector3 &ballPos, const Vector3 &aim) {
    Vector3 dir = (aim - ballPos).Get2D().GetNormalized(Vector3(1, 0, 0));
    float inward = std::fabs(aim.coords[1]) > 0.5f ? -aim.coords[1] : -ballPos.coords[1]; // al centro; al medio, desde el costado
    if (std::fabs(inward) < 0.1f) return 1;
    return inward * -dir.coords[0] > 0 ? 1 : -1; // derecha de dir = (dir.y, -dir.x)
  }

  float Lateral(float startZ, float speed, float vz, float dist, float zRot) {
    float lateral = 0;
    HeightAtGoal(startZ, speed, vz, dist, zRot * 0.7f / 100.0f, &lateral);
    return lateral;
  }

  void Fire(Player *player, int how, bool isPlaced) {
    if (taker != player || fired) return;
    kind = how;
    placed = isPlaced;
    firedAim = target + Drift();
    // colocado sin efecto elegido: rosca hacia adentro (se ve en el cartel del efecto hasta que patea)
    if (placed && freeKick && !ground && std::fabs(curve) < 0.05f) curve = 0.8f * InwardCurve(player->GetTeam()->GetMatch()->GetBall()->Predict(0), firedAim);
    fired = true;
    firedTime_ms = player->GetTeam()->GetMatch()->GetActualTime_ms();
    HideDots(); // como el FC: la línea se va al patear
  }

  bool Active() { return taker != 0; }
  bool For(Player *player) { return taker && taker == player; }
  float Power() { return power; }
  float Curve() { return curve; }
  bool FreeKick() { return taker && freeKick; }
  bool Ground() { return taker && ground; }
  int TeamID() { return taker ? taker->GetTeam()->GetID() : -1; }
  Vector3 Target() { return target; }
  Vector3 RingPosition() { return Shown(); }

  namespace {
    // tiro al aro: velocidad para que llegue a aim con el efecto y el golpe elegidos, y su giro como Ball::SetRotation
    Vector3 RingShot(const Vector3 &ballPos, const Vector3 &aim, float pw, radian &zRot, radian &xRot, radian &yRot) {
      // efecto: curva a la derecha de la pantalla (vista desde atrás) = giro negativo alrededor del eje vertical
      zRot = -curve * CURVE_MAX; // también los penales
      float topRot = topspin * TOP_MAX;
      float spin = zRot * 0.7f / 100.0f, top = topRot * 0.7f / 100.0f; // como lo usa Ball: mezcla 0.7 de SetRotation y rad/ms x 10
      float speed = (13.0f + pw * 21.0f) * (placed ? 0.9f : 1.0f); // m/s; colocado, un poco más suave
      Vector3 flat = (aim - ballPos).Get2D();
      float dist = flat.GetLength();
      float lo = -6, hi = 16; // velocidad vertical: la que deja la pelota a la altura del aro al llegar a la línea
      for (int i = 0; i < 30; i++) {
        float mid = (lo + hi) * 0.5f;
        if (HeightAtGoal(ballPos.coords[2], speed, mid, dist, spin, 0, top) < aim.coords[2]) lo = mid; else hi = mid;
      }
      float vz = (lo + hi) * 0.5f, lateral = 0;
      HeightAtGoal(ballPos.coords[2], speed, vz, dist, spin, &lateral, top);
      // el efecto la corre de costado: se sale hacia el otro lado para que la curva termine en el aro
      Vector3 dir = flat.GetNormalized(Vector3(1, 0, 0)), left(-dir.coords[1], dir.coords[0], 0);
      dir = (flat - left * lateral).GetNormalized(dir);
      // giro de arriba alrededor del eje izquierdo de la salida; Ball lo arma como (-x, y, z) * 0.007
      xRot = topRot * dir.coords[1];
      yRot = topRot * dir.coords[0];
      return dir * speed + Vector3(0, 0, vz);
    }
  }

  // tiro libre de la CPU: por afuera de la barrera y cerrándose, con el mismo cálculo que el aro de una persona
  Vector3 CurledShot(const Vector3 &ballPos, const Vector3 &aim, float pw, float spin, radian &xRot, radian &yRot, radian &zRot) {
    const float oldCurve = curve, oldTop = topspin;
    const bool oldPlaced = placed;
    curve = spin; topspin = 0.35f; placed = false;
    Vector3 v = RingShot(ballPos, aim, pw, zRot, xRot, yRot);
    curve = oldCurve; topspin = oldTop; placed = oldPlaced;
    return v;
  }

  // la línea del recorrido del modo efecto: el vuelo con la física de Ball hasta la línea de gol (o el piso)
  void DrawPath(const Vector3 &ballPos) {
    if (!SpinView() || dots.empty()) { HideDots(); return; }
    radian zRot = 0, xRot = 0, yRot = 0;
    Vector3 v = ground ? GroundVelocity(ballPos, target, power > 0 ? power : 0.5f, 2, zRot)
                       : RingShot(ballPos, Shown(), power > 0 ? power : 0.55f, zRot, xRot, yRot); // sin cargar: media potencia
    Vector3 rot = Vector3(-xRot, yRot, zRot) * 0.007f, p = ballPos;
    const float dt = 0.01f, goalX = ground ? pitchHalfW + 5 : std::fabs(target.coords[0]);
    const int every = ground ? 3 : 2; // los centros vuelan más: puntos más separados
    int n = 0;
    for (int i = 0; i < 700 && n < DOTS; i++) {
      v.coords[2] += -9.81f * dt;
      float speed = v.GetLength(), k = std::max(0.0f, speed - 0.015f * speed * speed * dt) / std::max(speed, 0.001f);
      v *= k;
      float c = Realismo::MagnusK(speed, rot.GetLength());
      v += v.GetCrossProduct(-rot) * c * dt;
      p += v * dt;
      if (std::fabs(p.coords[0]) > goalX || (p.coords[2] < 0.11f && v.coords[2] < 0)) break;
      if (i % every == every - 1) dots[n++]->SetPosition(p, false);
    }
    HideDots(n);
  }

  namespace {
    // córner / tiro libre lejano: velocidad para que pique en aim (how 1 al hueco, 2 centro; la carga elige la comba)
    Vector3 GroundVelocity(const Vector3 &ballPos, const Vector3 &aim, float charge, int how, radian &zRot) {
      zRot = -curve * CURVE_MAX;
      float spin = zRot * 0.7f / 100.0f;
      Vector3 flat = (aim - ballPos).Get2D();
      float dist = flat.GetLength(), lateral = 0;
      Vector3 dir = flat.GetNormalized(Vector3(1, 0, 0)), left(-dir.coords[1], dir.coords[0], 0);
      float elevation = how == 1 ? 0.35f - charge * 0.17f : 0.79f - charge * 0.44f; // rad
      float lo = 2, hi = 45; // velocidad que hace picar la pelota en el punto
      for (int i = 0; i < 30; i++) {
        float mid = (lo + hi) * 0.5f;
        if (LandingDistance(ballPos.coords[2], mid * std::cos(elevation), mid * std::sin(elevation), spin, &lateral) < dist) lo = mid; else hi = mid;
      }
      float speed = (lo + hi) * 0.5f;
      LandingDistance(ballPos.coords[2], speed * std::cos(elevation), speed * std::sin(elevation), spin, &lateral);
      dir = (flat - left * lateral).GetNormalized(dir); // el efecto la corre: sale hacia el otro lado
      return dir * (speed * std::cos(elevation)) + Vector3(0, 0, speed * std::sin(elevation));
    }
  }

  Vector3 ShotVector(Player *player, const Vector3 &ballPos, radian &zRot, radian *xRot, radian *yRot) {
    if (ground) {
      // la carga elige la comba: centro de bombeado (45°) a tenso (20°); al hueco más bajo; el pase corto, casi por el piso
      const float charge = power; // Stop() lo borra
      float over = clamp((charge - 0.85f) / 0.15f, 0.0f, 1.0f);
      float skill = clamp(player->GetStat("technical_highpass"), 0.0f, 1.0f), spread = 0.3f + (1.0f - skill) * 1.2f + over * 3.0f;
      Vector3 aim = target + Vector3(random(-spread, spread), random(-spread, spread), 0);
      if (kind == 0) { // rueda: la frena el pasto
        zRot = -curve * CURVE_MAX;
        Vector3 flat = (aim - ballPos).Get2D();
        Stop();
        return flat.GetNormalized(Vector3(1, 0, 0)) * (4.0f + flat.GetLength() * 0.55f) + Vector3(0, 0, 0.5f);
      }
      Vector3 v = GroundVelocity(ballPos, aim, charge, kind, zRot);
      Stop();
      return v;
    }
    // lo que se ve es lo que sale, como el FIFA: la pelota va adonde estaba el aro (con su temblor) al patear;
    // solo pasarse de potencia (zona roja) la abre y la manda arriba
    Vector3 aim = fired ? firedAim : target + Drift();
    float over = clamp((power - 0.85f) / 0.15f, 0.0f, 1.0f);
    float spread = 0.04f + over * 0.6f;
    aim.coords[1] += random(-spread, spread);
    aim.coords[2] += random(-spread * 0.5f, spread) + over * 0.9f;
    float x = 0, y = 0;
    Vector3 v = RingShot(ballPos, aim, power, zRot, x, y);
    if (xRot) *xRot = x;
    if (yRot) *yRot = y;
    Stop();
    return v;
  }

}
