#include "ui.hpp"
#include "audio.hpp"
#include "embedded_fonts.hpp"
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>
#include <filesystem>

namespace bp {

// ===========================================================================
// Profile persistence
// ===========================================================================
static std::string ProfilePath() {
    const char* app = std::getenv("APPDATA");
    if (app && app[0]) {
        std::string dir = std::string(app) + "\\BreachProtocol";
        // std::filesystem instead of std::system("mkdir ..."): spawning cmd.exe
        // every time settings were saved flashed a console window on screen.
        static bool dirReady = false;
        if (!dirReady) {
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
            dirReady = true;
        }
        return dir + "\\profile.txt";
    }
    return "profile.txt";
}

bool ProfileLoad(Profile& p) {
    FILE* f = std::fopen(ProfilePath().c_str(), "r");
    if (!f) return false;
    char key[64] = { 0 }; float fv = 0.0f;
    while (std::fscanf(f, " %63s %f", key, &fv) == 2) {
        int iv = (int)fv;
        if (!std::strcmp(key, "games")) p.games = iv;
        else if (!std::strcmp(key, "wins")) p.wins = iv;
        else if (!std::strcmp(key, "losses")) p.losses = iv;
        else if (!std::strcmp(key, "draws")) p.draws = iv;
        else if (!std::strcmp(key, "kills")) p.kills = iv;
        else if (!std::strcmp(key, "deaths")) p.deaths = iv;
        else if (!std::strcmp(key, "assists")) p.assists = iv;
        else if (!std::strcmp(key, "headshots")) p.headshots = iv;
        else if (!std::strcmp(key, "shots_fired")) p.shotsFired = iv;
        else if (!std::strcmp(key, "shots_hit")) p.shotsHit = iv;
        else if (!std::strcmp(key, "damage")) p.damage = fv;
        else if (!std::strcmp(key, "quality")) p.quality = iv;
        else if (!std::strcmp(key, "fov")) p.fov = fv;
        else if (!std::strcmp(key, "show_fps")) p.showFps = iv != 0;
        else if (!std::strcmp(key, "viewmodel")) p.viewmodel = iv != 0;
        else if (!std::strcmp(key, "music")) p.music = iv != 0;
        else if (!std::strcmp(key, "difficulty")) p.difficulty = iv;
        else if (!std::strcmp(key, "mode")) p.mode = iv;
        else if (!std::strcmp(key, "map")) p.mapIdx = iv;
    }
    std::fclose(f);
    p.quality = std::max(0, std::min(2, p.quality));
    p.fov = std::max(55.0f, std::min(95.0f, p.fov));
    p.difficulty = std::max(0, std::min(3, p.difficulty));
    p.mode = (p.mode == 1) ? 1 : 0;
    p.mapIdx = (p.mapIdx == 1) ? 1 : 0;
    return true;
}

bool ProfileSave(const Profile& p) {
    FILE* f = std::fopen(ProfilePath().c_str(), "w");
    if (!f) return false;
    std::fprintf(f, "games %d\nwins %d\nlosses %d\ndraws %d\n", p.games, p.wins, p.losses, p.draws);
    std::fprintf(f, "kills %d\ndeaths %d\nassists %d\nheadshots %d\n", p.kills, p.deaths, p.assists, p.headshots);
    std::fprintf(f, "shots_fired %d\nshots_hit %d\ndamage %.1f\n", p.shotsFired, p.shotsHit, p.damage);
    std::fprintf(f, "quality %d\nfov %.1f\n", p.quality, p.fov);
    std::fprintf(f, "show_fps %d\nviewmodel %d\nmusic %d\n", p.showFps ? 1 : 0, p.viewmodel ? 1 : 0, p.music ? 1 : 0);
    std::fprintf(f, "difficulty %d\nmode %d\nmap %d\n", p.difficulty, p.mode, p.mapIdx);
    std::fclose(f);
    return true;
}

// ===========================================================================
// Helpers
// ===========================================================================
namespace {

const Color cPanel = Col(13, 15, 19, 238);
const Color cPanel2 = Col(22, 26, 32, 238);
const Color cBorder = Col(72, 82, 94, 255);
const Color cBorderSoft = Col(48, 56, 66, 255);
const Color cText = Col(232, 232, 226, 255);
const Color cDim = Col(148, 152, 160, 255);
const Color cAccent = Col(240, 134, 58, 255);
const Color cBlue = Col(72, 162, 228, 255);
const Color cGood = Col(118, 224, 152, 255);
const Color cBad = Col(244, 104, 92, 255);
const Color cGold = Col(255, 198, 96, 255);

struct Rect { float x, y, w, h; };

bool InRect(Rect r, Vector2 p) {
    return p.x >= r.x && p.x <= r.x + r.w && p.y >= r.y && p.y <= r.y + r.h;
}

std::string Money(int v) {
    std::string s = std::to_string(std::max(0, v));
    std::string out;
    int n = 0;
    for (int i = (int)s.size() - 1; i >= 0; i--) {
        out.insert(out.begin(), s[i]);
        if (++n % 3 == 0 && i > 0) out.insert(out.begin(), ' ');
    }
    return "$" + out;
}

void DrawTextShadow(Font f, const char* s, float x, float y, float size, Color c, float shadow = 2.0f) {
    DrawTextEx(f, s, Vector2{ x + shadow, y + shadow + 1.0f }, size, 1.0f, Col(0, 0, 0, 170));
    DrawTextEx(f, s, Vector2{ x, y }, size, 1.0f, c);
}

void DrawTextCenter(Font f, const char* s, float cx, float y, float size, Color c, float shadow = 2.0f) {
    Vector2 m = MeasureTextEx(f, s, size, 1.0f);
    DrawTextShadow(f, s, cx - m.x * 0.5f, y, size, c, shadow);
}

void DrawPanel(Rect r, Color bg, Color border, float bw = 1.0f) {
    DrawRectangle((int)r.x, (int)r.y, (int)r.w, (int)r.h, bg);
    DrawRectangleLinesEx(Rectangle{ r.x, r.y, r.w, r.h }, bw, border);
}

bool DrawButton(Rect r, const char* label, Font f, float size, bool enabled, bool& hovered, Vector2 mouse) {
    hovered = enabled && InRect(r, mouse);
    Color bg = !enabled ? Col(40, 44, 50, 230) : (hovered ? Col(58, 66, 78, 240) : Col(26, 30, 37, 235));
    Color border = !enabled ? cBorderSoft : (hovered ? cAccent : cBorder);
    DrawPanel(r, bg, border, hovered ? 2.0f : 1.0f);
    Color tc = !enabled ? cDim : cText;
    DrawTextCenter(f, label, r.x + r.w * 0.5f, r.y + (r.h - size) * 0.5f - 1.0f, size, tc);
    return enabled && InRect(r, mouse) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

bool DrawToggle(Rect r, bool value, Font f, float size, bool& hovered, Vector2 mouse) {
    hovered = InRect(r, mouse);
    Color bg = value ? cBlue : Col(26, 30, 37, 235);
    DrawPanel(r, bg, hovered ? cAccent : cBorder, hovered ? 2.0f : 1.0f);
    DrawTextCenter(f, value ? "ВКЛ" : "ВЫКЛ", r.x + r.w * 0.5f, r.y + (r.h - size) * 0.5f - 1.0f, size, cText);
    return InRect(r, mouse) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

Vector2 MouseUI(const UiCtx& ctx) {
    return V2(GetMouseX() * (1280.0f / (float)ctx.winW), GetMouseY() * (720.0f / (float)ctx.winH));
}

bool AnyPressed() {
    return IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

} // namespace

// ===========================================================================
// Ui lifecycle
// ===========================================================================
void Ui::Init() {
    std::vector<int> cp;
    for (int c = 32; c <= 126; c++) cp.push_back(c);
    const int extra[] = {
        0x00AB, 0x00BB, 0x00B0, 0x00B7, 0x00D7,
        0x0401, 0x0410, 0x044F, 0x0451,
        0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D,
        0x2022, 0x2026, 0x2116,
        0x2190, 0x2191, 0x2192, 0x2193, 0x2194,
        0x20BD
    };
    for (int e : extra) {
        if (e == 0x0410 || e == 0x044F) {
            for (int c = 0x0410; c <= 0x044F; c++) cp.push_back(c);
        } else cp.push_back(e);
    }
    std::sort(cp.begin(), cp.end());
    cp.erase(std::unique(cp.begin(), cp.end()), cp.end());

    fTitle = LoadFontFromMemory(".ttf", kFontRusso, (int)kFontRussoSize, 80, cp.data(), (int)cp.size());
    fBody = LoadFontFromMemory(".ttf", kFontRoboto, (int)kFontRobotoSize, 40, cp.data(), (int)cp.size());
    if (fTitle.texture.id != 0) {
        GenTextureMipmaps(&fTitle.texture);
        SetTextureFilter(fTitle.texture, TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(fTitle.texture, TEXTURE_WRAP_CLAMP);
    }
    if (fBody.texture.id != 0) {
        GenTextureMipmaps(&fBody.texture);
        SetTextureFilter(fBody.texture, TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(fBody.texture, TEXTURE_WRAP_CLAMP);
    }

    ProfileLoad(profile);
    ready = true;
    t = 0.0f;
    screen = SCREEN_MENU;
    showBuy = showScore = showPause = false;
    result = UiResult{};
}

void Ui::Shutdown() {
    if (!ready) return;
    if (fTitle.texture.id != 0) UnloadFont(fTitle);
    if (fBody.texture.id != 0) UnloadFont(fBody);
    fTitle = Font{}; fBody = Font{};
    ready = false;
}

void Ui::Reset() {
    screen = SCREEN_MENU;
    showBuy = showScore = showPause = false;
}

bool Ui::WantCursor() const {
    if (screen != SCREEN_GAME) return true;
    if (showBuy || showPause) return true;
    return false;
}

void Ui::Toast(const char* text, int style) {
    toastText = text;
    toastStyle = style;
    toastTime = 2.6f;
}

// ===========================================================================
// Update: state transitions, keyboard handling, result reset.
// All mouse-driven widgets are drawn & processed in Draw().
// ===========================================================================
void Ui::Update(float dt, UiCtx& ctx) {
    t += dt;
    if (toastTime > 0.0f) toastTime -= dt;
    // NOTE: result flags are produced in Draw() and consumed by main.cpp at the
    // start of the next frame, so they must NOT be cleared here. They are
    // cleared at the beginning of Draw(), right before widgets can set new ones.

    if (screen != SCREEN_GAME) {
        showBuy = showScore = showPause = false;
    }
    if (screen == SCREEN_GAME && ctx.match) {
        Match& m = *ctx.match;
        Player* h = m.Human();
        if (m.phase == PHASE_MATCH_END) {
            showBuy = showScore = showPause = false;
            return;
        }
        bool canBuy = h && m.CanBuyNow(*h) && (m.phase == PHASE_FREEZE || m.phase == PHASE_LIVE);
        if (IsKeyPressed(KEY_ESCAPE)) {
            if (showPause) showPause = false;
            else if (showBuy) { showBuy = false; gAudio.PlayOne(gAudio.uiClick, 0.4f); }
            else if (m.phase == PHASE_FREEZE || m.phase == PHASE_LIVE || m.phase == PHASE_PLANTED) {
                showPause = true;
                gAudio.PlayOne(gAudio.uiClick, 0.4f);
            }
        }
        if (IsKeyPressed(KEY_B)) {
            if (canBuy) { showBuy = !showBuy; gAudio.PlayOne(gAudio.uiClick, 0.4f); }
        }
        if (showBuy && !canBuy) showBuy = false;
        if (IsKeyDown(KEY_TAB) && !showPause && !showBuy) showScore = true;
        if (!IsKeyDown(KEY_TAB) || showPause) showScore = false;
        (void)h;
    }
}

// ===========================================================================
// Draw: everything (menu screens, HUD, overlays).
// Bound texture at call time is the 1280x720 UI canvas.
// ===========================================================================
void Ui::Draw(UiCtx& ctx) {
    if (!ready) return;
    // Previous frame's results have been consumed by main.cpp by now; start
    // collecting a fresh set while widgets below are processed.
    result = UiResult{};

    // Darken the live 3D backdrop on menu screens so text and panels stay readable.
    if (screen != SCREEN_GAME) {
        DrawRectangleGradientV(0, 0, 1280, 720, Col(9, 11, 15, 168), Col(9, 11, 15, 208));
    }

    switch (screen) {
        case SCREEN_MENU: DrawMenu(ctx); break;
        case SCREEN_PLAY: DrawPlay(ctx); break;
        case SCREEN_SETTINGS: DrawSettings(ctx); break;
        case SCREEN_STATS: DrawStats(ctx); break;
        case SCREEN_CONTROLS: DrawControls(ctx); break;
        case SCREEN_GAME: {
            if (!ctx.match) { screen = SCREEN_MENU; break; }
            Match& m = *ctx.match;
            DrawHud(ctx);
            if (m.phase == PHASE_MATCH_END) {
                DrawMatchEnd(ctx);
            } else {
                if (showScore) DrawScoreboard(ctx);
                if (showPause) DrawPause(ctx);
                if (showBuy) DrawBuyMenu(ctx);
            }
            break;
        }
    }

    if (toastTime > 0.0f) {
        float a = Clamp01(toastTime / 0.5f) * Clamp01((2.6f - toastTime) / 0.25f + 0.1f);
        Color c = toastStyle == 1 ? cGood : (toastStyle == 2 ? cBad : cGold);
        c.a = (unsigned char)(a * 255.0f);
        DrawTextCenter(fBody, toastText.c_str(), 640.0f, 130.0f, 24.0f, c);
    }

    if (ctx.settings && ctx.settings->showFps) {
        // Top-right corner, above the killfeed, so it never collides with the HUD.
        std::string ft = std::to_string(ctx.fps) + " FPS";
        float fw = MeasureTextEx(fBody, ft.c_str(), 16.0f, 1.0f).x;
        DrawTextShadow(fBody, ft.c_str(), 1250.0f - fw, 12.0f, 16.0f, cDim, 1.0f);
    }
}

void Ui::DrawMenu(UiCtx& ctx) {
    Vector2 mouse = MouseUI(ctx);
    DrawTextCenter(fTitle, "BREACH PROTOCOL", 640.0f, 90.0f, 64.0f, Col(244, 236, 216, 255));
    DrawTextShadow(fBody, "ТАКТИЧЕСКИЙ ШТУРМ 5×5 · ОБЕЗВРЕЖИВАНИЕ ЗАРЯДА", 640.0f, 190.0f, 20.0f, cDim);
    DrawRectangle(420, 238, 440, 2, Col(90, 100, 112, 200));

    const char* items[5] = { "ИГРАТЬ", "НАСТРОЙКИ", "СТАТИСТИКА", "УПРАВЛЕНИЕ", "ВЫХОД" };
    float y = 300.0f;
    for (int i = 0; i < 5; i++) {
        Rect r{ 440.0f, y, 400.0f, 54.0f };
        bool hv = false;
        if (DrawButton(r, items[i], fBody, 24.0f, true, hv, mouse)) {
            gAudio.PlayOne(gAudio.uiClick, 0.5f);
            if (i == 0) { screen = SCREEN_PLAY; focused = 0; }
            else if (i == 1) { screen = SCREEN_SETTINGS; focused = 0; }
            else if (i == 2) { screen = SCREEN_STATS; focused = 0; }
            else if (i == 3) { screen = SCREEN_CONTROLS; focused = 0; }
            else result.quitApp = true;
        } else if (hv) gAudio.PlayOne(gAudio.uiHover, 0.18f);
        y += 64.0f;
    }

    DrawTextShadow(fBody, "Оригинальный проект. Не связан с Valve / Counter-Strike.", 640.0f, 660.0f, 15.0f, Col(110, 114, 122, 255));
    DrawTextShadow(fBody, "v1.0 · 2026", 640.0f, 682.0f, 14.0f, Col(100, 104, 112, 255));
}

void Ui::DrawPlay(UiCtx& ctx) {
    Vector2 mouse = MouseUI(ctx);
    DrawTextCenter(fTitle, "НОВЫЙ МАТЧ", 640.0f, 60.0f, 42.0f, cText);

    const char* maps[2] = { "ФОРТ", "ДЕПО" };
    const char* subs[2] = { "Пыльный плацдарм · 64×52", "Промышленный узел · 60×50" };
    for (int i = 0; i < 2; i++) {
        Rect r{ i == 0 ? 300.0f : 690.0f, 140.0f, 290.0f, 120.0f };
        bool sel = profile.mapIdx == i;
        Color bg = sel ? Col(38, 46, 58, 245) : Col(20, 24, 30, 240);
        DrawPanel(r, bg, sel ? cAccent : cBorder, sel ? 2.0f : 1.0f);
        DrawTextCenter(fTitle, maps[i], r.x + r.w * 0.5f, r.y + 16.0f, 30.0f, sel ? cGold : cText);
        DrawTextCenter(fBody, subs[i], r.x + r.w * 0.5f, r.y + 70.0f, 17.0f, cDim);
        if (InRect(r, mouse) && AnyPressed()) { profile.mapIdx = i; gAudio.PlayOne(gAudio.uiClick, 0.5f); }
    }

    // Rows share a left label column (x=300) and a right control column (x=520..1082).
    DrawTextShadow(fBody, "РЕЖИМ", 300.0f, 300.0f, 20.0f, cDim);
    const char* modes[2] = { "Быстрый · MR6", "Соревновательный · MR12" };
    for (int i = 0; i < 2; i++) {
        Rect r{ 520.0f + i * 287.0f, 288.0f, 275.0f, 44.0f };
        bool sel = profile.mode == i;
        DrawPanel(r, sel ? Col(34, 44, 56, 245) : Col(20, 24, 30, 240), sel ? cBlue : cBorder, sel ? 2.0f : 1.0f);
        DrawTextCenter(fBody, modes[i], r.x + r.w * 0.5f, r.y + 9.0f, 18.0f, sel ? cText : cDim);
        if (InRect(r, mouse) && AnyPressed()) { profile.mode = i; gAudio.PlayOne(gAudio.uiClick, 0.5f); }
    }

    DrawTextShadow(fBody, "СЛОЖНОСТЬ", 300.0f, 362.0f, 20.0f, cDim);
    const char* diffs[4] = { "Новичок", "Опытный", "Ветеран", "Элита" };
    for (int i = 0; i < 4; i++) {
        Rect r{ 520.0f + i * 143.0f, 350.0f, 133.0f, 44.0f };
        bool sel = profile.difficulty == i;
        DrawPanel(r, sel ? Col(34, 44, 56, 245) : Col(20, 24, 30, 240), sel ? cBlue : cBorder, sel ? 2.0f : 1.0f);
        DrawTextCenter(fBody, diffs[i], r.x + r.w * 0.5f, r.y + 9.0f, 18.0f, sel ? cText : cDim);
        if (InRect(r, mouse) && AnyPressed()) { profile.difficulty = i; gAudio.PlayOne(gAudio.uiClick, 0.5f); }
    }

    Rect start{ 390.0f, 456.0f, 500.0f, 60.0f };
    bool hv = false;
    if (DrawButton(start, "НАЧАТЬ МАТЧ", fTitle, 30.0f, true, hv, mouse)) {
        gAudio.PlayOne(gAudio.uiClick, 0.6f);
        result.startMatch = true;
        screen = SCREEN_GAME;
    }
    Rect back{ 390.0f, 536.0f, 500.0f, 48.0f };
    if (DrawButton(back, "НАЗАД", fBody, 22.0f, true, hv, mouse)) {
        gAudio.PlayOne(gAudio.uiClick, 0.5f);
        screen = SCREEN_MENU;
    }
}

void Ui::DrawSettings(UiCtx& ctx) {
    Vector2 mouse = MouseUI(ctx);
    DrawTextCenter(fTitle, "НАСТРОЙКИ", 640.0f, 60.0f, 42.0f, cText);
    float y = 120.0f;

    DrawTextShadow(fBody, "КАЧЕСТВО ГРАФИКИ", 280.0f, y, 22.0f, cDim);
    const char* quals[3] = { "Низкое", "Среднее", "Высокое" };
    for (int i = 0; i < 3; i++) {
        Rect r{ 640.0f + i * 170.0f, y - 4.0f, 158.0f, 44.0f };
        bool sel = profile.quality == i;
        DrawPanel(r, sel ? Col(34, 44, 56, 245) : Col(20, 24, 30, 240), sel ? cBlue : cBorder, sel ? 2.0f : 1.0f);
        DrawTextCenter(fBody, quals[i], r.x + r.w * 0.5f, r.y + 10.0f, 18.0f, sel ? cText : cDim);
        if (InRect(r, mouse) && AnyPressed()) { profile.quality = i; gAudio.PlayOne(gAudio.uiClick, 0.5f); }
    }
    y += 70.0f;

    DrawTextShadow(fBody, "ПОЛЕ ЗРЕНИЯ", 280.0f, y, 22.0f, cDim);
    Rect track{ 640.0f, y + 6.0f, 420.0f, 6.0f };
    DrawRectangle((int)track.x, (int)track.y, (int)track.w, (int)track.h, Col(40, 46, 56, 255));
    float frac = (profile.fov - 60.0f) / 30.0f;
    DrawRectangle((int)track.x, (int)track.y, (int)(track.w * frac), (int)track.h, cAccent);
    float knobX = track.x + track.w * frac;
    DrawCircle((int)knobX, (int)(track.y + 3.0f), 9.0f, cAccent);
    DrawTextShadow(fBody, std::to_string((int)profile.fov).c_str(), knobX - 14.0f, y - 30.0f, 20.0f, cText);
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && InRect(Rect{ track.x - 14.0f, track.y - 16.0f, track.w + 28.0f, 36.0f }, mouse)) {
        float f2 = (mouse.x - track.x) / track.w;
        profile.fov = 60.0f + Clamp01(f2) * 30.0f;
    }
    y += 76.0f;

    struct ToggleDef { const char* label; bool* value; };
    ToggleDef toggles[3] = {
        { "ПОКАЗЫВАТЬ FPS", &profile.showFps },
        { "ОРУЖИЕ ОТ ПЕРВОГО ЛИЦА", &profile.viewmodel },
        { "МУЗЫКА В МЕНЮ", &profile.music },
    };
    for (int i = 0; i < 3; i++) {
        DrawTextShadow(fBody, toggles[i].label, 280.0f, y + 6.0f, 20.0f, cText);
        Rect r{ 800.0f, y, 120.0f, 40.0f };
        bool hv = false;
        if (DrawToggle(r, *toggles[i].value, fBody, 18.0f, hv, mouse)) {
            *toggles[i].value = !*toggles[i].value;
            gAudio.PlayOne(gAudio.uiClick, 0.5f);
        }
        y += 58.0f;
    }

    Rect save{ 390.0f, 560.0f, 500.0f, 52.0f };
    bool hv = false;
    if (DrawButton(save, "СОХРАНИТЬ И НАЗАД", fBody, 22.0f, true, hv, mouse)) {
        gAudio.PlayOne(gAudio.uiClick, 0.5f);
        ProfileSave(profile);
        result.settingsChanged = true;
        screen = SCREEN_MENU;
    }
}

void Ui::DrawStats(UiCtx& ctx) {
    Vector2 mouse = MouseUI(ctx);
    int games = std::max(1, profile.games);
    float winPct = 100.0f * profile.wins / games;
    float acc = profile.shotsFired > 0 ? 100.0f * profile.shotsHit / profile.shotsFired : 0.0f;
    struct Row { const char* label; std::string value; Color col; };
    Row rows[] = {
        { "МАТЧИ", std::to_string(profile.games), cText },
        { "ПОБЕДЫ", std::to_string(profile.wins), cGood },
        { "ПОРАЖЕНИЯ", std::to_string(profile.losses), cBad },
        { "НИЧЬИ", std::to_string(profile.draws), cDim },
        { "ПРОЦЕНТ ПОБЕД", std::to_string((int)winPct) + "%", cGold },
        { "УБИЙСТВА", std::to_string(profile.kills), cText },
        { "СМЕРТИ", std::to_string(profile.deaths), cText },
        { "АССИСТЫ", std::to_string(profile.assists), cText },
        { "ХЕДШОТЫ", std::to_string(profile.headshots), cText },
        { "ТОЧНОСТЬ", std::to_string((int)acc) + "%", cText },
        { "УРОН", std::to_string((int)profile.damage), cText },
    };
    DrawTextCenter(fTitle, "СТАТИСТИКА", 640.0f, 60.0f, 42.0f, cText);
    float y = 150.0f;
    for (int i = 0; i < 11; i++) {
        bool odd = (i % 2) == 1;
        DrawRectangle(280, (int)y, 720, 40, odd ? Col(18, 22, 28, 230) : Col(24, 28, 36, 230));
        DrawTextShadow(fBody, rows[i].label, 306.0f, y + 8.0f, 19.0f, cDim);
        DrawTextShadow(fBody, rows[i].value.c_str(), 920.0f, y + 8.0f, 19.0f, rows[i].col);
        y += 44.0f;
    }
    Rect back{ 390.0f, y + 20.0f, 500.0f, 48.0f };
    bool hv = false;
    if (DrawButton(back, "НАЗАД", fBody, 22.0f, true, hv, mouse)) {
        gAudio.PlayOne(gAudio.uiClick, 0.5f);
        screen = SCREEN_MENU;
    }
}

void Ui::DrawControls(UiCtx& ctx) {
    Vector2 mouse = MouseUI(ctx);
    DrawTextCenter(fTitle, "УПРАВЛЕНИЕ", 640.0f, 50.0f, 42.0f, cText);
    struct Row { const char* key; const char* action; };
    const Row rows[] = {
        { "W A S D", "Перемещение" },
        { "SHIFT", "Шаг (тихий ход)" },
        { "CTRL", "Присесть" },
        { "ПРОБЕЛ", "Прыжок" },
        { "ЛКМ", "Огонь / бросок гранаты" },
        { "ПКМ", "Прицеливание (оптика)" },
        { "R", "Перезарядка" },
        { "1 / 2 / 3", "Основное / Пистолет / Нож" },
        { "4", "Выбор гранаты" },
        { "E", "Заложить / обезвредить / подобрать" },
        { "B", "Меню покупки" },
        { "TAB", "Таблица счёта" },
        { "ESC", "Пауза" },
        { "КОЛЕСО МЫШИ", "Смена оружия" },
        { "ЛКМ (при смерти)", "Смена наблюдаемого игрока" },
    };
    float y = 116.0f;
    for (int i = 0; i < 15; i++) {
        bool odd = (i % 2) == 1;
        DrawRectangle(260, (int)y, 760, 32, odd ? Col(18, 22, 28, 230) : Col(24, 28, 36, 230));
        DrawTextShadow(fBody, rows[i].key, 286.0f, y + 4.0f, 18.0f, cGold);
        DrawTextShadow(fBody, rows[i].action, 560.0f, y + 4.0f, 18.0f, cText);
        y += 34.0f;
    }
    Rect back{ 390.0f, y + 14.0f, 500.0f, 48.0f };
    bool hv = false;
    if (DrawButton(back, "НАЗАД", fBody, 22.0f, true, hv, mouse)) {
        gAudio.PlayOne(gAudio.uiClick, 0.5f);
        screen = SCREEN_MENU;
    }
}

// ===========================================================================
// HUD
// ===========================================================================
void Ui::DrawHud(UiCtx& ctx) {
    Match& m = *ctx.match;
    Player& h = m.players[m.humanIndex];
    bool att = m.IsAttacker(h);
    const MapDef& map = *m.map;

    Color colAtt = SideAccent(SIDE_ATTACK);
    Color colDef = SideAccent(SIDE_DEFEND);

    // ----- top score strip -----
    int scoreAtt = m.teams[0].side == SIDE_ATTACK ? m.teams[0].score : m.teams[1].score;
    int scoreDef = m.teams[0].side == SIDE_DEFEND ? m.teams[0].score : m.teams[1].score;
    {
        const std::string sa = std::to_string(scoreAtt), sd = std::to_string(scoreDef);
        Vector2 wa = MeasureTextEx(fTitle, sa.c_str(), 40.0f, 1.0f);
        DrawTextShadow(fTitle, sa.c_str(), 540.0f - wa.x, 10.0f, 40.0f, colAtt);
        DrawTextShadow(fTitle, sd.c_str(), 740.0f, 10.0f, 40.0f, colDef);
    }
    std::string roundTxt = "РАУНД " + std::to_string(m.roundNumber) + "  ·  " + map.name;
    DrawTextCenter(fBody, roundTxt.c_str(), 640.0f, 66.0f, 18.0f, cDim);

    // round timer: freeze countdown, remaining round time, or bomb countdown
    int t = 0;
    Color tc = cText;
    if (m.phase == PHASE_FREEZE) {
        t = (int)std::ceil(m.freezeRemain);
        tc = Col(255, 220, 140, 255);
    } else if (m.phase == PHASE_PLANTED) {
        t = (int)std::ceil(std::max(0.0f, m.bomb.timer));
        tc = Col(255, 80, 60, 255);
    } else {
        t = (int)std::ceil(std::max(0.0f, m.roundDuration - m.liveTime));
        if (m.phase == PHASE_LIVE && t <= 10) tc = Col(255, 150, 90, 255);
    }
    int mm = t / 60, ss = t % 60;
    char tb[16];
    std::snprintf(tb, sizeof(tb), "%02d:%02d", mm, ss);
    DrawTextCenter(fTitle, tb, 640.0f, 16.0f, 30.0f, tc);

    // planted bomb marker under the round strip
    if (m.phase == PHASE_PLANTED) {
        DrawTextCenter(fBody, "ЗАРЯД АКТИВЕН", 640.0f, 98.0f, 16.0f, Col(255, 80, 60, 235));
    }

    // ----- radar -----
    DrawRadar(ctx);

    // ----- killfeed -----
    float ky = 40.0f;
    for (const auto& e : m.killfeed) {
        float age = m.matchTime - e.bornAt;
        if (age > 6.0f) continue;
        float a = Clamp01(6.0f - age);
        if (age > 5.2f) a *= (6.0f - age) / 0.8f;
        int kSide = (e.killerTeam >= 0 && e.killerTeam < 2) ? m.side[e.killerTeam] : SIDE_ATTACK;
        int vSide = 1 - kSide;
        Color kc = SideAccent(kSide); kc.a = (unsigned char)(a * 255.0f);
        Color vc = SideAccent(vSide); vc.a = (unsigned char)(a * 255.0f);
        Color dimc = cDim; dimc.a = (unsigned char)(a * 255.0f);
        float size = 18.0f;
        std::string mid = "  " + std::string(kWeapons[e.weapon].shortName) + "  ";
        float w1 = MeasureTextEx(fBody, e.killer.c_str(), size, 1.0f).x;
        float w2 = MeasureTextEx(fBody, mid.c_str(), size, 1.0f).x;
        float w3 = MeasureTextEx(fBody, e.victim.c_str(), size, 1.0f).x;
        float x = 1248.0f - (w1 + w2 + w3);
        DrawRectangle((int)x - 8, (int)ky - 4, (int)(w1 + w2 + w3) + 16, 27, Col(8, 10, 14, (unsigned char)(a * 120.0f)));
        DrawTextShadow(fBody, e.killer.c_str(), x, ky, size, kc, 1.0f);
        x += w1;
        DrawTextShadow(fBody, mid.c_str(), x, ky, size, dimc, 1.0f);
        x += w2;
        DrawTextShadow(fBody, e.victim.c_str(), x, ky, size, vc, 1.0f);
        ky += 28.0f;
    }

    // ----- health / armor -----
    if (h.alive) {
        float hx = 30.0f, hy = 598.0f;
        DrawTextShadow(fBody, "ЗДОРОВЬЕ", hx, hy - 26.0f, 15.0f, cDim, 1.0f);
        DrawRectangle((int)hx, (int)hy, 260, 16, Col(30, 32, 38, 220));
        float hf = Clamp01(h.health / 100.0f);
        Color hc = hf > 0.5f ? cGood : (hf > 0.25f ? cGold : cBad);
        DrawRectangle((int)hx, (int)hy, (int)(260 * hf), 16, hc);
        DrawTextShadow(fBody, std::to_string((int)std::ceil(h.health)).c_str(), hx + 268.0f, hy - 2.0f, 20.0f, cText, 1.0f);

        float ay = hy + 36.0f;
        DrawTextShadow(fBody, "БРОНЯ", hx, ay - 20.0f, 15.0f, cDim, 1.0f);
        DrawRectangle((int)hx, (int)ay, 260, 16, Col(30, 32, 38, 220));
        float af = Clamp01(h.load.armor / 100.0f);
        DrawRectangle((int)hx, (int)ay, (int)(260 * af), 16, Col(72, 162, 228, 255));
        std::string armorTxt = std::to_string((int)h.load.armor);
        if (h.load.helmet) armorTxt += "  Ш";
        DrawTextShadow(fBody, armorTxt.c_str(), hx + 268.0f, ay - 2.0f, 20.0f, cText, 1.0f);

        DrawTextShadow(fTitle, Money(h.money).c_str(), hx, ay + 28.0f, 26.0f, cGold, 1.0f);
        if (m.CanBuyNow(h)) {
            DrawTextShadow(fBody, "B — ПОКУПКА", hx, ay + 65.0f, 14.0f, cDim, 1.0f);
        }
    }

    // ----- ammo -----
    if (h.alive) {
        int w = h.curWeapon;
        const float rx = 1248.0f;
        if (w >= WPN_P9 && w <= WPN_SNIPER) {
            int mag = m.CurMag(h), res = m.CurReserve(h);
            std::string ammo = std::to_string(mag);
            if (res > 0) ammo += " / " + std::to_string(res);
            Vector2 as = MeasureTextEx(fTitle, ammo.c_str(), 30.0f, 1.0f);
            DrawTextShadow(fTitle, ammo.c_str(), rx - as.x, 720.0f - 96.0f, 30.0f, cText, 1.0f);
            const char* wn = kWeapons[w].name;
            Vector2 ws = MeasureTextEx(fBody, wn, 16.0f, 1.0f);
            DrawTextShadow(fBody, wn, rx - ws.x, 720.0f - 62.0f, 16.0f, cDim, 1.0f);
            if (h.reloading) {
                float f = Clamp01(1.0f - (h.reloadEnd - m.matchTime) / std::max(0.01f, kWeapons[w].reloadTime));
                DrawRectangle(998, (int)(720.0f - 44.0f), 250, 5, Col(30, 32, 38, 220));
                DrawRectangle(998, (int)(720.0f - 44.0f), (int)(250 * f), 5, cGold);
            }
        } else if (IsGrenade(w)) {
            const char* gn = w == WPN_HE ? "ОСКОЛОЧНАЯ" : (w == WPN_FLASH ? "СВЕТОВАЯ" : "ДЫМОВАЯ");
            Vector2 gs = MeasureTextEx(fBody, gn, 20.0f, 1.0f);
            DrawTextShadow(fBody, gn, rx - gs.x, 720.0f - 70.0f, 20.0f, cText, 1.0f);
            const char* hint = "ЛКМ — бросок";
            Vector2 hs2 = MeasureTextEx(fBody, hint, 14.0f, 1.0f);
            DrawTextShadow(fBody, hint, rx - hs2.x, 720.0f - 46.0f, 14.0f, cDim, 1.0f);
        } else if (w == WPN_KNIFE) {
            Vector2 ks = MeasureTextEx(fBody, "НОЖ", 20.0f, 1.0f);
            DrawTextShadow(fBody, "НОЖ", rx - ks.x, 720.0f - 70.0f, 20.0f, cText, 1.0f);
        }

        float gx = 1000.0f, gy = 720.0f - 32.0f;
        const char* gl[3] = { "HE", "FL", "SM" };
        int counts[3] = { h.load.he, h.load.flash, h.load.smoke };
        for (int i = 0; i < 3; i++) {
            Color gc = counts[i] > 0 ? cText : cDim;
            if (h.grenadeSel == i && IsGrenade(w)) gc = cGold;
            DrawTextShadow(fBody, gl[i], gx + i * 62.0f, gy, 16.0f, gc, 1.0f);
            DrawTextShadow(fBody, std::to_string(counts[i]).c_str(), gx + i * 62.0f + 34.0f, gy, 16.0f, gc, 1.0f);
        }
    }

    // ----- crosshair -----
    if (h.alive && (m.phase == PHASE_LIVE || m.phase == PHASE_PLANTED)) {
        float spread = m.CurrentSpread(h);
        float gap = 6.0f + spread * 26.0f;
        if (gap > 44.0f) gap = 44.0f;
        Color ch = Col(255, 255, 255, 200);
        int cx = 640, cy = 360;
        int len = 7, th = 2;
        DrawRectangle(cx - th / 2, cy - (int)gap - len, th, len, ch);
        DrawRectangle(cx - th / 2, cy + (int)gap, th, len, ch);
        DrawRectangle(cx - (int)gap - len, cy - th / 2, len, th, ch);
        DrawRectangle(cx + (int)gap, cy - th / 2, len, th, ch);
        if (m.hitmarker > 0.0f) {
            float a = Clamp01(m.hitmarker / 0.25f);
            Color hc = m.hitmarkerKind == 1 ? cBad : Col(255, 255, 255, (unsigned char)(a * 255.0f));
            int s = m.hitmarkerKind == 1 ? 14 : 10;
            DrawLine(cx - s, cy - s, cx - s / 3, cy - s / 3, hc);
            DrawLine(cx + s, cy - s, cx + s / 3, cy - s / 3, hc);
            DrawLine(cx - s, cy + s, cx - s / 3, cy + s / 3, hc);
            DrawLine(cx + s, cy + s, cx + s / 3, cy + s / 3, hc);
        }
    }

    // ----- prompts -----
    float py = 540.0f;
    bool anyPrompt = false;
    if (h.alive) {
        if (att && m.IsBombCarrier(h) && m.phase == PHASE_LIVE && ctx.world->InAnySite(h.pos)) {
            DrawTextCenter(fBody, "E — ЗАЛОЖИТЬ ЗАРЯД", 640.0f, py, 22.0f, cGold);
            anyPrompt = true;
        } else if (!att && m.phase == PHASE_PLANTED && m.bomb.planted && Dist2D(h.pos, m.bomb.pos) < 1.8f) {
            DrawTextCenter(fBody, "E — ОБЕЗВРЕДИТЬ ЗАРЯД", 640.0f, py, 22.0f, cGood);
            anyPrompt = true;
        } else if (m.bomb.dropped && !m.bomb.planted && Dist2D(h.pos, m.bomb.dropPos) < 1.5f) {
            DrawTextCenter(fBody, "E — ПОДОБРАТЬ ЗАРЯД", 640.0f, py, 22.0f, cGold);
            anyPrompt = true;
        } else if (att && m.IsBombCarrier(h) && m.phase == PHASE_LIVE) {
            DrawTextCenter(fBody, "ЗАНЕСИТЕ ЗАРЯД НА ПЛОЩАДКУ (A / B)", 640.0f, py, 18.0f, cDim);
            anyPrompt = true;
        } else if (m.phase == PHASE_FREEZE) {
            DrawTextCenter(fBody, "ПРИГОТОВЬТЕСЬ...", 640.0f, py, 18.0f, cDim);
            anyPrompt = true;
        }
        if (anyPrompt && (h.planting || h.defusing)) {
            float f = h.planting ? m.playerPlantProgress : m.playerDefuseProgress;
            DrawRectangle(540, (int)(py + 34.0f), 200, 6, Col(30, 32, 38, 220));
            DrawRectangle(540, (int)(py + 34.0f), (int)(200 * Clamp01(f)), 6, h.planting ? cGold : cGood);
        }
    }

    // ----- spectate bar -----
    if (!h.alive && m.phase != PHASE_MATCH_END) {
        Player* view = m.Spectated();
        if (view) {
            std::string s = "НАБЛЮДЕНИЕ: " + view->name;
            DrawTextCenter(fBody, s.c_str(), 640.0f, 636.0f, 20.0f, cText);
            DrawTextCenter(fBody, "ЛКМ — следующий игрок", 640.0f, 662.0f, 15.0f, cDim);
        }
    }

    // ----- flash -----
    if (h.flash > 0.01f) {
        DrawRectangle(0, 0, 1280, 720, Col(255, 255, 255, (int)(Clamp01(h.flash) * 210.0f)));
    }
    if (m.damageFlash > 0.01f) {
        int intensity = (int)(Clamp01(m.damageFlash) * 150.0f);
        DrawRectangle(0, 0, 1280, 40, Col(200, 30, 30, intensity));
        DrawRectangle(0, 680, 1280, 40, Col(200, 30, 30, intensity));
        DrawRectangle(0, 0, 40, 720, Col(200, 30, 30, intensity));
        DrawRectangle(1240, 0, 40, 720, Col(200, 30, 30, intensity));
    }

    DrawBanner(ctx);
}

void Ui::DrawBanner(UiCtx& ctx) {
    Match& m = *ctx.match;
    if (m.bannerTime > m.bannerDuration) return;
    float age = m.bannerTime;
    if (m.bannerTitle.empty() && m.bannerSub.empty()) return;
    float a = 1.0f;
    if (age < 0.25f) a = age / 0.25f;
    if (age > m.bannerDuration - 0.6f) a = std::max(0.0f, (m.bannerDuration - age) / 0.6f);
    Color c = m.bannerColor;
    c.a = (unsigned char)(a * 255.0f);
    if (!m.bannerTitle.empty()) {
        Vector2 sz = MeasureTextEx(fTitle, m.bannerTitle.c_str(), 40.0f, 1.0f);
        float size = sz.x > 1100.0f ? 30.0f : 40.0f;
        DrawTextCenter(fTitle, m.bannerTitle.c_str(), 640.0f, 128.0f, size, c);
    }
    if (!m.bannerSub.empty()) {
        Vector2 sz = MeasureTextEx(fBody, m.bannerSub.c_str(), 20.0f, 1.0f);
        float size = sz.x > 1100.0f ? 16.0f : 20.0f;
        DrawTextCenter(fBody, m.bannerSub.c_str(), 640.0f, 180.0f, size, Col(c.r, c.g, c.b, (unsigned char)(a * 220.0f)));
    }
}

void Ui::DrawRadar(UiCtx& ctx) {
    Match& m = *ctx.match;
    if (!ctx.render) return;
    int mi = m.mapIndex;
    if (mi < 0 || mi > 1) return;
    Texture2D tex = ctx.render->radarTex[mi];
    if (tex.id == 0) return;
    int RW = ctx.render->radarW[mi], RH = ctx.render->radarH[mi];
    if (RW <= 0 || RH <= 0 || !m.map) return;

    // Fixed north-up minimap fitted into a square. The previous player-centred rotating
    // map pushed the panel off-screen near spawn corners.
    const float S = 210.0f;
    const float rx = 22.0f, ry = 22.0f;
    float fit = std::min(S / (float)RW, S / (float)RH);
    float dw = RW * fit, dh = RH * fit;
    float ox = rx + (S - dw) * 0.5f, oy = ry + (S - dh) * 0.5f;

    DrawRectangle((int)rx - 4, (int)ry - 4, (int)S + 8, (int)S + 8, Col(10, 12, 16, 205));
    DrawTexturePro(tex, Rectangle{ 0, 0, (float)RW, (float)RH },
                   Rectangle{ ox, oy, dw, dh }, Vector2{ 0, 0 }, 0.0f, WHITE);
    DrawRectangleLinesEx(Rectangle{ rx, ry, S, S }, 2.0f, Col(110, 120, 132, 210));
    DrawRectangleLinesEx(Rectangle{ rx - 4.0f, ry - 4.0f, S + 8.0f, S + 8.0f }, 1.0f, Col(40, 46, 56, 200));

    auto worldToScreen = [&](float wx, float wy, float& sx, float& sy) {
        sx = ox + (wx / (float)m.map->w) * dw;
        sy = oy + (wy / (float)m.map->h) * dh;
    };

    // site letters
    for (int si = 0; si < 2; si++) {
        const SiteDef& sd = m.map->sites[si];
        float sx, sy; worldToScreen(sd.center.x, sd.center.y, sx, sy);
        Color sc = si == 0 ? Col(120, 180, 235, 220) : Col(240, 190, 120, 220);
        DrawTextShadow(fBody, si == 0 ? "A" : "B", sx - 6.0f, sy - 10.0f, 20.0f, sc, 1.0f);
    }

    if (m.bomb.planted) {
        float bx, by; worldToScreen(m.bomb.pos.x, m.bomb.pos.y, bx, by);
        float pulse = 0.5f + 0.5f * std::sin(t * 8.0f);
        DrawCircle((int)bx, (int)by, 5.0f + 2.0f * pulse, Col(255, 70, 50, 235));
        DrawCircle((int)bx, (int)by, 9.0f + 3.0f * pulse, Col(255, 70, 50, 80));
    } else if (m.bomb.dropped) {
        float bx, by; worldToScreen(m.bomb.dropPos.x, m.bomb.dropPos.y, bx, by);
        DrawCircle((int)bx, (int)by, 4.0f, Col(255, 150, 60, 235));
    }

    Player& h = m.players[m.humanIndex];
    for (int i = 0; i < kMaxPlayers; i++) {
        const Player& p = m.players[i];
        if (!p.alive || i == m.humanIndex || p.team != h.team) continue;
        float sx, sy; worldToScreen(p.pos.x, p.pos.y, sx, sy);
        DrawCircle((int)sx, (int)sy, 3.2f, Col(130, 200, 130, 235));
    }

    {
        float px, py; worldToScreen(h.pos.x, h.pos.y, px, py);
        // yaw=0 faces -Y on the radar (north-up): rotate the local "up" arrow by +yaw.
        float ang = h.yaw * kDeg2Rad;
        float cs = std::cos(ang), sn = std::sin(ang);
        auto rp = [&](float lx, float ly, float& ax, float& ay) {
            ax = px + lx * cs - ly * sn;
            ay = py + lx * sn + ly * cs;
        };
        float x1, y1, x2, y2, x3, y3;
        rp(0.0f, -8.0f, x1, y1);
        rp(5.5f, 6.0f, x2, y2);
        rp(-5.5f, 6.0f, x3, y3);
        DrawTriangle(Vector2{ x1, y1 }, Vector2{ x2, y2 }, Vector2{ x3, y3 }, Col(255, 255, 255, 245));
    }
}

void Ui::DrawBuyMenu(UiCtx& ctx) {
    Match& m = *ctx.match;
    Player* h = m.Human();
    if (!h || !h->alive) { showBuy = false; return; }
    Vector2 mouse = MouseUI(ctx);

    DrawRectangle(0, 0, 1280, 720, Col(0, 0, 0, 120));
    Rect panel{ 160.0f, 60.0f, 960.0f, 600.0f };
    DrawPanel(panel, Col(12, 14, 18, 245), cBorder, 2.0f);
    DrawTextShadow(fTitle, "ПОКУПКА ОРУЖИЯ", 640.0f, 78.0f, 34.0f, cText);
    DrawTextShadow(fBody, Money(h->money).c_str(), 1030.0f, 84.0f, 24.0f, cGold);

    const int items[] = { BI_MAGNUM, BI_SMG, BI_RIFLE, BI_SHOTGUN, BI_SNIPER, BI_ARMOR, BI_KIT, BI_HE, BI_FLASH, BI_SMOKE };
    float y = 128.0f;
    for (int i = 0; i < 10; i++) {
        BuyOption o = m.GetBuyOption(*h, items[i]);
        Rect r{ 200.0f, y, 880.0f, 42.0f };
        bool hovered = InRect(r, mouse);
        Color bg = !o.allowed ? Col(26, 28, 34, 240) : (hovered ? Col(46, 54, 66, 245) : Col(20, 24, 31, 240));
        Color border = o.owned ? cGood : (hovered && o.allowed ? cAccent : cBorderSoft);
        DrawPanel(r, bg, border, hovered ? 2.0f : 1.0f);
        DrawTextShadow(fBody, o.name.c_str(), 220.0f, y + 8.0f, 20.0f, o.allowed ? cText : cDim);
        DrawTextShadow(fBody, o.sub.c_str(), 500.0f, y + 10.0f, 15.0f, cDim);
        if (o.owned) {
            DrawTextShadow(fBody, "КУПЛЕНО", 1000.0f, y + 8.0f, 18.0f, cGood);
        } else if (o.allowed) {
            DrawTextShadow(fBody, Money(o.price).c_str(), 1000.0f, y + 8.0f, 20.0f, h->money >= o.price ? cGold : cBad);
        } else {
            DrawTextShadow(fBody, "—", 1015.0f, y + 8.0f, 20.0f, cDim);
        }
        if (InRect(r, mouse) && AnyPressed()) {
            bool bought = m.TryBuy(*h, items[i], false);
            if (bought) gAudio.PlayOne(gAudio.buy, 0.6f);
            else gAudio.PlayOne(gAudio.deny, 0.5f);
        }
        y += 46.0f;
    }
    DrawTextShadow(fBody, "B / ESC — закрыть", 640.0f, y + 8.0f, 16.0f, cDim);
}

void Ui::DrawScoreboard(UiCtx& ctx) {
    Match& m = *ctx.match;
    DrawRectangle(0, 0, 1280, 720, Col(0, 0, 0, 130));
    const int W = 880, H = 356;
    const int X = (1280 - W) / 2, Y = (720 - H) / 2;
    DrawPanel(Rect{ (float)X, (float)Y, (float)W, (float)H }, Col(10, 12, 16, 246), cBorder, 2.0f);
    DrawTextCenter(fTitle, "ТАБЛИЦА СЧЁТА", X + W * 0.5f, Y + 12.0f, 24.0f, cText);

    for (int team = 0; team < 2; team++) {
        int tx = X + 20 + team * 440;
        Color sc = SideAccent(m.teams[team].side);
        bool att = m.teams[team].side == SIDE_ATTACK;
        std::string head = std::string(att ? "ШТУРМ" : "ОБОРОНА") + "  ·  " + std::to_string(m.teams[team].score);
        DrawTextShadow(fBody, head.c_str(), tx + 6.0f, Y + 50.0f, 18.0f, sc, 1.0f);

        const float colK = tx + 196.0f, colD = tx + 236.0f, colA = tx + 276.0f, colM = tx + 404.0f;
        const char* labels[4] = { "K", "D", "A", "$" };
        const float hx[4] = { colK, colD, colA, colM };
        for (int c = 0; c < 4; c++) {
            Vector2 hw = MeasureTextEx(fBody, labels[c], 14.0f, 1.0f);
            float lx = (c == 3) ? (hx[c] - hw.x) : hx[c];
            DrawTextShadow(fBody, labels[c], lx, Y + 80.0f, 14.0f, cDim, 1.0f);
        }

        for (int slot = 0; slot < 5; slot++) {
            int idx = team * 5 + slot;
            const Player& p = m.players[idx];
            float y = Y + 100.0f + slot * 38.0f;
            bool odd = (slot % 2) == 1;
            DrawRectangle(tx, (int)y, 420, 38, odd ? Col(22, 26, 33, 225) : Col(16, 19, 25, 225));
            bool me = idx == m.humanIndex;
            Color nc = me ? cGold : (p.alive ? cText : cDim);
            DrawTextShadow(fBody, p.name.c_str(), tx + 10.0f, y + 8.0f, 17.0f, nc, 1.0f);
            DrawTextShadow(fBody, std::to_string(p.kills).c_str(), colK, y + 8.0f, 17.0f, cText, 1.0f);
            DrawTextShadow(fBody, std::to_string(p.deaths).c_str(), colD, y + 8.0f, 17.0f, cText, 1.0f);
            DrawTextShadow(fBody, std::to_string(p.assists).c_str(), colA, y + 8.0f, 17.0f, cText, 1.0f);
            std::string ms = Money(p.money);
            Vector2 mw = MeasureTextEx(fBody, ms.c_str(), 15.0f, 1.0f);
            DrawTextShadow(fBody, ms.c_str(), colM - mw.x, y + 9.0f, 15.0f, cGold, 1.0f);
        }
    }
    DrawTextCenter(fBody, "TAB — закрыть", X + W * 0.5f, Y + H - 28.0f, 15.0f, cDim);
}

void Ui::DrawPause(UiCtx& ctx) {
    Vector2 mouse = MouseUI(ctx);
    DrawRectangle(0, 0, 1280, 720, Col(0, 0, 0, 150));
    DrawPanel(Rect{ 380.0f, 160.0f, 520.0f, 340.0f }, cPanel, cBorder, 2.0f);
    DrawTextCenter(fTitle, "ПАУЗА", 640.0f, 186.0f, 48.0f, cText);
    if (ctx.world && ctx.world->def) {
        const char* dm = "Опытный";
        if (profile.difficulty == 0) dm = "Новичок";
        else if (profile.difficulty == 2) dm = "Ветеран";
        else if (profile.difficulty == 3) dm = "Элита";
        std::string sub = std::string(ctx.world->def->name) + " · " + (profile.mode == 1 ? "MR12" : "MR6") + " · " + dm;
        DrawTextCenter(fBody, sub.c_str(), 640.0f, 252.0f, 18.0f, cDim);
    }
    Rect cont{ 440.0f, 300.0f, 400.0f, 54.0f };
    Rect restart{ 440.0f, 368.0f, 400.0f, 54.0f };
    Rect quit{ 440.0f, 436.0f, 400.0f, 50.0f };
    bool hv = false;
    if (DrawButton(cont, "ПРОДОЛЖИТЬ", fBody, 22.0f, true, hv, mouse)) {
        showPause = false; gAudio.PlayOne(gAudio.uiClick, 0.5f);
    }
    if (DrawButton(restart, "ЗАНОВО", fBody, 22.0f, true, hv, mouse)) {
        result.restartMatch = true; showPause = false;
    }
    if (DrawButton(quit, "ВЫЙТИ В МЕНЮ", fBody, 22.0f, true, hv, mouse)) {
        result.quitToMenu = true; showPause = false;
    }
}

void Ui::DrawMatchEnd(UiCtx& ctx) {
    Match& m = *ctx.match;
    Vector2 mouse = MouseUI(ctx);
    DrawRectangle(0, 0, 1280, 720, Col(0, 0, 0, 140));
    DrawPanel(Rect{ 240.0f, 140.0f, 800.0f, 460.0f }, Col(12, 14, 18, 245), cBorder, 2.0f);
    const char* title = "МАТЧ ЗАВЕРШЁН";
    Color tc = cText;
    if (m.matchWinner >= 0) {
        bool won = (m.matchWinner == m.players[m.humanIndex].team);
        title = won ? "ПОБЕДА" : "ПОРАЖЕНИЕ";
        tc = won ? cGood : cBad;
    } else { title = "НИЧЬЯ"; tc = cGold; }
    DrawTextCenter(fTitle, title, 640.0f, 172.0f, 56.0f, tc);
    std::string score = std::to_string(m.teams[0].score) + " : " + std::to_string(m.teams[1].score);
    DrawTextCenter(fBody, score.c_str(), 640.0f, 254.0f, 34.0f, cText);
    const Player& hp = m.players[m.humanIndex];
    std::string line = "Ваш счёт: " + std::to_string(hp.kills) + " / " + std::to_string(hp.deaths) + " / " +
                       std::to_string(hp.assists) + " (K / D / A)";
    DrawTextCenter(fBody, line.c_str(), 640.0f, 312.0f, 20.0f, cDim);
    Rect again{ 360.0f, 378.0f, 560.0f, 54.0f };
    Rect menu{ 360.0f, 446.0f, 560.0f, 48.0f };
    bool hv = false;
    if (DrawButton(again, "ИГРАТЬ СНОВА", fTitle, 26.0f, true, hv, mouse)) {
        result.restartMatch = true;
    }
    if (DrawButton(menu, "В ГЛАВНОЕ МЕНЮ", fBody, 22.0f, true, hv, mouse)) {
        result.quitToMenu = true;
    }
}

} // namespace bp
