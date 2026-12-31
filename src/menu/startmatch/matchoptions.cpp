// written by bastiaan konings schuiling 2008 - 2015
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "matchoptions.hpp"
#include "loadingmatch.hpp"
#include "../../lang.hpp"

#include "main.hpp"

#include "../pagefactory.hpp"
#include "../uistyle.hpp"
#include "../career.hpp"
#include "../legend.hpp"
#include "utils/database.hpp"
#include "base/math/bluntmath.hpp"

#include <boost/filesystem.hpp>
#include "SDL2/SDL_image.h"

using namespace blunted;

// dificultad de cada nivel (0..1, la de siempre: 0,6 = clase mundial) y minutos de partido a elegir
static const float difficultyValues[5] = { 0.05f, 0.25f, 0.45f, 0.6f, 0.9f };
static const int durationMinutes[6] = { 5, 8, 10, 12, 15, 20 };
// estadios: carpeta en media/objects/stadiums (match.cpp la carga) y nombre en el menú. El Faro es de Maldonado
// Creadores; La Estación, La Torre y el de la Bahía no son de nadie (cada hinchada tiene su fondo: onthepitch/hinchada.cpp)
// "test": el estadio original del juego, hecho para F11 (en F8 se achica); los otros en F11 se agrandan (match.cpp)
static const char *stadiums[][2] = { { "bombonera", "El Faro" }, { "siglo", "La Estación" }, { "torre", "La Torre" }, { "centenario", "Estadio Centenario" },
  { "campeonsiglo", "Campeón del Siglo" }, { "parquecentral", "Gran Parque Central" }, { "maracana", "Maracaná" }, { "wembley", "Wembley" },
  { "sansiro", "San Siro" }, { "munich", "Arena de Múnich" }, { "azteca", "Estadio Azteca" }, { "bahia", "Estadio de la Bahía" }, { "test", "Estadio Mundial" } };
static const int stadiumCount = sizeof(stadiums) / sizeof(stadiums[0]);

// color medio del pecho de una camiseta (el frente del atlas, ver kitImage); (-1000, ...) si no se puede leer
static Vector3 ShirtColor(const std::string &file) {
  SDL_Surface *raw = IMG_Load(file.c_str());
  SDL_Surface *img = raw ? SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0) : 0;
  if (raw) SDL_FreeSurface(raw);
  if (!img) return Vector3(-1000, -1000, -1000);
  Vector3 sum(0, 0, 0);
  int n = 0;
  for (int y = img->h * 12 / 100; y < img->h * 47 / 100; y += 4)
    for (int x = img->w * 9 / 100; x < img->w * 41 / 100; x += 4, n++) {
      const Uint8 *p = (const Uint8*)img->pixels + y * img->pitch + x * 4;
      sum += Vector3(p[0], p[1], p[2]);
    }
  SDL_FreeSurface(img);
  return n ? sum / (float)n : Vector3(-1000, -1000, -1000);
}

// si la visita se confunde con el local y su otra camiseta se distingue más, sale con la otra (en el menú se puede cambiar)
static void AvoidKitClash(const std::string &homeKit, const std::string &awayKit) {
  auto file = [](const std::string &kit, int num) { return "databases/default/" + kit + "_kit_0" + int_to_str(num) + ".png"; };
  int num = GetMenuTask()->GetTeamKitNum(1), other = 3 - num;
  if (!boost::filesystem::exists(file(awayKit, 2))) return; // tiene una sola
  Vector3 home = ShirtColor(file(homeKit, GetMenuTask()->GetTeamKitNum(0)));
  float now = home.GetDistance(ShirtColor(file(awayKit, num)));
  if (now < 70 && home.GetDistance(ShirtColor(file(awayKit, other))) > now) GetMenuTask()->SetTeamKitNum(1, other);
}

