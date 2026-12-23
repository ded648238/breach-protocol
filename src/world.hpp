#pragma once
#include "core.hpp"
#include <vector>
#include <array>

namespace bp {

// Visual / surface materials. Each has a procedurally generated tiling texture.
enum MatId {
    M_SANDSTONE = 0,
    M_PLASTER,
    M_BRICK,
    M_CONCRETE,
    M_SAND_FLOOR,
    M_STONE_FLOOR,
    M_ASPHALT,
    M_WOOD,
    M_METAL,
    M_CONTAINER_RUST,
    M_CONTAINER_TEAL,
    M_CONTAINER_BLUE,
    M_DARK,
    M_SANDBAG,
    M_ROOF,
    M_LAMP,
    M_COUNT
};

struct FloorRect {
    int x0, z0, x1, z1;
    int mat;
};

struct BoxDef {
    float x0, y0, z0, x1, y1, z1;
    int mat;
    bool solid = true;
    float shade = 1.0f;
};

struct SiteDef {
    float x0, z0, x1, z1;    // rect on the ground plane
    Vector2 preferredPlant;  // sweet spot for bots (validated by builder)
    Vector2 center;
};

struct MapDef {
    std::string id;
    std::string name;
    std::string tagline;
    int w = 0, h = 0;
    float wallH = 4.65f;
    int wallMat = M_SANDSTONE;
    int baseFloorMat = M_SAND_FLOOR;
    int outsideMat = M_ASPHALT;
    int trimMat = M_DARK;
    std::vector<FloorRect> floors;
    std::vector<BoxDef> boxes; // props + skyline + roofs, not boundary walls
    Vector2 attackSpawns[kTeamSize];
    Vector2 defendSpawns[kTeamSize];
    SiteDef sites[2];
    Vector2 lurkerHold;
    Vector2 rotatorHold;
    Vector2 rotatorLook;
    // Preferred pre-plant anchor positions per site ([site][pair]) and the choke they watch.
    Vector2 defenderSpots[2][2];
    Vector2 defenderLooks[2][2];
    // sky / atmosphere
    Color skyTop;
    Color skyBottom;
    Color horizonGlow;
    Color sunColor;
    Vector3 sunDir; // direction light travels (from sun towards scene), normalized
    int qualityHint = 0;
};

const MapDef& GetMapDef(int index);
int MapCount();

struct World {
    const MapDef* def = nullptr;
    int w = 0, h = 0;

    std::vector<uint8_t> floorMat; // w*h, 255 = void
    std::vector<uint8_t> nav;      // w*h, 1 = bot-walkable
    std::vector<AABB> solids;
    std::vector<std::vector<int>> siteCells; // per-site nav cell indices
    std::array<Model, M_COUNT> models{};
    std::array<bool, M_COUNT> hasModel{};
    bool meshesBuilt = false;

    void Build(const MapDef& d, const Texture2D* textures);
    void UnloadMeshes();

    bool InBounds(int x, int z) const { return x >= 0 && z >= 0 && x < w && z < h; }
    bool IsFloorCell(int x, int z) const { return InBounds(x, z) && floorMat[z * w + x] != 255; }
    bool IsNavCell(int x, int z) const { return InBounds(x, z) && nav[z * w + x] != 0; }
    bool CellAt(Vector2 p, int& x, int& z) const {
        x = (int)std::floor(p.x); z = (int)std::floor(p.y);
        return InBounds(x, z);
    }
    bool NavCellAt(Vector2 p) const { int x, z; return CellAt(p, x, z) && nav[z * w + x] != 0; }
    bool IsInsideSite(int site, Vector2 p) const;
    bool InAnySite(Vector2 p) const { return IsInsideSite(0, p) || IsInsideSite(1, p); }
    int SiteIndexAt(Vector2 p) const { return IsInsideSite(0, p) ? 0 : (IsInsideSite(1, p) ? 1 : -1); }

    void ResolveCircle(Vector2& pos, float radius) const;
    bool CircleFree(Vector2 pos, float radius) const;
    RayHit Raycast(Vector3 origin, Vector3 dir, float maxDist, bool includeGround = true) const;
    bool LineBlocked(Vector3 a, Vector3 b) const;

    Vector2 NearestNavPoint(Vector2 p, float maxRadius = 8.0f) const;
    bool NavLineClear(Vector2 a, Vector2 b) const;
    // True if a circle of `radius` can slide along the straight segment a-b without touching any low solid.
    bool PathClear(Vector2 a, Vector2 b, float radius = 0.39f) const;
    bool FindPath(Vector2 from, Vector2 to, std::vector<Vector2>& outPath) const;
    Vector2 RandomSitePoint(int site, bool preferPlant) const;
    Vector2 ClampToFloor(Vector2 p) const;
};

} // namespace bp
