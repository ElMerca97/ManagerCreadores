#include "ciudadpages.hpp"

#include <cmath>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL2_rotozoom.h>

#include "../ciudad/ciudad.hpp"
#include "../lang.hpp"
#include "../main.hpp"
#include "legend.hpp"
#include "legendpages.hpp"
#include "menutask.hpp"
#include "pagefactory.hpp"
#include "uistyle.hpp"
#include "widgets/playercard.hpp"
#include "base/utils.hpp"
#include "managers/environmentmanager.hpp"
#include "managers/usereventmanager.hpp"
#include "utils/database.hpp"

namespace {

  const float MPP = 1.5f, MX0 = -960, MY1 = 960; // mapa.png: metros por píxel y esquina de arriba a la izquierda (tools/ciudad/ciudad.py)

  SDL_Surface *Mapa() { // una sola vez en memoria (11 MB)
    static SDL_Surface *mapa = 0;
    if (!mapa) if (SDL_Surface *s = IMG_Load("media/objects/ciudad/mapa.png")) { mapa = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_RGBA32, 0); SDL_FreeSurface(s); }
    return mapa;
  }

  Uint32 Color(const SDL_Surface *s, const Vector3 &c) { return SDL_MapRGBA(s->format, Uint8(c.coords[0]), Uint8(c.coords[1]), Uint8(c.coords[2]), 255); }

  void Disco(SDL_Surface *s, float cx, float cy, float r, Uint32 color) {
    for (int y = std::max(0, int(cy - r)); y <= std::min(s->h - 1, int(cy + r)); y++) for (int x = std::max(0, int(cx - r)); x <= std::min(s->w - 1, int(cx + r)); x++)
      if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r) ((Uint32*)((Uint8*)s->pixels + y * s->pitch))[x] = color;
  }
  void Punto(SDL_Surface *s, float x, float y, float r, const Vector3 &c) { Disco(s, x, y, r + 1.5f, Color(s, Vector3(20, 26, 24))); Disco(s, x, y, r, Color(s, c)); }
  void Flecha(SDL_Surface *s, float cx, float cy, float rumbo, float r, const Vector3 &c) { // hacia dónde mira el jugador
    float fx = -std::sin(rumbo), fy = -std::cos(rumbo); // en la imagen, y va para abajo
    for (int pasada = 0; pasada < 2; pasada++) for (float a = 0; a <= 1; a += 0.04f) {
      float w = (1 - a) * r * 0.62f + (pasada ? 0 : 1.6f), b = a * r * 1.9f - r * 0.8f;
      for (float t = -w; t <= w; t += 0.5f) Disco(s, cx + fx * b - fy * t, cy + fy * b + fx * t, 0.8f, Color(s, pasada ? c : Vector3(20, 26, 24)));
    }
  }

  const char *TIPOS[10][3] = { { "casa", "Mi casa", "My home" }, { "cancha", "Cancha", "Pitch" }, { "estadio", "Estadio", "Stadium" }, { "sede", "Sede", "Club" }, { "comida", "Comida", "Food" },
                              { "deportes", "Casa de deportes", "Sports shop" }, { "barberia", "Barbería", "Barber" }, { "gimnasio", "Gimnasio", "Gym" }, { "vehiculos", "Automotora", "Car dealer" }, { "vista", "", "" } };
  const Vector3 COLORES[10] = { Vector3(60, 130, 230), Vector3(40, 150, 70), Vector3(212, 167, 58), Vector3(200, 50, 50), Vector3(235, 130, 40), Vector3(150, 80, 190), Vector3(230, 110, 160), Vector3(60, 170, 180), Vector3(70, 70, 80), Vector3(120, 120, 120) };
  int Tipo(const std::string &t) { for (int i = 0; i < 10; i++) if (t == TIPOS[i][0]) return i; return 9; }

  std::string Hora(float minuto) { int m = int(minuto) % 1440; char b[8]; snprintf(b, sizeof(b), "%02d:%02d", m / 60, m % 60); return b; }
  std::string Metros(float d) { return d < 1000 ? int_to_str(int(d / 10) * 10) + " m" : real_to_str(int(d / 100) / 10.0f).substr(0, 3) + " km"; }

  std::string Vehiculo(int i) { std::string s = Tr(Ciudad::Datos(i).es, Ciudad::Datos(i).en); s[0] = tolower(s[0]); return s; }

  std::string Logo(int teamID) {
    DatabaseResult *r = GetDB()->Query("select logo_url from teams where id = " + int_to_str(teamID));
    std::string url = r->data.empty() ? "" : "databases/default/" + r->data[0][0];
    delete r;
    return url;
  }

  std::vector<std::string> Renglones(const std::string &texto, size_t ancho) {
    std::vector<std::string> out(1);
    for (size_t i = 0; i < texto.size();) {
      size_t j = std::min(texto.find(' ', i), texto.size());
      if (!out.back().empty() && out.back().size() + 1 + j - i > ancho) out.push_back("");
      out.back() += (out.back().empty() ? "" : " ") + texto.substr(i, j - i);
      i = j + 1;
    }
    return out;
  }

  // los vecinos de la calle (ciudad/transito.cpp): se los cruza siempre con el mismo nombre. Van uno y una, como sus modelos
  const char *VECINOS[12] = { "Don Walter", "Noelia", "Nico", "Lucía", "El Negro Silva", "Karina", "Washington", "Doña Marta", "Santi", "Vale", "Rubén", "Doña Elsa" };

  // qué te dice: mira la hora, tu club, si hay partido, cómo venís de energía y en qué andás. No repite la última
  std::string Frase(const Ciudad::Estado &e) {
    const Legend::Life l = Legend::Today();
    const Legend::Info info = Legend::Get();
    const std::string nombre = info.firstName, club = info.club >= 0 ? Legend::TeamName(info.club) : "";
    const int h = int(e.minuto / 60) % 24;
    std::vector<std::string> f;
    auto di = [&](const std::string &es, const std::string &en, int peso = 1) { while (peso-- > 0) f.push_back(Tr(es, en)); };
    const bool firmado = info.state == Legend::Signed && !club.empty();
    if (l.matchToday()) {
      di("¡Hoy se juega, " + nombre + "! Toda la cuadra va a la cancha.", "Match day, " + nombre + "! The whole block is going.", 3);
      di("Dejá todo hoy, que mi cuñado apostó un asado.", "Give it everything today, my brother-in-law bet a barbecue on it.", 2);
      if (firmado) di("¡Vamo' arriba " + club + "!", "Come on " + club + "!", 3);
      di("¿Qué hacés caminando? ¡Tenés partido!", "What are you doing walking around? You have a match!", 2);
    }
    if (info.state == Legend::Offer) di("Me dijeron que " + club + " te quiere. ¡Firmá, bo!", "I heard " + club + " wants you. Sign it!", 5);
    if (info.state == Legend::Trial) di("¿Así que te prueban en " + club + "? Jugá tranquilo.", "So " + club + " is giving you a trial? Just play your game.", 4);
    if (info.state == Legend::FreeAgent) {
      di("¿Todavía sin club? Con lo que jugás en la canchita...", "Still no club? With the way you play down the park...", 2);
      di("Andá por las sedes, siempre falta alguien que corra.", "Try the clubs, they always need someone who runs.", 2);
    }
    if (firmado) {
      di("Yo soy de " + club + " desde que nací. No nos falles.", "I've been a " + club + " fan all my life. Don't let us down.", 2);
      if (info.goals > 0) di("¡Qué gol hiciste el otro día! Lo grité hasta en la feria.", "What a goal the other day! I screamed it at the market.", 2);
      if (info.matches > 2 && info.goals == 0) di("El gol ya va a venir, botija. Seguí metiendo.", "The goal will come, kid. Keep at it.", 2);
      if (info.lastRating >= 7.5f) di("La rompiste el último partido.", "You were on fire last match.", 3);
      if (info.lastRating > 0 && info.lastRating < 5.5f) di("El último partido no fue tu día. Pasa.", "Last match wasn't your day. It happens.", 3);
    }
    if (l.energy < 30) di("Tenés una cara de cansado... Andá a dormir.", "You look exhausted... Go get some sleep.", 4);
    if (l.energy < 50) di("Comete algo, que así no aguantás ni un tiempo.", "Eat something, you won't last a half like that.", 2);
    if (l.money > 20000) di("Con esa plata invitá una ronda, ¿no?", "With that money you could buy a round, right?", 2);
    if (l.money < 200) di("¿Andás corto? El que gana, cobra. A entrenar.", "Short on cash? Winners get paid. Go train.", 2);
    if (l.vehicle > 0) di("Lindo vehículo te compraste. No lo dejes en doble fila.", "Nice ride you got. Don't double-park it.");
    else if (l.day > 3) di("¿Siempre a pie? En la automotora hay monopatines baratos.", "Always on foot? The dealer has cheap scooters.");
    if (l.boots > 0) di("¡Qué botines! ¿Son nuevos?", "Nice boots! Are they new?");
    if (h >= 5 && h < 12) { di("Buen día, " + nombre + ". ¿Ya tomaste mate?", "Morning, " + nombre + ". Had your mate yet?", 2); di("¡Qué mañana! Ideal para salir a correr.", "What a morning! Perfect for a run."); di("Voy a buscar bizcochos antes de que se terminen.", "Off to get pastries before they run out."); }
    if (h >= 12 && h < 15) { di("Hora de comer: un chivito y a la siesta.", "Lunch time: a chivito and then a nap.", 2); di("A esta hora no anda ni el loro.", "Not a soul out at this hour."); }
    if (h >= 15 && h < 19) { di("Buenas tardes, " + nombre + ". ¿Vas a la cancha?", "Afternoon, " + nombre + ". Off to the pitch?", 2); di("Mirá cómo viene bajando el sol... Lindo para un picado.", "Look at that sun going down... Nice for a kickabout."); }
    if (h >= 18 && h < 23) { di("Se escuchan los tambores en la plaza. ¡Hay candombe!", "Hear the drums in the square? It's candombe night!", 2); di("Refrescó. Llevate un abrigo.", "It's getting chilly. Take a coat."); }
    if (h >= 21 || h < 5) { di("¿A esta hora en la calle? Mañana hay que entrenar.", "Out at this hour? You have training tomorrow.", 3); di("Buenas noches. Ojo con el perro de la esquina.", "Good night. Watch out for the dog on the corner."); }
    di("Dicen que de acá salió más de un crack.", "They say more than one star came from here.");
    di("Si llegás a Primera, acordate del barrio.", "If you make it to the top, remember the neighbourhood.");
    di("El sábado hay feria. Traigo pescado fresco.", "There's a market on Saturday. I'll bring fresh fish.");
    static std::string ultima;
    std::string s;
    for (int i = 0; i < 8 && (s.empty() || s == ultima); i++) s = f[rand() % f.size()];
    return ultima = s;
  }
}

