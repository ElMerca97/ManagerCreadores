#version 150

// Luz en el aire por raymarching, a un cuarto de la resolución (OpenGLRenderer3D::RenderEfectos): rayos del sol con su mapa de
// sombras y haces de faroles, faros y torres. postprocess.frag la suma a la imagen.

uniform vec2 tam; // de esta textura
uniform vec2 uvScale;

uniform sampler2D map_depth;
uniform sampler2DShadow map_shadow;

uniform mat4 inverseProjectionViewMatrix;
uniform mat4 lightViewProjectionMatrix;
uniform vec3 cameraPosition;
uniform vec3 solDir;
uniform vec3 solColor;
uniform float skyDepth;
uniform float densidad;
uniform float alcance;  // metros
uniform int pasos;      // 0: sin rayos de sol
uniform vec4 solPantalla; // sin mapa de sombras (z = 1): dónde está el sol en la pantalla, xy; w = cuánto está adelante, 0..1
uniform int muestras;   // por foco
uniform int cuantos;
uniform vec4 focos[48]; // posición y radio, dirección y coseno del borde (-2: para todos lados), color y fuerza en el aire

out vec4 stdout;

vec3 Aire(vec2 tc) {
  float depth = texture(map_depth, tc * uvScale).x;
  vec4 w = inverseProjectionViewMatrix * vec4(tc * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
  vec3 rayo = w.xyz / w.w - cameraPosition;
  float largo = length(rayo), hasta = depth > skyDepth ? alcance : min(largo, alcance);
  rayo /= largo;
  float azar = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
  vec3 luz = vec3(0.0);

  if (pasos > 0 && densidad > 0.0) {
    float c = dot(rayo, solDir), dt = hasta / float(pasos), suma = 0.0;
    float fase = 0.05 + 0.64 / (12.566 * pow(1.36 - 1.2 * c, 1.5)); // mirando hacia el sol se ve mucho más
    if (solPantalla.z > 0.5) { // lo que tapa el sol se busca en la profundidad de la imagen, yendo hacia él
      vec2 hacia = (solPantalla.xy - tc) * 0.9;
      for (int i = 0; i < pasos; i++) suma += step(skyDepth, texture(map_depth, clamp(tc + hacia * ((float(i) + azar) / float(pasos)), 0.002, 0.998) * uvScale).x);
      suma *= solPantalla.w;
    } else for (int i = 0; i < pasos; i++) {
      vec3 p = cameraPosition + rayo * ((float(i) + azar) * dt);
      vec4 s = lightViewProjectionMatrix * vec4(p, 1.0);
      vec3 q = s.xyz / s.w;
      float libre = all(greaterThan(q, vec3(0.0))) && all(lessThan(q, vec3(1.0))) ? textureProj(map_shadow, s) : 1.0;
      suma += libre * exp(-max(p.z, 0.0) * 0.05);
    }
    luz += solColor * (suma * dt * densidad * fase);
  }

  for (int i = 0; i < cuantos; i++) { // muestras parejas en ángulo visto desde la lámpara: pocas alcanzan
    vec4 f = focos[i * 3], d = focos[i * 3 + 1], c = focos[i * 3 + 2];
    float medio = dot(f.xyz - cameraPosition, rayo);
    float lejos = max(length(cameraPosition + rayo * medio - f.xyz), 0.05);
    if (lejos >= f.w || c.w <= 0.0) continue;
    float h = sqrt(f.w * f.w - lejos * lejos), a = max(0.0, medio - h), b = min(hasta, medio + h);
    if (b <= a) continue;
    float ta = atan((a - medio) / lejos), tb = atan((b - medio) / lejos), suma = 0.0;
    for (int k = 0; k < muestras; k++) {
      float t = lejos * tan(mix(ta, tb, (float(k) + azar) / float(muestras)));
      vec3 r = cameraPosition + rayo * (medio + t) - f.xyz;
      float l = length(r), cae = max(0.0, 1.0 - l / f.w);
      float cono = d.w < -1.5 ? 1.0 : smoothstep(d.w, mix(d.w, 1.0, 0.6), dot(r / l, d.xyz));
      suma += cae * cae * cono; // el 1 / l² se simplifica con el reparto de las muestras
    }
    luz += c.rgb * (c.w * suma / float(muestras) * (tb - ta) / lejos);
  }
  return min(luz, vec3(2.0));
}

void main(void) {
  stdout = vec4(Aire(gl_FragCoord.xy / tam), 1.0);
}