static const char *ballNames[11][2] = { { "Original", "Original" }, { "Clásica", "Classic" }, { "Invierno", "Winter" }, { "Hélice", "Helix" }, { "Creadores", "Creadores" },
  { "Celeste", "Sky blue" }, { "Fuego", "Fire" }, { "Noche", "Night" }, { "Retro", "Retro" }, { "Playa", "Beach" }, { "Diamante", "Diamond" } };
static const char *refereeNames[5][2] = { { "Verde", "Green" }, { "Negro", "Black" }, { "Amarillo", "Yellow" }, { "Rojo", "Red" }, { "Celeste", "Sky blue" } };

void MatchLooks::Create(Gui2WindowManager *wm, Gui2View *parent, const std::string &name, float w, float h, float previewH) {
  float ph = previewH > 0 ? previewH : h * 1.1f;
  ball = new Gui2Choice(wm, name + "_ball", 0, 0, w, h, Tr("Pelota", "Ball"));
  for (int i = 0; i < 11; i++) ball->AddOption(Tr(ballNames[i][0], ballNames[i][1]));
  ball->SetIndex(clamp(GetConfiguration()->GetInt("match_ball", 0), 0, 10));
  referee = new Gui2Choice(wm, name + "_referee", 0, 0, w, h, Tr("Árbitro", "Referee"));
  for (int i = 0; i < 5; i++) referee->AddOption(Tr(refereeNames[i][0], refereeNames[i][1]));
  referee->SetIndex(clamp(GetConfiguration()->GetInt("match_referee", 0), 0, 4));
  float ar = wm->GetAspectRatio();
  for (int i = 0; i < 11; i++) { // la original no tiene vista previa
    Gui2Image *img = new Gui2Image(wm, name + "_ballimg" + int_to_str(i), 0, 0, ph / ar, ph);
    if (i > 0) img->LoadImage("media/menu/balones/ball_" + int_to_str(i) + ".png");
    parent->AddView(img);
    img->Hide();
    ballImg.push_back(img);
  }
  for (int i = 0; i < 5; i++) { // la camiseta: frente y mangas, como las de los equipos
    Gui2Image *img = new Gui2Image(wm, name + "_refimg" + int_to_str(i), 0, 0, ph * (512.0f / 580.0f) / ar, ph);
    img->LoadImageCropped(std::string("media/objects/players/textures/referee_kit") + (i ? "_" + int_to_str(i) : std::string()) + ".png", 0.5f, 580.0f / 1024.0f, "media/menu/ui/shirt_mask.png");
    parent->AddView(img);
    img->Hide();
    refImg.push_back(img);
  }
}

void MatchLooks::Place(Gui2WindowManager *wm, float x) {
  float bx, by, rx, ry, w, h;
  ball->GetDerivedPosition(bx, by);
  referee->GetDerivedPosition(rx, ry);
  ball->GetSize(w, h);
  for (Gui2Image *img : ballImg) img->SetPosition(x, by - h * 0.05f);
  for (Gui2Image *img : refImg) img->SetPosition(x, ry - h * 0.05f);
  Update();
}

void MatchLooks::PlaceAt(float bx, float by, float rx, float ry) {
  for (Gui2Image *img : ballImg) img->SetPosition(bx, by);
  for (Gui2Image *img : refImg) img->SetPosition(rx, ry);
  Update();
}

void MatchLooks::Update() {
  int b = ball->GetIndex(), r = referee->GetIndex();
  for (int i = 0; i < (int)ballImg.size(); i++) if (i == b && i > 0) ballImg[i]->Show(); else ballImg[i]->Hide();
  for (int i = 0; i < (int)refImg.size(); i++) if (i == r) refImg[i]->Show(); else refImg[i]->Hide();
  if (GetConfiguration()->GetInt("match_ball", 0) != b || GetConfiguration()->GetInt("match_referee", 0) != r) {
    GetConfiguration()->Set("match_ball", b);
    GetConfiguration()->Set("match_referee", r);
    GetConfiguration()->SaveFile(GetConfigFilename());
  }
}

