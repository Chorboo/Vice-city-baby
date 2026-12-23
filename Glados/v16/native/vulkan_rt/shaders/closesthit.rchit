#version 460
#extension GL_EXT_ray_tracing : require

layout(location = 0) rayPayloadInEXT vec4 payload;
hitAttributeEXT vec2 barycentrics;
layout(set=0,binding=3,std430) readonly buffer Faces { vec4 faces[]; };

void main() {
  vec4 face=faces[gl_InstanceCustomIndexEXT+gl_PrimitiveID];
  vec3 base=pow(unpackUnorm4x8(floatBitsToUint(face.w)).bgr,vec3(2.2));
  vec3 normal=normalize(transpose(mat3(gl_WorldToObjectEXT))*face.xyz);
  normal=faceforward(normal,gl_WorldRayDirectionEXT,normal);
  const vec3 light = normalize(vec3(-0.4, 0.7, 0.5));
  const float diffuse = max(dot(normal, light), 0.0);
  payload = vec4(base * (0.20 + 0.80 * diffuse), gl_HitTEXT);
}
