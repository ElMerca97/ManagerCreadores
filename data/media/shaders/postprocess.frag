#version 150

#pragma optimize(on)

uniform sampler2D map_accumulation; // 0
uniform sampler2D map_modifier;     // 1
uniform sampler2D map_depth;        // 2

uniform float contextWidth;
uniform float contextHeight;
uniform float contextX;
uniform float contextY;

uniform float night; // 1 = partido de noche (cinemática): cielo oscuro y destellos en forma de estrella sobre los focos
uniform float natural; // 1 = video con imagen natural: poco contraste extra, sin tinte, viñeta y halo mínimos
uniform float skyDepth;  // desde acá es cielo
uniform int cielo;       // 1 = cielo de verdad: sol, nubes, luna y estrellas según la hora (partido y ciudad); 0 = degradé (menús)
uniform mat4 inverseProjectionViewMatrix;
uniform vec3 cameraPosition;
uniform vec3 solDir;
uniform vec3 solColor;
uniform float tarde;     // 1 = sol bajo, amanecer o atardecer
uniform float time;
uniform sampler2D map_aire;    // 3: efectos.frag, a un cuarto de resolución
uniform int aireOn;            // 1 = hay luz en el aire
uniform float horizonte; // ciudad: altura del horizonte en la pantalla, y bruma a lo lejos; negativo = no hay ciudad
uniform vec2 cameraClip;
uniform int ssaoOn;     // 0 = calidad sin SSAO: su blur no hace falta
uniform vec2 uvScale;   // resolución dinámica: la parte de los buffers que se dibujó (1,1 = entera)

out vec4 stdout;

// http://mouaif.wordpress.com/2009/01/05/photoshop-math-with-glsl-shaders/

#define GammaCorrection(color, gamma) pow(color, 1.0 / gamma)

// For all settings: 1.0 = 100% 0.5=50% 1.5 = 150%
vec3 ContrastSaturationBrightness(vec3 color, float brt, float con, float sat) {
  const vec3 LumCoeff = vec3(0.2125, 0.7154, 0.0721);
  // Increase or decrease these values to adjust r, g and b color channels seperately
  vec3 AvgLumin = vec3(0.5, 0.5, 0.5);
  vec3 brtColor = color * brt;
  vec3 intensity = vec3(dot(brtColor, LumCoeff));
  vec3 satColor = mix(intensity, brtColor, sat);
  vec3 conColor = mix(AvgLumin, satColor, con);

  return conColor;
}

vec3 AlternateContrast(vec3 color, float bias) {
  return color * (1.0f - bias) + (-cos(clamp(color, 0.0f, 1.0f) * 3.14159265f) * 0.5f + 0.5f) * bias;
}

vec3 Compress(vec3 color, float startThreshold, float endThreshold) {
  float range = endThreshold - startThreshold;
  float compressedRange = 1.0f - startThreshold;
  for (int c = 0; c < 3; c++) {
    if (color[c] > startThreshold) {
      color[c] = (color[c] - startThreshold) / range; // 0 to 1
      color[c] = pow(color[c], 0.5f);
      color[c] = startThreshold + color[c] * compressedRange;
    }
  }
  return color;
}


// FXAA (Timothy Lottes, NVIDIA): suaviza los bordes mirando el contraste de la imagen ya iluminada.
// Reemplaza al detector de bordes viejo (18 lecturas por píxel en ambient + 4 acá) y suaviza también líneas y camisetas.
float Luma(vec3 c) { return sqrt(dot(min(c, vec3(1.0)), vec3(0.299, 0.587, 0.114))); } // aprox. perceptual: la acumulación es lineal
// las 4 lecturas diagonales las hace main(): sirven también para el enfoque
vec3 FXAA(vec2 uv, vec3 rgbM, vec3 rgbNW, vec3 rgbNE, vec3 rgbSW, vec3 rgbSE, vec2 px) {
  float lumaNW = Luma(rgbNW);
  float lumaNE = Luma(rgbNE);
  float lumaSW = Luma(rgbSW);
  float lumaSE = Luma(rgbSE);
  float lumaM = Luma(rgbM);
  float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
  float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
  if (lumaMax - lumaMin < max(0.0312, lumaMax * 0.125)) return rgbM; // sin borde: la mayoría de los píxeles sale acá

  vec2 dir = vec2(-((lumaNW + lumaNE) - (lumaSW + lumaSE)), (lumaNW + lumaSW) - (lumaNE + lumaSE));
  float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * 0.25 * (1.0 / 8.0), 1.0 / 128.0);
  float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
  dir = clamp(dir * rcpDirMin, vec2(-8.0), vec2(8.0)) * px;

  vec3 rgbA = 0.5 * (textureLod(map_accumulation, uv + dir * (1.0 / 3.0 - 0.5), 0.0).rgb + textureLod(map_accumulation, uv + dir * (2.0 / 3.0 - 0.5), 0.0).rgb);
  vec3 rgbB = rgbA * 0.5 + 0.25 * (textureLod(map_accumulation, uv - dir * 0.5, 0.0).rgb + textureLod(map_accumulation, uv + dir * 0.5, 0.0).rgb);
  float lumaB = Luma(rgbB);
  return (lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB;
}

