#version 150

// Logos de la cinemática (onthepitch/cinematic.cpp), en una sola pasada a pantalla completa y sin texturas extra:
// mode 1 = NEXORA (túnel digital, partículas, destello y barrido de luz), mode 2 = MALDONADO CREADORES (luz dorada).
// La imagen trae el logo ya centrado; el logo en sí no se deforma (solo escala), los efectos van alrededor.

in vec2 TexCoords;
out vec4 stdout;

uniform sampler2D ourTexture;
uniform float time;   // segundos desde que empezó el logo
uniform int mode;
uniform float aspect; // ancho / alto de la pantalla

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float smooth01(float a, float b, float x) { return smoothstep(a, b, x); }

vec4 Logo(vec2 uv, float scale) {
  vec2 q = vec2(0.5) + (uv - vec2(0.5)) / scale;
  if (q.x < 0.0 || q.y < 0.0 || q.x > 1.0 || q.y > 1.0) return vec4(0.0);
  return texture(ourTexture, q);
}

// halo: alfa del logo alrededor, 16 muestras en dos anillos
float Halo(vec2 uv, float scale, float radius) {
  float sum = 0.0;
  for (int i = 0; i < 8; i++) {
    float a = float(i) * 0.785398;
    vec2 o = vec2(cos(a) / aspect, sin(a)) * radius;
    sum += Logo(uv + o, scale).a + Logo(uv + o * 2.2, scale).a * 0.6;
  }
  return sum / 12.8;
}

vec3 Nexora(vec2 uv) {
  vec2 p = (uv - 0.5) * vec2(aspect, 1.0);
  float r = length(p);
  float t = time;
  vec3 cyan = vec3(0.10, 0.75, 1.0), deep = vec3(0.02, 0.10, 0.30);

  // túnel digital: grilla en coordenadas polares que avanza hacia la cámara (se apaga cuando aparece el logo)
  float env = smooth01(0.4, 1.6, t) * (1.0 - 0.75 * smooth01(3.8, 4.6, t));
  float z = 0.35 / max(r, 0.02) + t * 1.6;
  float ang = atan(p.y, p.x) * 3.8197; // 12 sectores
  vec2 g = abs(fract(vec2(ang, z * 2.0)) - 0.5);
  float line = max(smoothstep(0.47, 0.5, g.x), smoothstep(0.46, 0.5, g.y));
  float depthFade = smooth01(0.03, 0.45, r);
  vec3 col = deep * smooth01(0.9, 0.0, r) * env;
  col += cyan * line * depthFade * 0.35 * env;

  // partículas metálicas que pasan volando (tres capas)
  for (int l = 0; l < 3; l++) {
    float fl = float(l);
    float zz = 0.5 / max(r, 0.02) + t * (2.5 + fl * 1.3) + fl * 7.0;
    vec2 cell = vec2(floor(ang * (2.0 + fl)), floor(zz * 1.5));
    float h = hash(cell + fl * 13.0);
    vec2 f = fract(vec2(ang * (2.0 + fl), zz * 1.5)) - vec2(0.5, 0.5);
    float spark = smoothstep(0.08, 0.0, abs(f.x)) * smoothstep(0.35, 0.0, abs(f.y)) * step(0.82, h);
    col += mix(vec3(0.75, 0.82, 0.9), cyan, h) * spark * depthFade * env * 0.9;
  }

  // estelas de luz horizontales que cruzan
  for (int s = 0; s < 3; s++) {
    float fs = float(s);
    float y = 0.25 + 0.25 * fs + 0.04 * sin(t * 0.7 + fs);
    float x = fract(t * (0.35 + 0.1 * fs) + fs * 0.37) * 1.6 - 0.3;
    float d = abs(uv.y - y);
    float streak = exp(-d * 400.0) * exp(-abs(uv.x - x) * 6.0);
    col += cyan * streak * env * 0.8;
  }

  // el logo: aparece de a bloques (efecto digital) entre 2,4 y 4,0 s, con un barrido de luz; golpe a los 4 s
  float reveal = smooth01(2.4, 4.0, t);
  float scale = mix(1.18, 1.0, smooth01(2.4, 4.2, t)) + 0.035 * smooth01(4.2, 7.0, t);
  vec2 block = floor(uv * vec2(48.0, 27.0));
  float blockOn = step(hash(block), reveal * 1.15 - 0.05);
  vec4 logo = Logo(uv, scale);
  float a = logo.a * mix(blockOn, 1.0, smooth01(3.7, 4.1, t));
  float halo = Halo(uv, scale, 0.012) * smooth01(2.8, 4.2, t);
  col += cyan * halo * (0.55 + 0.25 * sin(t * 3.0)) ;
  col = mix(col, logo.rgb * (1.0 + 0.25 * smooth01(4.0, 4.3, t) * (1.0 - smooth01(4.3, 5.2, t))), a);

  // barrido de luz diagonal sobre el logo
  float sweepPos = (t - 3.4) * 0.9, sweep2 = (t - 5.4) * 0.9;
  float band = exp(-pow((uv.x + uv.y * 0.35 - 0.2) - sweepPos, 2.0) * 900.0) + exp(-pow((uv.x + uv.y * 0.35 - 0.2) - sweep2, 2.0) * 900.0);
  col += vec3(0.9, 0.97, 1.0) * band * logo.a * 0.9;

  // golpe: destello central y estela anamórfica
  float hit = exp(-max(t - 4.0, 0.0) * 4.0) * step(4.0, t);
  col += vec3(0.7, 0.9, 1.0) * hit * (exp(-r * 6.0) * 1.2 + exp(-abs(p.y) * 120.0) * exp(-abs(p.x) * 1.2) * 1.5);

  // salida: blanco hacia el estadio
  col = mix(col, vec3(1.0), smooth01(6.6, 7.2, t));
  col *= smooth01(0.0, 0.5, t) * 0.85 + 0.15 * step(0.5, t); // arranca en negro
  return col;
}

