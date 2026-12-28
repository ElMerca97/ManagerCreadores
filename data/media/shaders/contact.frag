#version 150

// Multiplica la luz ya acumulada: negro justo donde la suela (o la pelota) toca y se abre y aclara a medida que se levanta.

uniform sampler2D map_depth;
uniform mat4 inverseProjectionViewMatrix;
uniform vec2 contextSize;
uniform vec2 uvScale;

flat in vec4 contact;

out vec4 stdout0;
out vec4 stdout1;

void main(void) {
  vec2 texCoord = gl_FragCoord.xy / contextSize;
  vec4 world = inverseProjectionViewMatrix * vec4(texCoord * 2.0 - 1.0, texture2D(map_depth, texCoord * uvScale).x * 2.0 - 1.0, 1.0);
  world.xyz /= world.w;

  vec2 d = world.xy - contact.xy;
  float height = max(contact.z, 0.0);
  vec2 radius;
  float dark;
  if (contact.w > 50.0) {
    radius = vec2(0.10 + height * 0.35);
    dark = 0.85 * exp(-height * 5.0);
  } else {
    float s = sin(contact.w), c = cos(contact.w);
    d = vec2(d.x * c + d.y * s, d.y * c - d.x * s); // ejes del pie: y a lo largo
    radius = vec2(0.075, 0.17) + height * 0.5;
    dark = 0.8 * exp(-height * 9.0);
  }
  float r = length(d / radius);
  float shadow = dark * (1.0 - smoothstep(0.35, 1.45, r));
  shadow *= 1.0 - smoothstep(0.05, 0.12, world.z); // sólo el piso y las hojas
  stdout0 = vec4(vec3(1.0 - shadow), 1.0);
  stdout1 = vec4(1.0);
}
