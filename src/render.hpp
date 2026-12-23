#pragma once
#include "core.hpp"
#include "world.hpp"
#include "match.hpp"

namespace bp {

struct RenderSettings {
    int quality = 1;       // 0 low, 1 medium, 2 high
    float fov = 62.0f;     // vertical field of view, degrees
    bool showFps = false;
    bool viewmodel = true;
};

enum { TEX_OK = 0 };

class Renderer {
public:
    bool ready = false;
    RenderSettings* settings = nullptr;
    Texture2D textures[M_COUNT]{};
    RenderTexture2D target{};
    Texture2D radarTex[2]{};
    int radarCell[2]{ 5, 5 };
    int radarW[2]{ 0, 0 }, radarH[2]{ 0, 0 };
    Texture2D scopeTex{};
    int targetW = 960, targetH = 540;

    void Init(RenderSettings* s);
    void Shutdown();
    void SetQuality(int quality);
    void EnsureTarget();
    void BuildRadar(int mapIdx, const World& w);

    Camera3D BuildCamera(Match& m, float time) const;
    Camera3D MenuCamera(const MapDef& map, float time) const;

    // Renders the complete 3D frame (sky, world, entities, viewmodel) into `target`.
    void RenderMatch(Match& m, const World& world, float time);
    void RenderMenuBackdrop(const World& world, float time);

    // Blit the render target onto the current framebuffer (real pixels).
    void DrawTarget(int winW, int winH) const;

private:
    void DrawSky(const MapDef& map, const Camera3D& cam, float time, int W, int H) const;
    void DrawViewModel(const Match& m, const Player& v, float time, float aspect) const;
};

// World-space drawing helpers (also used by the viewmodel pass).
void DrawOperatorModel(const Player& p, int side, bool bombCarrier, float time);
void DrawCorpseModel(const Corpse& c, Color accent);
Color SideAccent(int side);
Color TeamUniform(int side, float shade = 1.0f);

} // namespace bp
