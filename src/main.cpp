#include "core.hpp"
#include "world.hpp"
#include "match.hpp"
#include "render.hpp"
#include "audio.hpp"
#include "ui.hpp"
#include <cstdio>
#include <cstring>
#include <ctime>
#include <memory>
#include <filesystem>

#ifdef _WIN32
// Minimal declarations instead of <windows.h> (raylib declares ShowCursor etc.).
extern "C" {
    __declspec(dllimport) int __stdcall AttachConsole(unsigned long dwProcessId);
    __declspec(dllimport) int __stdcall AllocConsole(void);
    __declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction, unsigned int uiParam, void* pvParam, unsigned int fWinIni);
}
#ifndef ATTACH_PARENT_PROCESS
#define ATTACH_PARENT_PROCESS ((unsigned long)-1)
#endif
#endif

// Usable desktop rectangle (excludes the taskbar) so the game window with its
// title bar always fits on screen. Returns false if the query is unavailable.
static bool GetWorkArea(int& left, int& top, int& right, int& bottom) {
#ifdef _WIN32
    struct BpRect { long l, t, r, b; };
    BpRect rc{ 0, 0, 0, 0 };
    const unsigned int SPI_GETWORKAREA_ = 0x0030;
    if (SystemParametersInfoA(SPI_GETWORKAREA_, 0, &rc, 0) &&
        rc.r - rc.l >= 640 && rc.b - rc.t >= 360) {
        left = (int)rc.l; top = (int)rc.t; right = (int)rc.r; bottom = (int)rc.b;
        return true;
    }
#else
    (void)left; (void)top; (void)right; (void)bottom;
#endif
    return false;
}

using namespace bp;

// The game binary targets the Windows GUI subsystem, so stdin/stdout are not
// attached. When a console mode (--simulate / --benchmark) is requested, try to
// attach to the parent console or open a new one so diagnostics are visible.
static void EnsureConsoleOutput() {
#ifdef _WIN32
    static bool done = false;
    if (done) return;
    done = true;
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) AllocConsole();
    freopen("CONOUT$", "w", stdout);
    freopen("CONOUT$", "w", stderr);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
#endif
}

// ===========================================================================
// Command line
// ===========================================================================
static int gArgMap = -1;
static int gArgMode = -1;
static int gArgDiff = -1;
static uint32_t gSeedBase = 1000;
static int gSimulate = 0;
static const char* gOutFile = nullptr;
static const char* gShotsDir = nullptr;
static int gBenchmark = 0;
static int gBenchFrames = 300;

static int ParseI(const char* s, int dflt) {
    if (!s || !s[0]) return dflt;
    return std::atoi(s);
}

static void ParseArgs(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "--simulate") && i + 1 < argc) gSimulate = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--map") && i + 1 < argc) gArgMap = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--mode") && i + 1 < argc) gArgMode = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--diff") && i + 1 < argc) gArgDiff = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--seed") && i + 1 < argc) gSeedBase = (uint32_t)std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--out") && i + 1 < argc) gOutFile = argv[++i];
        else if (!std::strcmp(argv[i], "--shots") && i + 1 < argc) gShotsDir = argv[++i];
        else if (!std::strcmp(argv[i], "--benchmark")) {
            gBenchmark = 1;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9') gBenchFrames = ParseI(argv[++i], 300);
        }
    }
}

// ===========================================================================
// Headless simulation (CI / diagnostics)
// ===========================================================================
struct SimAgg {
    int rounds = 0, plants = 0, defuses = 0, booms = 0, tOut = 0;
    int aElim = 0, dElim = 0, attWins = 0;
    int t0 = 0, t1 = 0, dr = 0;
};

