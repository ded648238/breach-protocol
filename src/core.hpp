#pragma once
#include "raylib.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace bp {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDeg2Rad = kPi / 180.0f;
constexpr float kRad2Deg = 180.0f / kPi;
constexpr int kMaxPlayers = 10;
constexpr int kTeamSize = 5;
constexpr float kPlayerRadius = 0.36f;
constexpr float kEyeStand = 1.64f;
constexpr float kEyeCrouch = 1.12f;

// ---------------------------------------------------------------------------
// Math helpers
// ---------------------------------------------------------------------------
inline Vector2 V2(float x, float z) { return Vector2{ x, z }; }
inline Vector3 V3(float x, float y, float z) { return Vector3{ x, y, z }; }
inline Vector2 operator+(Vector2 a, Vector2 b) { return { a.x + b.x, a.y + b.y }; }
inline Vector2 operator-(Vector2 a, Vector2 b) { return { a.x - b.x, a.y - b.y }; }
inline Vector2 operator*(Vector2 a, float s) { return { a.x * s, a.y * s }; }
inline Vector2 operator*(float s, Vector2 a) { return { a.x * s, a.y * s }; }
inline Vector2 operator/(Vector2 a, float s) { return { a.x / s, a.y / s }; }
inline Vector3 operator+(Vector3 a, Vector3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vector3 operator-(Vector3 a, Vector3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline Vector3 operator*(Vector3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
inline Vector3 operator*(float s, Vector3 a) { return { a.x * s, a.y * s, a.z * s }; }
inline Vector3 operator-(Vector3 a) { return { -a.x, -a.y, -a.z }; }

inline float Clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float Lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float Len2(Vector2 v) { return std::sqrt(v.x * v.x + v.y * v.y); }
inline float Dist2D(Vector2 a, Vector2 b) { return Len2(a - b); }
inline float DistSq2D(Vector2 a, Vector2 b) { float dx = a.x - b.x, dz = a.y - b.y; return dx * dx + dz * dz; }
inline Vector2 Norm2D(Vector2 v) { float l = Len2(v); return l > 1e-6f ? v / l : Vector2{ 0, 0 }; }
inline Vector3 Norm3D(Vector3 v) { float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return l > 1e-6f ? v * (1.0f / l) : Vector3{ 0, 0, 0 }; }
inline float Len3D(Vector3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
inline float Dot2(Vector2 a, Vector2 b) { return a.x * b.x + a.y * b.y; }
inline float Dot3(Vector3 a, Vector3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vector3 Cross3(Vector3 a, Vector3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline float Clamp01(float v) { return Clampf(v, 0.0f, 1.0f); }
inline float SmoothStep(float t) { t = Clamp01(t); return t * t * (3.0f - 2.0f * t); }
inline float EaseOut(float t) { t = Clamp01(t); return 1.0f - (1.0f - t) * (1.0f - t); }

// yaw=0 faces -Z, positive yaw turns right (+X).
inline Vector2 YawForward(float yawDeg) {
    float r = yawDeg * kDeg2Rad;
    return { std::sin(r), -std::cos(r) };
}
inline Vector2 YawRight(float yawDeg) {
    float r = yawDeg * kDeg2Rad;
    return { std::cos(r), std::sin(r) };
}
inline float YawFromDir(Vector2 dir) { return std::atan2(dir.x, -dir.y) * kRad2Deg; }
inline float YawFromTo(Vector2 from, Vector2 to) { return YawFromDir(to - from); }

inline Vector3 DirFromYawPitch(float yawDeg, float pitchDeg) {
    float y = yawDeg * kDeg2Rad, p = pitchDeg * kDeg2Rad;
    float cp = std::cos(p);
    return { std::sin(y) * cp, std::sin(p), -std::cos(y) * cp };
}
inline void YawPitchFromDir(Vector3 d, float& yawDeg, float& pitchDeg) {
    d = Norm3D(d);
    yawDeg = std::atan2(d.x, -d.z) * kRad2Deg;
    pitchDeg = std::asin(Clampf(d.y, -1.0f, 1.0f)) * kRad2Deg;
}

inline float WrapAngle(float a) {
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}
inline float MoveTowardAngle(float cur, float target, float maxDelta) {
    float d = WrapAngle(target - cur);
    if (std::fabs(d) <= maxDelta) return target;
    return cur + (d > 0 ? maxDelta : -maxDelta);
}

inline Color Col(int r, int g, int b, int a = 255) { return Color{ (unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a }; }
inline Color WithAlpha(Color c, float alpha) { c.a = (unsigned char)Clampf(alpha * 255.0f, 0, 255); return c; }
inline Color MulColor(Color c, float k) { return Col((int)Clampf(c.r * k, 0, 255), (int)Clampf(c.g * k, 0, 255), (int)Clampf(c.b * k, 0, 255), c.a); }
inline Color LerpColor(Color a, Color b, float t) {
    t = Clamp01(t);
    return Col((int)Lerpf(a.r, b.r, t), (int)Lerpf(a.g, b.g, t), (int)Lerpf(a.b, b.b, t), (int)Lerpf(a.a, b.a, t));
}

// ---------------------------------------------------------------------------
// Deterministic RNG
// ---------------------------------------------------------------------------
void SeedRng(uint32_t seed);
uint32_t NextU32();
inline float Rand01() { return (NextU32() >> 8) * (1.0f / 16777216.0f); }
inline float RandRange(float a, float b) { return a + (b - a) * Rand01(); }
inline int RandInt(int n) { return n <= 1 ? 0 : (int)(NextU32() % (uint32_t)n); }
inline float RandSign() { return (NextU32() & 1) ? 1.0f : -1.0f; }
inline float RandGauss() { return (Rand01() + Rand01() + Rand01() + Rand01() - 2.0f) * 1.732f; }

// ---------------------------------------------------------------------------
// Weapons
// ---------------------------------------------------------------------------
enum WeaponId {
    WPN_NONE = -1,
    WPN_KNIFE = 0,
    WPN_P9,
    WPN_MAGNUM,
    WPN_SMG,
    WPN_AK,
    WPN_M4,
    WPN_SHOTGUN,
    WPN_SNIPER,
    WPN_HE,
    WPN_FLASH,
    WPN_SMOKE,
    WPN_COUNT
};

enum WeaponClass { WCLS_KNIFE = 0, WCLS_PISTOL, WCLS_SMG, WCLS_RIFLE, WCLS_SHOTGUN, WCLS_SNIPER, WCLS_GRENADE };

enum Side { SIDE_ATTACK = 0, SIDE_DEFEND = 1 };
constexpr int kSideFlagAttack = 1;
constexpr int kSideFlagDefend = 2;

struct WeaponDef {
    const char* name;
    const char* shortName;
    WeaponClass cls;
    int price;
    float damage;
    float rpm;
    int magSize;
    int reserve;
    float reloadTime;
    float spreadBase;
    float spreadMove;
    float spreadAir;
    float recoilUp;
    float recoilSide;
    float equipTime;
    float armorPen;
    float headMult;
    float legMult;
    float falloffStart;
    float falloffEnd;
    float falloffMin;
    float moveMul;
    int killAward;
    int pellets;
    bool automatic;
    int sideMask; // 1 attack only, 2 defend only, 3 both
    float zoomFov;
    int slot; // 1 primary, 2 secondary, 3 knife, 4 grenade
};

extern const WeaponDef kWeapons[WPN_COUNT];

inline bool IsGun(int w) { return w >= WPN_P9 && w <= WPN_SNIPER; }
inline bool IsGrenade(int w) { return w >= WPN_HE && w <= WPN_SMOKE; }
inline int SlotOfWeapon(int w) { return kWeapons[w].slot; }

// ---------------------------------------------------------------------------
// Ray / AABB helpers
// ---------------------------------------------------------------------------
struct AABB {
    float x0, y0, z0, x1, y1, z1;
    int surface = 0; // material id for impact FX
};

struct RayHit {
    bool hit = false;
    float t = 0.0f;
    Vector3 point{ 0, 0, 0 };
    Vector3 normal{ 0, 1, 0 };
    int surface = 0;
};

inline bool RayAABB(Vector3 o, Vector3 d, const AABB& b, float maxT, float& tOut, Vector3& nOut) {
    float tmin = 0.0f, tmax = maxT;
    Vector3 n{ 0, 1, 0 };
    const float od[3] = { o.x, o.y, o.z };
    const float dd[3] = { d.x, d.y, d.z };
    const float mn[3] = { b.x0, b.y0, b.z0 };
    const float mx[3] = { b.x1, b.y1, b.z1 };
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(dd[i]) < 1e-7f) {
            if (od[i] < mn[i] || od[i] > mx[i]) return false;
        } else {
            float inv = 1.0f / dd[i];
            float t1 = (mn[i] - od[i]) * inv;
            float t2 = (mx[i] - od[i]) * inv;
            float sign = -1.0f;
            if (t1 > t2) { std::swap(t1, t2); sign = 1.0f; }
            if (t1 > tmin) {
                tmin = t1;
                n = Vector3{ 0, 0, 0 };
                if (i == 0) n.x = sign; else if (i == 1) n.y = sign; else n.z = sign;
            }
            if (t2 < tmax) tmax = t2;
            if (tmin > tmax) return false;
        }
    }
    tOut = tmin;
    nOut = n;
    return true;
}

inline bool RaySphere(Vector3 o, Vector3 d, Vector3 c, float r, float maxT, float& tOut) {
    Vector3 oc = o - c;
    float b = Dot3(oc, d);
    float cc = Dot3(oc, oc) - r * r;
    float disc = b * b - cc;
    if (disc < 0.0f) return false;
    float s = std::sqrt(disc);
    float t = -b - s;
    if (t < 0.0f) t = -b + s;
    if (t < 0.0f || t > maxT) return false;
    tOut = t;
    return true;
}

// Cone spread helper: rotate a direction by a random angle inside a cone of half-angle degrees.
Vector3 ApplySpread(Vector3 dir, float coneDeg);
// Rotate direction around Y then around local right.
Vector3 RotateDirYawPitch(Vector3 baseDir, float yawOffDeg, float pitchOffDeg);

} // namespace bp
