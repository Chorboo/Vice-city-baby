// ClosestHit: sólo extrae los atributos geométricos del impacto y los deja en
// el payload. El sombreado (luces, sombras, texturas) se hace en raygen.
#version 460
#extension GL_EXT_ray_tracing : require
#extension GL_GOOGLE_include_directive : require

#include "rt_common.glsl"

layout(set = 0, binding = 4, std430) readonly buffer InstanceBlock { GpuInstance instances[]; };
layout(set = 0, binding = 7, std430) readonly buffer PositionBlock { vec4 positions[]; };
layout(set = 0, binding = 8, std430) readonly buffer NormalBlock   { vec4 normals[];   };
layout(set = 0, binding = 9, std430) readonly buffer UvBlock       { vec2 uvs[];       };
layout(set = 0, binding = 10, std430) readonly buffer IndexBlock   { uint indices[];   };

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
hitAttributeEXT vec2 hitAttribs;

void main() {
    const GpuInstance inst = instances[gl_InstanceCustomIndexEXT];
    const uint base = inst.idxOffset + uint(gl_PrimitiveID) * 3u;
    const uint i0 = indices[base + 0u];
    const uint i1 = indices[base + 1u];
    const uint i2 = indices[base + 2u];

    // hitAttribs = coordenadas baricéntricas (u, v) de los vértices 1 y 2.
    const vec3 bary = vec3(1.0 - hitAttribs.x - hitAttribs.y, hitAttribs.x, hitAttribs.y);

    const vec3 p0 = positions[inst.posOffset + i0].xyz;
    const vec3 p1 = positions[inst.posOffset + i1].xyz;
    const vec3 p2 = positions[inst.posOffset + i2].xyz;
    const vec3 n0 = normals[inst.nrmOffset + i0].xyz;
    const vec3 n1 = normals[inst.nrmOffset + i1].xyz;
    const vec3 n2 = normals[inst.nrmOffset + i2].xyz;
    const vec2 uv0 = uvs[inst.uvOffset + i0];
    const vec2 uv1 = uvs[inst.uvOffset + i1];
    const vec2 uv2 = uvs[inst.uvOffset + i2];

    const vec3 posObj = p0 * bary.x + p1 * bary.y + p2 * bary.z;
    const vec3 nrmObj = n0 * bary.x + n1 * bary.y + n2 * bary.z;

    const mat4 world = mat4(inst.w0, inst.w1, inst.w2, inst.w3);
    const mat3 W = mat3(world);

    const vec3 worldP0 = (world * vec4(p0, 1.0)).xyz;
    const vec3 worldP1 = (world * vec4(p1, 1.0)).xyz;
    const vec3 worldP2 = (world * vec4(p2, 1.0)).xyz;

    // Normal geometrica de cara (para orientar y para el offset de origen).
    vec3 geoN = cross(worldP1 - worldP0, worldP2 - worldP0);
    float geoLen = length(geoN);
    geoN = geoLen > 1e-12 ? geoN / geoLen : vec3(0.0, 1.0, 0.0);

    // Normal de shading transformada con la inversa traspuesta (cofactores de
    // W): exacta aunque la matriz mundo tenga escala no uniforme.
    const vec3 c0 = cross(W[1], W[2]);
    const vec3 c1 = cross(W[2], W[0]);
    const vec3 c2 = cross(W[0], W[1]);
    vec3 nWorld = c0 * nrmObj.x + c1 * nrmObj.y + c2 * nrmObj.z;
    float nLen = length(nWorld);
    nWorld = nLen > 1e-12 ? nWorld / nLen : geoN;

    primary.worldPos = (world * vec4(posObj, 1.0)).xyz;
    primary.hitT = gl_HitTEXT;
    primary.normal = nWorld;
    primary.geoNormal = geoN;
    primary.uv = uv0 * bary.x + uv1 * bary.y + uv2 * bary.z;
    primary.materialIndex = inst.matIndex;
}