// ---------- la calle

CiudadPage::CiudadPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Gui2WindowManager *wm = windowManager;
  Ciudad::Aspecto(LegendLook()); // volviendo de la barbería o de firmar con un club
  const float mw = 17, mh = mw * wm->GetAspectRatio();
  // arriba a la izquierda: día y hora, energía, plata y experiencia; al lado, qué conviene hacer
  UiStyle::Panel(wm, this, "ciudad_bg", 2, 3, 25, 13);
  hora = UiStyle::Text(wm, this, "ciudad_hora", 3.2f, 4, 3.2f, "-", UiStyle::GOLD);
  UiStyle::Text(wm, this, "ciudad_en", 3.2f, 8.4f, 2.0f, Tr("Energía", "Energy"), UiStyle::MUTED);
  UiStyle::Image(wm, this, "ciudad_barra0", 9.2f, 8.9f, 16.6f, 1.4f, "media/menu/backgrounds/black.png");
  barra = UiStyle::Image(wm, this, "ciudad_barra", 9.2f, 8.9f, 16.6f, 1.4f, "media/textures/orange.jpg");
  plata = UiStyle::Text(wm, this, "ciudad_plata", 3.2f, 11.8f, 2.6f, "-");
  UiStyle::Panel(wm, this, "ciudad_metabg", 28, 3, 70, 5);
  meta = UiStyle::Text(wm, this, "ciudad_meta", 29.2f, 4.1f, 2.5f, Legend::Goal());
  meta->SetMaxWidth(67.5f);
  // abajo a la izquierda, el minimapa (norte arriba) y la calle
  mapa = new Gui2Image(wm, "ciudad_mapa", 2, 92 - mh, mw, mh);
  this->AddView(mapa);
  mapa->Show();
  UiStyle::Panel(wm, this, "ciudad_callebg", 2, 92.4f, 30, 5);
  calle = UiStyle::Text(wm, this, "ciudad_calle", 3, 93.4f, 2.4f, " ");
  calle->SetMaxWidth(28);
  lejos = UiStyle::Text(wm, this, "ciudad_lejos", 2 + mw + 1, 88.5f, 2.3f, " ", UiStyle::GOLD);
  accion = UiStyle::Centered(wm, this, "ciudad_accion", 50, 84, 3.4f, " ", 60, UiStyle::GOLD);
  velocidad = UiStyle::Text(wm, this, "ciudad_velocidad", 2 + mw + 1, 83.5f, 3.6f, " ");
  ayuda = UiStyle::Text(wm, this, "ciudad_ayuda", 40, 94, 1.9f, " ");
  ayuda->SetMaxWidth(58);

  globo = UiStyle::Image(wm, this, "ciudad_globo", 27, 66, 46, 12.5f, "media/menu/ui/panel.png"); // sin el borde de Panel: se muestra y se esconde
  quien = UiStyle::Text(wm, this, "ciudad_quien", 28.5f, 67.2f, 2.3f, " ", UiStyle::GOLD);
  for (int i = 0; i < 2; i++) dicho[i] = UiStyle::Text(wm, this, "ciudad_dicho" + int_to_str(i), 28.5f, 70.6f + i * 3.3f, 2.4f, " ");
  Hablar("", "");
  charla = Ciudad::Ver().charla;

  if (pageData.properties && pageData.properties->GetInt("news", 0) && !Legend::News().empty()) {
    std::vector<std::string> l = Renglones(Legend::News(), 92);
    aviso.push_back(UiStyle::Panel(wm, this, "ciudad_avisobg", 18, 22, 64, 4 + l.size() * 3.2f));
    for (size_t i = 0; i < l.size(); i++) aviso.push_back(UiStyle::Text(wm, this, "ciudad_aviso" + int_to_str(i), 20, 24 + i * 3.2f, 2.2f, l[i]));
  }
  if (!Ciudad::Ver().lista) {
    float sx, sw;
    UiStyle::ScreenSpan(wm, sx, sw);
    tapa = UiStyle::Image(wm, this, "ciudad_tapa", sx, 0, sw, 100, "media/menu/backgrounds/arena.jpg");
    cargando = UiStyle::Centered(wm, this, "ciudad_cargando", 50, 46, 5, Tr("Llegando a Maldonado...", "Arriving in Maldonado..."), 80, UiStyle::GOLD);
  }
  guardado = EnvironmentManager::GetInstance().GetTime_ms();
  Datos();
  this->SetFocus();
  this->Show();
}

