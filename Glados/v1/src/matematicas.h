#pragma once
// Matemáticas mínimas para el motor: vectores 3D y matrices 4x4 en orden de columna.
#include <cmath>

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float longitud(Vec3 a) { return std::sqrt(dot(a, a)); }
inline Vec3 normalizar(Vec3 a) {
    float l = longitud(a);
    return l > 1e-8f ? a * (1.0f / l) : Vec3{0, 0, 0};
}

struct Mat4 {
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
};

inline Mat4 multiplicar(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int c = 0; c < 4; c++) {
        for (int fila = 0; fila < 4; fila++) {
            float s = 0;
            for (int k = 0; k < 4; k++) s += a.m[k * 4 + fila] * b.m[c * 4 + k];
            r.m[c * 4 + fila] = s;
        }
    }
    return r;
}

inline Mat4 traslacion(float x, float y, float z) {
    Mat4 r;
    r.m[12] = x; r.m[13] = y; r.m[14] = z;
    return r;
}

inline Mat4 escala(float x, float y, float z) {
    Mat4 r;
    r.m[0] = x; r.m[5] = y; r.m[10] = z;
    return r;
}

inline Mat4 rotacionX(float a) {
    Mat4 r;
    float c = std::cos(a), s = std::sin(a);
    r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c;
    return r;
}

inline Mat4 rotacionY(float a) {
    Mat4 r;
    float c = std::cos(a), s = std::sin(a);
    r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c;
    return r;
}

inline Mat4 perspectiva(float fovyRad, float aspecto, float cerca, float lejos) {
    Mat4 r;
    float f = 1.0f / std::tan(fovyRad * 0.5f);
    for (int i = 0; i < 16; i++) r.m[i] = 0;
    r.m[0] = f / aspecto;
    r.m[5] = f;
    r.m[10] = (lejos + cerca) / (cerca - lejos);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * lejos * cerca) / (cerca - lejos);
    return r;
}

inline Mat4 mirarA(Vec3 ojo, Vec3 objetivo, Vec3 arriba) {
    Vec3 f = normalizar(objetivo - ojo);
    Vec3 s = normalizar(cross(f, arriba));
    Vec3 u = cross(s, f);
    Mat4 r;
    r.m[0] = s.x;  r.m[1] = u.x;  r.m[2] = -f.x; r.m[3] = 0;
    r.m[4] = s.y;  r.m[5] = u.y;  r.m[6] = -f.y; r.m[7] = 0;
    r.m[8] = s.z;  r.m[9] = u.z;  r.m[10] = -f.z; r.m[11] = 0;
    r.m[12] = -dot(s, ojo); r.m[13] = -dot(u, ojo); r.m[14] = dot(f, ojo); r.m[15] = 1;
    return r;
}