vec3 Creadores(vec2 uv) {
  vec2 p = (uv - 0.5) * vec2(aspect, 1.0);
  float r = length(p);
  float t = time;
  vec3 gold = vec3(1.0, 0.74, 0.32), white = vec3(1.0, 0.97, 0.9);

  // rayos dorados detrás del logo (ruido angular que gira despacio) y un fondo azul noche
  float ang = atan(p.y, p.x);
  float rays = 0.5 + 0.5 * sin(ang * 14.0 + t * 0.4) * sin(ang * 5.0 - t * 0.25);
  float light = smooth01(0.2, 1.6, t) * (1.0 - smooth01(5.0, 6.0, t));
  vec3 col = vec3(0.02, 0.025, 0.06) + gold * exp(-r * 2.6) * 0.35 * light + gold * rays * exp(-r * 3.2) * 0.25 * light;

  // polvo dorado que sube
  for (int l = 0; l < 2; l++) {
    float fl = float(l);
    vec2 q = uv * vec2(aspect, 1.0) * (18.0 + fl * 10.0) + vec2(fl * 3.1, t * (0.6 + fl * 0.4));
    vec2 cell = floor(q);
    float h = hash(cell + fl * 7.0);
    vec2 f = fract(q) - 0.5 - 0.3 * vec2(hash(cell + 1.3) - 0.5, hash(cell + 2.7) - 0.5);
    col += gold * smoothstep(0.08, 0.0, length(f)) * step(0.86, h) * light * 0.8;
  }

  // logo nítido: aparece desde un brillo blanco, sin deformarse
  float fadeIn = smooth01(0.4, 1.6, t);
  vec4 logo = Logo(uv, 1.0);
  float halo = Halo(uv, 1.0, 0.01);
  col += mix(white, gold, 0.6) * halo * 0.5 * light;
  col = mix(col, logo.rgb, logo.a * fadeIn);
  col += white * logo.a * (1.0 - fadeIn) * smooth01(0.2, 0.6, t) * 0.9;

  // barrido de luz blanca y dorada
  float s = (t - 2.2) * 0.7;
  float band = exp(-pow((uv.x - uv.y * 0.4 + 0.1) - s, 2.0) * 700.0);
  col += white * band * logo.a * 0.55;

  // golpe de entrada y fundido a negro
  col += white * exp(-max(t - 0.4, 0.0) * 5.0) * step(0.4, t) * exp(-r * 4.0) * 0.8;
  col *= 1.0 - smooth01(5.2, 6.2, t);
  return col;
}

void main() {
  vec3 col = mode == 1 ? Nexora(TexCoords) : Creadores(TexCoords);
  stdout = vec4(clamp(col, 0.0, 1.0), 1.0);
}
