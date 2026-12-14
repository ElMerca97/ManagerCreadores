#include "hinchada.hpp"

#include "match.hpp"
#include "team.hpp"
#include "../data/teamdata.hpp"

#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"
#include "scene/resources/soundbuffer.hpp"
#include "systems/graphics/resources/texture.hpp"

#include "../main.hpp"
#include "base/log.hpp"

#include "SDL2/SDL_ttf.h"
#include "SDL2/SDL_image.h"

#include <algorithm>
#include <cmath>
#include <boost/filesystem.hpp>

namespace Hinchada {

  namespace {

    const std::string DIR = "media/objects/stadiums/hinchada/";
    // del mismo tamaño que los png de DIR (tools/creadores/hinchada.js): la textura se pisa sin crear otra
    struct Tex { const char *name; int w, h; };
    const Tex TEXTURES[3] = { { "trapo", 512, 256 }, { "bandera", 256, 128 }, { "publico", 2048, 256 } };
    const char *SIDES[2] = { "local", "visita" };
    // canto, canto2 y canto3: la hinchada de Boca de verdad (Wikimedia Commons, CC BY 3.0, ver CREDITOS.txt); el resto, sintetizado
    const int NCLIPS = 7;
    const char *CLIPS[NCLIPS] = { "bombo", "trompetas", "canto", "palmas", "canto2", "canto3", "festejo" };
    enum { BOMBO, TROMPETAS, CANTO, PALMAS, CANTO2, CANTO3, FESTEJO };

    Match *match = 0;
    SDL_Surface *surfaces[3][2] = {};   // quedan vivas: el renderizador las copia después (UpdateTexture no espera)
    bool painted[3][2] = {};
    int tries = 0;
    boost::intrusive_ptr<Sound> clips[NCLIPS];
    unsigned long clipMs[NCLIPS] = {};
    unsigned long nextChant = 0, quietUntil = 0;
    int lastClip = -1;

    struct Club { Vector3 c1, c2; std::string name, logo; };

    Vector3 Rgb(Vector3 c) { return (c.coords[0] <= 1 && c.coords[1] <= 1 && c.coords[2] <= 1) ? c * 255.0f : c; }

    Uint8 *Px(SDL_Surface *s, int x, int y) { return (Uint8*)s->pixels + y * s->pitch + x * 4; }

    void Fill(SDL_Surface *s, int x, int y, int w, int h, const Vector3 &c) {
      SDL_Rect r = { x, y, w, h };
      SDL_FillRect(s, &r, SDL_MapRGBA(s->format, (Uint8)c.coords[0], (Uint8)c.coords[1], (Uint8)c.coords[2], 255));
    }

    void Paste(SDL_Surface *out, SDL_Surface *src, SDL_Rect r) {
      SDL_Surface *conv = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_RGBA32, 0);
      if (!conv) return;
      SDL_SetSurfaceBlendMode(conv, SDL_BLENDMODE_BLEND);
      SDL_BlitScaled(conv, 0, out, &r);
      SDL_FreeSurface(conv);
    }

    // el escudo entero, centrado en (cx, cy) y de alto h como máximo
    void Crest(SDL_Surface *out, const Club &club, int cx, int cy, int h, int maxW) {
      SDL_Surface *img = IMG_Load(club.logo.c_str());
      if (!img) return;
      float z = std::min(h / (float)img->h, maxW / (float)img->w);
      Paste(out, img, { int(cx - img->w * z / 2), int(cy - img->h * z / 2), int(img->w * z), int(img->h * z) });
      SDL_FreeSurface(img);
    }

