#include "world.hpp"
#include <queue>
#include <cstdio>
#include <cstdlib>

namespace bp {

namespace {

struct MapBuilder {
    MapDef m;

    MapBuilder(const char* id, const char* name, const char* tag, int w, int h) {
        m.id = id; m.name = name; m.tagline = tag; m.w = w; m.h = h;
    }

    void floor(int x0, int z0, int x1, int z1, int mat) {
        m.floors.push_back(FloorRect{ x0, z0, x1, z1, mat });
    }
    void box(float x0, float y0, float z0, float x1, float y1, float z1, int mat, bool solid, float shade = 1.0f) {
        BoxDef b; b.x0 = x0; b.y0 = y0; b.z0 = z0; b.x1 = x1; b.y1 = y1; b.z1 = z1; b.mat = mat; b.solid = solid; b.shade = shade;
        m.boxes.push_back(b);
    }
    void prop(float cx, float cz, float w, float d, float h, int mat, float y0 = 0.0f, float shade = 1.0f) {
        box(cx - w * 0.5f, y0, cz - d * 0.5f, cx + w * 0.5f, y0 + h, cz + d * 0.5f, mat, true, shade);
    }
    void deco(float x0, float y0, float z0, float x1, float y1, float z1, int mat, float shade = 1.0f) {
        box(x0, y0, z0, x1, y1, z1, mat, false, shade);
    }
    void posts(float x0, float z0, float x1, float z1, float y0, float y1, float t, int mat) {
        float e = 0.025f;
        deco(x0 - e, y0, z0 - e, x0 + t, y1, z0 + t, mat, 0.9f);
        deco(x1 - t, y0, z0 - e, x1 + e, y1, z0 + t, mat, 0.85f);
        deco(x0 - e, y0, z1 - t, x0 + t, y1, z1 + e, mat, 0.9f);
        deco(x1 - t, y0, z1 - t, x1 + e, y1, z1 + e, mat, 0.85f);
    }
    void rails(float x0, float z0, float x1, float z1, float y, float t, float h, int mat) {
        float e = 0.025f;
        deco(x0 - e, y, z0 - e, x1 + e, y + h, z0 + t, mat, 0.92f);
        deco(x0 - e, y, z1 - t, x1 + e, y + h, z1 + e, mat, 0.84f);
        deco(x0 - e, y, z0 + t, x0 + t, y + h, z1 - t, mat, 0.9f);
        deco(x1 - t, y, z0 + t, x1 + e, y + h, z1 - t, mat, 0.84f);
    }
    void crate(float cx, float cz, float s, float h, float y0 = 0.0f) {
        float x0 = cx - s * 0.5f, x1 = cx + s * 0.5f, z0 = cz - s * 0.5f, z1 = cz + s * 0.5f;
        box(x0, y0, z0, x1, y0 + h, z1, M_WOOD, true, 1.0f);
        float t = std::min(0.11f, s * 0.09f);
        posts(x0, z0, x1, z1, y0, y0 + h, t, M_DARK);
        rails(x0, z0, x1, z1, y0 + h - t, t * 0.85f, t, M_DARK);
        rails(x0, z0, x1, z1, y0 + 0.02f, t * 0.7f, t * 0.8f, M_DARK);
    }
    void stackedCrate(float cx, float cz, float s, float h) {
        crate(cx, cz, s, h);
        crate(cx + 0.08f, cz - 0.05f, s * 0.62f, s * 0.55f, h);
    }
    void container(float cx, float cz, float w, float d, float h, int mat, float y0 = 0.0f) {
        float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f, z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
        box(x0, y0, z0, x1, y0 + h, z1, mat, true, 1.0f);
        float t = 0.14f;
        posts(x0, z0, x1, z1, y0, y0 + h, t, M_DARK);
        rails(x0, z0, x1, z1, y0 + 0.02f, t * 0.75f, t, M_DARK);
        rails(x0, z0, x1, z1, y0 + h - t, t * 0.75f, t, M_DARK);
    }
    void barrier(float cx, float cz, float w, float d, float h, int mat = M_SANDBAG) {
        float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f, z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
        box(x0, 0, z0, x1, h, z1, mat, true, 1.0f);
        // little lip on top to break the silhouette
        deco(x0 + 0.04f, h, z0 + 0.04f, x1 - 0.04f, h + 0.06f, z1 - 0.04f, M_DARK, 0.9f);
    }
    void pillar(float cx, float cz, float s) { pillar(cx, cz, s, m.wallH, M_CONCRETE); }
    void pillar(float cx, float cz, float s, float h, int mat = M_CONCRETE) {
        float hw = s * 0.5f;
        prop(cx, cz, s, s, h, mat);
        box(cx - hw - 0.08f, 0, cz - hw - 0.08f, cx + hw + 0.08f, 0.25f, cz + hw + 0.08f, M_CONCRETE, false, 0.82f);
        box(cx - hw - 0.06f, h - 0.22f, cz - hw - 0.06f, cx + hw + 0.06f, h, cz + hw + 0.06f, M_CONCRETE, false, 0.95f);
    }
    void roof(float x0, float z0, float x1, float z1, float y, float thick = 0.3f, int mat = M_ROOF) {
        deco(x0, y, z0, x1, y + thick, z1, mat, 0.95f);
    }
    void lamp(float cx, float cy, float cz, float w = 0.9f, float d = 0.28f) {
        deco(cx - w * 0.5f, cy, cz - d * 0.5f, cx + w * 0.5f, cy + 0.07f, cz + d * 0.5f, M_LAMP, 1.0f);
    }
    void skyline(float x0, float z0, float x1, float z1, float h, int mat, float shade = 0.82f) {
        box(x0, 0, z0, x1, h, z1, mat, false, shade);
        deco(x0 - 0.12f, h, z0 - 0.12f, x1 + 0.12f, h + 0.22f, z1 + 0.12f, M_DARK, 0.75f);
    }
    void spawns(Vector2 t[5], Vector2 ct[5]) {
        for (int i = 0; i < 5; i++) { m.attackSpawns[i] = t[i]; m.defendSpawns[i] = ct[i]; }
    }
    void site(int idx, float x0, float z0, float x1, float z1, Vector2 preferred) {
        m.sites[idx].x0 = x0; m.sites[idx].z0 = z0; m.sites[idx].x1 = x1; m.sites[idx].z1 = z1;
        m.sites[idx].preferredPlant = preferred;
        m.sites[idx].center = V2((x0 + x1) * 0.5f, (z0 + z1) * 0.5f);
    }
};

// ---------------------------------------------------------------------------
// FORT — sun-baked desert outpost. A site east, B site west, mid doors.
// ---------------------------------------------------------------------------
MapDef BuildFort() {
    MapBuilder b("fort", "ФОРТ", "ПЫЛЬНЫЙ ПЛАЦДАРМ", 64, 52);
    b.m.wallH = 4.65f;
    b.m.wallMat = M_SANDSTONE;
    b.m.baseFloorMat = M_SAND_FLOOR;
    b.m.outsideMat = M_SAND_FLOOR;
    b.m.trimMat = M_DARK;
    b.m.skyTop = Col(58, 122, 194);
    b.m.skyBottom = Col(244, 214, 166);
    b.m.horizonGlow = Col(255, 226, 172);
    b.m.sunColor = Col(255, 242, 208);
    b.m.sunDir = Norm3D(V3(0.45f, -0.8f, 0.35f));

    b.floor(18, 40, 46, 51, M_SAND_FLOOR);
    b.floor(46, 43, 51, 48, M_SAND_FLOOR);
    b.floor(51, 21, 59, 44, M_SAND_FLOOR);
    b.floor(43, 4, 63, 22, M_STONE_FLOOR);
    b.floor(22, 1, 43, 11, M_STONE_FLOOR);
    b.floor(27, 11, 35, 40, M_SAND_FLOOR);
    b.floor(35, 16, 43, 20, M_SAND_FLOOR);
    b.floor(1, 6, 21, 23, M_STONE_FLOOR);
    b.floor(21, 15, 27, 19, M_STONE_FLOOR);
    b.floor(14, 3, 22, 7, M_STONE_FLOOR);
    b.floor(8, 22, 14, 44, M_STONE_FLOOR);
    b.floor(14, 43, 18, 48, M_STONE_FLOOR);

    Vector2 ts[5] = { V2(25, 47), V2(28.5f, 47.6f), V2(32, 47), V2(35.5f, 47.6f), V2(39, 47) };
    Vector2 cs[5] = { V2(25, 4.7f), V2(28.5f, 4.2f), V2(32, 5.0f), V2(35.5f, 4.2f), V2(39, 4.7f) };
    b.spawns(ts, cs);

    b.site(0, 45, 6, 61.5f, 21, V2(57.4f, 11.4f));
    b.site(1, 2, 7, 20, 22, V2(9.6f, 11.4f));
    b.m.lurkerHold = V2(37.2f, 17.2f);
    // Rotator watches the mid gap from the CT side and can swing to either site.
    b.m.rotatorHold = V2(28.9f, 8.3f);
    b.m.rotatorLook = V2(30.5f, 20.0f);
    b.m.defenderSpots[0][0] = V2(55.1f, 9.1f);  b.m.defenderSpots[0][1] = V2(59.9f, 13.5f);
    b.m.defenderSpots[1][0] = V2(7.3f, 9.1f);   b.m.defenderSpots[1][1] = V2(12.1f, 13.5f);
    b.m.defenderLooks[0][0] = V2(54.5f, 23.0f); b.m.defenderLooks[0][1] = V2(55.5f, 23.0f);
    b.m.defenderLooks[1][0] = V2(10.5f, 23.0f); b.m.defenderLooks[1][1] = V2(10.5f, 23.0f);

    // --- T spawn -----------------------------------------------------------
    b.crate(22.3f, 43.4f, 1.6f, 1.5f);
    b.crate(41.6f, 44.2f, 1.4f, 1.4f);
    b.barrier(31.0f, 42.2f, 3.0f, 0.55f, 1.0f);

    // --- Long A ------------------------------------------------------------
    b.crate(48.6f, 47.15f, 1.15f, 1.15f);
    b.crate(56.7f, 26.0f, 1.8f, 1.8f);
    b.container(57.0f, 31.6f, 3.2f, 2.2f, 2.6f, M_CONTAINER_RUST);
    b.barrier(52.7f, 28.4f, 2.4f, 0.55f, 1.0f);
    b.crate(54.2f, 36.6f, 1.4f, 1.4f);
    b.crate(57.9f, 23.3f, 1.1f, 1.1f);

    // --- A site ------------------------------------------------------------
    b.crate(48.0f, 7.9f, 2.0f, 2.0f);
    b.container(59.0f, 7.0f, 4.2f, 2.2f, 2.8f, M_CONTAINER_TEAL);
    b.crate(52.1f, 12.5f, 1.6f, 1.6f);
    b.barrier(55.8f, 14.9f, 3.0f, 0.55f, 1.05f);
    b.crate(48.3f, 18.8f, 1.7f, 1.7f);
    b.crate(60.2f, 17.6f, 1.8f, 1.8f);
    b.barrier(56.6f, 19.6f, 2.6f, 0.5f, 1.0f);
    // Container screening the middle of the Long A mouth: no free long-range sightline
    // from the plant straight up the lane.
    b.container(56.6f, 19.9f, 4.4f, 2.4f, 2.6f, M_CONTAINER_TEAL);
    b.pillar(45.2f, 5.2f, 0.8f);
    b.pillar(61.0f, 20.4f, 0.8f);
    // canopy over the CT-side edge of A
    b.roof(43.2f, 4.0f, 47.2f, 10.2f, 4.65f, 0.3f);
    b.lamp(45.2f, 4.42f, 7.0f);

    // --- CT spawn ----------------------------------------------------------
    b.crate(24.5f, 8.4f, 1.5f, 1.5f);
    b.crate(40.6f, 2.5f, 1.5f, 1.5f);
    b.barrier(32.0f, 9.2f, 2.8f, 0.5f, 1.0f);

    // --- Mid ---------------------------------------------------------------
    // Three offset door frames make a dog-leg corridor: no straight sightline between the spawns.
    // North arch (gap on the west side, x 27..30.6).
    b.box(30.6f, 0, 12.5f, 35.0f, 4.65f, 15.5f, M_SANDSTONE, true, 0.96f);
    b.roof(27.0f, 12.5f, 35.0f, 15.5f, 4.65f, 0.34f);
    b.lamp(28.8f, 4.44f, 14.0f, 1.1f);
    // Middle arch (gap on the east side, x 31.4..35).
    b.box(27.0f, 0, 20.0f, 31.4f, 4.65f, 23.0f, M_SANDSTONE, true, 0.95f);
    b.roof(27.0f, 20.0f, 35.0f, 23.0f, 4.65f, 0.34f);
    b.lamp(33.0f, 4.44f, 21.5f, 1.1f);
    // South chokepoint walls (mid doors, gap in the centre x 30..33).
    b.box(27.0f, 0, 30.0f, 30.0f, 4.65f, 33.0f, M_SANDSTONE, true, 0.96f);
    b.box(33.0f, 0, 30.0f, 35.0f, 4.65f, 33.0f, M_SANDSTONE, true, 0.96f);
    b.roof(27.0f, 30.0f, 35.0f, 33.0f, 4.65f, 0.36f);
    b.lamp(31.5f, 4.42f, 31.5f, 1.2f);
    b.crate(28.4f, 26.4f, 1.4f, 1.4f);
    b.barrier(30.6f, 24.4f, 2.6f, 0.5f, 1.0f);
    b.crate(33.7f, 36.2f, 1.4f, 1.4f);
    b.crate(28.4f, 18.2f, 1.2f, 1.2f);

    // --- Connector A (mid -> A) -------------------------------------------
    b.crate(36.9f, 19.15f, 1.15f, 1.15f);
    b.roof(36.0f, 16.0f, 42.2f, 20.0f, 4.65f, 0.3f);
    b.lamp(39.2f, 4.45f, 18.0f);

    // --- B connector (mid -> B) -------------------------------------------
    b.crate(25.0f, 18.35f, 1.1f, 1.1f);
    b.roof(21.0f, 15.0f, 26.0f, 19.0f, 4.65f, 0.3f);
    b.lamp(23.6f, 4.45f, 17.0f);

    // --- B site ------------------------------------------------------------
    b.crate(4.2f, 9.0f, 2.0f, 2.0f);
    b.container(6.0f, 20.0f, 4.0f, 2.2f, 2.6f, M_CONTAINER_BLUE);
    b.crate(13.4f, 9.4f, 1.6f, 1.6f);
    b.barrier(12.0f, 15.6f, 3.2f, 0.55f, 1.0f);
    b.crate(18.1f, 19.7f, 1.6f, 1.6f);
    b.crate(17.9f, 7.4f, 1.4f, 1.4f);
    b.pillar(3.2f, 17.4f, 0.85f);
    b.roof(1.0f, 6.0f, 7.0f, 11.6f, 4.65f, 0.34f);
    b.lamp(4.0f, 4.42f, 9.2f);
    // Loading screen between the tunnel mouth and the plant: attackers emerge on the east side.
    b.container(9.7f, 19.9f, 3.4f, 2.4f, 2.6f, M_CONTAINER_RUST);
    // a small awning near the tunnel mouth of B
    b.roof(14.0f, 20.0f, 21.0f, 23.0f, 4.65f, 0.3f);
    b.lamp(17.2f, 4.45f, 21.4f);

    // --- CT -> B corridor --------------------------------------------------
    b.roof(15.0f, 3.0f, 21.0f, 7.0f, 4.65f, 0.3f);
    b.lamp(18.0f, 4.45f, 5.0f);

    // --- B tunnel ----------------------------------------------------------
    b.roof(8.0f, 24.0f, 14.0f, 41.0f, 4.65f, 0.32f);
    b.lamp(11.0f, 4.42f, 27.5f, 1.0f);
    b.lamp(11.0f, 4.42f, 33.0f, 1.0f);
    b.lamp(11.0f, 4.42f, 38.5f, 1.0f);
    b.crate(9.15f, 31.4f, 1.2f, 1.2f);
    b.crate(12.85f, 36.6f, 1.2f, 1.2f);

    // --- skyline (visual only) --------------------------------------------
    b.skyline(-9.5f, 4.0f, -1.4f, 19.0f, 9.0f, M_SANDSTONE, 0.82f);
    b.skyline(-9.5f, 24.0f, -1.4f, 34.0f, 6.6f, M_PLASTER, 0.86f);
    b.skyline(-9.0f, 38.0f, -1.4f, 49.0f, 8.0f, M_SANDSTONE, 0.8f);
    b.skyline(64.6f, 2.0f, 73.0f, 15.0f, 10.0f, M_SANDSTONE, 0.82f);
    b.skyline(64.6f, 20.0f, 72.0f, 30.0f, 6.8f, M_PLASTER, 0.84f);
    b.skyline(64.6f, 36.0f, 72.0f, 47.0f, 8.5f, M_SANDSTONE, 0.8f);
    b.skyline(4.0f, 53.0f, 16.0f, 60.0f, 8.5f, M_SANDSTONE, 0.82f);
    b.skyline(21.0f, 53.0f, 33.0f, 61.0f, 6.5f, M_PLASTER, 0.86f);
    b.skyline(43.0f, 53.0f, 57.0f, 60.0f, 9.5f, M_SANDSTONE, 0.8f);
    b.skyline(15.0f, -7.5f, 28.0f, -1.4f, 9.5f, M_SANDSTONE, 0.84f);
    b.skyline(33.0f, -7.5f, 47.0f, -1.4f, 7.5f, M_PLASTER, 0.86f);
    // Tall watch tower silhouette (visual)
    b.skyline(-8.5f, 44.0f, -4.5f, 48.0f, 13.0f, M_SANDSTONE, 0.8f);

    return b.m;
}

// ---------------------------------------------------------------------------
// DEPOT — dusk industrial yard. Shipping containers, covered warehouse B.
// ---------------------------------------------------------------------------
MapDef BuildDepot() {
    MapBuilder b("depot", "ДЕПО", "ПРОМЫШЛЕННЫЙ ТЕРМИНАЛ", 60, 50);
    b.m.wallH = 4.7f;
    b.m.wallMat = M_CONCRETE;
    b.m.baseFloorMat = M_ASPHALT;
    b.m.outsideMat = M_ASPHALT;
    b.m.trimMat = M_DARK;
    b.m.skyTop = Col(22, 36, 68);
    b.m.skyBottom = Col(232, 142, 92);
    b.m.horizonGlow = Col(255, 176, 108);
    b.m.sunColor = Col(255, 204, 150);
    b.m.sunDir = Norm3D(V3(-0.4f, -0.75f, 0.4f));

    b.floor(18, 38, 42, 49, M_CONCRETE);  // T spawn
    b.floor(20, 1, 41, 11, M_CONCRETE);   // CT spawn
    b.floor(42, 4, 59, 22, M_ASPHALT);    // A yard
    b.floor(1, 5, 20, 22, M_CONCRETE);    // B warehouse
    b.floor(26, 11, 34, 39, M_ASPHALT);   // mid
    b.floor(48, 21, 56, 42, M_ASPHALT);   // long A
    b.floor(42, 41, 48, 46, M_ASPHALT);   // T spawn -> long passage
    b.floor(6, 21, 12, 43, M_ASPHALT);    // B tunnel
    b.floor(12, 42, 18, 47, M_ASPHALT);   // tunnel -> T spawn passage
    b.floor(34, 15, 43, 19, M_CONCRETE);  // connector A
    b.floor(20, 14, 26, 18, M_CONCRETE);  // connector B
    b.floor(41, 5, 44, 8, M_ASPHALT);     // CT -> A
    b.floor(17, 3, 21, 7, M_CONCRETE);    // CT -> B

    Vector2 ts[5] = { V2(22, 44.6f), V2(26, 45.6f), V2(30, 45.0f), V2(34, 45.6f), V2(38, 44.6f) };
    // Slots 0-1 hold A (east), slots 2-3 hold B (west), slot 4 is the rotator: spawn each
    // anchor pair on its own side of CT so both posts are fully set before the first contact.
    Vector2 cs[5] = { V2(38.2f, 5.6f), V2(34.8f, 4.9f), V2(23.2f, 5.6f), V2(26.8f, 5.0f), V2(31.0f, 5.4f) };
    b.spawns(ts, cs);

    b.site(0, 44, 6, 57.5f, 21, V2(50.0f, 11.6f));
    b.site(1, 2, 6, 19, 21, V2(9.8f, 13.4f));
    b.m.lurkerHold = V2(37.6f, 16.3f);
    // Rotator watches the mid gap from the CT side and can swing to either site.
    b.m.rotatorHold = V2(32.4f, 7.1f);
    b.m.rotatorLook = V2(30.0f, 20.0f);
    // A yard: one anchor hides behind the rust container/crate cluster on the east flank,
    // the other watches the plant from the south-west corner. B: one sits behind the
    // tunnel-mouth crate, the other peeks past the pillar on the east flank.
    b.m.defenderSpots[0][0] = V2(56.5f, 13.5f); b.m.defenderSpots[0][1] = V2(45.5f, 20.5f);
    b.m.defenderSpots[1][0] = V2(8.5f, 17.5f);  b.m.defenderSpots[1][1] = V2(17.5f, 15.2f);
    b.m.defenderLooks[0][0] = V2(51.5f, 23.0f); b.m.defenderLooks[0][1] = V2(51.0f, 23.0f);
    b.m.defenderLooks[1][0] = V2(11.0f, 23.0f); b.m.defenderLooks[1][1] = V2(11.5f, 22.5f);

    // --- T spawn -----------------------------------------------------------
    b.crate(21.0f, 46.6f, 1.6f, 1.6f);
    b.crate(39.1f, 46.8f, 1.6f, 1.6f);
    b.barrier(30.0f, 42.6f, 3.0f, 0.55f, 1.0f, M_CONCRETE);

    // --- Long A ------------------------------------------------------------
    b.container(53.3f, 29.8f, 2.2f, 4.4f, 2.6f, M_CONTAINER_BLUE);
    b.barrier(52.3f, 24.2f, 2.4f, 0.55f, 1.0f, M_CONCRETE);
    b.crate(50.0f, 35.2f, 1.4f, 1.4f);
    b.crate(49.3f, 45.2f, 1.15f, 1.15f);

    // --- A yard ------------------------------------------------------------
    b.container(48.0f, 8.0f, 4.4f, 2.2f, 2.6f, M_CONTAINER_TEAL);
    b.container(55.2f, 16.6f, 2.2f, 4.2f, 2.6f, M_CONTAINER_RUST);
    // Container parked across the east half of the Long A mouth: attackers funnel through the
    // western gap and can no longer hold the whole yard from the lane.
    b.container(55.0f, 20.7f, 4.4f, 2.2f, 2.6f, M_CONTAINER_TEAL);
    b.crate(52.4f, 13.5f, 1.5f, 1.5f);
    b.barrier(46.0f, 14.9f, 3.0f, 0.55f, 1.0f, M_CONCRETE);
    b.crate(57.4f, 5.9f, 1.6f, 1.6f);
    b.pillar(44.0f, 20.2f, 0.8f);
    b.crate(43.8f, 12.0f, 1.2f, 1.2f);
    b.barrier(51.2f, 19.6f, 2.6f, 0.5f, 1.0f, M_CONCRETE);
    // yard lamp posts (decorative poles with bright heads)
    b.deco(58.2f, 0, 5.0f, 58.45f, 4.5f, 5.25f, M_METAL, 0.8f);
    b.deco(57.75f, 4.45f, 4.8f, 58.9f, 4.6f, 5.45f, M_LAMP, 1.0f);
    b.deco(43.1f, 0, 20.8f, 43.35f, 4.5f, 21.05f, M_METAL, 0.8f);
    b.deco(42.65f, 4.45f, 20.6f, 43.8f, 4.6f, 21.25f, M_LAMP, 1.0f);

    // --- CT spawn ----------------------------------------------------------
    b.crate(22.0f, 8.4f, 1.4f, 1.4f);
    b.crate(39.2f, 8.7f, 1.4f, 1.4f);
    b.barrier(31.0f, 9.6f, 2.8f, 0.5f, 1.0f, M_CONCRETE);

    // --- Mid ---------------------------------------------------------------
    // Dog-leg corridor with three offset gates so the spawns never share a straight sightline.
    // North gate (gap on the east side, x 30.4..34).
    b.box(26.0f, 0, 12.5f, 30.4f, 4.7f, 15.5f, M_CONCRETE, true, 0.95f);
    b.roof(26.0f, 12.5f, 34.0f, 15.5f, 4.7f, 0.34f);
    b.lamp(32.0f, 4.46f, 14.0f, 1.1f);
    // Middle gate (gap on the west side, x 26..29.6).
    b.box(29.6f, 0, 20.0f, 34.0f, 4.7f, 23.0f, M_CONCRETE, true, 0.95f);
    b.roof(26.0f, 20.0f, 34.0f, 23.0f, 4.7f, 0.34f);
    b.lamp(27.6f, 4.46f, 21.5f, 1.1f);
    // South gate (mid doors, gap x 28..32).
    b.box(26.0f, 0, 26.0f, 28.0f, 4.7f, 32.0f, M_CONCRETE, true, 0.95f);
    b.box(32.0f, 0, 26.0f, 34.0f, 4.7f, 32.0f, M_CONCRETE, true, 0.95f);
    b.roof(26.6f, 26.0f, 33.4f, 32.0f, 4.7f, 0.36f);
    b.lamp(30.0f, 4.45f, 29.0f, 1.2f);
    b.crate(27.7f, 24.5f, 1.2f, 1.2f);
    b.crate(32.8f, 35.2f, 1.4f, 1.4f);
    b.crate(27.9f, 17.6f, 1.2f, 1.2f);

    // --- Connector A -------------------------------------------------------
    b.crate(40.8f, 18.35f, 1.1f, 1.1f);
    b.roof(34.0f, 15.0f, 42.0f, 19.0f, 4.7f, 0.32f);
    b.lamp(38.0f, 4.46f, 17.0f);

    // --- Connector B -------------------------------------------------------
    b.crate(24.9f, 17.4f, 1.0f, 1.0f);
    b.roof(20.2f, 14.0f, 25.8f, 18.0f, 4.7f, 0.32f);
    b.lamp(23.0f, 4.46f, 16.0f);

    // --- B warehouse (fully roofed) ---------------------------------------
    b.roof(1.0f, 5.0f, 20.0f, 22.0f, 4.7f, 0.36f);
    b.lamp(6.0f, 4.44f, 12.0f, 1.4f);
    b.lamp(14.5f, 4.44f, 12.0f, 1.4f);
    b.lamp(10.5f, 4.44f, 18.2f, 1.4f);
    b.container(5.2f, 9.0f, 4.0f, 2.2f, 2.7f, M_CONTAINER_RUST);
    b.crate(8.5f, 19.0f, 2.0f, 2.0f);
    b.crate(15.8f, 17.8f, 1.8f, 1.8f);
    b.barrier(13.5f, 10.2f, 3.0f, 0.55f, 1.05f, M_CONCRETE);
    b.crate(17.2f, 7.3f, 1.5f, 1.5f);
    b.pillar(3.0f, 15.2f, 0.85f);
    b.pillar(16.8f, 12.4f, 0.85f);

    // --- Covered corridors ------------------------------------------------
    b.roof(17.0f, 3.0f, 21.0f, 7.0f, 4.7f, 0.32f);
    b.lamp(19.0f, 4.46f, 5.0f);

    // --- B tunnel ----------------------------------------------------------
    // Loading-dock partition narrows the warehouse mouth to a single 2 m gap on the east side.
    b.box(6.0f, 0, 20.6f, 10.2f, 3.2f, 22.2f, M_CONCRETE, true, 0.92f);
    b.roof(6.0f, 21.0f, 12.0f, 43.0f, 4.7f, 0.32f);
    b.lamp(9.0f, 4.44f, 25.5f, 1.0f);
    b.lamp(9.0f, 4.44f, 32.0f, 1.0f);
    b.lamp(9.0f, 4.44f, 38.5f, 1.0f);
    b.crate(7.2f, 30.6f, 1.15f, 1.15f);
    b.crate(10.75f, 36.4f, 1.15f, 1.15f);

    // --- skyline (visual only) --------------------------------------------
    b.skyline(-9.0f, 3.0f, -1.4f, 20.0f, 10.5f, M_CONCRETE, 0.68f);
    b.skyline(-9.0f, 23.0f, -1.4f, 37.0f, 7.5f, M_CONTAINER_RUST, 0.72f);
    b.skyline(-8.0f, 40.0f, -1.4f, 48.0f, 9.0f, M_CONCRETE, 0.66f);
    // chimney
    b.skyline(-6.5f, 39.5f, -3.5f, 42.5f, 17.0f, M_CONCRETE, 0.66f);
    b.deco(-6.7f, 17.0f, 39.3f, -3.3f, 17.5f, 42.7f, M_DARK, 0.7f);
    b.skyline(60.5f, 2.0f, 70.0f, 17.0f, 11.0f, M_CONCRETE, 0.68f);
    b.skyline(60.5f, 22.0f, 68.0f, 33.0f, 8.0f, M_CONTAINER_TEAL, 0.72f);
    b.skyline(60.5f, 38.0f, 69.0f, 48.0f, 9.0f, M_CONCRETE, 0.66f);
    b.skyline(4.0f, 51.0f, 16.0f, 59.0f, 8.5f, M_CONCRETE, 0.66f);
    b.skyline(21.0f, 51.0f, 33.0f, 60.0f, 10.0f, M_CONTAINER_RUST, 0.7f);
    b.skyline(43.0f, 51.0f, 56.0f, 58.0f, 9.0f, M_CONCRETE, 0.66f);
    b.skyline(14.0f, -8.5f, 27.0f, -1.4f, 10.0f, M_CONCRETE, 0.66f);
    b.skyline(32.0f, -8.5f, 46.0f, -1.4f, 12.0f, M_CONTAINER_TEAL, 0.68f);

    return b.m;
}

// ---------------------------------------------------------------------------
// Mesh building
// ---------------------------------------------------------------------------
struct MeshBuilder {
    std::vector<float> v, n, uv;
    std::vector<unsigned char> c;
    std::vector<unsigned short> idx;

