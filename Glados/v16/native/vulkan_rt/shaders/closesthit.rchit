#version 460
#extension GL_EXT_ray_tracing : require

struct Hit {vec4 colorT; vec4 normalR;};
layout(location = 0) rayPayloadInEXT Hit payload;
hitAttributeEXT vec2 barycentrics;
struct Face {vec3 normal; uint color;};
layout(set=0,binding=3,std430) readonly buffer Faces { Face faces[]; };

void main() {
  Face face=faces[gl_InstanceCustomIndexEXT+gl_PrimitiveID];
  vec4 material=unpackUnorm4x8(face.color);
  vec3 base=pow(material.bgr,vec3(2.2));
  vec3 normal=normalize(transpose(mat3(gl_WorldToObjectEXT))*face.normal);
  normal=faceforward(normal,gl_WorldRayDirectionEXT,normal);
  const vec3 light = normalize(vec3(-0.4, 0.7, 0.5));
  const float diffuse = max(dot(normal, light), 0.0);
  payload.colorT = vec4(base * (0.20 + 0.80 * diffuse), gl_HitTEXT);
  payload.normalR = vec4(normal,material.a);
}
