#include "render.hpp"
#include "rlgl.h"
#include <cstdlib>

// Depth-only clear of the currently bound framebuffer (used for the first-person viewmodel pass).
#ifndef GL_DEPTH_BUFFER_BIT
#define GL_DEPTH_BUFFER_BIT 0x00000100
#endif
extern "C" {
#if defined(_WIN32)
__declspec(dllimport) void __stdcall glClear(unsigned int mask);
#else
void glClear(unsigned int mask);
#endif
}

namespace bp {

// ===========================================================================
// Procedural textures
// ===========================================================================
namespace {

inline float Fract(float x) { return x - std::floor(x); }

inline float HashF(int x, int y, uint32_t seed) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xFFFFFFu) / 16777216.0f;
}

inline float PNoise(float u, float v, int period, uint32_t seed) {
    float x = u * period, y = v * period;
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);
    auto H = [&](int a, int b) {
        int am = ((a % period) + period) % period;
        int bm = ((b % period) + period) % period;
        return HashF(am, bm, seed);
    };
    float a = H(xi, yi), b = H(xi + 1, yi), c = H(xi, yi + 1), d = H(xi + 1, yi + 1);
    return Lerpf(Lerpf(a, b, fx), Lerpf(c, d, fx), fy);
}

inline float Fbm(float u, float v, int basePeriod, uint32_t seed, int oct = 3) {
    float sum = 0.0f, amp = 0.5f, norm = 0.0f;
    int per = basePeriod;
    for (int i = 0; i < oct; i++) {
        sum += amp * PNoise(u, v, per, seed + (uint32_t)i * 977u);
        norm += amp;
        amp *= 0.5f;
        per *= 2;
    }
    return sum / norm;
}

inline float Clamp01f(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

Color MakeMaterialPixel(int mat, float u, float v) {
    float r = 0.5f, g = 0.5f, b = 0.5f;
    switch (mat) {
        case M_SANDSTONE: {
            float fy = v * 8.0f; float row = std::floor(fy); float by = fy - row;
            float fx = u * 4.0f + ((int)row & 1 ? 0.5f : 0.0f);
            float col = std::floor(fx); float bx = fx - col;
            float rnd = HashF((int)col & 3, (int)row & 7, 17);
            float n = Fbm(u, v, 8, 3, 3);
            float f = 0.84f + 0.24f * rnd + (n - 0.5f) * 0.22f;
            r = 0.84f * f; g = 0.70f * f; b = 0.49f * f;
            if (by < 0.07f || bx < 0.035f) { r = 0.60f; g = 0.52f; b = 0.40f; }
            else if (by > 0.90f || bx > 0.965f) { r *= 0.86f; g *= 0.86f; b *= 0.86f; }
            if (by > 0.07f && by < 0.15f) { r *= 1.06f; g *= 1.06f; b *= 1.06f; }
            break;
        }
        case M_PLASTER: {
            float n = Fbm(u, v, 4, 7, 4);
            float n2 = Fbm(u, v, 16, 19, 2);
            float f = 0.84f + (n - 0.5f) * 0.26f + (n2 - 0.5f) * 0.10f;
            r = 0.82f * f; g = 0.74f * f; b = 0.60f * f;
            // peeled patches
            float p = PNoise(u, v, 3, 41) * 0.7f + PNoise(u, v, 9, 43) * 0.3f;
            if (p > 0.70f) { float k = (p - 0.70f) * 3.0f; r = Lerpf(r, 0.72f, k); g = Lerpf(g, 0.62f, k); b = Lerpf(b, 0.48f, k); }
            break;
        }
        case M_BRICK: {
            float fy = v * 10.0f; float row = std::floor(fy); float by = fy - row;
            float fx = u * 4.0f + ((int)row & 1 ? 0.5f : 0.0f);
            float col = std::floor(fx); float bx = fx - col;
            float rnd = HashF((int)col & 3, (int)row & 15, 23);
            float n = Fbm(u, v, 12, 29, 2);
            float f = 0.80f + 0.34f * rnd + (n - 0.5f) * 0.18f;
            r = 0.66f * f; g = 0.34f * f; b = 0.24f * f;
            if (by < 0.10f || bx < 0.045f) { r = 0.70f; g = 0.66f; b = 0.58f; }
            break;
        }
        case M_CONCRETE: {
            float n = Fbm(u, v, 6, 31, 4);
            float sp = HashF((int)(u * 128.0f), (int)(v * 128.0f), 37);
            float f = 0.78f + (n - 0.5f) * 0.30f + (sp - 0.5f) * 0.07f;
            r = 0.56f * f; g = 0.56f * f; b = 0.55f * f;
            // panel seams
            if (std::fabs(Fract(v * 2.0f) - 0.5f) > 0.488f || std::fabs(Fract(u * 2.0f + (std::floor(v * 2.0f) * 0.0f)) - 0.5f) > 0.492f) { r *= 0.72f; g *= 0.72f; b *= 0.72f; }
            break;
        }
        case M_SAND_FLOOR: {
            float n = Fbm(u, v, 5, 47, 4);
            float n2 = Fbm(u, v, 20, 53, 2);
            float f = 0.84f + (n - 0.5f) * 0.26f + (n2 - 0.5f) * 0.10f;
            r = 0.80f * f; g = 0.67f * f; b = 0.46f * f;
            // pebbles
            int px = (int)(u * 16.0f), py = (int)(v * 16.0f);
            float h = HashF(px, py, 59);
            if (h > 0.90f) {
                float cx = (px + 0.25f + 0.5f * HashF(px, py, 61)) / 16.0f;
                float cy = (py + 0.25f + 0.5f * HashF(px, py, 67)) / 16.0f;
                float du = (u - cx) * 16.0f, dv = (v - cy) * 16.0f;
                float d = du * du + dv * dv;
                if (d < 0.035f) { float k = (h > 0.95f) ? 0.55f : 0.44f; r = k * 1.08f; g = k; b = k * 0.86f; }
            }
            break;
        }
        case M_STONE_FLOOR: {
            float fx = u * 4.0f, fy = v * 4.0f;
            float cx = std::floor(fx), cy = std::floor(fy);
            float bx = fx - cx, by = fy - cy;
            float rnd = HashF((int)cx, (int)cy, 71);
            float n = Fbm(u, v, 10, 73, 3);
            float f = 0.80f + 0.20f * rnd + (n - 0.5f) * 0.24f;
            r = 0.60f * f; g = 0.56f * f; b = 0.48f * f;
            if (bx < 0.035f || by < 0.035f) { r = 0.33f; g = 0.31f; b = 0.28f; }
            else if (bx > 0.93f || by > 0.93f) { r *= 0.88f; g *= 0.88f; b *= 0.88f; }
            break;
        }
        case M_ASPHALT: {
            float n = Fbm(u, v, 8, 79, 4);
            float sp = HashF((int)(u * 128.0f), (int)(v * 128.0f), 83);
            float f = 0.72f + (n - 0.5f) * 0.22f + (sp - 0.5f) * 0.20f;
            r = 0.29f * f; g = 0.30f * f; b = 0.32f * f;
            break;
        }
        case M_WOOD: {
            float fx = u * 4.0f;
            float plank = std::floor(fx), bx = fx - plank;
            float rnd = HashF((int)plank & 3, 0, 89);
            float grain = std::sin((v * 14.0f + PNoise(u, v, 6, 91) * 3.5f + rnd * 7.0f) * 3.14159f);
            float f = 0.82f + 0.16f * rnd + 0.07f * grain + (Fbm(u, v, 16, 97, 2) - 0.5f) * 0.16f;
            r = 0.64f * f; g = 0.45f * f; b = 0.26f * f;
            if (bx < 0.035f) { r = 0.16f; g = 0.11f; b = 0.07f; }
            else if (bx > 0.965f) { r *= 0.78f; g *= 0.78f; b *= 0.78f; }
            break;
        }
        case M_METAL: {
            float f = 0.66f + (Fbm(u * 0.25f, v, 24, 101, 3) - 0.5f) * 0.16f + (Fbm(u, v, 6, 103, 2) - 0.5f) * 0.18f;
            r = 0.50f * f; g = 0.54f * f; b = 0.60f * f;
            float bx = Fract(u * 2.0f), by = Fract(v * 2.0f);
            if (bx < 0.018f || by < 0.018f) { r *= 0.62f; g *= 0.62f; b *= 0.64f; }
            // rivets
            float rx = Fract(u * 2.0f) - 0.09f, ry = Fract(v * 2.0f) - 0.09f;
            float rx2 = Fract(u * 2.0f) - 0.91f, ry2 = Fract(v * 2.0f) - 0.91f;
            if (rx * rx + ry * ry < 0.0011f || rx2 * rx2 + ry2 * ry2 < 0.0011f) { r *= 1.3f; g *= 1.3f; b *= 1.3f; }
            break;
        }
        case M_CONTAINER_RUST:
        case M_CONTAINER_TEAL:
        case M_CONTAINER_BLUE: {
            float rib = std::sin(u * 16.0f * 2.0f * 3.14159f);
            float f = 0.86f + 0.14f * rib + (Fbm(u, v, 8, 107 + mat, 3) - 0.5f) * 0.22f;
            if (mat == M_CONTAINER_RUST) { r = 0.66f * f; g = 0.34f * f; b = 0.21f * f; }
            else if (mat == M_CONTAINER_TEAL) { r = 0.20f * f; g = 0.53f * f; b = 0.52f * f; }
            else { r = 0.20f * f; g = 0.38f * f; b = 0.62f * f; }
            // rust blotches
            float blot = Fbm(u, v, 5, 113 + mat, 4);
            if (mat == M_CONTAINER_RUST) { if (blot > 0.56f) { float k = Clamp01f((blot - 0.56f) * 3.2f); r = Lerpf(r, 0.44f, k); g = Lerpf(g, 0.22f, k); b = Lerpf(b, 0.15f, k); } }
            else if (blot > 0.64f) { float k = Clamp01f((blot - 0.64f) * 2.6f); r = Lerpf(r, 0.50f, k); g = Lerpf(g, 0.30f, k); b = Lerpf(b, 0.18f, k); }
            break;
        }
        case M_DARK: {
            float n = Fbm(u, v, 10, 127, 3);
            float f = 0.82f + (n - 0.5f) * 0.24f;
            r = 0.21f * f; g = 0.22f * f; b = 0.25f * f;
            break;
        }
        case M_SANDBAG: {
            float fy = v * 5.0f; float row = std::floor(fy); float by = fy - row;
            float fx = u * 3.0f + ((int)row & 1 ? 0.5f : 0.0f);
            float col = std::floor(fx); float bx = fx - col;
            float pillow = std::sin(Clamp01f(bx) * 3.14159f) * std::sin(Clamp01f(by) * 3.14159f);
            float n = Fbm(u, v, 14, 131, 3);
            float f = 0.62f + 0.34f * std::pow(std::max(0.0f, pillow), 0.55f) + (n - 0.5f) * 0.22f;
            r = 0.64f * f; g = 0.57f * f; b = 0.40f * f;
            if (bx < 0.05f || by < 0.07f) { r *= 0.62f; g *= 0.60f; b *= 0.55f; }
            break;
        }
        case M_ROOF: {
            float fx = u * 4.0f, fy = v * 4.0f;
            float bx = fx - std::floor(fx), by = fy - std::floor(fy);
            float n = Fbm(u, v, 12, 137, 3);
            float f = 0.80f + (n - 0.5f) * 0.30f;
            r = 0.28f * f; g = 0.28f * f; b = 0.30f * f;
            if (bx < 0.04f || by < 0.04f) { r *= 0.72f; g *= 0.72f; b *= 0.72f; }
            break;
        }
        case M_LAMP: {
            float fx = u * 4.0f, bx = fx - std::floor(fx);
            float fy = v * 3.0f, by = fy - std::floor(fy);
            float glow = 0.86f + 0.14f * std::sin(u * 6.28318f) * std::sin(v * 6.28318f);
            r = 1.0f * glow; g = 0.93f * glow; b = 0.72f * glow;
            if (bx < 0.06f || by < 0.08f) { r = 0.22f; g = 0.20f; b = 0.16f; }
            break;
        }
        default: break;
    }
    return Col((int)(Clamp01f(r) * 255.0f + 0.5f), (int)(Clamp01f(g) * 255.0f + 0.5f), (int)(Clamp01f(b) * 255.0f + 0.5f), 255);
}

Image MakeMaterialImage(int mat, int size) {
    Image img = GenImageColor(size, size, BLACK);
    Color* px = (Color*)img.data;
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float u = (x + 0.5f) / size, v = (y + 0.5f) / size;
            px[y * size + x] = MakeMaterialPixel(mat, u, v);
        }
    }
    return img;
}