CiudadPage::~CiudadPage() { Ciudad::Control(false); }

void CiudadPage::Hablar(const std::string &nombre, const std::string &que) {
  std::vector<std::string> l = Renglones(que, 52);
  if (!que.empty()) Log(e_Notice, "Ciudad", "vecino", nombre + ": " + que);
  quien->SetCaption(nombre.empty() ? " " : nombre);
  for (int i = 0; i < 2; i++) dicho[i]->SetCaption(i < (int)l.size() && !l[i].empty() ? l[i] : " ");
  std::vector<Gui2View*> v = { globo, quien, dicho[0], dicho[1] };
  for (Gui2View *w : v) if (que.empty()) w->Hide(); else w->Show();
  dichoHasta = que.empty() ? 0 : EnvironmentManager::GetInstance().GetTime_ms() + 5500;
}

void CiudadPage::Datos() {
  Ciudad::Estado e = Ciudad::Ver();
  Legend::Life l = Legend::Today();
  Ciudad::Fiesta(l.matchToday());
  hora->SetCaption(Tr("Día ", "Day ") + int_to_str(l.day) + "  ·  " + Hora(e.minuto));
  plata->SetCaption("$" + int_to_str(l.money) + "   ·   " + int_to_str(l.xp) + " XP");
  std::string t = e.manejando ? Tr("Arriba: acelerar  ·  Abajo: frenar  ·  Costados: doblar  ·  H: bocina  ·  M: mapa  ·  Click derecho: cámara", "Up: accelerate  ·  Down: brake  ·  Sides: steer  ·  H: horn  ·  M: map  ·  Right click: camera")
                              : Tr("Flechas: caminar  ·  E: correr  ·  C: despacio  ·  M: mapa  ·  Click derecho: cámara  ·  Esc: Mi carrera", "Arrows: walk  ·  E: run  ·  C: slow  ·  M: map  ·  Right click: camera  ·  Esc: My career");
  if (ayuda->GetCaption() != t) ayuda->SetCaption(t);
  t = e.manejando ? int_to_str(int(std::fabs(e.velocidad) * 3.6f + 0.5f)) + " km/h" : " ";
  if (velocidad->GetCaption() != t) velocidad->SetCaption(t);
  if (energia != int(e.energia)) { energia = int(e.energia); barra->SetSize(std::max(0.2f, 16.6f * energia / 100), 1.4f); barra->Redraw(); }
  if (calle->GetCaption() != (e.calle.empty() ? "Maldonado" : e.calle)) calle->SetCaption(e.calle.empty() ? "Maldonado" : e.calle);
  std::string d = " ";
  if (e.destino >= 0 && e.destino < (int)Ciudad::Lugares().size()) {
    const Ciudad::Lugar &p = Ciudad::Lugares()[e.destino];
    float m = std::hypot(p.x - e.x, p.y - e.y);
    d = p.nombre + ": " + Metros(m);
    if (m < 12 || e.cerca == e.destino) { Ciudad::Destino(-1); d = " "; }
  }
  if (lejos->GetCaption() != d) lejos->SetCaption(d);
}

