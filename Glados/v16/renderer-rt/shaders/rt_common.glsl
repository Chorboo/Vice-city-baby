// Estructuras y utilidades compartidas por todos los shaders de ray tracing.
// El layout de estas estructuras está replicado byte a byte en C++
// (src/rt/GpuTypes.hpp). NO reordenar campos sin actualizar ambos lados.
#ifndef RT_COMMON_GLSL
#define RT_COMMON_GLSL

#extension GL_EXT_nonuniform_qualifier : enable

struct FrameUniforms {
    mat4 view;             // mundo -> vista (OpenGL)
    mat4 proj;             // vista -> clip (OpenGL, z [-1,1])
    mat4 invView;
    mat4 invProj;
    mat4 prevView;         // frame anterior SIN jitter (para reproyección)
    mat4 prevProj;
    vec4 cameraPos;        // xyz = posición cámara, w = reservado
    vec4 resolution;       // x = ancho, y = alto, z = 1/ancho, w = 1/alto (resolución de render)
    vec4 jitter;           // xy = jitter en NDC, z = índice TAA, w = historial válido (0/1)
    vec4 prevCameraPos;    // xyz = cámara del frame anterior
    vec4 sunDirIntensity;  // xyz = dirección HACIA el sol, w = intensidad
    vec4 sunColor;         // rgb = color del sol
    vec4 skyZenith;        // rgb = cénit, w = exposición
    vec4 skyHorizon;       // rgb = horizonte, w = intensidad ambiente
    vec4 groundColor;      // rgb = suelo/rebote, w = densidad de niebla
    vec4 lightCounts;      // x = nº luces en el buffer, y = reservado, z = reservado, w = semilla
    vec4 clipParams;       // x = near, y = far
    vec4 misc;             // x = 1 si el composite debe codificar sRGB a mano
};

// Instancia enviada al shader. 96 bytes (16-align).
struct GpuInstance {
    vec4 w0; // columna 0 de la matriz mundo (objeto -> mundo)
    vec4 w1; // columna 1
    vec4 w2; // columna 2
    vec4 w3; // columna 3 (traslación)
    uint posOffset;   // índice en el array global de posiciones (vec4)
    uint nrmOffset;   // índice en el array global de normales (vec4)
    uint uvOffset;    // índice en el array global de UVs (vec2)
    uint matIndex;    // índice de material
    uint idxOffset;   // índice en el array global de índices (uint)
    uint indexCount;
    uint flags;
    uint pad;
};

// Material. 48 bytes. params.w guarda el índice de textura como float (-1 = sin textura).
struct GpuMaterial {
    vec4 baseColor; // rgb = albedo (lineal), a = opacidad
    vec4 emission;  // rgb = emisión, a = intensidad emisiva
    vec4 params;    // x = roughness, y = metallic, z = alphaCutoff, w = albedoTex
};

// Luz. 64 bytes. positionType.w: 0 = direccional, 1 = punto, 2 = foco.
struct GpuLight {
    vec4 positionType;   // xyz = posición (point/spot)
    vec4 directionRange; // xyz = dirección de emisión (dir/spot), w = rango
    vec4 colorIntensity; // rgb = color, w = intensidad
    vec4 spotParams;     // x = cos(ángulo interno), y = cos(ángulo externo), z = radio, w = reservado
};

// Cielo procedural barato: gradiente cénit/horizonte + halo solar. Se usa tanto
// para rayos primarios que escapan como para el ambiente difuso/especular.
vec3 skyColor(in FrameUniforms u, vec3 dir) {
    float h = clamp(dir.y, -1.0, 1.0);
    vec3 col = (h >= 0.0)
        ? mix(u.skyHorizon.rgb, u.skyZenith.rgb, pow(h, 0.6))
        : mix(u.skyHorizon.rgb, u.groundColor.rgb, clamp(-h * 2.0, 0.0, 1.0));
    vec3 sunDir = normalize(u.sunDirIntensity.xyz);
    float s = max(dot(dir, sunDir), 0.0);
    // Disco solar + halo. El disco tiene un pico alto pero acotado.
    col += u.sunColor.rgb * (pow(s, 600.0) * 18.0 + pow(s, 24.0) * 0.35) * u.sunDirIntensity.w;
    return col;
}

uint hashUint(uint x) {
    x ^= x >> 16u; x *= 0x7feb352du;
    x ^= x >> 15u; x *= 0x846ca68bu;
    x ^= x >> 16u;
    return x;
}

// RNG PCG barato y determinista por píxel+frame.
float rand01(inout uint state) {
    state = state * 747796405u + 2891336453u;
    uint w = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    w = (w >> 22u) ^ w;
    return float(w) * (1.0 / 4294967296.0);
}

#endif // RT_COMMON_GLSL