// como la previa del FIFA: los dos escudos arriba y las opciones con su valor en palabras
static bool pendingFixed = false;
static std::function<void()> pendingCancel;

void OpenMatchOptions(Gui2Page *from, std::function<void()> cancel) {
  pendingFixed = true;
  pendingCancel = cancel;
  from->CreatePage(e_PageID_MatchOptions); // borra from: va al final
}

MatchOptionsPage::MatchOptionsPage(Gui2WindowManager *windowManager, const Gui2PageData &pageData) : Gui2Page(windowManager, pageData) {
  fixed = pendingFixed;
  cancel = pendingCancel;
  pendingFixed = false;
  pendingCancel = nullptr;
  UiStyle::Title(windowManager, this, "matchoptions_title", 8, 5, Tr("Opciones del partido", "Match options"));
  UiStyle::Hints(windowManager, this, "matchoptions_help", Tr("Arriba / abajo: elegir  ·  Izquierda / derecha: ajustar  ·  Esc: volver", "Up / down: select  ·  Left / right: adjust  ·  Esc: back"));

  UiStyle::Panel(windowManager, this, "matchoptions_matchup", 8, 15, 84, 24);
  std::string kitUrls[2];
  float crestW = 13, crestH = crestW * windowManager->GetAspectRatio();
  for (int side = 0; side < 2; side++) {
    DatabaseResult *team = GetDB()->Query("select name, logo_url, kit_url from teams where id = " + int_to_str(GetMenuTask()->GetTeamID(side)));
    if (!team->data.empty()) {
      kitUrls[side] = team->data[0][2];
      float x = side == 0 ? 18 : 82 - crestW;
      // camisetas: el frente del atlas (x 0-512, y 0-580 de 1024) recortado con la silueta de una camiseta; se ve la elegida
      float kitH = 16, kitW = kitH * (512.0f / 580.0f) / windowManager->GetAspectRatio();
      float kx = side == 0 ? x + crestW + 0.5f : x - 0.5f - kitW; // que no toquen el VS del medio
      for (int k = 0; k < 2; k++) {
        std::string file = "databases/default/" + team->data[0][2] + "_kit_0" + int_to_str(k + 1) + ".png";
        if (team->data[0][2].empty() || !boost::filesystem::exists(file)) continue;
        kitImage[side][k] = new Gui2Image(windowManager, "matchoptions_kit" + int_to_str(side) + int_to_str(k), kx, 17, kitW, kitH);
        kitImage[side][k]->LoadImageCropped(file, 0.5f, 580.0f / 1024.0f, "media/menu/ui/shirt_mask.png");
        this->AddView(kitImage[side][k]);
      }
      std::string logo = "databases/default/" + team->data[0][1];
      if (boost::filesystem::exists(logo)) UiStyle::Image(windowManager, this, "matchoptions_crest" + int_to_str(side), x, 17, crestW, std::min(crestH, 20.0f), logo);
      Gui2Caption *name = UiStyle::Text(windowManager, this, "matchoptions_team" + int_to_str(side), 0, 32, 3.4, team->data[0][0]);
      // centrado bajo el escudo, pero sin salirse del panel (14 a 86) con nombres largos
      float w = name->GetTextWidthPercent();
      name->SetPosition(clamp(x + crestW * 0.5f - w * 0.5f, 16.0f, std::max(16.0f, 84.0f - w)), 34);
    }
    delete team;
  }
  AvoidKitClash(kitUrls[0], kitUrls[1]);
  UiStyle::Text(windowManager, this, "matchoptions_vs", 46.6, 22, 8, "VS", UiStyle::GOLD);

  // como las condiciones del partido del FC: las opciones a la izquierda y a la derecha la foto del estadio, la pelota y el
  // árbitro elegidos. Diez filas de 3,4 + 1 de margen: 44; los paneles terminan antes de la barra de ayudas (93)
  UiStyle::Panel(windowManager, this, "matchoptions_panel", 8, 41, 47, 49.5f);
  Gui2Grid *grid = new Gui2Grid(windowManager, "matchoptions_grid", 10, 43.5f, 43, 44);
  UiStyle::Panel(windowManager, this, "matchoptions_preview", 57, 41, 35, 49.5f);
  UiStyle::Text(windowManager, this, "matchoptions_preview_l", 59, 42.4f, 2.4f, Tr("Estadio", "Stadium"), UiStyle::GOLD);
  float photoW = 31, photoH = photoW * (500.0f / 1024.0f) * windowManager->GetAspectRatio(); // tools/creadores: fotos de media/menu/estadios, 1024 x 500
  for (int i = 0; i < stadiumCount; i++) {
    std::string file = std::string("media/menu/estadios/") + stadiums[i][0] + ".jpg";
    Gui2Image *img = new Gui2Image(windowManager, "matchoptions_stadiumimg" + int_to_str(i), 59, 45.4f, photoW, photoH);
    if (boost::filesystem::exists(file)) img->LoadImage(file);
    this->AddView(img);
    img->Hide();
    stadiumImg.push_back(img);
  }
  stadiumName = UiStyle::Text(windowManager, this, "matchoptions_stadium_n", 59, 46.2f + photoH, 3.6f, "");
  stadiumInfo = UiStyle::Text(windowManager, this, "matchoptions_stadium_i", 59, 50.2f + photoH, 2.4f, "", UiStyle::MUTED);
  ballName = UiStyle::Text(windowManager, this, "matchoptions_ball_n", 59, 84.2f, 2.4f, "", UiStyle::MUTED);
  refName = UiStyle::Text(windowManager, this, "matchoptions_ref_n", 76, 84.2f, 2.4f, "", UiStyle::MUTED);
  for (Gui2Caption *c : { stadiumName, stadiumInfo, ballName, refName }) c->SetMaxWidth(c == refName ? 15.0f : c == ballName ? 16.0f : photoW);

  const float FILA = 3.4f;
  // nombre en el medio y flechas a los lados; se guarda el mismo valor 0..1 que usaba la barra
  // F8 (la de siempre, la de la carrera) o F11 en la cancha grande; LoadingMatchPage lo aplica con SetMatchFormat
  formatChoice = new Gui2Choice(windowManager, "matchoptions_choice_format", 0, 0, 43, FILA, Tr("Modalidad", "Format"));
  formatChoice->AddOption(Tr("Fútbol 8", "8-a-side"));
  formatChoice->AddOption(Tr("Fútbol 11", "11-a-side"));
  formatChoice->SetIndex(fixed ? (nextMatchF11 ? 1 : 0) : GetConfiguration()->GetInt("match_format", 8) == 11 ? 1 : 0);

  difficultyChoice = new Gui2Choice(windowManager, "matchoptions_choice_difficulty", 0, 0, 43, FILA, Tr("Dificultad", "Difficulty"));
  const char *levels[5][2] = { { "Principiante", "Beginner" }, { "Amateur", "Amateur" }, { "Profesional", "Professional" }, { "Clase mundial", "World class" }, { "Leyenda", "Legendary" } };
  for (int i = 0; i < 5; i++) difficultyChoice->AddOption(Tr(levels[i][0], levels[i][1]));
  float difficulty = GetConfiguration()->GetReal("match_difficulty", _default_Difficulty);
  int level = 0;
  for (int i = 1; i < 5; i++) if (fabs(difficultyValues[i] - difficulty) < fabs(difficultyValues[level] - difficulty)) level = i;
  difficultyChoice->SetIndex(level);

  durationChoice = new Gui2Choice(windowManager, "matchoptions_choice_duration", 0, 0, 43, FILA, Tr("Duración", "Duration"));
  float minutes = 90 * (GetConfiguration()->GetReal("match_duration", _default_MatchDuration) * 0.2f + 0.05f); // match.cpp: matchDurationFactor de 90 minutos
  int nearest = 0;
  for (int i = 0; i < 6; i++) {
    durationChoice->AddOption(int_to_str(durationMinutes[i]) + " min");
    if (fabs(durationMinutes[i] - minutes) < fabs(durationMinutes[nearest] - minutes)) nearest = i;
  }
  durationChoice->SetIndex(nearest);

  stadiumChoice = new Gui2Choice(windowManager, "matchoptions_choice_stadium", 0, 0, 43, FILA, Tr("Estadio", "Stadium"));
  std::string stadium = GetConfiguration()->Get("match_stadium", "bombonera");
  for (int i = 0; i < stadiumCount; i++) {
    stadiumChoice->AddOption(stadiums[i][1]);
    if (stadium == stadiums[i][0]) stadiumChoice->SetIndex(i);
  }
  // la carrera juega en la cancha del club de local (o en la del rival): se muestra, no se elige
  if (fixed) fixedStadium = Career::MatchStadium();
  bool careerStadium = !fixedStadium.empty();
  if (careerStadium) for (int i = 0; i < stadiumCount; i++) if (Career::MatchStadium() == stadiums[i][0]) stadiumChoice->SetIndex(i);

  // Match::SetRandomSunParams; en Ser Leyenda se juega a la hora que es en la ciudad
  hourChoice = new Gui2Choice(windowManager, "matchoptions_choice_hour", 0, 0, 43, FILA, Tr("Horario", "Kick-off time"));
  const char *hours[5][2] = { { "Automático", "Automatic" }, { "Mañana", "Morning" }, { "Tarde", "Afternoon" }, { "Atardecer", "Sunset" }, { "Noche", "Night" } };
  for (int i = 0; i < 5; i++) hourChoice->AddOption(Tr(hours[i][0], hours[i][1]));
  hourChoice->SetIndex(clamp(GetConfiguration()->GetInt("match_hour", 0), 0, 4));

  buttonStart = new Gui2Button(windowManager, "matchoptions_button_start", 0, 0, 43, FILA, Tr("Empezar partido", "Start match"));

  // lo que decide el modo (la modalidad; en la carrera, el estadio) queda fuera de la lista, pero se ve a la derecha
  int row = 0;
  for (Gui2Choice *c : { formatChoice, difficultyChoice, durationChoice, stadiumChoice, hourChoice }) {
    if ((c == hourChoice && Legend::MatchPending()) || (c == formatChoice && fixed) || (c == stadiumChoice && careerStadium)) { this->AddView(c); c->Hide(); continue; }
    grid->AddView(c, row++, 0);
  }
  looks.Create(windowManager, this, "matchoptions_looks", 43, FILA, 9.0f);
  grid->AddView(looks.ball, row++, 0);
  grid->AddView(looks.referee, row++, 0);
  // equipamiento de cada lado: titular (camiseta 1) o alternativo (2), si el club lo tiene
  for (int side = 0; side < 2; side++) {
    kitChoice[side] = new Gui2Choice(windowManager, "matchoptions_choice_kit" + int_to_str(side), 0, 0, 43, FILA, side == 0 ? Tr("Equip. local", "Home kit") : Tr("Equip. visita", "Away kit"));
    kitChoice[side]->AddOption(Tr("Titular", "Home"));
    if (kitImage[side][1]) kitChoice[side]->AddOption(Tr("Alternativo", "Away"));
    kitChoice[side]->SetIndex(std::min(GetMenuTask()->GetTeamKitNum(side), kitChoice[side]->GetCount()) - 1);
    kitChoice[side]->sig_OnChange.connect(boost::bind(&MatchOptionsPage::UpdateKits, this));
    grid->AddView(kitChoice[side], row++, 0);
  }
  grid->AddView(buttonStart, row, 0);
  grid->UpdateLayout(0.5);
  this->AddView(grid);
  grid->Show();
  looks.PlaceAt(60, 74.6f, 76, 74.6f);
  stadiumChoice->sig_OnChange.connect(boost::bind(&MatchOptionsPage::UpdatePreview, this));
  formatChoice->sig_OnChange.connect(boost::bind(&MatchOptionsPage::UpdatePreview, this));
  UpdatePreview();
  UpdateLooks();
  looks.ball->sig_OnChange.connect(boost::bind(&MatchOptionsPage::UpdateLooks, this));
  looks.referee->sig_OnChange.connect(boost::bind(&MatchOptionsPage::UpdateLooks, this));

  buttonStart->sig_OnClick.connect(boost::bind(&MatchOptionsPage::GoLoadingMatchPage, this));
  buttonStart->SetFocus();
  this->Show();
  UpdateKits();
}

