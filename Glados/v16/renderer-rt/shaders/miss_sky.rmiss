// Miss del rayo primario: escribe el cielo en el mismo payload que usaría el
// ClosestHit. El HitPayload debe coincidir con el de raygen.rgen.
#version 460
#extension GL_EXT_ray_tracing : require
#extension GL_GOOGLE_include_directive : require

#include "rt_common.glsl"

layout(set = 0, binding = 3, std430) readonly buffer FrameBlock { FrameUniforms u; };
struct HitPayload {
    vec3 worldPos;
    float hitT;
    vec3 normal;
    float pad0;
    vec3 geoNormal;
    float pad1;
    vec2 uv;
    uint materialIndex;
    uint pad2;
};

layout(location = 0) rayPayloadInEXT HitPayload primary;

void main() {
    // El color del cielo se calcula en raygen con la dirección del rayo;
    // aquí sólo marcamos "sin impacto" (hitT < 0).
    primary.hitT = -1.0;
    primary.materialIndex = 0u;
}
