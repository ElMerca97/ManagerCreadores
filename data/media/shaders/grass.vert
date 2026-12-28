#version 150

// Pasto instanciado, sin buffers: cada instancia es una mata de 3 hojas en una celda del piso cerca de la cámara.
// El color sale de la textura de la cancha en ese punto (así las líneas de cal siguen blancas).

uniform mat4 viewMatrix;
uniform mat4 projectionMatrix;

uniform sampler2D pitch1;
uniform sampler2D pitch2;
uniform sampler2D pitch3;
uniform sampler2D pitch4;

uniform vec3 cameraPosition;
uniform vec2 gridOrigin; // primera celda
uniform float gridWidth; // celdas por fila
uniform float cell;      // lado de la celda (m)
uniform float range;     // hasta dónde se dibuja (m)
uniform float pixel;     // tamaño de un píxel a 1 m de la cámara (m)
uniform float time;
uniform float bladeVerts; // 9 cerca (la hoja se dobla), 3 lejos
uniform vec3 pitchHalf;  // medio largo, medio ancho y metros por par de franjas
uniform vec2 pitchFull;

out vec3 frag_color;
out vec3 frag_normal;

float hash(uint n) {
  n = (n ^ 61u) ^ (n >> 16u);
  n *= 9u;
  n ^= n >> 4u;
  n *= 0x27d4eb2du;
  n ^= n >> 15u;
  return float(n & 0xffffu) / 65535.0;
}

float mow(float c) { return smoothstep(-0.25, 0.25, sin(c * 6.2831853)) * 2.0 - 1.0; }

void main(void) {
  vec2 c = gridOrigin + vec2(mod(float(gl_InstanceID), gridWidth), floor(float(gl_InstanceID) / gridWidth));
  int verts = int(bladeVerts);
  int blade = gl_VertexID / verts;
  int v = gl_VertexID - blade * verts;
  uint seed = uint(int(c.x) + 32768) * 73856093u ^ uint(int(c.y) + 32768) * 19349663u ^ uint(blade + 1) * 83492791u;
  float r1 = hash(seed), r2 = hash(seed + 1u), r3 = hash(seed + 2u), r4 = hash(seed + 3u);

  vec2 root = (c + vec2(r1, r2)) * cell;
  float dist = distance(cameraPosition, vec3(root, 0.0));
  // se achica hasta desaparecer en el borde: sin salto entre el pasto con hojas y la textura
  float fade = 1.0 - smoothstep(range * 0.55, range, dist);
  bool inside = abs(root.x) < pitchFull.x - 0.1 && abs(root.y) < pitchFull.y - 0.1;
  if (!inside || fade <= 0.01) {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    frag_color = vec3(0.0);
    frag_normal = vec3(0.0, 0.0, 1.0);
    return;
  }

  // altura en la hoja (t) y lado (s)
  float t, s;
  if (verts == 3) {
    t = v == 2 ? 1.0 : 0.0;
    s = v == 0 ? -1.0 : (v == 1 ? 1.0 : 0.0);
  } else {
    t = v == 8 ? 1.0 : ((v == 2 || v == 4 || v == 5 || v == 6 || v == 7) ? 0.5 : 0.0);
    s = v == 8 ? 0.0 : ((v == 0 || v == 2 || v == 5 || v == 6) ? -1.0 : 1.0);
    s *= t > 0.4 ? 0.7 : 1.0;
  }

  bool played = abs(root.x) < pitchHalf.x && abs(root.y) < pitchHalf.y;
  vec2 lean = played ? vec2(mow(root.y / pitchHalf.z) * 0.35, mow(root.x / pitchHalf.z)) * 0.45 : vec2(0.0); // peinada por la máquina
  float a = r3 * 6.2831853;
  lean += vec2(cos(a), sin(a)) * 0.35;
  // viento: ráfagas que cruzan la cancha y un temblor propio de cada hoja
  float gust = sin(root.x * 0.45 + root.y * 0.28 - time * 1.9) * 0.5 + sin(root.x * 0.17 - root.y * 0.33 - time * 1.1) * 0.5;
  lean += vec2(0.8, 0.45) * (0.12 + gust * 0.28) + vec2(sin(time * 7.0 + r4 * 40.0), cos(time * 6.1 + r1 * 40.0)) * 0.06;

  float h = (0.030 + 0.022 * r4) * fade;
  float len = min(length(lean), 0.9);
  lean = lean / max(length(lean), 0.001) * len;
  vec3 p = vec3(root + lean * h * t * t, h * t * sqrt(1.0 - len * len * t * 0.6));

  // la hoja mira a medias a la cámara y nunca es más fina que un píxel
  vec2 right = normalize(vec2(-(root.y - cameraPosition.y), root.x - cameraPosition.x));
  vec2 side = normalize(vec2(cos(a), sin(a)) * 0.8 + right);
  float width = max(0.0045 + 0.0025 * r2, dist * pixel * 0.55);
  p.xy += side * s * width;

  // los cuatro cuartos de la cancha: 1 y 2 del lado +y, 3 y 4 del -y (proceduralpitch.cpp dibuja y al revés)
  vec2 uv = root / pitchFull;
  uv.x = uv.x < 0.0 ? uv.x + 1.0 : uv.x;
  uv.y = uv.y > 0.0 ? 1.0 - uv.y : -uv.y;
  vec3 base;
  if (root.y > 0.0) base = root.x < 0.0 ? textureLod(pitch1, uv, 1.0).rgb : textureLod(pitch2, uv, 1.0).rgb;
  else              base = root.x < 0.0 ? textureLod(pitch3, uv, 1.0).rgb : textureLod(pitch4, uv, 1.0).rgb;
  // más oscura abajo, más clara en la punta; de lejos se iguala con la textura para que no se note el borde
  float shade = mix(1.0, mix(0.74, 1.26, t) * (0.90 + 0.20 * r3), fade);
  frag_color = base * shade;

  // casi la normal del piso: el pasto recibe la luz como la cancha, con un poco de la inclinación de la hoja
  frag_normal = normalize(vec3(lean * 0.25, 1.0));
  gl_Position = projectionMatrix * viewMatrix * vec4(p, 1.0);
}