void MatchOptionsPage::UpdatePreview() {
  int s = stadiumChoice->GetIndex();
  bool known = fixedStadium.empty() || fixedStadium == stadiums[s][0]; // la cancha del barrio de la carrera no tiene foto
  for (int i = 0; i < (int)stadiumImg.size(); i++) if (i == s && known) stadiumImg[i]->Show(); else stadiumImg[i]->Hide();
  stadiumName->SetCaption(known ? stadiums[s][1] : Tr("La cancha del club", "Club ground"));
  stadiumInfo->SetCaption(formatChoice->GetIndex() == 1 ? Tr("Fútbol 11 · cancha de 110 x 72 m", "11-a-side · 110 x 72 m pitch") : Tr("Fútbol 8 · cancha de 60 x 40 m", "8-a-side · 60 x 40 m pitch"));
}

void MatchOptionsPage::UpdateLooks() {
  looks.Update();
  int b = looks.ball->GetIndex(), r = looks.referee->GetIndex();
  ballName->SetCaption(Tr("Pelota: ", "Ball: ") + Tr(ballNames[b][0], ballNames[b][1]));
  refName->SetCaption(Tr("Árbitro: ", "Referee: ") + Tr(refereeNames[r][0], refereeNames[r][1]));
}

void MatchOptionsPage::UpdateKits() {
  for (int side = 0; side < 2; side++) {
    int k = kitChoice[side]->GetIndex();
    for (int i = 0; i < 2; i++) if (kitImage[side][i]) { if (i == k) kitImage[side][i]->Show(); else kitImage[side][i]->Hide(); }
  }
}

