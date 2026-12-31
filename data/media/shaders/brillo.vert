#version 150

// Lámparas encendidas: un disco de luz que mira a la cámara, tapado por lo que haya adelante

uniform mat4 projectionMatrix;
uniform mat4 viewMatrix;
uniform sampler2D map_depth;
uniform vec2 uvScale;
uniform float pixel; // metros por píxel a un metro
uniform vec4 brillos[192]; // posición y radio, color

out vec2 lugar;
flat out vec3 color;

void main(void) {
  vec2 q = vec2(gl_VertexID == 1 || gl_VertexID == 2 || gl_VertexID == 4 ? 1.0 : -1.0, gl_VertexID == 2 || gl_VertexID == 4 || gl_VertexID == 5 ? 1.0 : -1.0);
  vec4 a = brillos[gl_InstanceID * 2], c = brillos[gl_InstanceID * 2 + 1];
  vec4 v = viewMatrix * vec4(a.xyz, 1.0);
  lugar = q;
  color = vec3(0.0);
  gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
  if (v.z > -0.3) return;
  float l = length(v.xyz);
  vec4 cerca = projectionMatrix * vec4(v.xyz * (1.0 - min(0.4, 0.4 / l)), 1.0); // un poco adelante: su propia carcasa no la tapa
  vec2 tc = cerca.xy / cerca.w * 0.5 + 0.5;
  if (any(lessThan(tc, vec2(-0.1))) || any(greaterThan(tc, vec2(1.1)))) return;
  float z = cerca.z / cerca.w * 0.5 + 0.5, ve = 0.0;
  vec2 r = vec2(projectionMatrix[0][0], projectionMatrix[1][1]) * 0.06 / -v.z + 0.001;
  for (int i = 0; i < 5; i++) {
    vec2 o = i == 0 ? vec2(0.0) : i == 1 ? vec2(r.x, 0.0) : i == 2 ? vec2(-r.x, 0.0) : i == 3 ? vec2(0.0, r.y) : vec2(0.0, -r.y);
    ve += step(z, textureLod(map_depth, clamp(tc + o, 0.001, 0.999) * uvScale, 0.0).x) * 0.2;
  }
  if (ve <= 0.0) return;
  float radio = max(a.w, -v.z * pixel * 3.0);
  color = c.rgb * ve * (a.w / radio);
  v.xy += q * radio;
  gl_Position = projectionMatrix * v;
}
