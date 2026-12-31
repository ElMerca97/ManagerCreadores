#version 150

#pragma optimize(on)

uniform sampler2D map_albedo;
uniform sampler2D map_normal;
uniform sampler2D map_specular;
uniform sampler2D map_illumination;

uniform vec3 materialparams;
uniform vec3 materialbools;

// all these are in eye-space
in vec4 frag_position;
in vec3 frag_normal;
in vec3 frag_texcoord;
in vec3 frag_tangent;
in vec3 frag_bitangent;
flat in float frag_tint; // -(color 565 + 65536 si tiñe toda la textura + 131072 si es una ventana encendida); sin el 65536, sólo donde el alfa es 0.5

out vec4 stdout0;
out vec4 stdout1;
out vec4 stdout2;

void main(void) {

  vec4 base = texture2D(map_albedo, frag_texcoord.st);
  if (base.a < 0.12) discard;
  bool encendida = frag_tint < -131071.5;
  int t = frag_tint < -0.5 ? int(0.5 - frag_tint) & 131071 : 0;
  if (t != 0) {
    if (t >= 65536 || base.a < 0.75) base.rgb *= pow(vec3((t >> 11) & 31, (t >> 5) & 63, t & 31) / vec3(31.0, 63.0, 31.0), vec3(2.2));
  }
  vec3 bump;
  if (materialbools.x == 1.0f) {
    bump = normalize(texture2D(map_normal, frag_texcoord.st).xyz * 2.0 - 1.0);
  } else {
    bump = vec3(0, 0, 1);
  }
  float spec;
  if (materialbools.y == 1.0f) {
    spec = texture2D(map_specular, frag_texcoord.st).x * materialparams.y;
  } else {
    spec = materialparams.y;
  }
  float illumination;
  if (materialbools.z == 1.0f) {
    illumination = materialparams.z < 0.0 && !encendida ? 0.0 : texture2D(map_illumination, frag_texcoord.st).x; // negativo: fachadas de la ciudad, casa por casa
  } else {
    illumination = materialparams.z;
  }


  // todo: make sure bump mapping is 'correct'; more info @ http://blog.selfshadow.com/publications/blending-in-detail/

  // recently disabled vec3 n = normalize(frag_normal);
  vec3 bumpNormal = bump.x * frag_tangent + bump.y * frag_bitangent + bump.z * frag_normal;//n;

  // partial derivative
  // bumpNormal = normalize(vec3(n.xy * bn.z + bn.xy * n.z, n.z * bn.z));

  // white-out blending
  //bumpNormal = normalize(vec3(n.xy + bn.xy, n.z * bn.z));

  //bn = bn.x * frag_tangent + bn.y * frag_bitangent + bn.z * vec3(0, 0, 1);

  bumpNormal = normalize(bumpNormal);

  stdout0 = vec4(base.rgb, spec);
  stdout1 = vec4(bumpNormal.xyz, materialparams.x);
  //gl_FragData[2] = vec4(frag_position.xyz, illumination); // *fixed* position data is needed for the ssao ambient shader. maybe a bit inefficient? in the other shaders, position is calculated on the fly
  stdout2 = vec4(0, 0, 0, illumination); // free channels! for future use, methinks :)
}