MatchOptionsPage::~MatchOptionsPage() {
}

void MatchOptionsPage::ProcessWindowingEvent(WindowingEvent *event) {
  if (event->IsEscape() && cancel) cancel(); // volver al modo sin dejar el partido pendiente
  Gui2Page::ProcessWindowingEvent(event);
}

void MatchOptionsPage::GoLoadingMatchPage() {

  GetConfiguration()->Set("match_difficulty", (real)difficultyValues[difficultyChoice->GetIndex()]);
  GetConfiguration()->Set("match_duration", (real)((durationMinutes[durationChoice->GetIndex()] / 90.0f - 0.05f) / 0.2f));
  if (fixedStadium.empty()) GetConfiguration()->Set("match_stadium", std::string(stadiums[stadiumChoice->GetIndex()][0]));
  GetConfiguration()->Set("match_hour", hourChoice->GetIndex());
  if (!fixed) {
    GetConfiguration()->Set("match_format", formatChoice->GetIndex() == 1 ? 11 : 8);
    nextMatchF11 = formatChoice->GetIndex() == 1;
  }
  GetConfiguration()->SaveFile(GetConfigFilename());
  for (int side = 0; side < 2; side++) GetMenuTask()->SetTeamKitNum(side, kitChoice[side]->GetIndex() + 1);

  this->Exit();
  if (fixed) windowManager->GetPagePath()->Clear(); // como antes en los modos: después del partido se vuelve a su pantalla, no acá

  Properties properties;
  windowManager->GetPageFactory()->CreatePage((int)e_PageID_LoadingMatch, properties, 0);

  delete this;
}
