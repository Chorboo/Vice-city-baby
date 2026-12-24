// Miss del rayo de sombra (location 1): si no hay impacto, la luz es visible.
#version 460
#extension GL_EXT_ray_tracing : require

struct ShadowPayload { float visibility; };

layout(location = 1) rayPayloadInEXT ShadowPayload shadow;

void main() {
    shadow.visibility = 1.0;
}