    void quad(Vector3 a, Vector3 b, Vector3 cc, Vector3 d, Vector3 nrm, float u0, float v0, float u1, float v1, float u2, float v2, float u3, float v3, unsigned char shade) {
        // Ensure front face winding matches the supplied normal.
        Vector3 cr = Cross3(b - a, cc - a);
        if (Dot3(cr, nrm) < 0.0f) {
            std::swap(b, d); std::swap(v0, v3); std::swap(u0, u2); std::swap(v1, v2); std::swap(u1, u3);
        }
        unsigned short base = (unsigned short)(v.size() / 3);
        Vector3 pts[4] = { a, b, cc, d };
        float us[4] = { u0, u1, u2, u3 };
        float vs[4] = { v0, v1, v2, v3 };
        for (int i = 0; i < 4; i++) {
            v.push_back(pts[i].x); v.push_back(pts[i].y); v.push_back(pts[i].z);
            n.push_back(nrm.x); n.push_back(nrm.y); n.push_back(nrm.z);
            uv.push_back(us[i]); uv.push_back(vs[i]);
            c.push_back(shade); c.push_back(shade); c.push_back(shade); c.push_back(255);
        }
        idx.push_back(base); idx.push_back(base + 1); idx.push_back(base + 2);
        idx.push_back(base); idx.push_back(base + 2); idx.push_back(base + 3);
    }
};

float SurfaceLight(Vector3 n, Vector3 sunDir, float ambient) {
    Vector3 toSun = sunDir * -1.0f;
    float d = std::max(0.0f, Dot3(n, toSun));
    return ambient + (1.0f - ambient) * d;
}

void AddBoxMesh(std::array<MeshBuilder, M_COUNT>& mb, const BoxDef& b, Vector3 sunDir) {
    if (b.mat < 0 || b.mat >= M_COUNT) return;
    MeshBuilder& out = mb[b.mat];
    float x0 = b.x0, y0 = b.y0, z0 = b.z0, x1 = b.x1, y1 = b.y1, z1 = b.z1;
    float sx = x1 - x0, sy = y1 - y0, sz = z1 - z0;
    float tile = (b.mat == M_LAMP) ? 1.0f : 2.0f;
    float ambient = 0.60f;
    auto shadeFor = [&](Vector3 n, float extra = 0.0f) {
        float l = SurfaceLight(n, sunDir, ambient) * b.shade;
        if (n.y < -0.5f) l = ambient * 0.85f * b.shade; // undersides darker
        l = Clampf(l, 0.32f, 1.25f);
        return (unsigned char)(Clampf(l, 0.0f, 1.0f) * 255.0f);
    };
    // +Y (top)
    {
        unsigned char s = shadeFor(V3(0, 1, 0));
        float uo = x0 / tile, vo = z0 / tile;
        out.quad(V3(x0, y1, z1), V3(x1, y1, z1), V3(x1, y1, z0), V3(x0, y1, z0), V3(0, 1, 0),
                 uo, vo + sz / tile, uo + sx / tile, vo + sz / tile, uo + sx / tile, vo, uo, vo, s);
    }
    // -Y (bottom)
    {
        unsigned char s = shadeFor(V3(0, -1, 0));
        float uo = x0 / tile, vo = z0 / tile;
        out.quad(V3(x0, y0, z0), V3(x1, y0, z0), V3(x1, y0, z1), V3(x0, y0, z1), V3(0, -1, 0),
                 uo, vo, uo + sx / tile, vo, uo + sx / tile, vo + sz / tile, uo, vo + sz / tile, s);
    }
    // +X
    {
        unsigned char s = shadeFor(V3(1, 0, 0));
        float uo = z0 / tile, vo = (y0 + 40.0f) / tile;
        out.quad(V3(x1, y0, z1), V3(x1, y0, z0), V3(x1, y1, z0), V3(x1, y1, z1), V3(1, 0, 0),
                 uo, vo, uo + sz / tile, vo, uo + sz / tile, vo + sy / tile, uo, vo + sy / tile, s);
    }
    // -X
    {
        unsigned char s = shadeFor(V3(-1, 0, 0));
        float uo = z0 / tile, vo = (y0 + 40.0f) / tile;
        out.quad(V3(x0, y0, z0), V3(x0, y0, z1), V3(x0, y1, z1), V3(x0, y1, z0), V3(-1, 0, 0),
                 uo, vo, uo + sz / tile, vo, uo + sz / tile, vo + sy / tile, uo, vo + sy / tile, s);
    }
    // +Z
    {
        unsigned char s = shadeFor(V3(0, 0, 1));
        float uo = x0 / tile, vo = (y0 + 40.0f) / tile;
        out.quad(V3(x0, y0, z1), V3(x1, y0, z1), V3(x1, y1, z1), V3(x0, y1, z1), V3(0, 0, 1),
                 uo, vo, uo + sx / tile, vo, uo + sx / tile, vo + sy / tile, uo, vo + sy / tile, s);
    }
    // -Z
    {
        unsigned char s = shadeFor(V3(0, 0, -1));
        float uo = x0 / tile, vo = (y0 + 40.0f) / tile;
        out.quad(V3(x1, y0, z0), V3(x0, y0, z0), V3(x0, y1, z0), V3(x1, y1, z0), V3(0, 0, -1),
                 uo, vo, uo + sx / tile, vo, uo + sx / tile, vo + sy / tile, uo, vo + sy / tile, s);
    }
}

Model BuildModelFromBuilder(MeshBuilder& b, Texture2D tex) {
    Model model{};
    if (b.v.empty()) return model;
    Mesh mesh{};
    int vc = (int)(b.v.size() / 3);
    int tc = (int)(b.idx.size() / 3);
    mesh.vertexCount = vc;
    mesh.triangleCount = tc;
    mesh.vertices = (float*)MemAlloc(sizeof(float) * b.v.size());
    mesh.normals = (float*)MemAlloc(sizeof(float) * b.n.size());
    mesh.texcoords = (float*)MemAlloc(sizeof(float) * b.uv.size());
    mesh.colors = (unsigned char*)MemAlloc(sizeof(unsigned char) * b.c.size());
    mesh.indices = (unsigned short*)MemAlloc(sizeof(unsigned short) * b.idx.size());
    memcpy(mesh.vertices, b.v.data(), sizeof(float) * b.v.size());
    memcpy(mesh.normals, b.n.data(), sizeof(float) * b.n.size());
    memcpy(mesh.texcoords, b.uv.data(), sizeof(float) * b.uv.size());
    memcpy(mesh.colors, b.c.data(), sizeof(unsigned char) * b.c.size());
    memcpy(mesh.indices, b.idx.data(), sizeof(unsigned short) * b.idx.size());
    UploadMesh(&mesh, false);
    model = LoadModelFromMesh(mesh);
    if (model.materialCount > 0) {
        model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = tex;
    }
    return model;
}

} // namespace

int MapCount() { return 2; }

const MapDef& GetMapDef(int index) {
    static MapDef maps[2] = { BuildFort(), BuildDepot() };
    if (index < 0 || index >= 2) index = 0;
    return maps[index];
}

void World::Build(const MapDef& d, const Texture2D* textures) {
    def = &d;
    w = d.w; h = d.h;
    floorMat.assign((size_t)w * h, 255);
    for (const auto& r : d.floors) {
        for (int z = std::max(0, r.z0); z < std::min(h, r.z1); z++)
            for (int x = std::max(0, r.x0); x < std::min(w, r.x1); x++)
                floorMat[z * w + x] = (uint8_t)r.mat;
    }

    solids.clear();
    std::vector<BoxDef> visual;
    visual.reserve(4096);
    auto addSolid = [&](const BoxDef& b) {
        if (!b.solid) return;
        AABB a; a.x0 = b.x0; a.y0 = b.y0; a.z0 = b.z0; a.x1 = b.x1; a.y1 = b.y1; a.z1 = b.z1; a.surface = b.mat;
        solids.push_back(a);
    };
    auto addVisualBox = [&](const BoxDef& b, bool solid) {
        visual.push_back(b);
        if (solid) addSolid(b);
    };

    // Outside apron ground (visual only).
    {
        BoxDef g; g.x0 = -28.0f; g.y0 = -0.7f; g.z0 = -28.0f; g.x1 = w + 28.0f; g.y1 = -0.26f; g.z1 = h + 28.0f; g.mat = d.outsideMat; g.solid = false; g.shade = 0.78f;
        visual.push_back(g);
    }

    // Merged floor runs per row/material.
    for (int z = 0; z < h; z++) {
        int x = 0;
        while (x < w) {
            uint8_t m = floorMat[z * w + x];
            if (m == 255) { x++; continue; }
            int x0 = x;
            while (x < w && floorMat[z * w + x] == m) x++;
            BoxDef f; f.x0 = (float)x0; f.x1 = (float)x; f.z0 = (float)z; f.z1 = (float)(z + 1);
            f.y0 = -0.12f; f.y1 = 0.0f; f.mat = m; f.solid = false; f.shade = 1.0f;
            visual.push_back(f);
        }
    }

    // Auto-generate boundary walls around the walkable union.
    auto walk = [&](int x, int z) -> bool { return InBounds(x, z) && floorMat[z * w + x] != 255; };
    float thick = 0.85f, wallH = d.wallH;
    auto addWall = [&](float x0, float z0, float x1, float z1) {
        BoxDef b; b.x0 = x0; b.y0 = 0; b.z0 = z0; b.x1 = x1; b.y1 = wallH; b.z1 = z1; b.mat = d.wallMat; b.solid = true; b.shade = 1.0f;
        visual.push_back(b); addSolid(b);
        // cornice cap
        BoxDef cap = b; cap.x0 -= 0.05f; cap.x1 += 0.05f; cap.z0 -= 0.05f; cap.z1 += 0.05f;
        cap.y0 = wallH; cap.y1 = wallH + 0.16f; cap.mat = d.trimMat; cap.solid = false; cap.shade = 0.9f;
        visual.push_back(cap);
    };
    // North / south boundaries (horizontal runs along X).
    for (int z = 0; z <= h; z++) {
        for (int pass = 0; pass < 2; pass++) {
            int x = 0;
            while (x < w) {
                auto cond = [&](int cx) {
                    if (pass == 0) return walk(cx, z) && !walk(cx, z - 1);
                    return walk(cx, z) && !walk(cx, z + 1);
                };
                if (!cond(x)) { x++; continue; }
                int x0 = x;
                while (x < w && cond(x)) x++;
                if (pass == 0) addWall((float)x0, (float)z - thick, (float)x, (float)z);
                else addWall((float)x0, (float)(z + 1), (float)x, (float)(z + 1) + thick);
            }
        }
    }
    // West / east boundaries (vertical runs along Z).
    for (int x = 0; x <= w; x++) {
        for (int pass = 0; pass < 2; pass++) {
            int z = 0;
            while (z < h) {
                auto cond = [&](int cz) {
                    if (pass == 0) return walk(x, cz) && !walk(x - 1, cz);
                    return walk(x, cz) && !walk(x + 1, cz);
                };
                if (!cond(z)) { z++; continue; }
                int z0 = z;
                while (z < h && cond(z)) z++;
                if (pass == 0) addWall((float)x - thick, (float)z0, (float)x, (float)z);
                else addWall((float)(x + 1), (float)z0, (float)(x + 1) + thick, (float)z);
            }
        }
    }

    // Map props / skyline / roofs.
    for (const auto& b : d.boxes) addVisualBox(b, b.solid);

    // Navigation grid: cells blocked by solid props expanded by bot radius.
    nav.assign((size_t)w * h, 1);
    for (int z = 0; z < h; z++) {
        for (int x = 0; x < w; x++) {
            if (floorMat[z * w + x] == 255) { nav[z * w + x] = 0; continue; }
            float cx = x + 0.5f, cz = z + 0.5f;
            bool blocked = false;
            for (const auto& s : solids) {
                if (s.y0 > 1.2f || s.y1 < 0.4f) continue;
                const float r = 0.42f;
                if (cx > s.x0 - r && cx < s.x1 + r && cz > s.z0 - r && cz < s.z1 + r) { blocked = true; break; }
            }
            nav[z * w + x] = blocked ? 0 : 1;
        }
    }

    // Collect walkable cells inside each bomb site.
    siteCells.assign(2, {});
    for (int s = 0; s < 2; s++) {
        const auto& sd = d.sites[s];
        for (int z = 0; z < h; z++) for (int x = 0; x < w; x++) {
            if (!nav[z * w + x]) continue;
            float cx = x + 0.5f, cz = z + 0.5f;
            if (cx >= sd.x0 && cx <= sd.x1 && cz >= sd.z0 && cz <= sd.z1) siteCells[s].push_back(z * w + x);
        }
        if (siteCells[s].empty()) TraceLog(LOG_WARNING, "World %s: site %d has no walkable cells", d.id.c_str(), s);
    }

    // Build render meshes if textures are supplied.
    if (textures) {
        std::array<MeshBuilder, M_COUNT> mb;
        for (const auto& b : visual) AddBoxMesh(mb, b, d.sunDir);
        for (int m = 0; m < M_COUNT; m++) {
            hasModel[m] = !mb[m].v.empty();
            if (hasModel[m]) models[m] = BuildModelFromBuilder(mb[m], textures[m]);
        }
        meshesBuilt = true;
    }
}

void World::UnloadMeshes() {
    if (!meshesBuilt) return;
    for (int m = 0; m < M_COUNT; m++) {
        if (hasModel[m]) { UnloadModel(models[m]); hasModel[m] = false; }
    }
    meshesBuilt = false;
}

bool World::IsInsideSite(int site, Vector2 p) const {
    if (site < 0 || site > 1) return false;
    const auto& s = def->sites[site];
    return p.x >= s.x0 && p.x <= s.x1 && p.y >= s.z0 && p.y <= s.z1;
}

void World::ResolveCircle(Vector2& pos, float radius) const {
    for (int iter = 0; iter < 3; iter++) {
        for (const auto& b : solids) {
            if (b.y0 > 1.4f || b.y1 < 0.4f) continue;
            float cx = Clampf(pos.x, b.x0, b.x1);
            float cz = Clampf(pos.y, b.z0, b.z1);
            float dx = pos.x - cx, dz = pos.y - cz;
            float d2 = dx * dx + dz * dz;
            if (d2 < radius * radius) {
                if (d2 > 1e-8f) {
                    float d = std::sqrt(d2);
                    float push = radius - d;
                    pos.x += dx / d * push;
                    pos.y += dz / d * push;
                } else {
                    // Center is inside the box: push out along the axis of least penetration.
                    float l = pos.x - b.x0, r = b.x1 - pos.x, t = pos.y - b.z0, bt = b.z1 - pos.y;
                    float m = std::min(std::min(l, r), std::min(t, bt));
                    if (m == l) pos.x = b.x0 - radius;
                    else if (m == r) pos.x = b.x1 + radius;
                    else if (m == t) pos.y = b.z0 - radius;
                    else pos.y = b.z1 + radius;
                }
            }
        }
    }
    pos.x = Clampf(pos.x, 0.35f, (float)w - 0.35f);
    pos.y = Clampf(pos.y, 0.35f, (float)h - 0.35f);
}

bool World::CircleFree(Vector2 pos, float radius) const {
    if (!NavCellAt(pos)) return false;
    for (const auto& b : solids) {
        if (b.y0 > 1.4f || b.y1 < 0.4f) continue;
        float cx = Clampf(pos.x, b.x0, b.x1);
        float cz = Clampf(pos.y, b.z0, b.z1);
        float dx = pos.x - cx, dz = pos.y - cz;
        if (dx * dx + dz * dz < radius * radius) return false;
    }
    return true;
}

RayHit World::Raycast(Vector3 origin, Vector3 dir, float maxDist, bool includeGround) const {
    RayHit best;
    best.hit = false;
    best.t = maxDist;
    for (const auto& b : solids) {
        float t; Vector3 n;
        if (RayAABB(origin, dir, b, best.t, t, n)) {
            best.hit = true; best.t = t; best.normal = n; best.surface = b.surface;
        }
    }
    if (includeGround && dir.y < -1e-6f) {
        float tg = -origin.y / dir.y;
        if (tg >= 0.0f && tg < best.t) {
            best.hit = true; best.t = tg; best.normal = V3(0, 1, 0);
            best.surface = def ? def->baseFloorMat : 0;
        }
    }
    if (best.hit) best.point = origin + dir * best.t;
    return best;
}

bool World::LineBlocked(Vector3 a, Vector3 b) const {
    Vector3 d = b - a;
    float len = Len3D(d);
    if (len < 1e-5f) return false;
    RayHit h = Raycast(a, d * (1.0f / len), len, false);
    return h.hit && h.t < len - 0.02f;
}

Vector2 World::NearestNavPoint(Vector2 p, float maxRadius) const {
    int cx, cz;
    if (CellAt(p, cx, cz) && nav[cz * w + cx]) return p;
    int maxR = (int)std::ceil(maxRadius);
    float bestD = 1e9f; Vector2 best = p; bool found = false;
    for (int r = 1; r <= maxR && !found; r++) {
        for (int dz = -r; dz <= r; dz++) {
            for (int dx = -r; dx <= r; dx++) {
                if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
                int x = cx + dx, z = cz + dz;
                if (!IsNavCell(x, z)) continue;
                Vector2 c = V2(x + 0.5f, z + 0.5f);
                float d = DistSq2D(c, p);
                if (d < bestD) { bestD = d; best = c; found = true; }
            }
        }
    }
    return best;
}

bool World::NavLineClear(Vector2 a, Vector2 b) const {
    float len = Dist2D(a, b);
    int steps = std::max(1, (int)std::ceil(len / 0.2f));
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / (float)steps;
        Vector2 p = a + (b - a) * t;
        int x, z;
        if (!CellAt(p, x, z)) return false;
        if (!nav[z * w + x]) return false;
    }
    return true;
}

