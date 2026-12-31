#include "terreno.hpp"

#include <cmath>
#include <cstring>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <SDL2/SDL2_rotozoom.h>

#include "../main.hpp"
#include "base/geometry/trianglemeshutils.hpp"
#include "managers/resourcemanagerpool.hpp"
#include "scene/objectfactory.hpp"
#include "systems/graphics/resources/texture.hpp"
#include "systems/graphics/resources/vertexbuffer.hpp"
#include "utils/database.hpp"

using namespace blunted;

namespace Ciudad {

  namespace {
    // materiales, en el orden de tools/ciudad/base.py; tile: la textura entera se tiñe (si no, sólo donde el alfa es 0.5)
    enum { ASF, VER, PAS, CEM, TEJ, FAC, CAR, ARB, AUT, SED, MATERIALES };
    const char *TEXTURAS[MATERIALES] = { "c_asfalto.jpg", "c_vereda.jpg", "c_pasto.jpg", "c_cemento.jpg", "c_tejas.jpg", "fachadas.png", "carteles.png", "arboles.png", "autos.png", "sedes.png" };
    bool TodaTenida(int mat) { return mat <= TEJ || mat == ARB; }

    template <class T> T Leer(const char *&p) { T v; memcpy(&v, p, sizeof(T)); p += sizeof(T); return v; }
    template <class T> T Leer(std::ifstream &f) { T v = T(); f.read((char*)&v, sizeof(T)); return v; }
    SDL_Surface *Color(SDL_Surface *s) { SDL_Surface *c = s ? SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_RGBA32, 0) : 0; if (s) SDL_FreeSurface(s); return c; }
  }

  Terreno::Terreno() : archivo(std::string(CARPETA) + "ciudad.bin", std::ios::binary) {
    char firma[4] = {};
    archivo.read(firma, 4);
    if (memcmp(firma, "CDAD", 4) != 0) { Log(e_FatalError, "Ciudad", "Terreno", "falta media/objects/ciudad/ciudad.bin"); return; }
    Leer<int>(archivo); // versión
    x0 = Leer<float>(archivo); y0 = Leer<float>(archivo); lado = (float)Leer<int>(archivo);
    nx = Leer<int>(archivo); ny = Leer<int>(archivo);
    int cuantos = Leer<int>(archivo);
    for (int i = 0; i < cuantos; i++) {
      Mod m;
      char nombre[17] = {};
      archivo.read(nombre, 16);
      m.nombre = nombre;
      m.tieneLejos = Leer<unsigned char>(archivo) != 0;
      m.lejosEsCerca = Leer<unsigned char>(archivo) != 0;
      m.cerca = LeerBloque(archivo);
      if (m.tieneLejos && !m.lejosEsCerca) m.lejos = LeerBloque(archivo);
      if (m.nombre == "farola") farola = i;
      modelos.push_back(m);
    }
    tabla.resize(nx * ny * 2);
    archivo.read((char*)tabla.data(), tabla.size() * 4);

    cw = int(nx * lado * 2); ch = int(ny * lado * 2); // recuadros de medio metro
    choque.resize(cw * ch / 4);
    std::ifstream(std::string(CARPETA) + "choques.bin", std::ios::binary).read((char*)choque.data(), choque.size());

    std::ifstream f(std::string(CARPETA) + "calles.txt");
    for (std::string l; std::getline(f, l);) {
      Calle c;
      size_t a = l.find('|'), b = l.find('|', a + 1), d = l.find('|', b + 1), e = l.find('|', d + 1);
      if (e == std::string::npos) continue;
      c.nombre = l.substr(0, a); c.mano = l[a + 1] == '1'; c.servicio = l[b + 1] == '1'; c.ancho = (float)atof(l.c_str() + d + 1);
      for (const char *p = l.c_str() + e + 1; p && *p;) {
        int n = 0; float x = 0, y = 0;
        if (sscanf(p, "%d,%f,%f", &n, &x, &y) != 3) break;
        c.nodo.push_back(n); c.p.push_back(Vector3(x, y, 0));
        p = strchr(p, ' ');
        if (p) p++;
      }
      if (c.p.size() > 1) calles.push_back(c);
    }

    auto sedes = CartelesDeSedes(std::string(CARPETA) + TEXTURAS[SED]); // se guarda: si no la usa nadie, una limpieza la borra mientras se cargan las demás
    for (int i = 0; i < MATERIALES; i++) {
      Material m;
      m.diffuseTexture = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(std::string(CARPETA) + TEXTURAS[i], i != SED, true);
      m.shininess = i == FAC || i == AUT ? 0.5f : 0.1f;
      m.specular_amount = i == AUT ? 0.12f : i == FAC ? 0.03f : 0.0f;
      m.self_illumination = Vector3(i == FAC ? -1 : 0); // simple.frag: sólo las ventanas encendidas (Sumar)
      if (i == FAC) m.illuminationTexture = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(std::string(CARPETA) + "fachadas_luz.png", true, true);
      materiales.push_back(m);
    }
  }

  Terreno::~Terreno() {}

  int Terreno::En(float x, float y) const {
    int i = int((x - x0) * 2), j = int((y - y0) * 2);
    if (i < 0 || j < 0 || i >= cw || j >= ch) return 3;
    int k = j * cw + i;
    return choque[k >> 2] >> ((k & 3) * 2) & 3;
  }

  bool Terreno::Libre(float x, float y, float r) const {
    for (int k = 0; k < 8; k++) if (En(x + r * std::cos(k * 0.7854f), y + r * std::sin(k * 0.7854f)) >= 2) return false;
    return En(x, y) < 2;
  }

  std::string Terreno::NombreDeCalle(float x, float y) const {
    float mejor = 22 * 22;
    std::string nombre;
    Vector3 q(x, y, 0);
    for (const Calle &c : calles) {
      if (c.nombre.empty()) continue;
      for (size_t i = 1; i < c.p.size(); i++) {
        Vector3 d = c.p[i] - c.p[i - 1], r = q - c.p[i - 1];
        float l = d.GetDotProduct(d), t = l > 0 ? clamp(r.GetDotProduct(d) / l, 0.0f, 1.0f) : 0;
        Vector3 s = r - d * t;
        float m = s.GetDotProduct(s);
        if (m < mejor) { mejor = m; nombre = c.nombre; }
      }
    }
    return nombre;
  }

  // ---------- mallas

  Terreno::Bloque Terreno::LeerBloque(std::ifstream &f) {
    Bloque b;
    unsigned char mats = Leer<unsigned char>(f);
    b.push_back((char)mats);
    for (int m = 0; m < mats; m++) {
      char cab[10];
      f.read(cab, 10);
      unsigned int nv, ni;
      memcpy(&nv, cab + 2, 4); memcpy(&ni, cab + 6, 4);
      size_t bytes = nv * 16 + ni * (cab[1] ? 4 : 2), en = b.size() + 10;
      b.insert(b.end(), cab, cab + 10);
      b.resize(en + bytes);
      f.read(&b[en], bytes);
    }
    return b;
  }

  void Terreno::Sumar(Malla &m, const Bloque &b, float x, float y, float z, float ang, float escala, unsigned int tinte) {
    const char *p = b.data();
    int mats = Leer<unsigned char>(p);
    float c = std::cos(ang), s = std::sin(ang);
    for (int k = 0; k < mats; k++) {
      int mat = Leer<unsigned char>(p);
      bool grande = Leer<unsigned char>(p) != 0;
      unsigned int nv = Leer<unsigned int>(p), ni = Leer<unsigned int>(p);
      Malla::Parte &d = m.partes[mat];
      unsigned int base = d.pos.size() / 3;
      const float uvs = mat <= TEJ ? 1 / 512.0f : 1 / 16384.0f;
      for (unsigned int i = 0; i < nv; i++, p += 16) {
        short q[3], uv[2]; signed char n[3]; unsigned short t;
        memcpy(q, p, 6); memcpy(n, p + 6, 3); memcpy(uv, p + 10, 4); memcpy(&t, p + 14, 2);
        float vx = q[0] * 0.01f * escala, vy = q[1] * 0.01f * escala, ex = n[0] / 127.0f, ey = n[1] / 127.0f;
        const float v[3] = { x + vx * c - vy * s, y + vx * s + vy * c, z + q[2] * 0.01f * escala }, w[3] = { ex * c - ey * s, ex * s + ey * c, n[2] / 127.0f };
        unsigned int color = t == 1 ? tinte : t;
        const float u[3] = { uv[0] * uvs, uv[1] * uvs, color ? -float(color + (TodaTenida(mat) ? 65536 : 0)) : 0.0f }; // simple.vert
        d.pos.insert(d.pos.end(), v, v + 3); d.nor.insert(d.nor.end(), w, w + 3); d.uv.insert(d.uv.end(), u, u + 3);
      }
      const size_t desde = d.idx.size();
      for (unsigned int i = 0; i < ni; i++) d.idx.push_back(base + (grande ? Leer<unsigned int>(p) : Leer<unsigned short>(p)));
      if (mat == FAC) for (size_t i = desde; i + 6 <= d.idx.size();) { // cada paño (0 1 2, 0 2 3) es una ventana o una puerta: de noche, unas prendidas y otras no
        const unsigned int *q = &d.idx[i];
        if (q[0] != q[3] || q[2] != q[4]) { i += 3; continue; }
        const float *a = &d.pos[q[0] * 3], *b = &d.pos[q[2] * 3];
        const unsigned int azar = (unsigned int)(int(std::floor((a[0] + b[0]) * 2)) * 73856093 ^ int(std::floor((a[1] + b[1]) * 2)) * 19349663 ^ int(std::floor((a[2] + b[2]) * 2)) * 83492791) >> 7;
        if (azar % 100 < 45) for (unsigned int k : { q[0], q[1], q[2], q[5] }) if (d.uv[k * 3 + 2] > -131071.5f) d.uv[k * 3 + 2] -= 131072;
        i += 6;
      }
    }
  }

  boost::intrusive_ptr<Geometry> Terreno::Armar(Malla &m, const std::string &nombre) {
    std::string id = "ciudad_" + nombre + "_" + int_to_str(++serie);
    boost::intrusive_ptr< Resource<GeometryData> > data(new Resource<GeometryData>(id));
    bool algo = false;
    for (int k = 0; k < MATERIALES; k++) {
      Malla::Parte &d = m.partes[k];
      size_t n = d.pos.size();
      if (n == 0 || d.idx.empty()) continue;
      float *v = new float[n * GetTriangleMeshElementCount()](); // sin mapas de relieve: tangentes en cero
      memcpy(v, d.pos.data(), n * 4); memcpy(v + n, d.nor.data(), n * 4); memcpy(v + n * 2, d.uv.data(), n * 4);
      data->GetResource()->AddTriangleMesh(materiales[k], v, n * GetTriangleMeshElementCount(), d.idx);
      d = Malla::Parte();
      algo = true;
    }
    if (!algo) return boost::intrusive_ptr<Geometry>();
    boost::intrusive_ptr<Geometry> g = boost::static_pointer_cast<Geometry>(ObjectFactory::GetInstance().CreateObject(id, e_ObjectType_Geometry));
    GetScene3D()->CreateSystemObjects(g);
    g->SetGeometryData(data);
    // ya está en la placa: las copias en memoria no hacen falta (el juego es de 32 bits y son dos por vértice)
    data->GetResource()->GetAABB();
    for (MaterializedTriangleMesh &t : data->GetResource()->GetTriangleMeshesRef()) { delete [] t.vertices; t.vertices = 0; t.verticesDataSize = 0; std::vector<unsigned int>().swap(t.indices); }
    ResourceManagerPool::GetInstance().GetManager<VertexBuffer>(e_ResourceType_VertexBuffer)->Fetch(id, false, true)->GetResource()->FreeCopy();
    return g;
  }

  const std::vector<char> &Terreno::Datos(int i, int j) {
    int k = j * nx + i;
    if (k != datosDe) {
      datos.resize(tabla[k * 2 + 1]);
      archivo.clear();
      archivo.seekg(tabla[k * 2]);
      archivo.read(datos.data(), datos.size());
      datosDe = k;
    }
    return datos;
  }

  boost::intrusive_ptr<Geometry> Terreno::Fija(int i, int j) {
    Malla m;
    Sumar(m, Datos(i, j), 0, 0, 0, 0, 1, 0);
    return Armar(m, "fija");
  }

  boost::intrusive_ptr<Geometry> Terreno::Copias(int i, int j, bool cerca, std::vector<Vector3> *faroles) {
    const std::vector<char> &b = Datos(i, j);
    const char *p = b.data();
    for (int mats = Leer<unsigned char>(p); mats > 0; mats--) { // después de la malla de la cuadra
      p++;
      bool grande = Leer<unsigned char>(p) != 0;
      unsigned int nv = Leer<unsigned int>(p), ni = Leer<unsigned int>(p);
      p += nv * 16 + ni * (grande ? 4 : 2);
    }
    Malla m;
    for (unsigned int n = Leer<unsigned int>(p); n > 0; n--) {
      int modelo = Leer<unsigned char>(p);
      float escala = Leer<unsigned char>(p) * 0.01f, x = Leer<short>(p) * 0.01f, y = Leer<short>(p) * 0.01f, z = Leer<short>(p) * 0.01f, ang = Leer<unsigned short>(p) / 65535.0f * 2 * pi;
      unsigned int tinte = Leer<unsigned short>(p);
      if (modelo >= (int)modelos.size()) continue;
      const Mod &d = modelos[modelo];
      if (faroles && modelo == farola) faroles->push_back(Vector3(x0 + i * lado + x - 1.75f * std::sin(ang), y0 + j * lado + y + 1.75f * std::cos(ang), 7.6f));
      if (!cerca && !d.tieneLejos) continue;
      Sumar(m, cerca || d.lejosEsCerca ? d.cerca : d.lejos, x, y, z, ang, escala, tinte);
    }
    return Armar(m, cerca ? "cerca" : "lejos");
  }

  boost::intrusive_ptr<Geometry> Terreno::Modelo(const std::string &nombre, unsigned int color) {
    for (Mod &d : modelos) if (d.nombre == nombre) { Malla m; Sumar(m, d.cerca, 0, 0, 0, 0, 1, color); return Armar(m, nombre); }
    return boost::intrusive_ptr<Geometry>();
  }

  // ---------- sedes: 4 columnas x 5 filas, el club n en el recuadro n - 1

  boost::intrusive_ptr< Resource<Surface> > CartelesDeSedes(const std::string &recurso) {
    bool ya = false;
    boost::intrusive_ptr< Resource<Surface> > r = ResourceManagerPool::GetInstance().GetManager<Surface>(e_ResourceType_Surface)->Fetch(recurso, false, ya, true);
    if (ya) return r;
    const int W = 256, H = 212;
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, W * 4, H * 5, 32, SDL_PIXELFORMAT_RGBA32);
    SDL_FillRect(s, 0, SDL_MapRGBA(s->format, 240, 240, 236, 255));
    TTF_Font *font = TTF_OpenFont(GetConfiguration()->Get("ui_font_filename", "C:/Windows/Fonts/bahnschrift.ttf").c_str(), 44);
    if (!font) font = TTF_OpenFont("C:/Windows/Fonts/segoeuib.ttf", 44);
    DatabaseResult *q = GetDB()->Query("select id, name, logo_url, color1 from teams where id between 1 and 20");
    for (auto &t : q->data) {
      int k = atoi(t[0].c_str()) - 1, x = k % 4 * W, y = k / 4 * H, c[3] = { 40, 60, 90 };
      sscanf(t[3].c_str(), "%d,%d,%d", &c[0], &c[1], &c[2]);
      SDL_Rect abajo = { x, y + 160, W, H - 160 };
      SDL_FillRect(s, &abajo, SDL_MapRGBA(s->format, c[0], c[1], c[2], 255));
      if (SDL_Surface *logo = Color(IMG_Load(("databases/default/" + t[2]).c_str()))) {
        float e = std::min(230.0f / logo->w, 150.0f / logo->h);
        SDL_Surface *z = zoomSurface(logo, e, e, 1);
        SDL_Rect a = { x + (W - z->w) / 2, y + 5 + (150 - z->h) / 2, z->w, z->h };
        SDL_SetSurfaceBlendMode(z, SDL_BLENDMODE_BLEND);
        SDL_BlitSurface(z, 0, s, &a);
        SDL_FreeSurface(z); SDL_FreeSurface(logo);
      }
      bool claro = c[0] * 3 + c[1] * 6 + c[2] > 1500;
      SDL_Color tinta = { Uint8(claro ? 20 : 255), Uint8(claro ? 20 : 255), Uint8(claro ? 20 : 255), 255 };
      if (SDL_Surface *n = font ? Color(TTF_RenderUTF8_Blended(font, t[1].c_str(), tinta)) : 0) {
        float e = std::min(1.0f, std::min(236.0f / n->w, 44.0f / n->h));
        SDL_Surface *z = zoomSurface(n, e, e, 1);
        SDL_Rect a = { x + (W - z->w) / 2, y + 186 - z->h / 2, z->w, z->h };
        SDL_SetSurfaceBlendMode(z, SDL_BLENDMODE_BLEND);
        SDL_BlitSurface(z, 0, s, &a);
        SDL_FreeSurface(z); SDL_FreeSurface(n);
      }
    }
    delete q;
    if (font) TTF_CloseFont(font);
    r->resourceMutex.lock();
    r->GetResource()->SetData(s);
    r->resourceMutex.unlock();
    return r;
  }

  void Limpiar() {
    ResourceManagerPool &pool = ResourceManagerPool::GetInstance();
    pool.GetManager<VertexBuffer>(e_ResourceType_VertexBuffer)->RemoveUnused();
    pool.GetManager<Texture>(e_ResourceType_Texture)->RemoveUnused();
    pool.GetManager<Surface>(e_ResourceType_Surface)->RemoveUnused();
  }

}