static void RunHeadlessMatch(const World& w, int mi, int mode, int diff, uint32_t seed, SimAgg& a) {
    Match m;
    m.Init(const_cast<World*>(&w), mi, mode, diff, true, true, seed);
    int prevPhase = -1;
    while (m.phase != PHASE_MATCH_END) {
        m.Update(1.0f / 60.0f, PlayerInput{});
        if (m.eventBombPlanted) a.plants++;
        if (m.phase == PHASE_ROUND_END && prevPhase != (int)PHASE_ROUND_END) {
            a.rounds++;
            if (m.lastReason == RER_BOMB_DEFUSED) a.defuses++;
            else if (m.lastReason == RER_BOMB_EXPLODED) a.booms++;
            else if (m.lastReason == RER_TIME) a.tOut++;
            else if (m.lastReason == RER_ATTACK_ELIM) a.aElim++;
            else if (m.lastReason == RER_DEFEND_ELIM) a.dElim++;
            if (m.lastWinner >= 0 && m.teams[m.lastWinner].side == SIDE_ATTACK) a.attWins++;
        }
        prevPhase = (int)m.phase;
    }
    if (m.teams[0].score > m.teams[1].score) a.t0++;
    else if (m.teams[1].score > m.teams[0].score) a.t1++;
    else a.dr++;
}

static int SimulateLoop() {
    int maps[2], nMaps = 0;
    int diffs[4], nDiffs = 0;
    if (gArgMap >= 0 && gArgMap <= 1) maps[nMaps++] = gArgMap;
    else { maps[0] = 0; maps[1] = 1; nMaps = 2; }
    if (gArgDiff >= 0 && gArgDiff <= 3) diffs[nDiffs++] = gArgDiff;
    else { for (int d = 0; d < 4; d++) diffs[nDiffs++] = d; }
    int mode = (gArgMode == 1) ? 1 : 0;

    FILE* out = gOutFile ? std::fopen(gOutFile, "w") : nullptr;

    for (int mi = 0; mi < nMaps; mi++) {
        const MapDef& def = GetMapDef(maps[mi]);
        World w;
        w.Build(def, nullptr);
        for (int di = 0; di < nDiffs; di++) {
            SimAgg a;
            for (int i = 0; i < gSimulate; i++) {
                uint32_t seed = gSeedBase + (uint32_t)(maps[mi] * 1000 + diffs[di] * 100 + i);
                RunHeadlessMatch(w, maps[mi], mode, diffs[di], seed, a);
            }
            int total = std::max(1, a.rounds);
            int attPct = (int)(100.0f * a.attWins / total + 0.5f);
            char line[512];
            std::snprintf(line, sizeof(line),
                "%s m=%d d=%d n=%d | t0=%d t1=%d dr=%d | rounds=%d plant=%d defuse=%d boom=%d tOut=%d aElim=%d dElim=%d | ATT %d%% DEF %d%%",
                def.id.c_str(), mode, diffs[di], gSimulate, a.t0, a.t1, a.dr,
                a.rounds, a.plants, a.defuses, a.booms, a.tOut, a.aElim, a.dElim,
                attPct, 100 - attPct);
            std::printf("%s\n", line);
            std::fflush(stdout);
            if (out) { std::fprintf(out, "%s\n", line); }
        }
    }
    if (out) std::fclose(out);
    return 0;
}

// ===========================================================================
// Windowed application
// ===========================================================================
static bool gWantExit = false;

static void StartMatch(std::unique_ptr<Match>& match, World* worlds, int mi, int mode, int diff, bool autoPilot) {
    match.reset(new Match());
    uint32_t seed = (uint32_t)(std::time(nullptr) ^ (uintptr_t)match.get());
    match->Init(&worlds[mi], mi, mode, diff, false, autoPilot, seed);
}

static void CommitStats(Match& m, Profile& pr) {
    Player& h = m.players[m.humanIndex];
    pr.games++;
    if (m.matchWinner == h.team) pr.wins++;
    else if (m.matchWinner >= 0) pr.losses++;
    else pr.draws++;
    pr.kills += h.kills;
    pr.deaths += h.deaths;
    pr.assists += h.assists;
    pr.headshots += h.headshots;
    pr.shotsFired += h.shotsFired;
    pr.shotsHit += h.shotsHit;
    pr.damage += h.damageDealt;
    ProfileSave(pr);
}

