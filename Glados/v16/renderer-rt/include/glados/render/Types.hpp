// Tipos públicos del renderizador. Este header NO incluye Vulkan ni ningún
// tipo de backend: es el contrato que ve el resto del motor.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace glados::render {

struct Vec2 { float x = 0.0f, y = 0.0f; };
struct Vec3 { float x = 0.0f, y = 0.0f, z = 0.0f; };
struct Vec4 { float x = 0.0f, y = 0.0f, z = 0.0f, w = 0.0f; };

// Matriz 4x4 en orden column-major (m[col * 4 + row]), igual que GLSL y que
// THREE.Matrix4.elements. Se usa la convención de cámara/vista de Three.js:
//   - Sistema diestro, cámara mirando por -Z.
//   - Proyección en espacio de clip OpenGL: x,y en [-1,1], z en [-1,1].
// El backend adapta internamente la profundidad al rasterizado de Vulkan.
struct alignas(16) Mat4 {
    float m[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
};

inline Mat4 matIdentity() { return Mat4{}; }

inline Mat4 matMul(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + row] * b.m[col * 4 + k];
            r.m[col * 4 + row] = s;
        }
    }
    return r;
}

inline Vec4 matMulVec4(const Mat4& a, const Vec4& v) {
    return {
        a.m[0] * v.x + a.m[4] * v.y + a.m[8]  * v.z + a.m[12] * v.w,
        a.m[1] * v.x + a.m[5] * v.y + a.m[9]  * v.z + a.m[13] * v.w,
        a.m[2] * v.x + a.m[6] * v.y + a.m[10] * v.z + a.m[14] * v.w,
        a.m[3] * v.x + a.m[7] * v.y + a.m[11] * v.z + a.m[15] * v.w
    };
}

// Inversa general 4x4 (cofactores). Se usa sólo en CPU (cámara/denoiser).
inline Mat4 matInverse(const Mat4& in) {
    const float* a = in.m;
    float inv[16];

    inv[0] = a[5]  * a[10] * a[15] - a[5]  * a[11] * a[14] - a[9]  * a[6]  * a[15]
           + a[9]  * a[7]  * a[14] + a[13] * a[6]  * a[11] - a[13] * a[7]  * a[10];
    inv[4] = -a[4] * a[10] * a[15] + a[4]  * a[11] * a[14] + a[8]  * a[6]  * a[15]
           - a[8]  * a[7]  * a[14] - a[12] * a[6]  * a[11] + a[12] * a[7]  * a[10];
    inv[8] = a[4]  * a[9]  * a[15] - a[4]  * a[11] * a[13] - a[8]  * a[5]  * a[15]
           + a[8]  * a[7]  * a[13] + a[12] * a[5]  * a[11] - a[12] * a[7]  * a[9];
    inv[12] = -a[4] * a[9]  * a[14] + a[4] * a[10] * a[13] + a[8]  * a[5] * a[14]
            - a[8]  * a[6]  * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];

    inv[1] = -a[1] * a[10] * a[15] + a[1]  * a[11] * a[14] + a[9]  * a[2]  * a[15]
           - a[9]  * a[3]  * a[14] - a[13] * a[2]  * a[11] + a[13] * a[3]  * a[10];
    inv[5] = a[0]  * a[10] * a[15] - a[0]  * a[11] * a[14] - a[8]  * a[2]  * a[15]
           + a[8]  * a[3]  * a[14] + a[12] * a[2]  * a[11] - a[12] * a[3]  * a[10];
    inv[9] = -a[0] * a[9]  * a[15] + a[0]  * a[11] * a[13] + a[8]  * a[1]  * a[15]
           - a[8]  * a[3]  * a[13] - a[12] * a[1]  * a[11] + a[12] * a[3]  * a[9];
    inv[13] = a[0] * a[9]  * a[14] - a[0]  * a[10] * a[13] - a[8]  * a[1] * a[14]
            + a[8]  * a[2]  * a[13] + a[12] * a[1]  * a[10] - a[12] * a[2] * a[9];

    inv[2] = a[1]  * a[6] * a[15] - a[1]  * a[7] * a[14] - a[5]  * a[2] * a[15]
           + a[5]  * a[3] * a[14] + a[13] * a[2] * a[7]  - a[13] * a[3] * a[6];
    inv[6] = -a[0] * a[6] * a[15] + a[0]  * a[7] * a[14] + a[4]  * a[2] * a[15]
           - a[4]  * a[3] * a[14] - a[12] * a[2] * a[7]  + a[12] * a[3] * a[6];
    inv[10] = a[0] * a[5] * a[15] - a[0]  * a[7] * a[13] - a[4]  * a[1] * a[15]
            + a[4]  * a[3] * a[13] + a[12] * a[1] * a[7]  - a[12] * a[3] * a[5];
    inv[14] = -a[0] * a[5] * a[14] + a[0] * a[6] * a[13] + a[4]  * a[1] * a[14]
            - a[4]  * a[2] * a[13] - a[12] * a[1] * a[6]  + a[12] * a[2] * a[5];

    inv[3] = -a[1] * a[6] * a[11] + a[1]  * a[7] * a[10] + a[5]  * a[2] * a[11]
           - a[5]  * a[3] * a[10] - a[9]  * a[2] * a[7]  + a[9]  * a[3] * a[6];
    inv[7] = a[0]  * a[6] * a[11] - a[0]  * a[7] * a[10] - a[4]  * a[2] * a[11]
           + a[4]  * a[3] * a[10] + a[8]  * a[2] * a[7]  - a[8]  * a[3] * a[6];
    inv[11] = -a[0] * a[5] * a[11] + a[0] * a[7] * a[9]  + a[4]  * a[1] * a[11]
            - a[4]  * a[3] * a[9]  - a[8]  * a[1] * a[7]  + a[8]  * a[3] * a[5];
    inv[15] = a[0] * a[5] * a[10] - a[0]  * a[6] * a[9]  - a[4]  * a[1] * a[10]
            + a[4]  * a[2] * a[9]  + a[8]  * a[1] * a[6]  - a[8]  * a[2] * a[5];

    float det = a[0] * inv[0] + a[1] * inv[4] + a[2] * inv[8] + a[3] * inv[12];
    Mat4 r{};
    if (std::fabs(det) < 1e-20f) return r; // identidad si es singular
    det = 1.0f / det;
    for (int i = 0; i < 16; ++i) r.m[i] = inv[i] * det;
    return r;
}