float Azar(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float Ruido(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(Azar(i), Azar(i + vec2(1, 0)), f.x), mix(Azar(i + vec2(0, 1)), Azar(i + vec2(1, 1)), f.x), f.y);
}

// el color del aire en esa dirección, sin nubes ni astros: también es el de la bruma
vec3 Aire(vec3 d) {
  float az = dot(normalize(d.xy + 0.0001), normalize(solDir.xy + 0.0001)) * 0.5 + 0.5;
  vec3 horiz = mix(vec3(0.60, 0.74, 0.91), mix(vec3(0.44, 0.36, 0.46), vec3(1.0, 0.50, 0.20), az * az), tarde);
  vec3 zenit = mix(vec3(0.10, 0.27, 0.72), vec3(0.10, 0.16, 0.40), tarde);
  horiz = mix(horiz, vec3(0.045, 0.06, 0.12), night);
  zenit = mix(zenit, vec3(0.004, 0.007, 0.022), night);
  return mix(zenit, horiz, exp(-max(d.z, 0.0) * 3.0));
}

vec3 Cielo(vec3 d) {
  vec3 c = Aire(d);
  float s = max(dot(d, solDir), 0.0), dia = 1.0 - night;
  if (d.z > 0.0) {
    if (night > 0.05) { // estrellas y luna
      vec3 p = d * 85.0, q = floor(p);
      float h = Azar(q.xy + q.z * 17.0);
      vec3 o = vec3(Azar(q.yz), Azar(q.zx + 3.0), Azar(q.xy + 5.0)) * 0.5 - 0.25;
      c += vec3(0.8, 0.88, 1.0) * step(0.965, h) * smoothstep(0.13, 0.03, length(fract(p) - 0.5 - o)) * (h - 0.955) * 22.0 * night * smoothstep(0.02, 0.25, d.z);
      vec3 luna = normalize(vec3(0.55, 0.6, 0.6));
      float m = dot(d, luna);
      c += vec3(0.85, 0.88, 0.95) * (smoothstep(0.99972, 0.99980, m) * (0.75 + 0.25 * Ruido(d.xy * 160.0)) + pow(max(m, 0.0), 700.0) * 0.12) * night;
    }
    vec2 p = d.xy / (d.z + 0.12) * 1.3 + vec2(time * 0.004, time * 0.002);
    float n = Ruido(p) * 0.5 + Ruido(p * 2.1 + 7.0) * 0.27 + Ruido(p * 4.3 + 3.0) * 0.15 + Ruido(p * 8.9) * 0.08;
    float nube = smoothstep(0.52, 0.78, n) * smoothstep(0.01, 0.16, d.z);
    vec3 alta = mix(vec3(0.95, 0.97, 1.0), vec3(1.0, 0.58, 0.40), tarde) * (0.82 + 0.35 * pow(s, 6.0)), baja = mix(vec3(0.62, 0.68, 0.78), vec3(0.38, 0.28, 0.38), tarde);
    vec3 color = mix(mix(alta, baja, smoothstep(0.62, 0.9, n)), vec3(0.018, 0.022, 0.038), night);
    c = mix(c, color, nube * 0.8);
    c += solColor * dia * (smoothstep(0.99965, 0.9998, s) * 3.0 * (1.0 - nube * 0.7)); // el disco
  }
  c += solColor * dia * (pow(s, 90.0) * 0.30 + pow(s, 9.0) * 0.10 * (0.4 + tarde)); // y su halo
  return c;
}