void CiudadPage::Minimapa() {
  SDL_Surface *m = Mapa();
  if (!m) return;
  Ciudad::Estado e = Ciudad::Ver();
  boost::intrusive_ptr<Image2D> im = mapa->GetImage2D();
  boost::intrusive_ptr< Resource<Surface> > r = im->GetImage();
  r->resourceMutex.lock();
  SDL_Surface *s = r->GetResource()->GetData();
  const float lado = 190, ppm = s->w / lado; // metros que se ven y píxeles por metro
  const Uint32 fuera = Color(s, Vector3(196, 212, 180));
  for (int y = 0; y < s->h; y++) {
    Uint32 *d = (Uint32*)((Uint8*)s->pixels + y * s->pitch);
    int my = int((MY1 - (e.y + (s->h * 0.5f - y) / ppm)) / MPP);
    for (int x = 0; x < s->w; x++) {
      int mx = int((e.x + (x - s->w * 0.5f) / ppm - MX0) / MPP);
      d[x] = mx < 0 || my < 0 || mx >= m->w || my >= m->h ? fuera : ((Uint32*)((Uint8*)m->pixels + my * m->pitch))[mx];
      if (x < 2 || y < 2 || x >= s->w - 2 || y >= s->h - 2) d[x] = Color(s, UiStyle::GOLD);
    }
  }
  const std::vector<Ciudad::Lugar> &l = Ciudad::Lugares();
  float rp = std::max(3.0f, s->w * 0.018f);
  auto poner = [&](float lx, float ly, float radio, const Vector3 &color, bool borde) {
    float x = s->w * 0.5f + (lx - e.x) * ppm, y = s->h * 0.5f - (ly - e.y) * ppm, q = radio + 3;
    if (!borde && (x < q || y < q || x > s->w - q || y > s->h - q)) return;
    float k = std::max(std::fabs(x - s->w * 0.5f) / (s->w * 0.5f - q), std::fabs(y - s->h * 0.5f) / (s->h * 0.5f - q)); // el destino lejano, en el borde
    if (k > 1) { x = s->w * 0.5f + (x - s->w * 0.5f) / k; y = s->h * 0.5f + (y - s->h * 0.5f) / k; }
    Punto(s, x, y, radio, color);
  };
  for (size_t i = 0; i < l.size(); i++) if (l[i].tipo != "vista") poner(l[i].x, l[i].y, rp, COLORES[Tipo(l[i].tipo)], false);
  if (e.vehiculo && !e.manejando) poner(e.vx, e.vy, rp * 1.3f, Vector3(255, 255, 255), true); // dónde quedó tu vehículo
  if (e.destino >= 0) poner(l[e.destino].x, l[e.destino].y, rp * 1.6f, Vector3(255, 210, 60), true);
  Flecha(s, s->w * 0.5f, s->h * 0.5f, e.rumbo, s->w * 0.035f, Vector3(255, 255, 255));
  r->resourceMutex.unlock();
  im->OnChange();
}

void CiudadPage::Process() {
  Gui2Page::Process();
  if (!IsVisible()) return;
  Ciudad::Estado e = Ciudad::Ver();
  unsigned long ahora = EnvironmentManager::GetInstance().GetTime_ms();
  if (tapa) {
    if (!e.lista) return;
    tapa->Hide(); cargando->Hide();
    tapa = 0;
  }
  if (!e.control) Ciudad::Control(true);
  if (!aviso.empty()) {
    if (!avisoHasta) avisoHasta = ahora + 12000;
    if (ahora > avisoHasta) { for (Gui2View *v : aviso) v->Hide(); aviso.clear(); }
  }
  if (e.charla != charla) { if (e.charla > 0) Hablar(VECINOS[e.vecino % 12], Frase(e)); charla = e.charla; }
  if (dichoHasta && ahora > dichoHasta) Hablar("", "");
  if (UserEventManager::GetInstance().GetKeyboardState(SDLK_h)) { UserEventManager::GetInstance().SetKeyboardState(SDLK_h, false); if (e.manejando) Ciudad::Bocina(); }
  if (vuelta % 5 == 0) Minimapa();   // los pasos son de 10 ms
  if (vuelta % 25 == 0) Datos();
  if (vuelta % 500 == 0) meta->SetCaption(Legend::Goal());
  vuelta++;
  const int que = e.manejando ? (std::fabs(e.velocidad) < 2 ? -2 : -3) : e.alVehiculo ? -4 : e.cerca;
  if (que != cerca) {
    cerca = que;
    std::string t = " ";
    if (cerca >= 0) {
      const Ciudad::Lugar &l = Ciudad::Lugares()[cerca];
      t = l.tipo == "vista" ? l.nombre : std::string("Enter: ") + (l.tipo == "cancha" ? Tr("entrenar o jugar en ", "train or play at ") : Tr("entrar a ", "enter ")) + l.nombre;
    }
    if (cerca == -2) t = Tr("Enter: bajarte", "Enter: get off");
    if (cerca == -4) t = Tr("Enter: subir a tu ", "Enter: use your ") + Vehiculo(e.vehiculo);
    accion->SetCaption(t);
    accion->SetPosition(50 - accion->GetTextWidthPercent() * 0.5f, 84);
  }
  if (ahora - guardado > 10000) { guardado = ahora; Legend::SaveCity(); }
  if (UserEventManager::GetInstance().GetKeyboardState(SDLK_m)) {
    UserEventManager::GetInstance().SetKeyboardState(SDLK_m, false);
    CreatePage(e_PageID_Ciudad_Mapa);
    return;
  }
  for (IHIDevice *c : GetControllers()) if (c->GetDeviceType() == e_HIDeviceType_Gamepad && c->GetButton(e_ButtonFunction_Select) && !c->GetPreviousButtonState(e_ButtonFunction_Select)) { CreatePage(e_PageID_Ciudad_Mapa); return; }
  if (e.minuto >= Legend::PASS_OUT) {
    Legend::Sleep(true);
    Properties p;
    p.Set("news", 1);
    windowManager->GetPagePath()->Clear();
    CreatePage(e_PageID_Ciudad, p);
  }
}

void CiudadPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (tapa) return;
  if (event->IsEscape()) { Legend::SaveCity(); CreatePage(e_PageID_Legend); return; }
  if (event->IsActivate()) {
    Ciudad::Estado e = Ciudad::Ver();
    if (e.manejando || e.alVehiculo) { Ciudad::Subir(); return; }
    int c = e.cerca;
    if (c < 0 || Ciudad::Lugares()[c].tipo == "vista") return;
    Legend::SaveCity();
    Properties p;
    p.Set("lugar", c);
    CreatePage(e_PageID_Ciudad_Lugar, p);
  }
}

// ---------- el mapa grande