    void Text(SDL_Surface *out, const std::string &str, int cx, int cy, int h, int maxW, const Vector3 &color, const Vector3 &outline) {
      static TTF_Font *font = 0;
      if (!font) font = TTF_OpenFont(GetConfiguration()->Get("ui_font_filename", "C:/Windows/Fonts/bahnschrift.ttf").c_str(), 96);
      if (!font) font = TTF_OpenFont("C:/Windows/Fonts/segoeuib.ttf", 96);
      if (!font || str.empty()) return;
      for (int pass = 0; pass < 2; pass++) { // primero el borde (corrido en 8 direcciones), después la letra
        Vector3 c = pass ? color : outline;
        SDL_Color sc = { (Uint8)c.coords[0], (Uint8)c.coords[1], (Uint8)c.coords[2], 255 };
        SDL_Surface *ts = TTF_RenderUTF8_Blended(font, str.c_str(), sc);
        if (!ts) return;
        float z = h / (float)ts->h, w = ts->w * z;
        if (w > maxW) { z *= maxW / w; w = (float)maxW; }
        int th = int(ts->h * z), x = int(cx - w / 2), y = cy - th / 2, o = std::max(2, th / 18);
        if (pass) Paste(out, ts, { x, y, int(w), th });
        else for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) if (dx || dy) Paste(out, ts, { x + dx * o, y + dy * o, int(w), th });
        SDL_FreeSurface(ts);
      }
    }

    float Lum(const Vector3 &c) { return (c.coords[0] * 0.3f + c.coords[1] * 0.59f + c.coords[2] * 0.11f) / 255.0f; }

    // trapo de la baranda: color del club con franjas del otro, el escudo y el nombre
    SDL_Surface *Trapo(const Club &club) {
      SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, 512, 256, 32, SDL_PIXELFORMAT_RGBA32);
      Fill(s, 0, 0, 512, 256, club.c1);
      Fill(s, 0, 0, 512, 26, club.c2);
      Fill(s, 0, 230, 512, 26, club.c2);
      Crest(s, club, 92, 128, 180, 150);
      Vector3 ink = Lum(club.c1) > 0.55f ? Vector3(20, 20, 24) : Vector3(250, 250, 250);
      Text(s, club.name, 340, 128, 92, 320, ink, Lum(ink) > 0.5f ? Vector3(10, 10, 12) : Vector3(240, 240, 240));
      return s;
    }

    // bandera de los mástiles: bastones de los dos colores con el escudo
    SDL_Surface *Bandera(const Club &club) {
      SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, 256, 128, 32, SDL_PIXELFORMAT_RGBA32);
      for (int i = 0; i < 4; i++) { Fill(s, i * 64, 0, 32, 128, club.c1); Fill(s, i * 64 + 32, 0, 32, 128, club.c2); }
      Crest(s, club, 128, 64, 110, 120);
      return s;
    }

    // publico_hd.png (tools/creadores/grada.js, 22 personas) con la gente vestida con los colores del club (una camiseta de cada color) y las butacas del principal
    SDL_Surface *Publico(const Club &club) {
      SDL_Surface *src = IMG_Load("media/textures/stadium/publico_hd.png");
      if (!src) return 0;
      SDL_Surface *s = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_RGBA32, 0);
      SDL_FreeSurface(src);
      if (!s) return 0;
      if (s->w != TEXTURES[2].w || s->h != TEXTURES[2].h) { SDL_FreeSurface(s); return 0; }
      SDL_LockSurface(s);
      for (int y = 0; y < s->h; y++) for (int x = 0; x < s->w; x++) {
        Uint8 *p = Px(s, x, y);
        if (p[3] < 100) continue;
        float r = p[0] / 255.0f, g = p[1] / 255.0f, b = p[2] / 255.0f, l = (r * 0.3f + g * 0.59f + b * 0.11f);
        bool seat = g > r + 0.04f && g > b + 0.04f && l < 0.3f;
        Vector3 c;
        if (seat) c = club.c1 * 0.35f;                                         // butaca: el color, oscuro
        else if (y > s->h * 31 / 64) c = ((x * 22 / s->w) % 3 == 1 ? club.c2 : club.c1) * (0.45f + l * 0.9f); // del pecho para abajo
        else continue;                                                         // las caras y el pelo quedan
        for (int k = 0; k < 3; k++) p[k] = (Uint8)std::min(255.0f, c.coords[k]);
      }
      SDL_UnlockSurface(s);
      return s;
    }

    bool PaintAll() {
      bool all = true;
      for (int t = 0; t < 3; t++) for (int side = 0; side < 2; side++) {
        if (painted[t][side]) continue;
        if (!surfaces[t][side]) { all = false; continue; }
        bool alreadyThere = false;
        boost::intrusive_ptr < Resource<Texture> > texture = ResourceManagerPool::GetInstance().GetManager<Texture>(e_ResourceType_Texture)->Fetch(DIR + TEXTURES[t].name + "_" + SIDES[side] + ".png", false, alreadyThere, true);
        // el estadio todavía no la subió (o no la usa): Fetch sin cargar deja registrado un recurso vacío, que la vuelta
        // siguiente aparece como "ya está" sin textura; pintarlo rompía las canchas que no usan las 6 texturas
        int w = 0, h = 0;
        if (alreadyThere && texture->GetResource()) texture->GetResource()->GetSize(w, h);
        if (!alreadyThere || w <= 0) { all = false; continue; }
        texture->resourceMutex.lock();
        texture->GetResource()->UpdateTexture(surfaces[t][side], true, true);
        texture->resourceMutex.unlock();
        painted[t][side] = true;
      }
      return all;
    }

    void Play(int clip, unsigned long now, float gain = 1.0f) {
      if (!clips[clip]) return;
      clips[clip]->SetGain(gain * 0.9f * GetConfiguration()->GetReal("audio_volume", 0.5f));
      clips[clip]->Poke(e_SystemType_Audio);
      lastClip = clip;
      Log(e_Notice, "Hinchada", "Play", std::string("suena ") + CLIPS[clip]);
      quietUntil = now + clipMs[clip] + 1000; // no se pisan
    }

  }

  void Start(Match *m) {
    match = m;
    tries = 0;
    lastClip = -1;
    nextChant = 2500; // el bombo arranca con la presentación
    quietUntil = 0;
    for (int side = 0; side < 2; side++) {
      TeamData *data = m->GetTeam(side)->GetTeamData();
      Club club = { Rgb(data->GetColor1()), Rgb(data->GetColor2()), data->GetName(), data->GetLogoUrl() }; // ya viene con databases/default/
      if ((club.c1 - club.c2).GetLength() < 60) club.c2 = Lum(club.c1) > 0.5f ? Vector3(25, 25, 30) : Vector3(245, 245, 245); // que se distingan
      for (int t = 0; t < 3; t++) {
        if (surfaces[t][side]) SDL_FreeSurface(surfaces[t][side]);
        surfaces[t][side] = t == 0 ? Trapo(club) : t == 1 ? Bandera(club) : Publico(club);
        painted[t][side] = false;
      }
    }
    for (int i = 0; i < NCLIPS; i++) {
      std::string file = std::string("media/sounds/hinchada_") + CLIPS[i] + ".wav";
      if (!boost::filesystem::exists(file)) continue;
      clipMs[i] = (unsigned long)((boost::filesystem::file_size(file) - 44) * 1000 / (44100 * 4)); // 44,1 kHz estéreo 16 bits
      boost::intrusive_ptr < Resource<SoundBuffer> > buffer = ResourceManagerPool::GetInstance().GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)->Fetch(file, true, true);
      clips[i] = boost::static_pointer_cast<Sound>(ObjectFactory::GetInstance().CreateObject(std::string("hinchada_") + CLIPS[i], e_ObjectType_Sound));
      GetScene3D()->CreateSystemObjects(clips[i]);
      clips[i]->SetSoundBuffer(buffer);
      clips[i]->SetGain(0.0f);
      clips[i]->SetLoop(false);
      GetScene3D()->AddObject(clips[i]);
    }
  }

  void Stop(Match *m) {
    if (m != match) return;
    for (int i = 0; i < NCLIPS; i++) if (clips[i]) { GetScene3D()->DeleteObject(clips[i]); clips[i].reset(); }
    match = 0;
  }

  void Tick(Match *m) {
    if (m != match) return;
    if (tries < 600) { // unos segundos: lo que el estadio no usa queda sin pintar
      if (PaintAll()) { tries = 600; Log(e_Notice, "Hinchada", "Tick", "trapos, banderas y publico pintados"); }
      else if (++tries == 600) Log(e_Notice, "Hinchada", "Tick", "el estadio no usa todas las texturas de la hinchada");
    }
    unsigned long now = m->GetActualTime_ms();
    if (now < quietUntil || now < nextChant) return;
    // un repertorio que no repite el anterior; cada 25 a 55 s
    int pick = BOMBO;
    for (int k = 0; k < 20; k++) { pick = rand() % FESTEJO; if (pick != lastClip && clips[pick]) break; } // sin bucle infinito si faltan archivos
    if (lastClip < 0) pick = BOMBO;
    Play(pick, now, pick == PALMAS ? 0.8f : 1.0f);
    nextChant = now + 25000 + rand() % 30000;
  }

  void Goal(int team) {
    if (!match) return;
    unsigned long now = match->GetActualTime_ms();
    Play(FESTEJO, now, 1.1f);
    nextChant = now + 20000;
  }

}