void main(void) {
  vec2 texCoord = gl_FragCoord.xy;
  texCoord.x -= contextX;
  texCoord.y -= contextY;
  texCoord.x /= contextWidth;
  texCoord.y /= contextHeight;

  vec2 px = 1.0 / vec2(textureSize(map_accumulation, 0)); // tamaño de texel real (con renderScale != 1 no es el de la ventana)
  vec2 uv = min(texCoord * uvScale, uvScale - px); // sin pasarse del borde de lo dibujado (lo de afuera es basura de otro cuadro)
  vec4 accum = texture2D(map_accumulation, uv);
  vec3 base = accum.rgb;

  vec3 rgbNW = texture(map_accumulation, uv + vec2(-0.5, -0.5) * px).rgb; // cada lectura entre 4 texeles ya promedia 2x2
  vec3 rgbNE = texture(map_accumulation, uv + vec2( 0.5, -0.5) * px).rgb;
  vec3 rgbSW = texture(map_accumulation, uv + vec2(-0.5,  0.5) * px).rgb;
  vec3 rgbSE = texture(map_accumulation, uv + vec2( 0.5,  0.5) * px).rgb;
  vec3 blur = 0.25 * (rgbNW + rgbNE + rgbSW + rgbSE);
  if (contextWidth * px.x / uvScale.x < 0.9) {
    // supersampling (Ultra 4K): cada píxel de pantalla junta varios del 3D; el promedio ya deja los bordes limpios, sin FXAA ni enfoque
    base = blur;
  } else {
    base = FXAA(uv, base, rgbNW, rgbNE, rgbSW, rgbSE, px);
    // enfoque (máscara de desenfoque): devuelve la nitidez que se come el FXAA. El desenfoque es el 3x3 que dan las 4 diagonales
    // (antes 4 lecturas más en cruz); 0.8 en vez de 0.5 porque este núcleo incluye el centro
    base = max(base + (accum.rgb - blur) * 0.8, vec3(0.0));
  }


  // SSAO blur

  // promedio 4x4 (el tamaño del ruido del SSAO) con 4 lecturas: la textura es lineal y cada lectura entre 4 texeles ya promedia 2x2
  vec2 texelSize = 1.0f / vec2(textureSize(map_modifier, 0));
  float SSAO = 1.0f;
  if (ssaoOn != 0) SSAO = 0.25f * (texture(map_modifier, uv + vec2(-1.5f, -1.5f) * texelSize).g +
                        texture(map_modifier, uv + vec2( 0.5f, -1.5f) * texelSize).g +
                        texture(map_modifier, uv + vec2(-1.5f,  0.5f) * texelSize).g +
                        texture(map_modifier, uv + vec2( 0.5f,  0.5f) * texelSize).g);
  //SSAO = clamp(SSAO * 3.0f - 2.0f, 0.0f, 1.0f);

  //vec3 fragColor = vec3(SSAO);
  vec3 fragColor = base * SSAO;


  float depth = texture2D(map_depth, uv).x;

  // ManagerCreadores: cielo celeste en degradé (antes era un gris blanco parejo).
  // Colores lineales: la salida pasa a sRGB sola (GL_FRAMEBUFFER_SRGB).
  vec3 horizonColor = mix(vec3(0.60, 0.74, 0.91), vec3(0.045, 0.06, 0.12), night);
  vec3 zenithColor = mix(vec3(0.10, 0.27, 0.72), vec3(0.004, 0.007, 0.022), night);

  // sin niebla ni brillo difuso alrededor de lo claro: la imagen queda nítida

  if (cielo != 0) {
    vec4 w = inverseProjectionViewMatrix * vec4(texCoord * 2.0 - 1.0, 1.0, 1.0);
    vec3 dir = normalize(w.xyz / w.w - cameraPosition);
    if (depth > skyDepth) fragColor = Cielo(dir) + base; // base: las lámparas encendidas que se recortan contra el cielo
    else if (horizonte > -0.5) fragColor = mix(fragColor, Aire(normalize(vec3(dir.xy, 0.02))), smoothstep(90.0, 440.0, cameraClip.y / (depth - cameraClip.x)) * 0.96); // bruma: tapa el borde de lo cargado
  } else if (horizonte > -0.5) {
    if (depth > skyDepth) fragColor = mix(horizonColor, zenithColor, smoothstep(horizonte, horizonte + 0.9, texCoord.y)); // editor de aspecto, en la ciudad
  } else if (depth > skyDepth) fragColor = mix(horizonColor, zenithColor, smoothstep(0.35f, 1.0f, texCoord.y)); // cielo

  if (aireOn != 0) {
    vec2 q = vec2(1.0) / vec2(textureSize(map_aire, 0));
    fragColor += 0.25 * (texture(map_aire, texCoord + vec2(q.x, q.y)).rgb + texture(map_aire, texCoord + vec2(-q.x, q.y)).rgb + texture(map_aire, texCoord + vec2(q.x, -q.y)).rgb + texture(map_aire, texCoord - q).rgb);
  }

  float brightness = 1.0f;
  float contrastBias = mix(0.35f, 0.1f, natural); // 0 == normal .. 1 == 'fake hdri'
  float saturation = mix(1.12f, 1.0f, natural) * mix(0.4f + SSAO * 0.6f, 0.75f + SSAO * 0.25f, natural); // SSAO shadows are less saturated

  // now happens automagically because of glEnable(GL_FRAMEBUFFER_SRGB)
/*
  fragColor.r = GammaCorrection(fragColor.r, gamma);
  fragColor.g = GammaCorrection(fragColor.g, gamma);
  fragColor.b = GammaCorrection(fragColor.b, gamma);
*/

  fragColor = ContrastSaturationBrightness(fragColor, brightness, 1.0f, saturation);
  fragColor = AlternateContrast(fragColor, contrastBias);
  fragColor *= mix(mix(vec3(1.03f, 1.0f, 0.95f), vec3(0.97f, 1.0f, 1.04f), night), vec3(1.0f), natural); // un toque cálido, de tarde de sol
  fragColor = clamp(fragColor, 0.0, 1.0);

  //gl_FragColor = vec4(fragColor, 0);
  //fragColor = vec3(0, 0.5, 1.0);
  stdout = vec4(fragColor, 0);
}