CiudadMapaPage::CiudadMapaPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Gui2WindowManager *wm = windowManager;
  const std::vector<Ciudad::Lugar> &l = Ciudad::Lugares();
  Ciudad::Estado e = Ciudad::Ver();
  UiStyle::Title(wm, this, "ciudadmapa_title", 8, 5, Tr("Mapa de Maldonado", "Map of Maldonado"));
  UiStyle::Hints(wm, this, "ciudadmapa_hints", Tr("Flechas: elegir  ·  Enter: marcar el camino  ·  Esc: volver", "Arrows: select  ·  Enter: set route  ·  Esc: back"));

  // destinos: lo que más se usa y las 20 sedes
  struct Destino { std::string texto; int lugar; };
  std::vector<Destino> d;
  auto cerca = [&](const char *tipo, const std::string &t) { int i = Ciudad::Buscar(tipo, e.x, e.y); if (i >= 0) d.push_back({ t, i }); };
  if (Legend::MatchPlace() >= 0) d.push_back({ Tr("Mi próximo partido", "My next match"), Legend::MatchPlace() });
  cerca("casa", Tr("Mi casa", "My home"));
  cerca("cancha", Tr("Cancha más cercana", "Nearest pitch"));
  cerca("comida", Tr("Comer algo", "Get some food"));
  cerca("gimnasio", Tr("Gimnasio", "Gym"));
  cerca("deportes", Tr("Casa de deportes", "Sports shop"));
  cerca("barberia", Tr("Barbería", "Barber"));
  cerca("vehiculos", Tr("Automotora", "Car dealer"));
  size_t utiles = d.size();
  for (size_t i = 0; i < l.size(); i++) if (l[i].tipo == "sede") d.push_back({ l[i].nombre, (int)i });

  // mapa a la izquierda, con todos los lugares marcados
  const float W = 60;
  SDL_Surface *m = Mapa();
  float H = W * wm->GetAspectRatio() * (m ? (float)m->h / m->w : 0.65f);
  Gui2Image *im = new Gui2Image(wm, "ciudadmapa_mapa", 3, 14, W, H);
  this->AddView(im);
  im->Show();
  if (m) {
    boost::intrusive_ptr< Resource<Surface> > r = im->GetImage2D()->GetImage();
    r->resourceMutex.lock();
    SDL_Surface *s = r->GetResource()->GetData();
    SDL_Surface *z = zoomSurface(m, (double)s->w / m->w, (double)s->h / m->h, 1);
    SDL_SetSurfaceBlendMode(z, SDL_BLENDMODE_NONE);
    SDL_BlitSurface(z, 0, s, 0);
    SDL_FreeSurface(z);
    float k = s->w / (m->w * MPP);
    auto en = [&](float x, float y, float &px, float &py) { px = (x - MX0) * k; py = (MY1 - y) * k; };
    float px, py;
    for (const Ciudad::Lugar &p : l) if (p.tipo != "vista") { en(p.x, p.y, px, py); Punto(s, px, py, p.tipo == "comida" ? 1.6f : 3.2f, COLORES[Tipo(p.tipo)]); }
    if (e.destino >= 0) { en(l[e.destino].x, l[e.destino].y, px, py); Punto(s, px, py, 6, Vector3(255, 210, 60)); }
    if (e.vehiculo && !e.manejando) { en(e.vx, e.vy, px, py); Punto(s, px, py, 4.5f, Vector3(255, 255, 255)); }
    en(e.x, e.y, px, py);
    Flecha(s, px, py, e.rumbo, 9, Vector3(255, 255, 255));
    r->resourceMutex.unlock();
    im->GetImage2D()->OnChange();
  }
  float lx = 3;
  for (int i = 0; i < 9; i++) { // referencias
    UiStyle::Text(wm, this, "ciudadmapa_ref" + int_to_str(i), lx, 15 + H, 1.75f, i == 5 ? Tr("Deportes", "Sports") : i == 8 ? Tr("Autos", "Cars") : Tr(TIPOS[i][1], TIPOS[i][2]), COLORES[i] * 0.6f + Vector3(255) * 0.4f);
    lx += 7.1f;
  }
  UiStyle::Text(wm, this, "ciudadmapa_osm", 3, 18.5f + H, 1.7f, Tr("Calles y edificios: © colaboradores de OpenStreetMap", "Streets and buildings: © OpenStreetMap contributors"), UiStyle::MUTED);

  auto boton = [&](const Destino &q, int n, float x, float y, float w) {
    float dist = std::hypot(l[q.lugar].x - e.x, l[q.lugar].y - e.y);
    Gui2Button *b = new Gui2Button(wm, "ciudadmapa_b" + int_to_str(n), x, y, w, 4.2f, q.texto + "  " + Metros(dist));
    this->AddView(b);
    b->Show();
    b->SetTextSize(2.0f);
    int lugar = q.lugar;
    b->sig_OnClick.connect([this, lugar](Gui2Button*) { Ciudad::Destino(lugar); Volver(); });
    nav.push_back(b);
  };
  UiStyle::Text(wm, this, "ciudadmapa_t1", 65, 13.5f, 2.2f, Tr("¿A DÓNDE VAS?", "WHERE TO?"), UiStyle::GOLD);
  for (size_t i = 0; i < utiles; i++) boton(d[i], i, 65 + (i % 2) * 16.3f, 17 + (i / 2) * 4.8f, 15.8f);
  float y0 = 17 + ((utiles + 1) / 2) * 4.8f + 1;
  UiStyle::Text(wm, this, "ciudadmapa_t2", 65, y0, 2.2f, Tr("SEDES DE LOS CLUBES", "CLUB HEADQUARTERS"), UiStyle::GOLD);
  for (size_t i = utiles; i < d.size(); i++) boton(d[i], i, 65 + ((i - utiles) % 2) * 16.3f, y0 + 3.5f + ((i - utiles) / 2) * 4.8f, 15.8f);
  nav[0]->SetFocus();
  this->Show();
}

void CiudadMapaPage::Volver() { windowManager->GetPagePath()->Clear(); CreatePage(e_PageID_Ciudad); }

void CiudadMapaPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape()) { Volver(); return; }
  Vector3 d = event->GetDirection();
  if (d.coords[0] != 0 || d.coords[1] != 0) { UiStyle::NavigateNearest(nav, d); return; }
  Gui2Page::ProcessWindowingEvent(event);
}

// ---------- adentro de un lugar

void CiudadLugarPage::Opcion(const std::string &texto, std::function<void()> fn, bool activa) {
  Gui2Button *b = new Gui2Button(windowManager, "lugar_b" + int_to_str(nav.size()) + (activa ? "" : "x") + int_to_str(int(y * 10)), 27, y, 46, 5.4f, texto);
  this->AddView(b);
  b->Show();
  b->SetTextSize(2.6f);
  y += 6.4f;
  if (!activa) { b->SetActive(false); return; }
  b->sig_OnClick.connect([fn](Gui2Button*) { fn(); });
  nav.push_back(b);
}