bool World::PathClear(Vector2 a, Vector2 b, float radius) const {
    float dx = b.x - a.x, dz = b.y - a.y;
    for (const auto& s : solids) {
        if (s.y0 > 1.4f || s.y1 < 0.4f) continue;
        float x0 = s.x0 - radius, x1 = s.x1 + radius;
        float z0 = s.z0 - radius, z1 = s.z1 + radius;
        float tmin = 0.0f, tmax = 1.0f;
        bool hit = true;
        // X slab
        if (std::fabs(dx) < 1e-7f) {
            if (a.x < x0 || a.x > x1) hit = false;
        } else {
            float t1 = (x0 - a.x) / dx, t2 = (x1 - a.x) / dx;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1); tmax = std::min(tmax, t2);
            if (tmin > tmax) hit = false;
        }
        if (hit) {
            if (std::fabs(dz) < 1e-7f) {
                if (a.y < z0 || a.y > z1) hit = false;
            } else {
                float t1 = (z0 - a.y) / dz, t2 = (z1 - a.y) / dz;
                if (t1 > t2) std::swap(t1, t2);
                tmin = std::max(tmin, t1); tmax = std::min(tmax, t2);
                if (tmin > tmax) hit = false;
            }
        }
        if (hit) return false;
    }
    return true;
}

