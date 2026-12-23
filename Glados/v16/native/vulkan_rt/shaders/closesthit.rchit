#version 460
#extension GL_EXT_ray_tracing : require

layout(location = 0) rayPayloadInEXT vec4 payload;
hitAttributeEXT vec2 barycentrics;

void main() {
  const vec3 base = vec3(0.15, 0.62, 0.95);
  const vec3 normal = normalize(vec3(0.0, 0.0, 1.0));
  const vec3 light = normalize(vec3(-0.4, 0.7, 0.5));
  const float diffuse = max(dot(normal, light), 0.0);
  payload = vec4(base * (0.12 + 0.88 * diffuse), 1.0);
}