void CiudadLugarPage::Otra(const std::string &mensaje) {
  Properties p;
  p.Set("lugar", lugar);
  p.Set("mensaje", mensaje);
  windowManager->GetPagePath()->Clear();
  CreatePage(e_PageID_Ciudad_Lugar, p);
}

void CiudadLugarPage::Salir() { windowManager->GetPagePath()->Clear(); CreatePage(e_PageID_Ciudad); }

CiudadLugarPage::CiudadLugarPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Gui2WindowManager *wm = windowManager;
  lugar = pageData.properties ? pageData.properties->GetInt("lugar", -1) : -1;
  std::string mensaje = pageData.properties ? pageData.properties->Get("mensaje", "") : "";
  if (lugar < 0 || lugar >= (int)Ciudad::Lugares().size()) lugar = std::max(0, Ciudad::Buscar("casa", 0, 0));
  const Ciudad::Lugar &l = Ciudad::Lugares()[lugar];
  Legend::Life v = Legend::Today();
  Legend::Info info = Legend::Get();
  int hora = int(v.minute) / 60;
  const bool hoyAca = v.matchToday() && Legend::MatchPlace() == lugar && info.state != Legend::Offer;

  UiStyle::Panel(wm, this, "lugar_bg", 24, 12, 52, 76);
  UiStyle::Text(wm, this, "lugar_titulo", 27, 15, 4, l.nombre, UiStyle::GOLD)->SetMaxWidth(46);
  UiStyle::Text(wm, this, "lugar_datos", 27, 20.5f, 2.2f, Tr("Día ", "Day ") + int_to_str(v.day) + "  ·  " + Hora(v.minute) + "  ·  " + Tr("Energía ", "Energy ") + int_to_str(int(v.energy)) + "  ·  $" + int_to_str(v.money) + "  ·  " + int_to_str(v.xp) + " XP", UiStyle::MUTED);
  UiStyle::Hints(wm, this, "lugar_hints", Tr("Arriba / abajo: elegir  ·  Enter: confirmar  ·  Esc: salir a la calle", "Up / down: select  ·  Enter: confirm  ·  Esc: back to the street"));

  std::string texto;
  struct Op { std::string texto; std::function<void()> fn; bool activa; };
  std::vector<Op> ops;
  auto cerrado = [&](int abre, int cierra) {
    if (hora >= abre && hora < cierra) return false;
    texto = Tr("Está cerrado. Abre de ", "It's closed. Open from ") + int_to_str(abre) + Tr(" a ", " to ") + int_to_str(cierra) + Tr(" horas.", ":00.");
    return true;
  };
  bool conEscudo = false;

  if (l.tipo == "casa") {
    texto = v.matchToday() && info.state != Legend::Offer ? Tr("Hoy tenés partido: si te acostás ahora te lo perdés.", "You have a match today: if you go to bed now you'll miss it.")
                                                         : Tr("Durmiendo recuperás toda la energía y te levantás mañana a las 8.", "Sleep to recover all your energy and wake up tomorrow at 8.");
    ops.push_back({ Tr("Dormir hasta mañana", "Sleep until tomorrow"), [this] {
      Legend::Sleep();
      Properties p;
      p.Set("news", 1);
      this->windowManager->GetPagePath()->Clear();
      CreatePage(e_PageID_Ciudad, p);
    }, true });
    ops.push_back({ Tr("Cambiarme de look", "Change my look"), [this] { Properties p; p.Set("playerID", Legend::PlayerID()); p.Set("appearance", 1); CreatePage(e_PageID_EditorPlayer, p); }, true });
  } else if (l.tipo == "cancha" || l.tipo == "estadio") {
    if (hoyAca) {
      Legend::Next next = info.state == Legend::Signed ? Legend::NextMatch() : Legend::Next();
      if (info.state == Legend::Signed) texto = Tr("Fecha ", "Round ") + int_to_str(next.round) + ": " + Legend::TeamName(next.home ? info.club : next.rival) + " - " + Legend::TeamName(next.home ? next.rival : info.club) + ". " +
                                                 (next.starter ? Tr("Sos titular.", "You start.") : Tr("Hoy arrancás en el banco.", "You start on the bench today."));
      else texto = Tr("Partido de prueba ", "Trial match ") + int_to_str(info.trialPlayed + 1) + "/" + int_to_str(Legend::TRIAL_MATCHES) + Tr(" con ", " with ") + Legend::TeamName(info.club) + ".";
      if (info.state == Legend::Signed && !next.starter)
        ops.push_back({ Tr("Ir al banco (se simula)", "Take the bench (simulated)"), [this] { Legend::SimulateMatch(); Otra(Legend::News()); }, true });
      else ops.push_back({ Tr("Jugar el partido", "Play the match"), [this] { PlayLegendMatch(this); }, true });
    } else if (l.tipo == "estadio") {
      texto = info.state == Legend::Signed ? Tr("Acá juega la Liga Creadores. Tu próximo partido es el día ", "The Creadores League is played here. Your next match is on day ") + int_to_str(v.matchDay) + "."
                                           : Tr("Acá juega la Liga Creadores. Firmá con un club y vas a pisar este pasto.", "The Creadores League is played here. Sign for a club and you'll step on this grass.");
      if (info.state == Legend::Signed && v.matchDay == 0) texto = Tr("La temporada terminó. Empezá la próxima desde Mi carrera.", "The season is over. Start the next one from My career.");
    }
    if (l.tipo == "cancha") {
      if (texto.empty()) texto = Tr("Acá podés entrenar. Cada sesión cansa ", "You can train here. Each session costs ") + int_to_str(Legend::TRAIN_ENERGY) + Tr(" de energía, lleva una hora y te da experiencia.", " energy, takes an hour and gives you experience.");
      ops.push_back({ Legend::CanTrain() ? Tr("Entrenar", "Train") : Tr("Entrenar (estás muy cansado)", "Train (too tired)"), [this] { CreatePage(e_PageID_Legend_Training); }, Legend::CanTrain() });
    }
  } else if (l.tipo == "comida") {
    if (!cerrado(8, 24)) {
      texto = Tr("Un buen plato te devuelve ", "A good meal gives you back ") + int_to_str(Legend::FOOD_ENERGY) + Tr(" de energía.", " energy.");
      ops.push_back({ Tr("Comer algo  ·  $", "Eat something  ·  $") + int_to_str(Legend::FOOD_PRICE), [this] { Otra(Legend::Eat() ? Tr("¡Qué rico! Ya te sentís mejor.", "Delicious! You feel better already.") : ""); }, v.money >= Legend::FOOD_PRICE && v.energy < 100 });
    }
  } else if (l.tipo == "deportes") {
    if (!cerrado(9, 20)) {
      int precio = Legend::BootsPrice();
      const char *pares[3][2] = { { "Botines de cancha", "Turf boots" }, { "Botines profesionales", "Professional boots" }, { "Botines de figura", "Star boots" } };
      texto = precio ? Tr("Con mejores botines sos más rápido y le pegás mejor. Tenés: nivel ", "Better boots make you faster and improve your shot. You have: level ") + int_to_str(v.boots) + "." : Tr("Ya tenés los mejores botines de la tienda.", "You already own the best boots in the shop.");
      if (precio) ops.push_back({ std::string(Tr(pares[std::min(2, v.boots)][0], pares[std::min(2, v.boots)][1])) + "  ·  $" + int_to_str(precio), [this] { Otra(Legend::BuyBoots() ? Tr("¡Te quedan pintados! Subiste ritmo, tiro y regate.", "Perfect fit! Your pace, shooting and dribbling went up.") : ""); }, v.money >= precio });
    }
  } else if (l.tipo == "vehiculos") {
    if (!cerrado(9, 20)) {
      texto = Tr("Para no ir caminando a todos lados. Te lo dejan estacionado en la calle, acá cerca.", "So you don't have to walk everywhere. They leave it parked on the street, close by.");
      if (v.vehicle) texto += Tr(" Por tu ", " For your ") + Vehiculo(v.vehicle) + Tr(" te dan $", " they give you $") + int_to_str(Ciudad::Datos(v.vehicle).precio / 2) + Tr(" (ya descontados).", " (already deducted).");
      for (int i = std::max(1, v.vehicle); i < Ciudad::VEHICULOS; i++) { // los peores que el tuyo, no: un Enter de más te lo cambiaría
        const Ciudad::Vehiculo &d = Ciudad::Datos(i);
        int precio = Legend::VehiclePrice(i);
        std::string nombre = std::string(Tr(d.es, d.en)) + "  ·  " + int_to_str(int(d.vmax * 3.6f + 0.5f)) + " km/h  ·  ";
        if (i == v.vehicle) ops.push_back({ nombre + Tr("es el tuyo", "yours"), [] {}, false });
        else ops.push_back({ nombre + "$" + int_to_str(precio), [this, i] { Otra(Legend::BuyVehicle(i) ? Tr("¡Es tuyo! Está en la calle: el punto blanco del minimapa.", "It's yours! It's on the street: the white dot on the minimap.") : ""); }, v.money >= precio });
      }
    }
  } else if (l.tipo == "barberia") {
    if (!cerrado(9, 20)) {
      texto = Tr("Corte, color y barba. Hoy invita la casa.", "Haircut, colour and beard. On the house today.");
      ops.push_back({ Tr("Sentarse en el sillón", "Take a seat"), [this] { Properties p; p.Set("playerID", Legend::PlayerID()); p.Set("appearance", 1); CreatePage(e_PageID_EditorPlayer, p); }, true });
    }
  } else if (l.tipo == "gimnasio") {
    if (!cerrado(7, 23)) {
      texto = Tr("Una hora de fierros: cansa ", "An hour of weights: costs ") + int_to_str(Legend::TRAIN_ENERGY) + Tr(" de energía y da ", " energy and gives ") + int_to_str(Legend::GYM_XP) + Tr(" de experiencia segura.", " guaranteed experience.");
      ops.push_back({ Tr("Hacer una rutina  ·  $", "Work out  ·  $") + int_to_str(Legend::GYM_PRICE), [this] { Otra(Legend::Gym() ? Tr("¡Buena rutina! Sumaste experiencia.", "Good workout! You gained experience.") : ""); }, v.money >= Legend::GYM_PRICE && v.energy >= Legend::TRAIN_ENERGY });
    }
  } else if (l.tipo == "sede") {
    conEscudo = true;
    UiStyle::CrestImage(wm, this, "lugar_escudo", 68, 14, 13, Logo(l.club));
    int club = l.club, faltan = 0;
    Legend::Answer antes = Legend::LastAnswer(club, &faltan);
    int nivel = Legend::ClubLevel(club), mia = ReadCardStats(Legend::PlayerID()).overall;
    std::string medias = Tr("Media del plantel: ", "Squad average: ") + int_to_str(nivel) + Tr("  ·  La tuya: ", "  ·  Yours: ") + int_to_str(mia) + ". ";
    auto firmar = [this, club] { Legend::SignWith(club); Otra(Legend::News()); };
    if (cerrado(9, 20)) {
    } else if (info.club == club && info.state == Legend::Offer) {
      texto = medias + Tr("Pasaste la prueba: el contrato está sobre la mesa.", "You passed the trial: the contract is on the table.");
      ops.push_back({ Tr("Firmar el contrato", "Sign the contract"), firmar, true });
      ops.push_back({ Tr("No, gracias", "No, thanks"), [this] { Legend::Reject(); Otra(Legend::News()); }, true });
    } else if (info.club == club) {
      texto = info.state == Legend::Trial ? Tr("Estás a prueba acá: te esperan en la cancha.", "You're on trial here: they expect you on the pitch.") : Tr("Es tu club. Confianza del DT: ", "This is your club. Coach's trust: ") + int_to_str(info.trust) + "/100.";
    } else if (info.state == Legend::Trial) {
      texto = Tr("Ya estás a prueba en ", "You're already on trial at ") + Legend::TeamName(info.club) + Tr(". Terminá eso primero.", ". Finish that first.");
    } else if (antes == Legend::A_Contract) {
      texto = medias + Tr("¡Te quieren! Te ofrecen contrato directo", "They want you! They offer a direct contract") + (info.state == Legend::Signed ? Tr(": dejarías ", ": you would leave ") + Legend::TeamName(info.club) : "") + ".";
      ops.push_back({ Tr("Firmar con ", "Sign for ") + l.nombre, firmar, true });
    } else if (antes == Legend::A_Rejected) {
      texto = medias + Tr("Te dijeron que no. Podés volver a presentarte en ", "They turned you down. You can apply again in ") + int_to_str(faltan) + (faltan == 1 ? Tr(" día", " day") : Tr(" días", " days")) + Tr(": entrená y subí tu media.", ": train and raise your overall.");
    } else {
      texto = medias + (info.state == Legend::Signed ? Tr("Tenés contrato: sólo te llevan si sos de los mejores.", "You're under contract: they'll only take you if you're one of the best.") : Tr("Pueden rechazarte, tomarte a prueba o contratarte.", "They may reject you, take you on trial or sign you."));
      ops.push_back({ Tr("Presentar la solicitud", "Submit an application"), [this, club] {
        Legend::Answer a = Legend::Apply(club);
        std::string r = Legend::TeamName(club) + ": ";
        if (a == Legend::A_Contract) r += Tr("\"¡Te vimos jugar, te queremos ya!\"", "\"We've seen you play, we want you now!\"");
        else if (a == Legend::A_Trial) r = Legend::News();
        else r += Tr("\"Gracias por venir, pero todavía te falta. Seguí entrenando.\"", "\"Thanks for coming, but you're not ready yet. Keep training.\"");
        Otra(r);
      }, true });
    }
  }

  y = 26;
  for (const std::string &s : { texto, mensaje }) {
    if (s.empty()) continue;
    std::vector<std::string> r = Renglones(s, conEscudo && y < 27 ? 56 : 68);
    for (size_t i = 0; i < r.size(); i++, y += 3.1f) UiStyle::Text(wm, this, "lugar_t" + int_to_str(int(y * 10)), 27, y, 2.2f, r[i], &s == &texto ? UiStyle::WHITE : UiStyle::GOLD)->SetMaxWidth(conEscudo && y < 27 ? 36 : 46);
    y += 1.5f;
  }
  y = std::max(y + 1, 40.0f);
  for (const Op &o : ops) Opcion(o.texto, o.fn, o.activa);
  Opcion(Tr("Salir a la calle", "Back to the street"), [this] { Salir(); });
  (l.tipo == "vehiculos" && !mensaje.empty() ? nav.back() : nav[0])->SetFocus(); // recién comprado: que otro Enter no compre el siguiente
  this->Show();
}

void CiudadLugarPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape()) { Salir(); return; }
  Vector3 d = event->GetDirection();
  if (d.coords[0] != 0 || d.coords[1] != 0) { UiStyle::NavigateNearest(nav, d); return; }
  Gui2Page::ProcessWindowingEvent(event);
}

// ---------- experiencia

LegendSkillsPage::LegendSkillsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  Gui2WindowManager *wm = windowManager;
  const char *NOMBRES[6][2] = { { "Ritmo", "Pace" }, { "Tiro", "Shooting" }, { "Pase", "Passing" }, { "Regate", "Dribbling" }, { "Defensa", "Defending" }, { "Físico", "Physical" } };
  int xp = Legend::Today().xp, foco = pageData.properties ? pageData.properties->GetInt("foco", 0) : 0;
  CardStats s = ReadCardStats(Legend::PlayerID());
  UiStyle::Panel(wm, this, "legendskills_bg", 8, 12, 84, 74);
  UiStyle::Title(wm, this, "legendskills_title", 8, 5, Tr("Subir atributos", "Raise attributes"));
  UiStyle::Hints(wm, this, "legendskills_hints", Tr("Arriba / abajo: elegir  ·  Enter: mejorar  ·  Esc: volver", "Up / down: select  ·  Enter: upgrade  ·  Esc: back"));
  float ch = 56;
  PlayerCard *card = new PlayerCard(wm, "legendskills_card", 11, 19, ch, Legend::PlayerID());
  this->AddView(card);
  card->Show();
  float x = 11 + PlayerCard::Width(wm, ch) + 4, w = 89 - x;
  UiStyle::Text(wm, this, "legendskills_xp", x, 15, 3.6f, Tr("Experiencia: ", "Experience: ") + int_to_str(xp), UiStyle::GOLD);
  UiStyle::Text(wm, this, "legendskills_t", x, 20, 2.1f, Tr("Se gana entrenando y jugando. Cada mejora sube ese atributo y, de a poco, tu media.", "Earned by training and playing. Each upgrade raises that attribute and, little by little, your overall."), UiStyle::MUTED)->SetMaxWidth(w);
  for (int a = 0; a < 6; a++) {
    float yy = 26 + a * 9.4f;
    int costo = Legend::UpgradeCost(a);
    UiStyle::Rating r = UiStyle::RatingBar(wm, this, "legendskills_r" + int_to_str(a), x + 5, yy, w * 0.55f - 5, 3, "");
    UiStyle::Text(wm, this, "legendskills_n" + int_to_str(a), x, yy, 3, Tr(NOMBRES[a][0], NOMBRES[a][1]), UiStyle::MUTED)->SetMaxWidth(9);
    r.Set(s.attributes[a]);
    Gui2Button *b = new Gui2Button(wm, "legendskills_b" + int_to_str(a), x + w * 0.62f, yy - 1, w * 0.38f, 5.6f, costo ? Tr("Mejorar  ·  ", "Upgrade  ·  ") + int_to_str(costo) + " XP" : Tr("Al máximo", "Maxed out"));
    this->AddView(b);
    b->Show();
    b->SetTextSize(2.4f);
    if (!costo || costo > xp) { b->SetActive(false); continue; }
    b->sig_OnClick.connect([this, a](Gui2Button*) {
      Legend::Upgrade(a);
      Properties p;
      p.Set("foco", a);
      this->windowManager->GetPagePath()->Pop(); // esta misma pantalla, sin sumarla dos veces al camino
      CreatePage(e_PageID_Legend_Skills, p);
    });
    nav.push_back(b);
    if (a == foco) b->SetFocus();
    else if (nav.size() == 1) b->SetFocus();
  }
  if (nav.empty()) this->SetFocus();
  this->Show();
}

void LegendSkillsPage::ProcessWindowingEvent(WindowingEvent *event) {
  Vector3 d = event->GetDirection();
  if (!event->IsEscape() && !nav.empty() && (d.coords[0] != 0 || d.coords[1] != 0)) { UiStyle::NavigateNearest(nav, d); return; }
  Gui2Page::ProcessWindowingEvent(event);
}