Texture2D MakeScopeTexture() {
    const int S = 512;
    const float c = (S - 1) * 0.5f;
    const float R = 240.0f;
    Image img = GenImageColor(S, S, BLANK);
    Color* px = (Color*)img.data;
    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            float dx = x - c, dy = y - c;
            float d = std::sqrt(dx * dx + dy * dy);
            Color o = Col(0, 0, 0, 0);
            if (d > R) {
                float a = Clamp01f((d - R) / 4.0f);
                o = Col(0, 0, 0, (int)(a * 255.0f));
                if (d < R + 14.0f) {
                    float ring = 1.0f - (d - R) / 14.0f;
                    o = LerpColor(o, Col(0, 0, 0, 255), 0.35f * ring);
                }
            } else {
                // slight inner vignette for lens depth
                float vg = Clamp01f((d - (R - 46.0f)) / 46.0f);
                o = Col(0, 0, 0, (int)(vg * vg * 90.0f));
            }
            // reticle: thin cross + thick posts
            bool thin = (std::fabs(dx) < 1.15f || std::fabs(dy) < 1.15f);
            bool postH = std::fabs(dy) < 3.6f && std::fabs(dx) > 92.0f;
            bool postV = std::fabs(dx) < 3.6f && std::fabs(dy) > 92.0f;
            if (d <= R && (thin || postH || postV)) o = Col(4, 5, 6, 255);
            // mil dots
            float dots[4][2] = { { 0.0f, 34.0f }, { 0.0f, 68.0f }, { 34.0f, 0.0f }, { -34.0f, 0.0f } };
            for (int k = 0; k < 4; k++) {
                float ex = dx - dots[k][0], ey = dy - dots[k][1];
                if (ex * ex + ey * ey < 5.0f) o = Col(4, 5, 6, 255);
            }
            if (d <= R && (dx * dx + dy * dy) < 2.4f) o = Col(4, 5, 6, 255);
            px[y * S + x] = o;
        }
    }
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    return t;
}

Color RadarFloorColor(int mat, bool blocked, float noise) {
    static const int base[16][3] = {
        { 122, 126, 132 }, // sandstone
        { 118, 122, 130 }, // plaster
        { 112, 118, 128 }, // brick
        { 100, 106, 118 }, // concrete
        { 132, 130, 124 }, // sand floor
        { 112, 118, 130 }, // stone floor
        { 86, 92, 104 },   // asphalt
        { 120, 120, 128 }, // wood
        { 96, 104, 118 },  // metal
        { 102, 102, 110 }, // rust
        { 96, 108, 120 },  // teal
        { 92, 104, 124 },  // blue
        { 80, 86, 98 },    // dark
        { 118, 116, 110 }, // sandbag
        { 88, 92, 102 },   // roof
        { 140, 136, 120 }, // lamp
    };
    int m = (mat >= 0 && mat < 16) ? mat : 0;
    float k = (blocked ? 0.72f : 1.0f) * (0.94f + noise * 0.10f);
    return Col((int)(base[m][0] * k), (int)(base[m][1] * k), (int)(base[m][2] * k), 255);
}

} // namespace

