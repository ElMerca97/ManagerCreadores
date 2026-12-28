#version 150

// un cuadrado apoyado en el piso por cada suela y por la pelota; la forma la hace contact.frag

uniform mat4 viewMatrix;
uniform mat4 projectionMatrix;
uniform vec4 contacts[64]; // x, y, altura, giro (100 = pelota)

flat out vec4 contact;

void main(void) {
  contact = contacts[gl_InstanceID];
  vec2 corner = vec2(gl_VertexID == 1 || gl_VertexID == 2 || gl_VertexID == 4 ? 1.0 : -1.0, gl_VertexID == 2 || gl_VertexID == 4 || gl_VertexID == 5 ? 1.0 : -1.0);
  gl_Position = projectionMatrix * viewMatrix * vec4(contact.xy + corner * 0.42, 0.02, 1.0);
}