static int RunWindowed() {
    if (!gBenchmark) SetConfigFlags(FLAG_VSYNC_HINT);
    // Create the window first: monitor queries need GLFW to be initialised.
    InitWindow(1280, 720, "Breach Protocol");
    // raylib closes the window on ESC by default; ESC is the in-game pause key.
    SetExitKey(KEY_NULL);

    int monW = GetMonitorWidth(GetCurrentMonitor());
    int monH = GetMonitorHeight(GetCurrentMonitor());
    int W = 1280, H = 720;
    int posX = 0, posY = 0;
    bool havePos = false;

    int wl = 0, wt = 0, wr = 0, wb = 0;
    if (GetWorkArea(wl, wt, wr, wb)) {
        // GLFW positions the window by its client area and the title bar is
        // drawn above it, so reserve frameTop pixels for the frame and keep the
        // whole window inside the work area (above the taskbar).
        const int ww = wr - wl, wh = wb - wt;
        const int frameTop = 32, gap = 8;
        W = std::min(1280, ww - 16);
        H = W * 9 / 16;
        int maxH = wh - frameTop - gap;
        if (H > maxH) { H = maxH; W = H * 16 / 9; }
        W = std::max(640, std::min(ww - 4, (W / 2) * 2));
        H = std::max(360, std::min(wh - frameTop - 2, (H / 2) * 2));
        int spare = std::max(0, wh - frameTop - H);
        posX = wl + std::max(0, (ww - W) / 2);
        posY = wt + frameTop + spare / 2;
        havePos = true;
    } else if (monW > 0 && monH > 0) {
        W = std::min(1280, monW - 16);
        H = std::min(W * 9 / 16, monH - 80);
        W = std::min(monW - 4, H * 16 / 9);
        W = std::max(640, (W / 2) * 2);
        H = std::max(360, (H / 2) * 2);
        posX = std::max(0, (monW - W) / 2);
        posY = std::min(std::max((monH - H) / 2, 34), std::max(0, monH - H - 8));
        havePos = true;
    }
    if (W != 1280 || H != 720) SetWindowSize(W, H);
    if (havePos) SetWindowPosition(posX, posY);
    SetTargetFPS(0);

    gAudio.Init();
    gAudio.SetMusic(true);

    RenderSettings rs;
    Renderer render;
    render.Init(&rs);

    World worlds[2];
    for (int mi = 0; mi < 2; mi++) {
        worlds[mi].Build(GetMapDef(mi), render.textures);
        render.BuildRadar(mi, worlds[mi]);
    }

    Ui ui;
    ui.Init();
    rs.quality = ui.profile.quality;
    rs.fov = ui.profile.fov;
    rs.showFps = ui.profile.showFps;
    rs.viewmodel = ui.profile.viewmodel;
    gAudio.SetMusic(ui.profile.music);

    RenderTexture2D uiTarget = LoadRenderTexture(1280, 720);
    SetTextureFilter(uiTarget.texture, TEXTURE_FILTER_BILINEAR);

    std::unique_ptr<Match> match;
    bool inGame = false;
    int curMap = 0, curMode = 0, curDiff = 1;

    if (gBenchmark) {
        // Benchmark real gameplay, not the menu: start a bot-driven match right away.
        curMap = std::max(0, std::min(1, ui.profile.mapIdx));
        curMode = std::max(0, std::min(1, ui.profile.mode));
        curDiff = std::max(0, std::min(3, ui.profile.difficulty));
        StartMatch(match, worlds, curMap, curMode, curDiff, true);
        inGame = true;
        ui.screen = SCREEN_GAME;
    }

    float time = 0.0f;

    // screenshot automation
    int shotCount = 0;
    int maxShots = 21;
    float nextShotAt = 0.0f;
    bool autoMatchStarted = false;
    int tourIndex = 0;
    int tourWait = 1; // let the initial menu frame present before capturing it
    int frameNo = 0;

    // benchmark
    int benchFrames = 0;
    double benchSum = 0.0;
    double benchMin = 1e9, benchMax = 0.0;

    auto captureShot = [&](const char* name) {
        if (!gShotsDir) return;
        std::string dir = gShotsDir;
        if (dir.size() && dir.back() != '\\' && dir.back() != '/') dir += "\\";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        std::string p = dir + name;
        TakeScreenshot(p.c_str());
        shotCount++;
    };

    while (!WindowShouldClose() && !gWantExit) {
        float rawDt = GetFrameTime();
        float dt = rawDt > 0.1f ? 0.1f : rawDt;
        time += dt;
        frameNo++;

        if (gBenchmark && benchFrames >= gBenchFrames) break;
        if (gShotsDir && shotCount >= maxShots) break;

        // apply settings from profile
        rs.quality = ui.profile.quality;
        rs.fov = ui.profile.fov;
        rs.showFps = ui.profile.showFps;
        rs.viewmodel = ui.profile.viewmodel;
        gAudio.Update(dt);

        if (inGame && match && !ui.showPause) {
            PlayerInput in{};
            bool lockInput = ui.showBuy;
            if (!lockInput) {
                Vector2 md = GetMouseDelta();
                in.lookDx = md.x * 0.085f;
                in.lookDy = -md.y * 0.085f;
                in.moveForward = (IsKeyDown(KEY_W) ? 1.0f : 0.0f) - (IsKeyDown(KEY_S) ? 1.0f : 0.0f);
                in.moveRight = (IsKeyDown(KEY_D) ? 1.0f : 0.0f) - (IsKeyDown(KEY_A) ? 1.0f : 0.0f);
                in.jump = IsKeyPressed(KEY_SPACE);
                in.crouch = IsKeyDown(KEY_LEFT_CONTROL);
                in.walk = IsKeyDown(KEY_LEFT_SHIFT);
                in.reload = IsKeyPressed(KEY_R);
                in.useHeld = IsKeyDown(KEY_E);
                in.fireHeld = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
                in.firePressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
                in.altHeld = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
                in.wheel = GetMouseWheelMove();
                if (IsKeyPressed(KEY_ONE)) in.selectSlot = 1;
                else if (IsKeyPressed(KEY_TWO)) in.selectSlot = 2;
                else if (IsKeyPressed(KEY_THREE)) in.selectSlot = 3;
                else if (IsKeyPressed(KEY_FOUR)) in.selectSlot = 4;
            }
            // cycle spectate with LMB while dead
            if (!match->players[match->humanIndex].alive &&
                (match->phase == PHASE_LIVE || match->phase == PHASE_PLANTED) &&
                IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                match->CycleSpectate();
            }
            match->Update(dt, in);

            if (match->phase == PHASE_MATCH_END && !match->statsCommitted) {
                match->statsCommitted = true;
                CommitStats(*match, ui.profile);
                ui.Toast("Результаты сохранены", 0);
            }
        }

        UiCtx ctx{ match.get(), inGame ? &worlds[curMap] : nullptr, &render, &rs, inGame, W, H, GetFPS() };
        ui.Update(dt, ctx);

        if (ui.result.startMatch) {
            inGame = true;
            curMap = ui.profile.mapIdx;
            curMode = ui.profile.mode;
            curDiff = ui.profile.difficulty;
            StartMatch(match, worlds, curMap, curMode, curDiff, false);
            ui.screen = SCREEN_GAME;
            ui.cursorVisible = false;
            DisableCursor();
        }
        if (ui.result.restartMatch && inGame && match) {
            StartMatch(match, worlds, curMap, curMode, curDiff, false);
        }
        if (ui.result.quitToMenu) {
            inGame = false;
            match.reset();
            ui.Reset();
        }
        if (ui.result.quitApp) {
            gWantExit = true;
        }
        if (ui.result.settingsChanged) {
            ProfileSave(ui.profile);
        }

        // Results handled above can create or destroy the match (start, restart,
        // quit to menu), so refresh the context before rendering and Ui::Draw.
        ctx.match = inGame ? match.get() : nullptr;
        ctx.world = inGame ? &worlds[curMap] : nullptr;
        ctx.inGame = inGame;

        // cursor management
        bool wantCur = !inGame || ui.WantCursor() || (match && match->phase == PHASE_MATCH_END);
        if (wantCur != ui.cursorVisible) {
            ui.cursorVisible = wantCur;
            if (wantCur) EnableCursor();
            else DisableCursor();
        }

        // render 3D
        if (inGame && match) render.RenderMatch(*match, worlds[curMap], time);
        else render.RenderMenuBackdrop(worlds[ui.profile.mapIdx], time);

        // composite UI canvas
        BeginTextureMode(uiTarget);
        {
            Rectangle src{ 0, 0, (float)render.target.texture.width, -(float)render.target.texture.height };
            Rectangle dst{ 0, 0, 1280.0f, 720.0f };
            DrawTexturePro(render.target.texture, src, dst, Vector2{ 0, 0 }, 0.0f, WHITE);
        }
        ctx.fps = GetFPS();
        ui.Draw(ctx);
        EndTextureMode();

        BeginDrawing();
        ClearBackground(BLACK);
        {
            Rectangle src{ 0, 0, 1280.0f, -720.0f };
            Rectangle dst{ 0, 0, (float)W, (float)H };
            DrawTexturePro(uiTarget.texture, src, dst, Vector2{ 0, 0 }, 0.0f, WHITE);
        }
        EndDrawing();

        if (gBenchmark) {
            // Skip the first 30 frames (shader/texture warm-up, first present).
            if (frameNo > 30) {
                double frameMs = (double)rawDt * 1000.0;
                benchSum += frameMs;
                if (frameMs < benchMin) benchMin = frameMs;
                if (frameMs > benchMax) benchMax = frameMs;
                benchFrames++;
            }
        }

        // Screenshot automation. TakeScreenshot() reads the back buffer after the
        // swap, i.e. the previously presented frame, so every screen is allowed
        // one extra frame to present before it is captured. First a tour of the
        // menu screens, then a bot-driven match.
        if (gShotsDir) {
            if (!autoMatchStarted) {
                static const int tourScreens[5] = { SCREEN_MENU, SCREEN_PLAY, SCREEN_SETTINGS, SCREEN_STATS, SCREEN_CONTROLS };
                static const char* tourNames[5] = { "00_menu.png", "01_play.png", "02_settings.png", "03_stats.png", "04_controls.png" };
                if (tourWait > 0) {
                    tourWait--;
                } else if (tourIndex < 5) {
                    captureShot(tourNames[tourIndex]);
                    tourIndex++;
                    if (tourIndex < 5) {
                        ui.screen = (UiScreen)tourScreens[tourIndex];
                        tourWait = 1;
                    } else {
                        autoMatchStarted = true;
                        curMap = std::max(0, std::min(1, ui.profile.mapIdx));
                        curMode = std::max(0, std::min(1, ui.profile.mode));
                        curDiff = std::max(0, std::min(3, ui.profile.difficulty));
                        StartMatch(match, worlds, curMap, curMode, curDiff, true);
                        inGame = true;
                        ui.screen = SCREEN_GAME;
                        nextShotAt = time + 0.4f;
                    }
                }
            } else if (time >= nextShotAt && shotCount < maxShots) {
                nextShotAt = time + 0.65f;
                char nm[64];
                std::snprintf(nm, sizeof(nm), "shot_%02d.png", shotCount);
                captureShot(nm);
            }
        }
    }

    if (gBenchmark && benchFrames > 0) {
        double avg = benchSum / benchFrames;
        char line[256];
        std::snprintf(line, sizeof(line),
            "benchmark: map=%d mode=%d diff=%d quality=%d frames=%d avg=%.2f ms (%.1f fps) min=%.2f max=%.2f\n",
            curMap, curMode, curDiff, rs.quality, benchFrames, avg, 1000.0 / std::max(0.001, avg), benchMin, benchMax);
        std::printf("%s", line);
        std::fflush(stdout);
        if (gOutFile) {
            FILE* f = std::fopen(gOutFile, "w");
            if (f) { std::fputs(line, f); std::fclose(f); }
        }
    }

    UnloadRenderTexture(uiTarget);
    ui.Shutdown();
    for (int mi = 0; mi < 2; mi++) worlds[mi].UnloadMeshes();
    render.Shutdown();
    gAudio.Shutdown();
    CloseWindow();
    return 0;
}

int main(int argc, char** argv) {
    ParseArgs(argc, argv);

    if (gSimulate > 0) {
        EnsureConsoleOutput();
        return SimulateLoop();
    }
    if (gBenchmark) EnsureConsoleOutput();

    return RunWindowed();
}