// ===========================================================================
// Renderer lifecycle
// ===========================================================================
void Renderer::Init(RenderSettings* s) {
    settings = s;
    for (int m = 0; m < M_COUNT; m++) {
        Image img = MakeMaterialImage(m, 128);
        textures[m] = LoadTextureFromImage(img);
        UnloadImage(img);
        GenTextureMipmaps(&textures[m]);
        SetTextureFilter(textures[m], TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(textures[m], TEXTURE_WRAP_REPEAT);
    }
    scopeTex = MakeScopeTexture();
    target = RenderTexture2D{};
    targetW = targetH = 0;
    SetQuality(settings->quality);
    ready = true;
}

void Renderer::Shutdown() {
    if (!ready) return;
    for (int m = 0; m < M_COUNT; m++) if (textures[m].id != 0) UnloadTexture(textures[m]);
    for (int i = 0; i < 2; i++) if (radarTex[i].id != 0) UnloadTexture(radarTex[i]);
    if (scopeTex.id != 0) UnloadTexture(scopeTex);
    if (target.id != 0) UnloadRenderTexture(target);
    target.id = 0;
    scopeTex.id = 0;
    radarTex[0].id = radarTex[1].id = 0;
    ready = false;
}

void Renderer::SetQuality(int quality) {
    int w = 960, h = 540;
    if (quality <= 0) { w = 800; h = 450; }
    else if (quality == 1) { w = 960; h = 540; }
    else { w = 1280; h = 720; }
    if (target.id == 0 || targetW != w || targetH != h) {
        if (target.id != 0) UnloadRenderTexture(target);
        targetW = w; targetH = h;
        target = LoadRenderTexture(targetW, targetH);
        SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(target.texture, TEXTURE_WRAP_CLAMP);
    }
    if (settings) settings->quality = quality;
}

void Renderer::EnsureTarget() {
    if (settings && settings->quality != 0 && target.id == 0) SetQuality(settings->quality);
}

void Renderer::BuildRadar(int mapIdx, const World& w) {
    if (mapIdx < 0 || mapIdx > 1) return;
    if (radarTex[mapIdx].id != 0) UnloadTexture(radarTex[mapIdx]);
    int cell = (w.w >= 64) ? 5 : 5;
    int W = w.w * cell, H = w.h * cell;
    radarCell[mapIdx] = cell;
    radarW[mapIdx] = W; radarH[mapIdx] = H;
    Image img = GenImageColor(W, H, BLANK);
    Color* px = (Color*)img.data;
    for (int z = 0; z < w.h; z++) {
        for (int x = 0; x < w.w; x++) {
            uint8_t m = w.floorMat[z * w.w + x];
            if (m == 255) continue;
            Color c = RadarFloorColor(m, w.nav[z * w.w + x] == 0, HashF(x, z, 311));
            for (int yy = 0; yy < cell; yy++) {
                for (int xx = 0; xx < cell; xx++) {
                    bool edge = (xx == 0 || yy == 0);
                    Color cc = c;
                    if (edge) { cc.r = (unsigned char)(cc.r * 0.86f); cc.g = (unsigned char)(cc.g * 0.86f); cc.b = (unsigned char)(cc.b * 0.88f); }
                    px[(z * cell + yy) * W + x * cell + xx] = cc;
                }
            }
        }
    }
    // Stamp bomb-site rectangles and their preferred plant spots.
    for (int si = 0; si < 2; si++) {
        const SiteDef& sd = w.def->sites[si];
        Color siteCol = (si == 0) ? Col(74, 138, 200) : Col(200, 150, 96);
        int x0 = std::max(0, (int)sd.x0), x1 = std::min(w.w, (int)std::ceil(sd.x1));
        int z0 = std::max(0, (int)sd.z0), z1 = std::min(w.h, (int)std::ceil(sd.z1));
        for (int z = z0; z < z1; z++) {
            for (int x = x0; x < x1; x++) {
                if (w.floorMat[z * w.w + x] == 255) continue;
                for (int yy = 0; yy < cell; yy++) {
                    for (int xx = 0; xx < cell; xx++) {
                        int i = (z * cell + yy) * W + x * cell + xx;
                        Color base = px[i];
                        float t = 0.34f;
                        if (xx == 0 || yy == 0 || xx == cell - 1 || yy == cell - 1) t = 0.55f;
                        px[i] = Col(
                            (unsigned char)(base.r * (1.0f - t) + siteCol.r * t),
                            (unsigned char)(base.g * (1.0f - t) + siteCol.g * t),
                            (unsigned char)(base.b * (1.0f - t) + siteCol.b * t), 255);
                    }
                }
            }
        }
        int px0 = (int)(sd.preferredPlant.x * cell), py0 = (int)(sd.preferredPlant.y * cell);
        for (int yy = -3; yy <= 3; yy++) {
            for (int xx = -3; xx <= 3; xx++) {
                if (xx * xx + yy * yy > 9) continue;
                int i = (py0 + yy) * W + (px0 + xx);
                if (i >= 0 && i < W * H) px[i] = Col(255, 214, 140, 255);
            }
        }
    }
    radarTex[mapIdx] = LoadTextureFromImage(img);
    UnloadImage(img);
    radarTex[mapIdx].width = W; radarTex[mapIdx].height = H;
    SetTextureFilter(radarTex[mapIdx], TEXTURE_FILTER_BILINEAR);
}

// ===========================================================================
// Cameras
// ===========================================================================
Camera3D Renderer::BuildCamera(Match& m, float time) const {
    Player* view = m.Spectated();
    if (!view) view = &m.players[m.humanIndex];
    float fov = settings ? settings->fov : 62.0f;
    Vector3 eye = m.EyePos(*view);
    float yaw = view->yaw, pitch = view->pitch;
    float sh = m.shake;
    if (sh > 0.001f) {
        float t = time * 47.0f;
        yaw += std::sin(t * 1.13f) * sh * 1.5f;
        pitch += std::cos(t * 1.71f) * sh * 1.2f;
        eye.x += std::sin(t * 0.93f + 1.3f) * sh * 0.045f;
        eye.y += std::cos(t * 1.37f) * sh * 0.04f;
    }
    Vector3 dir = DirFromYawPitch(yaw, Clampf(pitch, -89.5f, 89.5f));
    if (view->scoped && view->curWeapon == WPN_SNIPER) fov = kWeapons[WPN_SNIPER].zoomFov;
    Camera3D cam{};
    cam.position = eye;
    cam.target = eye + dir;
    cam.up = V3(0, 1, 0);
    cam.fovy = fov;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}

Camera3D Renderer::MenuCamera(const MapDef& map, float time) const {
    float cx = map.w * 0.5f, cz = map.h * 0.5f;
    float ang = time * 0.075f + 0.6f;
    float px = cx + std::sin(ang) * map.w * 0.34f;
    float pz = cz + std::cos(ang) * map.h * 0.36f;
    float py = 13.0f + std::sin(time * 0.13f) * 1.1f;
    Camera3D cam{};
    cam.position = V3(px, py, pz);
    cam.target = V3(cx + std::sin(time * 0.05f) * 5.0f, 0.4f, cz - 2.0f);
    cam.up = V3(0, 1, 0);
    cam.fovy = 52.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}

void Renderer::DrawTarget(int winW, int winH) const {
    if (target.id == 0) return;
    Rectangle src{ 0.0f, 0.0f, (float)target.texture.width, -(float)target.texture.height };
    Rectangle dst{ 0.0f, 0.0f, (float)winW, (float)winH };
    DrawTexturePro(target.texture, src, dst, Vector2{ 0, 0 }, 0.0f, WHITE);
}

// ===========================================================================
// Sky
// ===========================================================================
void Renderer::DrawSky(const MapDef& map, const Camera3D& cam, float time, int W, int H) const {
    Vector3 fwd = Norm3D(cam.target - cam.position);
    float pitch = std::asin(Clampf(fwd.y, -1.0f, 1.0f));
    float focalY = (H * 0.5f) / std::tan(cam.fovy * 0.5f * kDeg2Rad);
    float horizon = H * 0.5f + std::tan(pitch) * focalY;

    // Upper dome
    if (horizon > 0.0f) {
        float hy = Clampf(horizon, 0.0f, (float)H);
        DrawRectangleGradientV(0, 0, W, (int)hy, map.skyTop, map.skyBottom);
    }
    // Below horizon (usually hidden by walls, but visible from high vantage points)
    if (horizon < (float)H) {
        float hy = Clampf(horizon, 0.0f, (float)H);
        DrawRectangleGradientV(0, (int)hy, W, H - (int)hy, map.horizonGlow, Col(96, 84, 74));
    }
    // Warm glow band along the horizon
    if (horizon > -60.0f && horizon < H + 60.0f) {
        int bandH = 46;
        for (int i = 0; i < 6; i++) {
            float a = 0.10f * (1.0f - i / 6.0f);
            int yy = (int)horizon - bandH + i * 12;
            if (yy + 12 > 0 && yy < H) DrawRectangle(0, std::max(0, yy), W, 12, WithAlpha(map.horizonGlow, a));
        }
    }

    // Sun disc + halo
    Vector3 toSun = Norm3D(map.sunDir * -1.0f);
    Vector3 right = Norm3D(Cross3(fwd, V3(0, 1, 0)));
    Vector3 up = Cross3(right, fwd);
    float dz = Dot3(toSun, fwd);
    if (dz > 0.08f) {
        float aspect = (float)W / (float)H;
        float focalX = focalY * aspect;
        float sx = W * 0.5f + (Dot3(toSun, right) / dz) * focalX;
        float sy = H * 0.5f - (Dot3(toSun, up) / dz) * focalY;
        float rad = std::min(W, H) * 0.055f;
        float pulse = 0.95f + 0.05f * std::sin(time * 0.6f);
        if (sx > -300 && sx < W + 300 && sy > -300 && sy < H + 300) {
            DrawCircleGradient(Vector2{ sx, sy }, rad * 9.0f, WithAlpha(map.horizonGlow, 0.20f), WithAlpha(map.horizonGlow, 0.0f));
            DrawCircleGradient(Vector2{ sx, sy }, rad * 3.2f, WithAlpha(map.sunColor, 0.55f), WithAlpha(map.sunColor, 0.0f));
            DrawCircle((int)sx, (int)sy, rad * 1.05f * pulse, WithAlpha(map.sunColor, 0.35f));
            DrawCircle((int)sx, (int)sy, rad * 0.72f, map.sunColor);
            DrawCircle((int)sx, (int)sy, rad * 0.5f, Col(255, 252, 240));
        }
    }
}

// ===========================================================================
// Entity drawing helpers
// ===========================================================================
Color SideAccent(int side) {
    return side == SIDE_ATTACK ? Col(240, 134, 58) : Col(72, 162, 228);
}

Color TeamUniform(int side, float shade) {
    Color base = side == SIDE_ATTACK ? Col(92, 74, 58) : Col(54, 68, 88);
    return MulColor(base, shade);
}

namespace {

void DrawHeldWeaponShapes(int w) {
    const Color metal = Col(42, 45, 52);
    const Color metal2 = Col(68, 72, 82);
    const Color steel = Col(132, 138, 148);
    const Color wood = Col(128, 84, 46);
    const Color woodD = Col(96, 62, 34);
    const Color dark = Col(26, 28, 33);
    auto cube = [&](float x, float y, float z, float sx, float sy, float sz, Color c) {
        DrawCube(V3(x, y, z), sx, sy, sz, c);
    };
    auto cylZ = [&](float x, float y, float z0, float z1, float r, int sides, Color c) {
        DrawCylinderEx(V3(x, y, z0), V3(x, y, z1), r, r, sides, c);
    };
    switch (w) {
        case WPN_P9: {
            const Color slide = Col(98, 104, 118);
            cube(0, 0.035f, -0.09f, 0.042f, 0.052f, 0.21f, slide);
            cube(0, 0.063f, -0.095f, 0.022f, 0.006f, 0.17f, Col(138, 144, 158));
            cube(0, -0.012f, -0.07f, 0.046f, 0.034f, 0.19f, dark);
            cube(0, 0.068f, 0.004f, 0.032f, 0.012f, 0.014f, dark);
            cube(0, 0.068f, -0.183f, 0.009f, 0.012f, 0.016f, dark);
            for (int i = 0; i < 4; i++) cube(0, 0.035f, -0.004f - i * 0.012f, 0.044f, 0.05f, 0.005f, Col(44, 48, 58));
            cylZ(0, 0.038f, -0.195f, -0.225f, 0.016f, 6, dark);
            rlPushMatrix(); rlTranslatef(0, -0.07f, 0.0f); rlRotatef(14.0f, 1, 0, 0);
            cube(0, 0, 0, 0.042f, 0.12f, 0.062f, Col(48, 50, 56)); rlPopMatrix();
            cube(0, -0.03f, -0.055f, 0.022f, 0.008f, 0.06f, dark);
            break;
        }
        case WPN_MAGNUM: {
            cube(0, 0.038f, -0.13f, 0.038f, 0.05f, 0.28f, steel);
            cube(0, 0.0f, -0.06f, 0.04f, 0.04f, 0.15f, metal2);
            DrawCylinderEx(V3(0, 0.035f, -0.02f), V3(0, 0.035f, -0.09f), 0.043f, 0.043f, 8, metal2);
            cylZ(0, 0.066f, -0.15f, -0.24f, 0.014f, 6, steel);
            rlPushMatrix(); rlTranslatef(0, -0.075f, 0.035f); rlRotatef(16.0f, 1, 0, 0);
            cube(0, 0, 0, 0.04f, 0.125f, 0.07f, wood); rlPopMatrix();
            break;
        }
        case WPN_SMG: {
            cube(0, 0.02f, -0.12f, 0.058f, 0.092f, 0.36f, metal);
            cube(0, 0.072f, -0.14f, 0.034f, 0.024f, 0.30f, dark);
            cylZ(0, 0.035f, -0.30f, -0.46f, 0.021f, 6, metal2);
            cylZ(0, 0.035f, -0.46f, -0.50f, 0.027f, 6, dark);
            rlPushMatrix(); rlTranslatef(0, -0.02f, -0.11f); rlRotatef(-6.0f, 1, 0, 0);
            cube(0, -0.12f, 0, 0.04f, 0.24f, 0.062f, metal2); rlPopMatrix();
            cube(0, 0.03f, 0.13f, 0.026f, 0.026f, 0.16f, metal2);
            cube(0, -0.02f, 0.2f, 0.05f, 0.11f, 0.03f, dark);
            rlPushMatrix(); rlTranslatef(0, -0.05f, 0.02f); rlRotatef(14, 1, 0, 0);
            cube(0, -0.04f, 0, 0.04f, 0.11f, 0.055f, dark); rlPopMatrix();
            cube(0, -0.035f, -0.05f, 0.022f, 0.008f, 0.07f, dark);
            break;
        }
        case WPN_AK: {
            cube(0, 0.025f, -0.16f, 0.062f, 0.088f, 0.44f, metal);
            cube(0, 0.03f, -0.45f, 0.068f, 0.072f, 0.20f, wood);
            cube(0, 0.078f, -0.44f, 0.036f, 0.036f, 0.17f, woodD);
            cylZ(0, 0.036f, -0.55f, -0.74f, 0.017f, 6, metal2);
            cylZ(0, 0.036f, -0.74f, -0.80f, 0.024f, 6, dark);
            cube(0, 0.086f, -0.77f, 0.012f, 0.07f, 0.03f, dark);
            rlPushMatrix(); rlTranslatef(0, -0.03f, -0.265f); rlRotatef(-10.0f, 1, 0, 0);
            cube(0, -0.08f, 0, 0.046f, 0.17f, 0.078f, metal2);
            rlTranslatef(0, -0.16f, -0.005f); rlRotatef(-16.0f, 1, 0, 0);
            cube(0, -0.055f, 0, 0.046f, 0.13f, 0.075f, metal2); rlPopMatrix();
            rlPushMatrix(); rlTranslatef(0, 0.0f, 0.08f); rlRotatef(-4.0f, 1, 0, 0);
            cube(0, 0.0f, 0.14f, 0.052f, 0.088f, 0.28f, wood); rlPopMatrix();
            rlPushMatrix(); rlTranslatef(0, -0.04f, 0.02f); rlRotatef(16.0f, 1, 0, 0);
            cube(0, -0.045f, 0, 0.048f, 0.105f, 0.058f, woodD); rlPopMatrix();
            cube(0, -0.035f, -0.05f, 0.022f, 0.008f, 0.07f, dark);
            break;
        }
        case WPN_M4: {
            cube(0, 0.025f, -0.15f, 0.06f, 0.086f, 0.42f, metal);
            cube(0, 0.03f, -0.46f, 0.064f, 0.068f, 0.26f, dark);
            cube(0, 0.072f, -0.45f, 0.03f, 0.02f, 0.34f, metal2);
            cylZ(0, 0.032f, -0.59f, -0.80f, 0.016f, 6, metal2);
            cylZ(0, 0.032f, -0.80f, -0.86f, 0.026f, 6, dark);
            cube(0, 0.082f, -0.15f, 0.034f, 0.036f, 0.16f, dark);
            cube(0, 0.105f, -0.15f, 0.022f, 0.022f, 0.10f, metal2);
            rlPushMatrix(); rlTranslatef(0, -0.025f, -0.235f); rlRotatef(-8.0f, 1, 0, 0);
            cube(0, -0.085f, 0, 0.042f, 0.17f, 0.07f, metal2); rlPopMatrix();
            cube(0, 0.01f, 0.19f, 0.05f, 0.092f, 0.24f, dark);
            cube(0, -0.005f, 0.08f, 0.04f, 0.05f, 0.16f, metal2);
            rlPushMatrix(); rlTranslatef(0, -0.04f, 0.02f); rlRotatef(16.0f, 1, 0, 0);
            cube(0, -0.045f, 0, 0.044f, 0.10f, 0.055f, dark); rlPopMatrix();
            cube(0, -0.035f, -0.05f, 0.022f, 0.008f, 0.07f, dark);
            break;
        }
        case WPN_SHOTGUN: {
            cube(0, 0.02f, -0.2f, 0.06f, 0.074f, 0.5f, metal);
            cube(0, -0.005f, -0.43f, 0.072f, 0.062f, 0.2f, wood);
            cube(0, 0.065f, -0.52f, 0.038f, 0.038f, 0.52f, metal2);
            cylZ(0, 0.065f, -0.78f, -0.80f, 0.024f, 6, dark);
            rlPushMatrix(); rlTranslatef(0, -0.01f, 0.1f); rlRotatef(-8.0f, 1, 0, 0);
            cube(0, -0.02f, 0.18f, 0.054f, 0.10f, 0.32f, wood); rlPopMatrix();
            cube(0, 0.045f, -0.1f, 0.03f, 0.02f, 0.12f, dark);
            break;
        }
        case WPN_SNIPER: {
            const Color olive = Col(76, 82, 60);
            cube(0, 0.015f, -0.24f, 0.058f, 0.082f, 0.54f, olive);
            cube(0, 0.03f, -0.62f, 0.068f, 0.07f, 0.26f, olive);
            cylZ(0, 0.04f, -0.73f, -1.16f, 0.017f, 6, metal);
            cylZ(0, 0.04f, -1.16f, -1.20f, 0.024f, 6, dark);
            DrawCylinderEx(V3(0, 0.125f, -0.10f), V3(0, 0.125f, -0.42f), 0.032f, 0.032f, 8, dark);
            DrawCylinderEx(V3(0, 0.125f, -0.42f), V3(0, 0.125f, -0.52f), 0.044f, 0.044f, 8, metal2);
            DrawCylinderEx(V3(0, 0.125f, -0.02f), V3(0, 0.125f, -0.10f), 0.038f, 0.034f, 8, metal2);
            cube(0.065f, 0.11f, -0.2f, 0.06f, 0.03f, 0.03f, metal2);
            cube(0, 0.095f, -0.3f, 0.024f, 0.04f, 0.03f, dark);
            cube(0, 0.095f, -0.14f, 0.024f, 0.04f, 0.03f, dark);
            DrawSphereEx(V3(0.055f, 0.035f, -0.1f), 0.022f, 4, 6, steel);
            cube(0.035f, 0.035f, -0.1f, 0.04f, 0.02f, 0.02f, steel);
            rlPushMatrix(); rlTranslatef(0, -0.02f, 0.12f); rlRotatef(-6.0f, 1, 0, 0);
            cube(0, -0.015f, 0.17f, 0.056f, 0.105f, 0.32f, olive); rlPopMatrix();
            rlPushMatrix(); rlTranslatef(0, -0.045f, 0.04f); rlRotatef(16.0f, 1, 0, 0);
            cube(0, -0.04f, 0, 0.046f, 0.10f, 0.058f, olive); rlPopMatrix();
            break;
        }
        default: break;
    }
}

float GunMuzzleZ(int w) {
    switch (w) {
        case WPN_P9: return -0.24f;
        case WPN_MAGNUM: return -0.27f;
        case WPN_SMG: return -0.53f;
        case WPN_AK: return -0.83f;
        case WPN_M4: return -0.89f;
        case WPN_SHOTGUN: return -0.84f;
        case WPN_SNIPER: return -1.23f;
        default: return -0.3f;
    }
}

float GunLeftHandZ(int w) {
    switch (w) {
        case WPN_P9: return -0.02f;
        case WPN_MAGNUM: return -0.01f;
        case WPN_SMG: return -0.30f;
        case WPN_AK: return -0.44f;
        case WPN_M4: return -0.45f;
        case WPN_SHOTGUN: return -0.42f;
        case WPN_SNIPER: return -0.52f;
        default: return -0.3f;
    }
}

void DrawKnifeShapes() {
    DrawCube(V3(0, 0, 0.0f), 0.032f, 0.038f, 0.13f, Col(34, 36, 42));
    DrawCube(V3(0, 0.012f, -0.075f), 0.075f, 0.022f, 0.016f, Col(60, 64, 72));
    DrawCube(V3(0, 0.016f, -0.19f), 0.014f, 0.044f, 0.22f, Col(196, 204, 214));
    DrawCube(V3(0, 0.024f, -0.325f), 0.013f, 0.028f, 0.07f, Col(210, 218, 228));
    DrawCube(V3(0, 0.022f, -0.17f), 0.016f, 0.012f, 0.16f, Col(140, 148, 160));
}

void DrawGrenadeShapes(int w) {
    Color body = w == WPN_HE ? Col(84, 96, 62) : (w == WPN_FLASH ? Col(126, 130, 136) : Col(88, 94, 100));
    Color band = w == WPN_HE ? Col(220, 82, 48) : (w == WPN_FLASH ? Col(240, 202, 70) : Col(72, 168, 214));
    DrawSphereEx(V3(0, 0.02f, 0.0f), 0.056f, 6, 8, body);
    DrawCube(V3(0, 0.02f, 0.0f), 0.122f, 0.022f, 0.122f, band);
    DrawCylinderEx(V3(0, 0.065f, 0), V3(0, 0.1f, 0), 0.022f, 0.02f, 6, Col(170, 176, 184));
    DrawCube(V3(0.03f, 0.085f, 0), 0.03f, 0.016f, 0.012f, Col(190, 196, 200));
    DrawCube(V3(-0.04f, 0.07f, 0), 0.012f, 0.06f, 0.03f, Col(180, 186, 192));
}

} // namespace

// ===========================================================================
// Operators
// ===========================================================================
void DrawOperatorModel(const Player& p, int side, bool bombCarrier, float time) {
    Color accent = SideAccent(side);
    Color uni = SideAccent(side);
    Color sleeve = side == SIDE_ATTACK ? Col(104, 84, 62) : Col(58, 72, 92);
    Color pants = side == SIDE_ATTACK ? Col(56, 50, 46) : Col(40, 46, 58);
    Color vest = side == SIDE_ATTACK ? Col(98, 76, 56) : Col(46, 58, 74);
    Color gear = side == SIDE_ATTACK ? Col(98, 68, 44) : Col(52, 62, 74);
    Color skin = Col(202, 162, 124);
    Color gloves = Col(30, 32, 38);
    Color boots = Col(24, 24, 28);
    (void)uni;

    bool low = p.crouching || p.planting || p.defusing;
    float yoff = low ? -0.40f : 0.0f;
    float speed = Len2(p.vel);
    float amp = Clamp01(speed / 5.0f);
    float phase = p.stepAccum / 2.25f * 2.0f * kPi;
    int w = p.curWeapon;

    rlPushMatrix();
    rlTranslatef(p.pos.x, p.height, p.pos.y);
    rlRotatef(-p.yaw, 0.0f, 1.0f, 0.0f);

    // soft ground shadow
    DrawCube(V3(0.0f, 0.012f - p.height, 0.0f), 0.62f, 0.01f, 0.62f, Col(16, 16, 20, 105));

    // legs
    for (int li = 0; li < 2; li++) {
        float sgn = li == 0 ? -1.0f : 1.0f;
        Vector3 hip = V3(0.115f * sgn, 0.88f + yoff, 0.0f);
        Vector3 knee, foot;
        if (low) {
            knee = V3(0.14f * sgn, 0.47f, -0.24f);
            foot = V3(0.14f * sgn, 0.07f, 0.03f);
        } else {
            float ph = phase + (li == 0 ? 0.0f : kPi);
            float stride = std::sin(ph) * 0.30f * amp;
            float lift = std::max(0.0f, std::cos(ph)) * 0.11f * amp;
            if (!p.onGround) { stride = sgn * 0.12f; lift = 0.08f; }
            knee = V3(0.12f * sgn, 0.47f, -0.05f + stride * 0.42f);
            foot = V3(0.12f * sgn, 0.07f + lift, stride);
        }
        DrawCylinderEx(hip, knee, 0.108f, 0.09f, 6, MulColor(pants, 1.0f));
        DrawCylinderEx(knee, V3(foot.x, foot.y + 0.06f, foot.z), 0.088f, 0.072f, 6, pants);
        DrawCube(V3(foot.x, foot.y + 0.035f, foot.z - 0.045f), 0.175f, 0.115f, 0.28f, boots);
    }

    // hips + belt
    DrawCube(V3(0.0f, 0.91f + yoff, 0.0f), 0.42f, 0.2f, 0.27f, pants);
    DrawCube(V3(0.0f, 0.995f + yoff, 0.0f), 0.45f, 0.065f, 0.29f, Col(28, 29, 34));
    DrawCube(V3(0.13f, 0.95f + yoff, -0.13f), 0.1f, 0.11f, 0.07f, Col(34, 36, 42));

    // torso + plate carrier
    DrawCube(V3(0.0f, 1.26f + yoff, 0.0f), 0.47f, 0.56f, 0.28f, sleeve);
    DrawCube(V3(0.0f, 1.27f + yoff, -0.005f), 0.52f, 0.40f, 0.34f, vest);
    DrawCube(V3(0.13f, 1.17f + yoff, -0.185f), 0.13f, 0.16f, 0.05f, Col(32, 34, 40));
    DrawCube(V3(-0.13f, 1.17f + yoff, -0.185f), 0.13f, 0.16f, 0.05f, Col(32, 34, 40));
    DrawCube(V3(0.0f, 1.36f + yoff, -0.18f), 0.26f, 0.05f, 0.03f, MulColor(accent, 0.9f));
    // shoulders
    DrawCube(V3(0.295f, 1.46f + yoff, 0.0f), 0.15f, 0.17f, 0.29f, MulColor(accent, 0.72f));
    DrawCube(V3(-0.295f, 1.46f + yoff, 0.0f), 0.15f, 0.17f, 0.29f, MulColor(accent, 0.72f));
    // neck
    DrawCylinderEx(V3(0, 1.52f + yoff, 0), V3(0, 1.62f + yoff, 0), 0.065f, 0.06f, 6, Col(44, 42, 44));

    // head
    DrawSphereEx(V3(0.0f, 1.63f + yoff, 0.0f), 0.158f, 6, 8, gear);
    DrawCube(V3(0.0f, 1.59f + yoff, -0.118f), 0.175f, 0.105f, 0.085f, skin);
    DrawCube(V3(0.0f, 1.642f + yoff, -0.152f), 0.19f, 0.06f, 0.045f, Col(24, 28, 34));
    DrawCube(V3(0.0f, 1.642f + yoff, -0.172f), 0.15f, 0.032f, 0.014f, MulColor(accent, 1.15f));
    DrawCube(V3(0.0f, 1.752f + yoff, 0.015f), 0.07f, 0.035f, 0.25f, MulColor(accent, 0.95f));

    // backpack (bomb carrier)
    if (bombCarrier) {
        DrawCube(V3(0.0f, 1.27f + yoff, 0.22f), 0.3f, 0.36f, 0.17f, Col(52, 56, 46));
        DrawCube(V3(0.0f, 1.34f + yoff, 0.31f), 0.16f, 0.05f, 0.02f, Col(48, 50, 56));
        float blink = 0.5f + 0.5f * std::sin(time * 7.0f);
        DrawCube(V3(0.09f, 1.41f + yoff, 0.315f), 0.045f, 0.045f, 0.02f, Col(255, (int)(60 + 90 * blink), 40));
    }

    // arms + weapon
    bool busy = p.planting || p.defusing;
    Vector3 shoulderR = V3(0.30f, 1.45f + yoff, 0.0f);
    Vector3 shoulderL = V3(-0.30f, 1.45f + yoff, 0.0f);
    Vector3 handR, elbowR, handL, elbowL;
    bool hasGun = IsGun(w);
    if (busy) {
        handR = V3(0.15f, 0.55f + yoff + 0.40f, -0.40f); elbowR = V3(0.32f, 1.12f + yoff, -0.14f);
        handL = V3(-0.13f, 0.55f + yoff + 0.40f, -0.40f); elbowL = V3(-0.30f, 1.12f + yoff, -0.14f);
        DrawCylinderEx(shoulderR, elbowR, 0.078f, 0.065f, 6, sleeve);
        DrawCylinderEx(elbowR, handR, 0.064f, 0.052f, 6, sleeve);
        DrawCylinderEx(shoulderL, elbowL, 0.078f, 0.065f, 6, sleeve);
        DrawCylinderEx(elbowL, handL, 0.064f, 0.052f, 6, sleeve);
        DrawSphereEx(handR, 0.058f, 5, 6, gloves);
        DrawSphereEx(handL, 0.058f, 5, 6, gloves);
    } else {
        if (hasGun && (kWeapons[w].cls == WCLS_PISTOL)) {
            handR = V3(0.08f, 1.28f + yoff, -0.42f); elbowR = V3(0.31f, 1.25f + yoff, -0.16f);
            handL = V3(-0.02f, 1.24f + yoff, -0.40f); elbowL = V3(-0.28f, 1.25f + yoff, -0.20f);
        } else if (hasGun) {
            handR = V3(0.16f, 1.21f + yoff, -0.34f); elbowR = V3(0.34f, 1.24f + yoff, -0.10f);
            handL = V3(0.03f, 1.31f + yoff, -0.62f); elbowL = V3(-0.28f, 1.26f + yoff, -0.30f);
        } else if (w == WPN_KNIFE) {
            handR = V3(0.27f, 1.29f + yoff, -0.25f); elbowR = V3(0.34f, 1.27f + yoff, -0.06f);
            handL = V3(-0.26f, 1.26f + yoff, -0.28f); elbowL = V3(-0.32f, 1.24f + yoff, -0.08f);
        } else {
            handR = V3(0.21f, 1.33f + yoff, -0.30f); elbowR = V3(0.34f, 1.27f + yoff, -0.10f);
            handL = V3(-0.23f, 1.30f + yoff, -0.27f); elbowL = V3(-0.32f, 1.24f + yoff, -0.08f);
        }
        DrawCylinderEx(shoulderR, elbowR, 0.078f, 0.065f, 6, sleeve);
        DrawCylinderEx(elbowR, handR, 0.064f, 0.052f, 6, sleeve);
        DrawCylinderEx(shoulderL, elbowL, 0.078f, 0.065f, 6, sleeve);
        DrawCylinderEx(elbowL, handL, 0.064f, 0.052f, 6, sleeve);
        DrawSphereEx(handR, 0.058f, 5, 6, gloves);
        DrawSphereEx(handL, 0.058f, 5, 6, gloves);

        if (hasGun) {
            rlPushMatrix();
            rlTranslatef(handR.x, handR.y, handR.z + 0.02f);
            rlRotatef(p.pitch, 1.0f, 0.0f, 0.0f);
            DrawHeldWeaponShapes(w);
            rlPopMatrix();
        } else if (w == WPN_KNIFE) {
            rlPushMatrix();
            rlTranslatef(handR.x, handR.y, handR.z);
            rlRotatef(p.pitch, 1.0f, 0.0f, 0.0f);
            rlRotatef(24.0f, 0.0f, 1.0f, 0.0f);
            DrawKnifeShapes();
            rlPopMatrix();
        } else if (IsGrenade(w)) {
            rlPushMatrix();
            rlTranslatef(handR.x, handR.y + 0.06f, handR.z - 0.02f);
            DrawGrenadeShapes(w);
            rlPopMatrix();
        }
    }

    rlPopMatrix();
}

void DrawCorpseModel(const Corpse& c, Color accent) {
    int side = c.side;
    Color sleeve = side == SIDE_ATTACK ? Col(104, 84, 62) : Col(58, 72, 92);
    Color pants = side == SIDE_ATTACK ? Col(56, 50, 46) : Col(40, 46, 58);
    Color vest = side == SIDE_ATTACK ? Col(98, 76, 56) : Col(46, 58, 74);
    Color gear = side == SIDE_ATTACK ? Col(98, 68, 44) : Col(52, 62, 74);
    Color skin = Col(202, 162, 124);
    rlPushMatrix();
    rlTranslatef(c.pos.x, 0.02f, c.pos.y);
    rlRotatef(-c.yaw + c.fallSign * 24.0f, 0.0f, 1.0f, 0.0f);
    // torso lying on back
    DrawCube(V3(0.0f, 0.16f, 0.0f), 0.5f, 0.28f, 0.56f, sleeve);
    DrawCube(V3(0.0f, 0.24f, 0.02f), 0.44f, 0.2f, 0.42f, vest);
    DrawCube(V3(0.0f, 0.1f, -0.42f), 0.26f, 0.24f, 0.34f, pants);
    DrawCylinderEx(V3(-0.14f, 0.08f, -0.52f), V3(-0.3f, 0.06f, -0.95f), 0.09f, 0.07f, 5, pants);
    DrawCylinderEx(V3(0.14f, 0.08f, -0.52f), V3(0.22f, 0.06f, -0.98f), 0.09f, 0.07f, 5, pants);
    // arms sprawled
    DrawCylinderEx(V3(-0.27f, 0.16f, 0.12f), V3(-0.62f, 0.07f, 0.3f), 0.07f, 0.055f, 5, sleeve);
    DrawCylinderEx(V3(-0.62f, 0.07f, 0.3f), V3(-0.78f, 0.06f, -0.05f), 0.055f, 0.05f, 5, sleeve);
    DrawCylinderEx(V3(0.27f, 0.16f, 0.1f), V3(0.56f, 0.07f, 0.22f), 0.07f, 0.055f, 5, sleeve);
    DrawCylinderEx(V3(0.56f, 0.07f, 0.22f), V3(0.66f, 0.06f, -0.14f), 0.055f, 0.05f, 5, sleeve);
    // head
    DrawSphereEx(V3(0.0f, 0.17f, 0.42f), 0.158f, 6, 8, gear);
    DrawCube(V3(0.0f, 0.24f, 0.46f), 0.17f, 0.08f, 0.12f, skin);
    DrawCube(V3(0.0f, 0.31f, 0.42f), 0.07f, 0.03f, 0.22f, MulColor(accent, 0.95f));
    rlPopMatrix();
    (void)gear;
}

// ===========================================================================
// Viewmodel
// ===========================================================================
void Renderer::DrawViewModel(const Match& m, const Player& v, float time, float aspect) const {
    if (!settings || !settings->viewmodel) return;
    if (!v.alive || v.planting || v.defusing) return;
    int w = v.curWeapon;
    if (w < 0 || w >= WPN_COUNT) return;
    if (v.scoped && w == WPN_SNIPER) return;
    (void)aspect;

    Camera3D vm{};
    vm.position = V3(0, 0, 0);
    vm.target = V3(0, 0, -1);
    vm.up = V3(0, 1, 0);
    vm.fovy = 58.0f;
    vm.projection = CAMERA_PERSPECTIVE;

    int side = m.side[v.team];
    Color sleeve = side == SIDE_ATTACK ? Col(112, 90, 66) : Col(62, 78, 100);
    Color gloves = Col(30, 32, 38);

    float speed = Len2(v.vel);
    float moveAmt = Clamp01(speed / 5.2f) * (v.onGround ? 1.0f : 0.35f);
    float ph = v.stepAccum / 2.25f * 2.0f * kPi;
    float bobX = std::sin(ph) * 0.013f * moveAmt + std::sin(time * 1.35f) * 0.0022f;
    float bobY = std::fabs(std::cos(ph)) * 0.012f * moveAmt + std::sin(time * 1.85f) * 0.002f;

    float lower = 0.0f, pitchRot = 0.0f, yawRot = 0.0f, rollRot = 0.0f;
    float eqRemain = v.equipEnd - m.matchTime;
    if (eqRemain > 0.0f) lower += Clamp01(eqRemain / 0.30f) * 0.26f;
    float since = m.matchTime - v.lastShotTime;
    bool gun = IsGun(w);
    if (v.reloading) {
        lower += 0.13f + 0.025f * std::sin(time * 20.0f);
        rollRot += 24.0f;
        pitchRot -= 14.0f;
    }
    float kick = 0.0f, rotKick = 0.0f;
    if (gun && since >= 0.0f) {
        kick = std::exp(-since * 19.0f) * 0.05f;
        rotKick = std::exp(-since * 13.0f) * 5.0f;
    }

    float bx = 0.155f, by = -0.168f, bz = -0.32f;
    if (w == WPN_KNIFE) { bx = 0.205f; by = -0.175f; bz = -0.30f; }
    if (IsGrenade(w)) { bx = 0.19f; by = -0.15f; bz = -0.28f; }

    glClear(GL_DEPTH_BUFFER_BIT);
    BeginMode3D(vm);

    rlPushMatrix();
    rlTranslatef(bx + bobX, by - bobY - lower, bz + kick);
    rlRotatef(pitchRot + rotKick, 1.0f, 0.0f, 0.0f);
    rlRotatef(yawRot, 0.0f, 1.0f, 0.0f);
    rlRotatef(rollRot, 0.0f, 0.0f, 1.0f);

    if (gun) {
        DrawHeldWeaponShapes(w);
        float mz = GunMuzzleZ(w);
        // hands + sleeves
        DrawCylinderEx(V3(0.14f, -0.30f, -0.02f), V3(-0.025f, -0.075f, 0.02f), 0.066f, 0.052f, 6, sleeve);
        DrawSphereEx(V3(-0.018f, -0.052f, 0.0f), 0.055f, 5, 6, gloves);
        float lz = GunLeftHandZ(w);
        DrawCylinderEx(V3(-0.26f, -0.33f, -0.12f), V3(-0.045f, -0.02f, lz + 0.03f), 0.068f, 0.052f, 6, sleeve);
        DrawSphereEx(V3(-0.035f, -0.008f, lz), 0.052f, 5, 6, gloves);
        // muzzle flash
        if (since >= 0.0f && since < 0.05f) {
            float f = 1.0f - since / 0.05f;
            float rnd = 0.75f + 0.25f * std::sin(time * 173.0f);
            Vector3 mp = V3(0.0f, 0.036f, mz);
            DrawSphereEx(mp, (0.045f + 0.03f * rnd) * f, 4, 6, Col(255, 238, 164));
            DrawCube(mp, 0.19f * f, 0.035f * f, 0.035f * f, Col(255, 212, 118));
            DrawCube(mp, 0.035f * f, 0.19f * f, 0.035f * f, Col(255, 212, 118));
            DrawCube(mp + V3(0, 0, -0.09f * f), 0.04f * f, 0.04f * f, 0.22f * f, Col(255, 186, 84));
            DrawCube(mp + V3(0.06f, 0.05f, -0.05f), 0.025f, 0.025f, 0.16f, Col(255, 170, 70));
            DrawCube(mp + V3(-0.06f, -0.02f, -0.05f), 0.025f, 0.025f, 0.16f, Col(255, 170, 70));
        }
    } else if (w == WPN_KNIFE) {
        if (since >= 0.0f && since < 0.32f) {
            float t = since / 0.32f;
            float sw = std::sin(t * kPi);
            rlTranslatef(-0.10f * sw, 0.03f * sw, -0.14f * sw);
            rlRotatef(-58.0f + 118.0f * EaseOut(t), 0.0f, 1.0f, 0.0f);
            rlRotatef(-45.0f * sw, 0.0f, 0.0f, 1.0f);
        } else {
            rlRotatef(14.0f, 0.0f, 1.0f, 0.0f);
        }
        DrawKnifeShapes();
        DrawCylinderEx(V3(0.14f, -0.30f, -0.02f), V3(-0.01f, -0.06f, 0.02f), 0.066f, 0.052f, 6, sleeve);
        DrawSphereEx(V3(-0.005f, -0.045f, 0.0f), 0.056f, 5, 6, gloves);
        DrawCylinderEx(V3(-0.26f, -0.33f, -0.10f), V3(-0.13f, -0.14f, -0.06f), 0.066f, 0.052f, 6, sleeve);
        DrawSphereEx(V3(-0.12f, -0.125f, -0.055f), 0.052f, 5, 6, gloves);
    } else {
        float sinceThrow = m.matchTime - v.lastThrowTime;
        bool thrown = sinceThrow >= 0.0f && sinceThrow < 0.32f;
        if (thrown) {
            float t = sinceThrow / 0.32f;
            float sw = std::sin(t * kPi);
            rlTranslatef(-0.06f * sw, 0.06f * sw, -0.20f * sw);
            rlRotatef(24.0f * sw, 0.0f, 1.0f, 0.0f);
        }
        if (!thrown) DrawGrenadeShapes(w);
        DrawCylinderEx(V3(0.14f, -0.30f, -0.02f), V3(-0.01f, -0.075f, -0.01f), 0.066f, 0.052f, 6, sleeve);
        DrawSphereEx(V3(-0.006f, -0.05f, -0.01f), 0.056f, 5, 6, gloves);
        DrawCylinderEx(V3(-0.25f, -0.32f, -0.08f), V3(-0.09f, -0.11f, -0.035f), 0.066f, 0.052f, 6, sleeve);
        DrawSphereEx(V3(-0.08f, -0.10f, -0.03f), 0.052f, 5, 6, gloves);
    }

    rlPopMatrix();
    EndMode3D();
}

// ===========================================================================
// Scene assembly
// ===========================================================================
namespace {

void DrawParticlesAndFx(const Match& m, float time) {
    // decals (bullet holes)
    for (const auto& d : m.decals) {
        Vector3 p = d.pos + d.normal * 0.012f;
        DrawCube(p, 0.055f, 0.012f, 0.055f, Col(22, 20, 20, 200));
    }
    // planted / dropped bomb
    if (m.bomb.planted) {
        Vector3 b = V3(m.bomb.pos.x, 0.0f, m.bomb.pos.y);
        DrawCube(b + V3(0, 0.03f, 0), 0.36f, 0.05f, 0.28f, Col(30, 32, 36));
        DrawCube(b + V3(0, 0.11f, 0), 0.26f, 0.13f, 0.18f, Col(64, 70, 54));
        DrawCube(b + V3(-0.08f, 0.145f, -0.095f), 0.07f, 0.07f, 0.05f, Col(120, 54, 44));
        DrawCube(b + V3(0.07f, 0.175f, 0.0f), 0.05f, 0.035f, 0.1f, Col(40, 42, 48));
        float rate = 6.0f + (40.0f - m.bomb.timer) * 0.55f;
        float blink = 0.5f + 0.5f * std::sin(time * rate);
        float rr = 0.028f + 0.022f * blink;
        DrawSphereEx(b + V3(0.07f, 0.205f, 0.0f), rr, 4, 6, Col(255, (int)(50 + 110 * blink), 40));
        if (blink > 0.55f) DrawSphereEx(b + V3(0.07f, 0.205f, 0.0f), rr * 2.1f, 4, 6, Col(255, 70, 40, 60));
    } else if (m.bomb.dropped) {
        Vector3 b = V3(m.bomb.dropPos.x, 0.06f, m.bomb.dropPos.y);
        DrawCube(b, 0.3f, 0.12f, 0.22f, Col(64, 70, 54));
        DrawCube(b + V3(0, 0.02f, 0), 0.32f, 0.04f, 0.06f, Col(34, 36, 40));
        float blink = 0.5f + 0.5f * std::sin(time * 6.0f);
        DrawSphereEx(b + V3(0.08f, 0.085f, 0.0f), 0.03f + 0.015f * blink, 4, 6, Col(255, (int)(120 + 90 * blink), 50));
    }
    // live grenades
    for (const auto& g : m.grenades) {
        Color body = g.weapon == WPN_HE ? Col(84, 96, 62) : (g.weapon == WPN_FLASH ? Col(130, 134, 140) : Col(88, 96, 102));
        Color band = g.weapon == WPN_HE ? Col(220, 82, 48) : (g.weapon == WPN_FLASH ? Col(240, 202, 70) : Col(72, 168, 214));
        DrawSphereEx(g.pos, 0.06f, 5, 6, body);
        DrawCube(g.pos, 0.13f, 0.024f, 0.13f, band);
        DrawCylinderEx(g.pos + V3(0, 0.05f, 0), g.pos + V3(0, 0.09f, 0), 0.02f, 0.018f, 5, Col(170, 176, 184));
    }
    // corpses
    for (const auto& c : m.corpses) DrawCorpseModel(c, SideAccent(c.side));
    // particles
    for (const auto& p : m.particles) {
        float lifeFrac = Clamp01(p.life / std::max(0.01f, p.maxLife));
        if (p.kind == 2) {
            float grow = 1.0f + (1.0f - lifeFrac) * 0.9f;
            Color c = p.color; c.a = (unsigned char)(p.color.a * Clamp01(lifeFrac * 1.6f));
            DrawSphereEx(p.pos, p.size * grow, 5, 6, c);
        } else if (p.kind == 4) {
            float sz = p.size * (0.5f + 0.5f * lifeFrac);
            Color c = p.color; c.a = (unsigned char)(Clamp01(lifeFrac * 2.2f) * 235.0f);
            DrawSphereEx(p.pos, sz, 4, 6, c);
        } else {
            DrawCube(p.pos, p.size, p.size, p.size, p.color);
        }
    }
    // tracers
    for (const auto& t : m.tracers) {
        float f = Clamp01((t.expire - m.matchTime) / 0.085f);
        Color c = t.color; c.a = (unsigned char)(f * t.color.a);
        DrawLine3D(t.a, t.b, c);
        DrawLine3D(t.a + V3(0, 0.012f, 0), t.b + V3(0, 0.012f, 0), c);
    }
    // smoke clouds (drawn last so alpha blends over characters)
    for (const auto& s : m.smokes) {
        float grow = Clamp01(s.radius / std::max(0.1f, s.maxRadius));
        float fade = Clamp01(s.timeLeft / 1.5f) * Clamp01(s.age / 0.35f);
        float baseA = 150.0f * fade * (0.35f + 0.65f * grow);
        float r = s.radius;
        for (int i = 0; i < 9; i++) {
            float ang = i * 2.399f + s.age * 0.22f * ((i & 1) ? 1.0f : -1.0f);
            float rad = (i < 3) ? 0.0f : (0.42f + 0.12f * (i % 3)) * r;
            float hy = (i == 0) ? 1.2f : (0.7f + 0.28f * ((i * 7) % 5));
            float sz = (i < 3) ? 0.72f : 0.62f;
            Vector3 c3 = s.pos + V3(std::cos(ang) * rad, hy + std::sin(s.age * 0.6f + i) * 0.18f, std::sin(ang) * rad);
            int a = (int)(baseA * (i < 3 ? 0.95f : 0.78f));
            Color col = (i & 1) ? Col(224, 226, 228, a) : Col(204, 206, 210, a);
            DrawSphereEx(c3, r * sz, 6, 8, col);
        }
        // ground skirt
        DrawSphereEx(s.pos + V3(0, 0.5f, 0), r * 0.86f, 6, 8, Col(212, 212, 210, (int)(baseA * 0.78f)));
    }
}

void DrawPlayers3D(const Match& m, const Player* view, float time) {
    int viewId = view ? view->id : -1;
    for (int i = 0; i < kMaxPlayers; i++) {
        const Player& p = m.players[i];
        if (!p.alive) continue;
        if (p.id == viewId && p.team == -1) continue;
        if (p.id == viewId) continue; // own body / spectated body hidden in first-person
        bool carrier = (m.bomb.carrier == p.id && !m.bomb.planted);
        DrawOperatorModel(p, m.side[p.team], carrier, time);
    }
}

} // namespace

void Renderer::RenderMatch(Match& m, const World& world, float time) {
    if (!ready || !m.map) return;
    EnsureTarget();
    BeginTextureMode(target);
    Camera3D cam = BuildCamera(m, time);
    DrawSky(*m.map, cam, time, targetW, targetH);
    BeginMode3D(cam);
    for (int mm = 0; mm < M_COUNT; mm++) {
        if (world.hasModel[mm]) DrawModel(world.models[mm], V3(0, 0, 0), 1.0f, WHITE);
    }
    Player* view = m.Spectated();
    if (!view) view = &m.players[m.humanIndex];
    DrawPlayers3D(m, view, time);
    DrawParticlesAndFx(m, time);
    EndMode3D();
    DrawViewModel(m, *view, time, (float)targetW / (float)targetH);
    EndTextureMode();
}

void Renderer::RenderMenuBackdrop(const World& world, float time) {
    if (!ready || !world.def) return;
    EnsureTarget();
    BeginTextureMode(target);
    Camera3D cam = MenuCamera(*world.def, time);
    DrawSky(*world.def, cam, time, targetW, targetH);
    BeginMode3D(cam);
    for (int mm = 0; mm < M_COUNT; mm++) {
        if (world.hasModel[mm]) DrawModel(world.models[mm], V3(0, 0, 0), 1.0f, WHITE);
    }
    EndMode3D();
    EndTextureMode();
}

} // namespace bp
