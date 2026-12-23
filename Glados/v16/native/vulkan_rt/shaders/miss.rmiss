#version 460
#extension GL_EXT_ray_tracing : require

struct Hit {vec4 colorT; vec4 normalR;};
layout(location = 0) rayPayloadInEXT Hit payload;

void main() {
  vec3 sky = mix(vec3(0.015, 0.02, 0.04), vec3(0.10, 0.16, 0.30),
                 0.5 + 0.5 * gl_WorldRayDirectionEXT.y);
  payload.colorT = vec4(sky, -1.0);
  payload.normalR = vec4(0.);
}
