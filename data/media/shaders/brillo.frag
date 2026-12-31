#version 150

in vec2 lugar;
flat in vec3 color;

out vec4 stdout0;
out vec4 stdout1;

void main(void) {
  float d = length(lugar);
  float f = smoothstep(0.34, 0.14, d) * 2.0 + max(0.0, exp(-d * d * 7.0) - 0.0009) * 0.35;
  if (d >= 1.0) f = 0.0;
  stdout0 = vec4(color * f, 0.0);
  stdout1 = vec4(0.0);
}