bool World::FindPath(Vector2 from, Vector2 to, std::vector<Vector2>& outPath) const {
    outPath.clear();
    Vector2 start = NearestNavPoint(from, 6.0f);
    Vector2 goal = NearestNavPoint(to, 8.0f);
    int sx, sz, gx, gz;
    if (!CellAt(start, sx, sz) || !CellAt(goal, gx, gz)) return false;
    int startIdx = sz * w + sx, goalIdx = gz * w + gx;
    const int N = w * h;
    std::vector<float> gScore((size_t)N, 1e9f);
    std::vector<int> came((size_t)N, -1);
    struct Node { float f; int idx; };
    struct Cmp { bool operator()(const Node& a, const Node& b) const { return a.f > b.f; } };
    std::priority_queue<Node, std::vector<Node>, Cmp> open;
    auto heur = [&](int idx) {
        int x = idx % w, z = idx / w;
        int dx = std::abs(x - gx), dz = std::abs(z - gz);
        return (float)(std::max(dx, dz)) + 0.41421356f * (float)(std::min(dx, dz));
    };
    gScore[startIdx] = 0.0f;
    open.push({ heur(startIdx), startIdx });
    static const int ddx[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
    static const int ddz[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
    bool found = false;
    while (!open.empty()) {
        Node cur = open.top(); open.pop();
        if (cur.idx == goalIdx) { found = true; break; }
        int cx = cur.idx % w, cz = cur.idx / w;
        float cg = gScore[cur.idx];
        for (int d = 0; d < 8; d++) {
            int nx = cx + ddx[d], nz = cz + ddz[d];
            if (!IsNavCell(nx, nz)) continue;
            if (d >= 4) {
                if (!IsNavCell(cx + ddx[d], cz) || !IsNavCell(cx, cz + ddz[d])) continue;
            }
            int ni = nz * w + nx;
            float step = (d >= 4) ? 1.41421356f : 1.0f;
            float ng = cg + step;
            if (ng < gScore[ni]) {
                gScore[ni] = ng; came[ni] = cur.idx;
                open.push({ ng + heur(ni), ni });
            }
        }
    }
    if (!found) return false;
    std::vector<Vector2> raw;
    for (int i = goalIdx; i != -1; i = came[i]) {
        if (i == startIdx) { raw.push_back(start); break; }
        raw.push_back(V2((i % w) + 0.5f, (i / w) + 0.5f));
    }
    std::reverse(raw.begin(), raw.end());
    if (raw.empty()) raw.push_back(goal);
    // Greedy string pulling, validated against the real solids with the agent's radius
    // (a pure nav-cell sample test lets smoothed lines clip obstacle corners).
    outPath.push_back(raw.front());
    size_t cur = 0;
    while (cur + 1 < raw.size()) {
        size_t next = cur + 1;
        for (size_t j = raw.size() - 1; j > cur + 1; j--) {
            if (PathClear(raw[cur], raw[j]) && NavLineClear(raw[cur], raw[j])) { next = j; break; }
        }
        outPath.push_back(raw[next]);
        cur = next;
    }
    return true;
}

Vector2 World::RandomSitePoint(int site, bool preferPlant) const {
    if (site < 0 || site > 1) return V2(w * 0.5f, h * 0.5f);
    const auto& cells = siteCells[site];
    if (cells.empty()) return def->sites[site].center;
    if (preferPlant) {
        Vector2 p = def->sites[site].preferredPlant;
        if (NavCellAt(p) && IsInsideSite(site, p)) return p;
        Vector2 near = NearestNavPoint(p, 6.0f);
        if (IsInsideSite(site, near)) return near;
    }
    int idx = cells[RandInt((int)cells.size())];
    return V2((idx % w) + 0.5f, (idx / w) + 0.5f);
}

Vector2 World::ClampToFloor(Vector2 p) const {
    return NearestNavPoint(p, 12.0f);
}

// ---------------------------------------------------------------------------
// Global RNG
// ---------------------------------------------------------------------------
static uint32_t gRngState = 0x9E3779B9u;
void SeedRng(uint32_t seed) { gRngState = seed ? seed : 0x1234567u; }
uint32_t NextU32() {
    uint32_t x = gRngState;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    gRngState = x;
    return x;
}

Vector3 ApplySpread(Vector3 dir, float coneDeg) {
    if (coneDeg <= 0.0001f) return dir;
    float yaw, pitch;
    YawPitchFromDir(dir, yaw, pitch);
    // Uniform-ish spot inside a cone: radius scales with sqrt(rand).
    float ang = Rand01() * 2.0f * kPi;
    float rad = std::sqrt(Rand01()) * coneDeg;
    yaw += std::cos(ang) * rad;
    pitch += std::sin(ang) * rad;
    return DirFromYawPitch(yaw, pitch);
}

Vector3 RotateDirYawPitch(Vector3 baseDir, float yawOffDeg, float pitchOffDeg) {
    float yaw, pitch;
    YawPitchFromDir(baseDir, yaw, pitch);
    return DirFromYawPitch(yaw + yawOffDeg, Clampf(pitch + pitchOffDeg, -89.0f, 89.0f));
}

} // namespace bp