inline Mat4 matTranslation(const Vec3& t) {
    Mat4 r{};
    r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
    return r;
}

inline Mat4 matScale(const Vec3& s) {
    Mat4 r{};
    r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z;
    return r;
}

// Rotación Euler en radianes, orden XYZ (R = Rx * Ry * Rz).
inline Mat4 matRotationEulerXYZ(const Vec3& e) {
    const float cx = std::cos(e.x), sx = std::sin(e.x);
    const float cy = std::cos(e.y), sy = std::sin(e.y);
    const float cz = std::cos(e.z), sz = std::sin(e.z);

    Mat4 rx{}, ry{}, rz{};
    rx.m[5] = cx;  rx.m[6] = sx;  rx.m[9] = -sx; rx.m[10] = cx;
    ry.m[0] = cy;  ry.m[2] = -sy; ry.m[8] = sy;  ry.m[10] = cy;
    rz.m[0] = cz;  rz.m[1] = sz;  rz.m[4] = -sz; rz.m[5] = cz;
    return matMul(matMul(rx, ry), rz);
}

inline Mat4 matTRS(const Vec3& pos, const Vec3& eulerRads, const Vec3& scale) {
    return matMul(matTranslation(pos), matMul(matRotationEulerXYZ(eulerRads), matScale(scale)));
}

// Vista mirando de eye a target con up (sistema diestro, -Z hacia delante).
inline Mat4 matLookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
    auto sub = [](Vec3 a, Vec3 b) { return Vec3{a.x - b.x, a.y - b.y, a.z - b.z}; };
    auto cross = [](Vec3 a, Vec3 b) { return Vec3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; };
    auto dot = [](Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
    auto norm = [&](Vec3 v) { float l = std::sqrt(dot(v, v)); return l > 1e-20f ? Vec3{v.x / l, v.y / l, v.z / l} : Vec3{0, 0, -1}; };

    const Vec3 f = norm(sub(target, eye));
    const Vec3 s = norm(cross(f, up));
    const Vec3 u = cross(s, f);

    Mat4 r{};
    r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;  r.m[12] = -dot(s, eye);
    r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;  r.m[13] = -dot(u, eye);
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z; r.m[14] = dot(f, eye);
    return r;
}

// Proyección perspectiva con profundidad OpenGL [-1,1] (compatible con Three.js).
inline Mat4 matPerspectiveGL(float fovYRadians, float aspect, float nearZ, float farZ) {
    const float f = 1.0f / std::tan(fovYRadians * 0.5f);
    Mat4 r{};
    std::memset(r.m, 0, sizeof(r.m));
    r.m[0]  = f / aspect;
    r.m[5]  = f;
    r.m[10] = (farZ + nearZ) / (nearZ - farZ);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * farZ * nearZ) / (nearZ - farZ);
    return r;
}

// Handles opacos. 0 = inválido. El backend los interpreta como índice+1.
template <typename Tag>
struct Handle {
    uint32_t id = 0;
    bool valid() const { return id != 0; }
    bool operator==(const Handle& o) const { return id == o.id; }
    bool operator!=(const Handle& o) const { return id != o.id; }
};
struct MeshTag {}; struct TextureTag {}; struct MaterialTag {};
using MeshHandle = Handle<MeshTag>;
using TextureHandle = Handle<TextureTag>;
using MaterialHandle = Handle<MaterialTag>;

} // namespace glados::render
