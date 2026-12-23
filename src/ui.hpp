#pragma once
#include "core.hpp"
#include "world.hpp"
#include "match.hpp"
#include "render.hpp"
#include <string>

namespace bp {

// ---------------------------------------------------------------------------
// Persistent profile: career stats + user settings.
// Stored in %APPDATA%\BreachProtocol\profile.txt (fallback: ./profile.txt).
// ---------------------------------------------------------------------------
struct Profile {
    int games = 0, wins = 0, losses = 0, draws = 0;
    int kills = 0, deaths = 0, assists = 0, headshots = 0;
    int shotsFired = 0, shotsHit = 0;
    float damage = 0.0f;

    // settings
    int quality = 1;          // 0 low, 1 medium, 2 high
    float fov = 62.0f;
    bool showFps = false;
    bool viewmodel = true;
    bool music = true;
    int difficulty = 1;       // 0..3
    int mode = 0;             // 0 quick MR6, 1 competitive MR12
    int mapIdx = 0;           // 0 Fort, 1 Depot
};

bool ProfileLoad(Profile& p);
bool ProfileSave(const Profile& p);

enum UiScreen {
    SCREEN_MENU = 0,
    SCREEN_PLAY,
    SCREEN_SETTINGS,
    SCREEN_STATS,
    SCREEN_CONTROLS,
    SCREEN_GAME
};

struct UiResult {
    bool startMatch = false;   // begin a new match with profile.mapIdx/mode/difficulty
    bool restartMatch = false; // restart current match with same settings
    bool quitToMenu = false;
    bool quitApp = false;
    bool settingsChanged = false; // profile settings changed -> save
};

struct UiCtx {
    Match* match = nullptr;
    const World* world = nullptr;
    const Renderer* render = nullptr;
    RenderSettings* settings = nullptr;
    bool inGame = false;       // application is inside a running match
    int winW = 1280, winH = 720;
    int fps = 60;
};

class Ui {
public:
    bool ready = false;
    Profile profile;
    UiScreen screen = SCREEN_MENU;
    bool showBuy = false;
    bool showScore = false;
    bool showPause = false;
    bool cursorVisible = false;
    UiResult result;

    void Init();
    void Shutdown();
    void Reset(); // return to main menu, clear match overlays

    void Update(float dt, UiCtx& ctx);
    void Draw(UiCtx& ctx);

    // whether the OS cursor should be visible right now
    bool WantCursor() const;

    void Toast(const char* text, int style);

private:
    Font fTitle{};
    Font fBody{};
    float t = 0.0f;
    float menuCamTime = 0.0f;

    // menu widget state
    int focused = 0;
    float toastTime = 0.0f;
    std::string toastText;
    int toastStyle = 0;

    float confirmQuitGame = 0.0f;

    void DrawMenu(UiCtx& ctx);
    void DrawPlay(UiCtx& ctx);
    void DrawSettings(UiCtx& ctx);
    void DrawStats(UiCtx& ctx);
    void DrawControls(UiCtx& ctx);
    void DrawHud(UiCtx& ctx);
    void DrawBuyMenu(UiCtx& ctx);
    void DrawScoreboard(UiCtx& ctx);
    void DrawPause(UiCtx& ctx);
    void DrawMatchEnd(UiCtx& ctx);
    void DrawBanner(UiCtx& ctx);
    void DrawRadar(UiCtx& ctx);
};

} // namespace bp
