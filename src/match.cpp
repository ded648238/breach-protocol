#include "match.hpp"
#include "audio.hpp"
#include <limits>

namespace bp {

// ---------------------------------------------------------------------------
// Weapon table
// ---------------------------------------------------------------------------
const WeaponDef kWeapons[WPN_COUNT] = {
    // name, short, cls, price, dmg, rpm, mag, reserve, reload, spreadBase, spreadMove, spreadAir, recoilUp, recoilSide, equip, armorPen, headMult, legMult, falloffStart, falloffEnd, falloffMin, moveMul, killAward, pellets, automatic, sideMask, zoomFov, slot
    { "Нож", "НОЖ", WCLS_KNIFE, 0, 55.0f, 120.0f, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.35f, 0.80f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.06f, 1500, 1, false, 3, 0.0f, 3 },
    { "P9 Кобальт", "P9", WCLS_PISTOL, 0, 26.0f, 380.0f, 12, 36, 1.8f, 0.95f, 1.15f, 3.2f, 1.45f, 0.35f, 0.38f, 0.55f, 2.6f, 0.85f, 22.0f, 45.0f, 0.62f, 1.00f, 300, 1, false, 3, 0.0f, 2 },
    { "Магнум .50", "МАГНУМ", WCLS_PISTOL, 700, 58.0f, 150.0f, 6, 24, 2.2f, 0.75f, 2.0f, 5.2f, 4.0f, 1.1f, 0.45f, 0.88f, 2.4f, 0.90f, 28.0f, 55.0f, 0.70f, 1.00f, 300, 1, false, 3, 0.0f, 2 },
    { "Вектор-9", "ВЕКТОР-9", WCLS_SMG, 1500, 23.0f, 800.0f, 30, 90, 2.1f, 1.00f, 0.55f, 3.0f, 1.05f, 0.45f, 0.55f, 0.60f, 2.5f, 0.90f, 18.0f, 40.0f, 0.58f, 0.98f, 600, 1, true, 3, 0.0f, 1 },
    { "Гроза-7", "ГРОЗА-7", WCLS_RIFLE, 2700, 36.0f, 600.0f, 30, 90, 2.5f, 0.85f, 2.4f, 6.0f, 2.0f, 0.65f, 0.70f, 0.78f, 3.9f, 0.85f, 28.0f, 65.0f, 0.72f, 0.92f, 300, 1, true, 1, 0.0f, 1 },
    { "Страж-4", "СТРАЖ-4", WCLS_RIFLE, 2900, 33.0f, 666.0f, 30, 90, 2.4f, 0.75f, 2.0f, 5.5f, 1.65f, 0.50f, 0.65f, 0.74f, 3.7f, 0.85f, 30.0f, 70.0f, 0.74f, 0.92f, 300, 1, true, 2, 0.0f, 1 },
    { "Дробовик М12", "М12", WCLS_SHOTGUN, 1100, 23.0f, 78.0f, 8, 32, 2.9f, 3.4f, 1.4f, 4.0f, 3.2f, 1.0f, 0.65f, 0.62f, 1.7f, 0.90f, 10.0f, 28.0f, 0.35f, 0.94f, 900, 9, false, 3, 0.0f, 1 },
    { "Дальнобой-А", "ДАЛЬНЕБОЙ", WCLS_SNIPER, 4750, 115.0f, 41.0f, 5, 25, 3.4f, 0.25f, 5.5f, 10.0f, 5.2f, 1.0f, 0.85f, 0.97f, 2.5f, 0.90f, 80.0f, 140.0f, 0.90f, 0.82f, 100, 1, false, 3, 26.0f, 1 },
    { "Осколочная граната", "HE", WCLS_GRENADE, 300, 98.0f, 0.0f, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.50f, 0.55f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.00f, 300, 0, false, 3, 0.0f, 4 },
    { "Световая граната", "ФЛЕШ", WCLS_GRENADE, 200, 0.0f, 0.0f, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.50f, 0.50f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.00f, 300, 0, false, 3, 0.0f, 4 },
    { "Дымовая граната", "ДЫМ", WCLS_GRENADE, 300, 0.0f, 0.0f, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.50f, 0.50f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.00f, 300, 0, false, 3, 0.0f, 4 },
};

namespace {

bool IsAutoControlled(const Match& m, const Player& p) {
    return !(p.isHuman && m.humanControlled && !m.autopilot && !m.headless);
}

int GrenadeCount(const Player& p, int sel) {
    return sel == 0 ? p.load.he : (sel == 1 ? p.load.flash : p.load.smoke);
}

void SetCurMag(Player& p, int w, int mag) {
    if (w == p.load.primary) p.magPrimary = mag;
    else if (w == p.load.secondary) p.magSecondary = mag;
}

const char* ReasonText(RoundEndReason r) {
    switch (r) {
        case RER_ATTACK_ELIM: return "Штурм ликвидирован";
        case RER_DEFEND_ELIM: return "Оборона ликвидирована";
        case RER_TIME: return "Время вышло";
        case RER_BOMB_EXPLODED: return "Заряд сдетонировал";
        case RER_BOMB_DEFUSED: return "Заряд обезврежен";
        default: return "";
    }
}

const char* SiteLabel(int site) { return site == 0 ? "A" : "B"; }

std::string RoundInt(int n) { return std::to_string(n); }

} // namespace

const char* PhaseDebugName(RoundPhase p) {
    switch (p) {
        case PHASE_FREEZE: return "FREEZE";
        case PHASE_LIVE: return "LIVE";
        case PHASE_PLANTED: return "PLANTED";
        case PHASE_ROUND_END: return "ROUND_END";
        case PHASE_HALFTIME: return "HALFTIME";
        case PHASE_MATCH_END: return "MATCH_END";
    }
    return "?";
}

// ===========================================================================
// Init / round lifecycle
// ===========================================================================
void Match::Init(World* w, int mapIdx, int gameMode, int diff, bool isHeadless, bool autoPilot, uint32_t seed) {
    SeedRng(seed);
    world = w;
    mapIndex = mapIdx;
    map = w ? w->def : nullptr;
    mode = gameMode;
    halfRounds = (mode == 1) ? 12 : 6;
    winRounds = halfRounds + 1;
    maxRounds = halfRounds * 2;
    difficulty = std::max(0, std::min(3, diff));
    headless = isHeadless;
    autopilot = autoPilot || isHeadless;
    humanIndex = 0;

    static const char* names[10] = {
        "ВЫ", "СОКОЛ", "БАРС", "ФИЛИН", "КОБРА",
        "ВОРОН", "ШТЫК", "ГРОЗА", "ТЕНЬ", "КЛЫК"
    };

    memset((void*)teams, 0, sizeof(teams));
    side[0] = SIDE_ATTACK;
    side[1] = SIDE_DEFEND;
    teams[0].side = side[0];
    teams[1].side = side[1];
    teams[0].lastAttackSite = teams[1].lastAttackSite = -1;

    for (int i = 0; i < kMaxPlayers; i++) {
        players[i] = Player{};
        Player& p = players[i];
        p.id = i;
        p.team = i / kTeamSize;
        p.slot = i % kTeamSize;
        p.isHuman = (i == humanIndex);
        p.name = names[i];
        p.load = Loadout{};
        p.load.secondary = WPN_P9;
        p.magSecondary = kWeapons[WPN_P9].magSize;
        p.resSecondary = kWeapons[WPN_P9].reserve;
        p.curWeapon = WPN_P9;
        p.prevWeapon = WPN_P9;
        p.money = 800;
        p.lastShotTime = -10.0f;
        p.lastThrowTime = -10.0f;
        p.lastHurtTime = -100.0f;
        p.bot.nextNadeAt = 8.0f;
        p.bot.target = -1;
    }

    matchTime = 0.0f;
    roundsPlayed = 0;
    roundNumber = 0;
    halftimeDone = false;
    matchWinner = -1;
    statsCommitted = false;
    lastWinner = -1;
    lastReason = RER_NONE;
    bombPlantedThisRound = false;
    spectateIdx = -1;
    tracers.clear(); particles.clear(); decals.clear(); smokes.clear(); grenades.clear(); corpses.clear();
    damageIndicators.clear(); killfeed.clear();
    hitmarker = damageFlash = shake = flashAmount = 0.0f;
    eventBombPlanted = eventBombDefused = eventBombExploded = eventRoundEnded = eventMatchEnded = false;

    StartRound();
}

void Match::StartRound() {
    roundNumber = roundsPlayed + 1;
    roundInHalf = roundNumber - (halftimeDone ? halfRounds : 0);
    phase = PHASE_FREEZE;
    freezeRemain = 4.5f;
    liveTime = 0.0f;
    buyTimeRemain = 20.0f;
    roundEndRemain = 0.0f;
    halftimeRemain = 0.0f;
    bombPlantedThisRound = false;
    lastWinner = -1;
    lastReason = RER_NONE;
    playerPlanting = playerDefusing = false;
    playerPlantProgress = playerDefuseProgress = 0.0f;
    spectateIdx = -1;
    tracers.clear(); particles.clear(); decals.clear(); smokes.clear(); grenades.clear(); corpses.clear();
    damageIndicators.clear(); killfeed.clear();
    hitmarker = damageFlash = shake = flashAmount = 0.0f;

    bomb = BombState{};
    bomb.carrier = -1;
    bomb.planter = -1;
    bomb.total = 40.0f;

    for (int i = 0; i < kMaxPlayers; i++) {
        Player& p = players[i];
        p.pos = SideSpawn(side[p.team], p.slot);
        world->ResolveCircle(p.pos, kPlayerRadius);
        p.vel = V2(0, 0);
        p.height = 0.0f; p.vy = 0.0f; p.onGround = true; p.crouching = false;
        p.yaw = SpawnYaw(p.pos);
        p.pitch = 0.0f;
        p.alive = true;
        p.health = 100.0f;
        p.planting = p.defusing = false;
        p.plantProgress = p.defuseProgress = 0.0f;
        p.load.bomb = false;
        p.reloading = false; p.reloadEnd = 0.0f; p.equipEnd = 0.0f;
        p.nextFire = 0.0f; p.spreadBloom = 0.0f; p.lastShotTime = -10.0f; p.lastThrowTime = -10.0f;
        p.recoilDebtPitch = p.recoilDebtYaw = 0.0f; p.recoilIndex = 0;
        p.scoped = false; p.throwCooldown = 0.0f; p.flash = 0.0f;
        p.stepAccum = 0.0f;
        p.roundKills = 0;
        p.lastHurtBy = -1; p.lastHurtTime = -100.0f;
        RefillAmmo(p);
        p.curWeapon = p.load.primary != WPN_NONE ? p.load.primary : p.load.secondary;
        p.prevWeapon = p.curWeapon;
        p.grenadeSel = 0;

        BotBrain& b = p.bot;
        b = BotBrain{};
        b.target = -1;
        b.targetSeenAt = -100.0f; b.targetFirstSeen = -100.0f; b.reactAt = 0.0f;
        b.lastSeenEnemyTime = -100.0f; b.nextSenseAt = 0.0f; b.objThinkAt = 0.0f; b.repathAt = 0.0f;
        b.strafeDir = 1.0f; b.burstLeft = 0; b.errResampleAt = 0.0f;
        b.nextNadeAt = matchTime + RandRange(10.0f, 16.0f);
        b.stuckAnchor = p.pos;
        b.path.clear(); b.pathIdx = 0;
    }

    // Pick attack site and roles.
    PlanRound();

    // Assign the bomb to an attacker.
    {
        int att = AttackTeam();
        int carrier = -1;
        if (IsAttacker(players[humanIndex])) carrier = humanIndex;
        else {
            for (int i = 0; i < kMaxPlayers; i++) {
                if (players[i].team == att && players[i].slot == 4) { carrier = i; break; }
            }
            if (carrier < 0) for (int i = 0; i < kMaxPlayers; i++) if (players[i].team == att) { carrier = i; break; }
        }
        if (carrier >= 0) {
            bomb.carrier = carrier;
            players[carrier].load.bomb = true;
        }
    }

    // Bots (and autopilot player) buy equipment for the new round.
    for (int i = 0; i < kMaxPlayers; i++) {
        Player& p = players[i];
        if (IsAutoControlled(*this, p)) BotBuy(p);
    }
    for (int i = 0; i < kMaxPlayers; i++) {
        Player& p = players[i];
        RefillAmmo(p);
        p.curWeapon = p.load.primary != WPN_NONE ? p.load.primary : p.load.secondary;
        p.prevWeapon = p.curWeapon;
        p.equipEnd = 0.0f;
        p.scoped = false;
    }

    AddBanner("", "", Col(255, 255, 255), 0.0f, 0);
    bannerTime = 10.0f;
}

Vector2 Match::SideSpawn(int sideIndex, int slot) const {
    if (!map) return V2(1, 1);
    slot = std::max(0, std::min(kTeamSize - 1, slot));
    return sideIndex == SIDE_ATTACK ? map->attackSpawns[slot] : map->defendSpawns[slot];
}

float Match::SpawnYaw(const Vector2& pos) const {
    if (!map) return 0.0f;
    Vector2 goal = V2(map->w * 0.5f, map->h * 0.5f);
    return YawFromTo(pos, goal);
}

void Match::AddBanner(const std::string& title, const std::string& sub, Color color, float duration, int style) {
    bannerTitle = title; bannerSub = sub; bannerColor = color; bannerDuration = duration; bannerTime = 0.0f; bannerStyle = style;
}

void Match::AddKillfeed(int killer, int victim, int weapon, bool headshot) {
    if (victim < 0 || victim >= kMaxPlayers) return;
    KillEntry e;
    e.victim = players[victim].name;
    e.killer = (killer >= 0 && killer < kMaxPlayers) ? players[killer].name : "МИР";
    e.killerTeam = (killer >= 0 && killer < kMaxPlayers) ? players[killer].team : players[victim].team;
    e.weapon = weapon;
    e.headshot = headshot;
    e.involvesHuman = (killer == humanIndex || victim == humanIndex);
    e.bornAt = matchTime;
    killfeed.push_front(e);
    while (killfeed.size() > 6) killfeed.pop_back();
}

void Match::PlanRound() {
    if (!world || !map) return;
    int att = AttackTeam();
    int def = DefendTeam();
    int site = PickSiteForAttack(att);
    teams[def].siteNoiseAt[0] = teams[def].siteNoiseAt[1] = -100.0f;
    teams[def].siteNoiseCount[0] = teams[def].siteNoiseCount[1] = 0;

    // A walkable point near the site's plant area, at the given offset. Falls back to a
    // random site point if the offset lands on geometry or outside the site.
    auto nearPlant = [&](int targetSite, float ox, float oz, bool& ok) -> Vector2 {
        Vector2 base = map->sites[targetSite].preferredPlant;
        Vector2 want = V2(base.x + ox, base.y + oz);
        Vector2 p = world->NearestNavPoint(want, 4.0f);
        ok = world->IsInsideSite(targetSite, p) && Dist2D(p, want) < 2.3f;
        return p;
    };

    for (int i = 0; i < kMaxPlayers; i++) {
        Player& p = players[i];
        BotBrain& b = p.bot;
        b.assignedSite = -1;
        b.isRotator = b.isLurker = false;
        if (IsAttacker(p)) {
            if (p.slot == 3) {
                b.isLurker = true;
                b.assignedSite = 1 - site;
                b.lurkerGoAt = matchTime + RandRange(13.0f, 21.0f);
                b.holdSpot = world->RandomSitePoint(b.assignedSite, false);
            } else {
                b.assignedSite = site;
                // Escort the carrier: take up positions around the plant area.
                static const float aox[5] = { 0.0f, -1.9f, 1.9f, 0.0f, 0.8f };
                static const float aoz[5] = { 1.5f, 2.3f, 2.3f, 0.0f, -1.9f };
                bool ok = false;
                b.holdSpot = nearPlant(site, aox[p.slot], aoz[p.slot], ok);
                if (!ok) b.holdSpot = world->RandomSitePoint(site, false);
            }
            b.holdYaw = YawFromTo(b.holdSpot, V2(map->w * 0.5f, map->h * 0.5f));
        } else {
            Vector2 look;
            if (p.slot == 4) {
                b.isRotator = true;
                b.assignedSite = 0;
                b.holdSpot = world->NearestNavPoint(map->rotatorHold, 5.0f);
                look = map->rotatorLook;
            } else {
                b.assignedSite = (p.slot <= 1) ? 0 : 1;
                // Each map places its anchors at hand-picked off-angle cover spots with a view
                // of the plant; fall back to the generic plant offset if the spot is unusable.
                static const float dox[2] = { -2.3f, 2.5f };
                static const float doz[2] = { -2.3f, 2.1f };
                int pairIdx = (p.slot == 0 || p.slot == 2) ? 0 : 1;
                Vector2 want = map->defenderSpots[b.assignedSite][pairIdx];
                bool ok = false;
                Vector2 hs = world->NearestNavPoint(want, 4.0f);
                ok = world->IsInsideSite(b.assignedSite, hs) && Dist2D(hs, want) < 1.6f;
                if (!ok) {
                    hs = nearPlant(b.assignedSite, dox[pairIdx], doz[pairIdx], ok);
                    if (!ok) hs = world->RandomSitePoint(b.assignedSite, false);
                }
                b.holdSpot = hs;
                look = map->defenderLooks[b.assignedSite][pairIdx];
            }
            b.holdYaw = YawFromTo(b.holdSpot, look);
        }
        b.goal = BG_NONE;
        b.objThinkAt = 0.0f;
        b.path.clear();
        b.pathIdx = 0;
    }
}

int Match::PickSiteForAttack(int team) {
    int s = RandInt(2);
    if (teams[team].lastAttackSite == s && Rand01() < 0.62f) s = 1 - s;
    teams[team].attackSite = s;
    teams[team].lastAttackSite = s;
    return s;
}

void Match::RefillAmmo(Player& p) {
    if (p.load.primary != WPN_NONE) {
        const WeaponDef& d = kWeapons[p.load.primary];
        p.magPrimary = d.magSize; p.resPrimary = d.reserve;
    } else { p.magPrimary = 0; p.resPrimary = 0; }
    int sec = p.load.secondary != WPN_NONE ? p.load.secondary : WPN_P9;
    if (p.load.secondary == WPN_NONE) p.load.secondary = WPN_P9;
    const WeaponDef& sd = kWeapons[p.load.secondary];
    p.magSecondary = sd.magSize; p.resSecondary = sd.reserve;
    p.reloading = false; p.reloadEnd = 0.0f; p.spreadBloom = 0.0f;
    p.recoilDebtPitch = p.recoilDebtYaw = 0.0f; p.recoilIndex = 0;
    p.nextFire = 0.0f;
    if (p.curWeapon != p.load.primary && p.curWeapon != p.load.secondary && p.curWeapon != WPN_KNIFE && !IsGrenade(p.curWeapon))
        p.curWeapon = p.load.primary != WPN_NONE ? p.load.primary : p.load.secondary;
    (void)sec;
}

void Match::ResetLoadoutOnDeath(Player& p) {
    p.load = Loadout{};
    p.load.secondary = WPN_P9;
    p.magPrimary = 0; p.resPrimary = 0;
    p.magSecondary = 12; p.resSecondary = 36;
    p.curWeapon = WPN_P9; p.prevWeapon = WPN_P9;
    p.reloading = false; p.scoped = false; p.planting = p.defusing = false;
    p.plantProgress = p.defuseProgress = 0.0f;
    p.grenadeSel = 0;
}

int Match::AliveCount(int team) const {
    int n = 0;
    for (int i = 0; i < kMaxPlayers; i++) if (players[i].alive && players[i].team == team) n++;
    return n;
}

int Match::TotalAlive() const { return AliveCount(0) + AliveCount(1); }

bool Match::CanBuyNow(const Player& p) const {
    if (!p.alive) return false;
    if (phase != PHASE_FREEZE && phase != PHASE_LIVE) return false;
    return buyTimeRemain > 0.0f;
}

// ===========================================================================
// Buy menu
// ===========================================================================
BuyOption Match::GetBuyOption(const Player& p, int item) const {
    BuyOption o;
    bool att = IsAttacker(p);
    switch (item) {
        case BI_MAGNUM:
            o.name = "Магнум .50"; o.sub = "Пистолет · 58 урона · 6 патронов"; o.price = 700;
            o.owned = (p.load.secondary == WPN_MAGNUM); break;
        case BI_SMG:
            o.name = "Вектор-9"; o.sub = "ПП · 23 урона · 800 выстр/мин"; o.price = 1500;
            o.owned = (p.load.primary == WPN_SMG); break;
        case BI_RIFLE:
            if (att) { o.name = "Гроза-7"; o.sub = "Автомат · 36 урона · 600 выстр/мин"; o.price = 2700; o.owned = (p.load.primary == WPN_AK); }
            else { o.name = "Страж-4"; o.sub = "Автомат · 33 урона · 666 выстр/мин"; o.price = 2900; o.owned = (p.load.primary == WPN_M4); }
            break;
        case BI_SHOTGUN:
            o.name = "Дробовик М12"; o.sub = "9 дробин · 78 выстр/мин · ближний бой"; o.price = 1100;
            o.owned = (p.load.primary == WPN_SHOTGUN); break;
        case BI_SNIPER:
            o.name = "Дальнобой-А"; o.sub = "Снайперская винтовка · 115 урона · оптика"; o.price = 4750;
            o.owned = (p.load.primary == WPN_SNIPER); break;
        case BI_ARMOR:
            if (p.load.armor < 99.5f) {
                o.name = "Броня"; o.sub = "Кевларовый жилет · 100 ед. защиты"; o.price = 650; o.owned = false;
            } else if (!p.load.helmet) {
                o.name = "Шлем"; o.sub = "Дополнение к броне · защита головы"; o.price = 350; o.owned = false;
            } else {
                o.name = "Броня и шлем"; o.sub = "Полная защита"; o.price = 1000; o.owned = true;
            }
            break;
        case BI_KIT:
            o.name = "Набор сапёра"; o.sub = "Обезвреживание заряда за 5 секунд"; o.price = 400;
            o.owned = p.load.kit; o.allowed = !att; break;
        case BI_HE:
            o.name = "Осколочная граната"; o.sub = "Урон по площади · 1 шт."; o.price = 300;
            o.owned = p.load.he >= 1; break;
        case BI_FLASH:
            o.name = "Световая граната"; o.sub = "Ослепляет противников · до 2 шт."; o.price = 200;
            o.owned = p.load.flash >= 2; break;
        case BI_SMOKE:
            o.name = "Дымовая граната"; o.sub = "Густая завеса на 14 секунд · 1 шт."; o.price = 300;
            o.owned = p.load.smoke >= 1; break;
        default: break;
    }
    return o;
}

bool Match::TryBuy(Player& p, int item, bool silent) {
    if (item < 0 || item >= BI_COUNT) return false;
    BuyOption o = GetBuyOption(p, item);
    bool humanManual = p.isHuman && !IsAutoControlled(*this, p) && !headless;
    if (!o.allowed || o.owned || p.money < o.price) {
        if (!silent && humanManual) SfxOne(gAudio.deny, 0.55f);
        return false;
    }
    p.money -= o.price;
    switch (item) {
        case BI_MAGNUM: GiveWeapon(p, WPN_MAGNUM, true); break;
        case BI_SMG: GiveWeapon(p, WPN_SMG, true); break;
        case BI_RIFLE: GiveWeapon(p, IsAttacker(p) ? WPN_AK : WPN_M4, true); break;
        case BI_SHOTGUN: GiveWeapon(p, WPN_SHOTGUN, true); break;
        case BI_SNIPER: GiveWeapon(p, WPN_SNIPER, true); break;
        case BI_ARMOR:
            if (p.load.armor < 99.5f) p.load.armor = 100.0f;
            else p.load.helmet = true;
            break;
        case BI_KIT: p.load.kit = true; break;
        case BI_HE: p.load.he = std::min(1, p.load.he + 1); break;
        case BI_FLASH: p.load.flash = std::min(2, p.load.flash + 1); break;
        case BI_SMOKE: p.load.smoke = std::min(1, p.load.smoke + 1); break;
        default: break;
    }
    if (!silent && humanManual) SfxOne(gAudio.buy, 0.6f);
    return true;
}

void Match::BotBuy(Player& p) {
    bool att = IsAttacker(p);
    int rifleCost = att ? 2700 : 2900;
    int need = rifleCost + 650; // rifle + kevlar
    bool boughtPrimary = false;
    bool lastRoundOfHalf = (roundInHalf >= halfRounds);

    // Economy: without a primary rifle, save up instead of force-buying an SMG every
    // round. Otherwise a team that loses the pistol round is stuck on SMGs for the whole
    // half while the winners snowball with rifles. On the last round of a half, spend all.
    bool eco = (p.load.primary == WPN_NONE && p.money < need && !lastRoundOfHalf);

    if (p.load.primary == WPN_NONE && !eco && p.money >= 5550) {
        // Occasionally a designated player invests in a sniper rifle when wealthy.
        bool sniperRole = (side[p.team] == SIDE_DEFEND && p.slot == 4) || (side[p.team] == SIDE_ATTACK && p.slot == 3);
        if (sniperRole && Rand01() < 0.45f) {
            if (TryBuy(p, BI_SNIPER, true)) boughtPrimary = true;
        }
    }
    if (!boughtPrimary && !eco) {
        if (p.money >= need) {
            if (TryBuy(p, BI_RIFLE, true)) boughtPrimary = true;
        } else if (p.money >= 1500) {
            if (TryBuy(p, BI_SMG, true)) boughtPrimary = true;
        }
    }
    if (!eco) {
        // Armor (kevlar first, then helmet).
        for (int k = 0; k < 2; k++) {
            if (p.load.armor < 99.5f || !p.load.helmet) {
                if (!TryBuy(p, BI_ARMOR, true)) break;
            } else break;
        }
        if (!att && !p.load.kit && p.money >= 400 && (boughtPrimary || mode == 0)) TryBuy(p, BI_KIT, true);
        // Grenades with leftover money.
        if (p.money >= 300 && p.load.he < 1) TryBuy(p, BI_HE, true);
        if (p.money >= 200 && p.load.flash < 1) TryBuy(p, BI_FLASH, true);
        if (p.money >= 300 && p.load.smoke < 1) TryBuy(p, BI_SMOKE, true);
        if (p.money >= 200 && p.load.flash < 2) TryBuy(p, BI_FLASH, true);
    }

    p.curWeapon = p.load.primary != WPN_NONE ? p.load.primary : p.load.secondary;
    p.prevWeapon = p.curWeapon;
    p.equipEnd = 0.0f;
    p.reloading = false;
    p.scoped = false;
}

// ===========================================================================
// Main update loop
// ===========================================================================
void Match::Update(float dt, const PlayerInput& in) {
    if (dt > 0.05f) dt = 0.05f;
    eventBombPlanted = eventBombDefused = eventBombExploded = eventRoundEnded = eventMatchEnded = false;
    matchTime += dt;

    if (bannerTime < bannerDuration + 10.0f) bannerTime += dt;
    hitmarker = std::max(0.0f, hitmarker - dt);
    damageFlash = std::max(0.0f, damageFlash - dt * 1.9f);
    shake = std::max(0.0f, shake - dt * 3.6f);
    flashAmount = std::max(0.0f, flashAmount - dt);
    for (auto& d : damageIndicators) d.time += dt;
    damageIndicators.erase(std::remove_if(damageIndicators.begin(), damageIndicators.end(),
        [](const DamageIndicator& d) { return d.time > 1.2f; }), damageIndicators.end());
    while (!killfeed.empty() && matchTime - killfeed.back().bornAt > 6.0f) killfeed.pop_back();

    Player& human = players[humanIndex];
    bool manualHuman = !IsAutoControlled(*this, human);

    switch (phase) {
        case PHASE_FREEZE: {
            freezeRemain -= dt;
            if (buyTimeRemain > 0.0f) buyTimeRemain = std::max(0.0f, buyTimeRemain - dt);
            if (manualHuman && human.alive) UpdateHuman(dt, in);
            if (freezeRemain <= 0.0f) {
                freezeRemain = 0.0f;
                phase = PHASE_LIVE;
                liveTime = 0.0f;
                bool att = IsAttacker(human);
                AddBanner("РАУНД " + RoundInt(roundNumber), att ? "ШТУРМ · ЗАЛОЖИТЕ ЗАРЯД" : "ОБОРОНА · НЕ ДАЙТЕ ЗАЛОЖИТЬ",
                          att ? Col(255, 166, 82) : Col(108, 190, 236), 2.1f, 0);
                SfxOne(gAudio.roundStart, 0.65f);
            }
            break;
        }
        case PHASE_LIVE:
        case PHASE_PLANTED: {
            if (buyTimeRemain > 0.0f) buyTimeRemain = std::max(0.0f, buyTimeRemain - dt);
            liveTime += dt;

            if (phase == PHASE_LIVE && liveTime >= roundDuration) {
                ResolveRound(DefendTeam(), RER_TIME);
                break;
            }
            if (phase == PHASE_PLANTED) {
                bomb.timer -= dt;
                bomb.nextBeep -= dt;
                if (bomb.nextBeep <= 0.0f) {
                    float interval = Clampf(bomb.timer * 0.024f + 0.11f, 0.11f, 0.92f);
                    bomb.nextBeep = interval;
                    SfxSpatial(gAudio.bombBeep, V3(bomb.pos.x, 0.3f, bomb.pos.y), 0.95f, 60.0f);
                }
                if (bomb.timer <= 0.0f) {
                    bomb.timer = 0.0f;
                    ExplodeBomb();
                    break;
                }
            }

            if (manualHuman && human.alive) UpdateHuman(dt, in);
            if (phase != PHASE_LIVE && phase != PHASE_PLANTED) break;
            UpdateBots(dt);
            if (phase != PHASE_LIVE && phase != PHASE_PLANTED) break;

            for (int i = 0; i < kMaxPlayers; i++) if (players[i].alive) UpdatePlayerCommon(players[i], dt);
            UpdateProjectiles(dt);
            UpdateEffects(dt);
            if (phase == PHASE_LIVE || phase == PHASE_PLANTED) CheckWinConditions();
            break;
        }
        case PHASE_ROUND_END: {
            roundEndRemain -= dt;
            UpdateProjectiles(dt);
            UpdateEffects(dt);
            if (roundEndRemain <= 0.0f) { roundEndRemain = 0.0f; AdvanceAfterRound(); }
            break;
        }
        case PHASE_HALFTIME: {
            halftimeRemain -= dt;
            UpdateEffects(dt);
            if (halftimeRemain <= 0.0f) { halftimeRemain = 0.0f; StartRound(); }
            break;
        }
        case PHASE_MATCH_END: {
            UpdateEffects(dt);
            break;
        }
    }

    if (!human.alive && (phase == PHASE_LIVE || phase == PHASE_PLANTED || phase == PHASE_ROUND_END)) {
        if (spectateIdx < 0 || spectateIdx >= kMaxPlayers || !players[spectateIdx].alive) ChooseSpectate();
    } else if (human.alive) {
        spectateIdx = -1;
    }
}

void Match::UpdateHuman(float dt, const PlayerInput& in) {
    Player& p = players[humanIndex];
    if (!p.alive) return;

    p.yaw = WrapAngle(p.yaw + in.lookDx);
    p.pitch = Clampf(p.pitch + in.lookDy, -89.0f, 89.0f);

    auto cancelActions = [&]() {
        if (p.planting) CancelPlant(p);
        if (p.defusing) CancelDefuse(p);
    };
    auto trySelect = [&](int w) {
        if (w == WPN_NONE || w == p.curWeapon) return;
        bool ok = (w == WPN_KNIFE) || (w == p.load.primary) || (w == p.load.secondary) ||
                  (IsGrenade(w) && GrenadeCount(p, w - WPN_HE) > 0);
        if (!ok) return;
        cancelActions();
        SwitchWeapon(p, w, false);
    };

    if (in.selectSlot == 1) trySelect(p.load.primary);
    else if (in.selectSlot == 2) trySelect(p.load.secondary);
    else if (in.selectSlot == 3) trySelect(WPN_KNIFE);
    else if (in.selectSlot == 4) {
        int curSel = IsGrenade(p.curWeapon) ? (p.curWeapon - WPN_HE) : ((p.grenadeSel + 2) % 3);
        for (int step = 1; step <= 3; step++) {
            int sel = (curSel + step) % 3;
            if (GrenadeCount(p, sel) > 0) {
                p.grenadeSel = sel;
                cancelActions();
                if (p.curWeapon != WPN_HE + sel) SwitchWeapon(p, WPN_HE + sel, false);
                break;
            }
        }
    }
    if (std::fabs(in.wheel) > 0.01f && !p.planting && !p.defusing) {
        int slots[3] = { p.load.primary, p.load.secondary, WPN_KNIFE };
        int curIdx = 1;
        for (int i = 0; i < 3; i++) if (slots[i] == p.curWeapon) curIdx = i;
        int d = in.wheel > 0.0f ? 1 : -1;
        for (int k = 1; k <= 3; k++) {
            int idx = (curIdx + d * k + 9) % 3;
            if (slots[idx] != WPN_NONE) { cancelActions(); SwitchWeapon(p, slots[idx], false); break; }
        }
    }

    if (phase == PHASE_FREEZE) {
        p.scoped = false;
        UpdateMovement(p, V2(0, 0), 0.0f, false, false, false, dt);
        return;
    }
    if (phase != PHASE_LIVE && phase != PHASE_PLANTED) return;

    // Scope
    if (p.curWeapon == WPN_SNIPER && !p.reloading && p.equipEnd <= matchTime && !p.planting && !p.defusing) p.scoped = in.altHeld;
    else p.scoped = false;

    if (in.reload) StartReload(p);

    // Plant / defuse
    bool usingNow = false;
    if (IsAttacker(p) && IsBombCarrier(p) && phase == PHASE_LIVE && world->InAnySite(p.pos)) {
        if (in.useHeld) {
            usingNow = true;
            TryPlantStart(p, dt);
        } else if (p.planting) CancelPlant(p);
    } else if (p.planting) CancelPlant(p);

    if (!p.planting && !IsAttacker(p) && phase == PHASE_PLANTED && Dist2D(p.pos, bomb.pos) < 1.8f) {
        if (in.useHeld) {
            usingNow = true;
            TryDefuse(p, dt);
        } else if (p.defusing) CancelDefuse(p);
    } else if (p.defusing) CancelDefuse(p);

    playerPlanting = p.planting; playerPlantProgress = p.plantProgress;
    playerDefusing = p.defusing; playerDefuseProgress = p.defuseProgress;

    if (phase != PHASE_LIVE && phase != PHASE_PLANTED) return;

    // Movement
    if (usingNow || p.planting || p.defusing) {
        UpdateMovement(p, V2(0, 0), 0.0f, false, false, false, dt);
    } else {
        Vector2 fwd = YawForward(p.yaw), right = YawRight(p.yaw);
        Vector2 wish = fwd * in.moveForward + right * in.moveRight;
        float l = Len2(wish);
        if (l > 1.0f) wish = wish / l;
        float speed = p.crouching ? 2.35f : (in.walk ? 2.65f : 5.35f);
        int w = p.curWeapon;
        if (w >= 0 && w < WPN_COUNT) speed *= kWeapons[w].moveMul;
        if (p.scoped) speed *= 0.55f;
        UpdateMovement(p, wish, speed, in.jump, in.crouch, in.walk, dt);
    }

    // Firing
    if (!p.planting && !p.defusing && (phase == PHASE_LIVE || phase == PHASE_PLANTED)) {
        int w = p.curWeapon;
        if (w >= 0 && w < WPN_COUNT) {
            Vector3 dir = DirFromYawPitch(p.yaw, p.pitch);
            if (IsGrenade(w)) {
                if (in.firePressed && matchTime >= p.nextFire) {
                    Vector3 v = DirFromYawPitch(p.yaw, Clampf(p.pitch + 7.0f, -80.0f, 80.0f)) * 15.5f + V3(p.vel.x * 0.3f, 0.0f, p.vel.y * 0.3f);
                    ThrowGrenade(p, v);
                }
            } else if (w == WPN_KNIFE) {
                if (in.firePressed && matchTime >= p.nextFire) FireWeapon(p, dir, true);
            } else {
                bool want = kWeapons[w].automatic ? in.fireHeld : in.firePressed;
                if (want) FireWeapon(p, dir, true);
            }
        }
    }
}

void Match::UpdatePlayerCommon(Player& p, float dt) {
    if (!p.alive) return;
    if (p.reloading && matchTime >= p.reloadEnd) FinishReload(p);
    if (p.planting && phase != PHASE_LIVE) CancelPlant(p);
    if (p.defusing && phase != PHASE_PLANTED) CancelDefuse(p);

    if (matchTime - p.lastShotTime > 0.11f) {
        int w = (p.curWeapon >= 0 && p.curWeapon < WPN_COUNT) ? p.curWeapon : WPN_P9;
        float rate = (w == WPN_AK || w == WPN_M4 || w == WPN_SMG) ? 1.9f : 3.2f;
        p.spreadBloom = std::max(0.0f, p.spreadBloom - dt * rate);
    }
    if (matchTime - p.lastShotTime > 0.35f) p.recoilIndex = 0;

    // Manual human recoil recovery (view punch settles back down).
    if (p.isHuman && !IsAutoControlled(*this, p) && matchTime - p.lastShotTime > 0.09f) {
        float k = std::min(1.0f, dt * 8.5f);
        float dp = p.recoilDebtPitch * k;
        float dy = p.recoilDebtYaw * k;
        p.pitch = Clampf(p.pitch - dp, -89.0f, 89.0f);
        p.yaw = WrapAngle(p.yaw - dy);
        p.recoilDebtPitch -= dp; p.recoilDebtYaw -= dy;
        if (std::fabs(p.recoilDebtPitch) < 0.002f) p.recoilDebtPitch = 0.0f;
        if (std::fabs(p.recoilDebtYaw) < 0.002f) p.recoilDebtYaw = 0.0f;
    }

    // Footsteps + noise.
    float sp = Len2(p.vel);
    if (p.onGround && sp > 2.9f) {
        p.stepAccum += sp * dt;
        if (p.stepAccum >= 2.25f) {
            p.stepAccum = 0.0f;
            bool manual = p.isHuman && !IsAutoControlled(*this, p);
            if (manual) SfxOne(gAudio.footstep[RandInt(4)], 0.22f);
            else SfxSpatial(gAudio.footstep[RandInt(4)], V3(p.pos.x, 0.1f, p.pos.y), 0.38f, 22.0f);
            NotifyNoise(V3(p.pos.x, 0.2f, p.pos.y), 9.5f, p.team);
        }
    } else if (sp < 0.6f) {
        p.stepAccum = std::max(0.0f, p.stepAccum - dt * 2.0f);
    }
}

void Match::UpdateMovement(Player& p, Vector2 wishDir, float wishSpeed, bool jump, bool crouch, bool walk, float dt) {
    if (dt <= 0.0f) return;
    p.crouching = crouch;
    float wl = Len2(wishDir);
    if (wl > 1.0001f) wishDir = wishDir / wl;
    Vector2 desired = wishDir * wishSpeed;
    if (Len2(wishDir) > 0.01f) {
        float accel = p.onGround ? 15.0f : 3.8f;
        p.vel = p.vel + (desired - p.vel) * Clamp01(accel * dt);
    } else {
        float fr = p.onGround ? 12.5f : 0.5f;
        p.vel = p.vel * std::max(0.0f, 1.0f - fr * dt);
        if (Len2(p.vel) < 0.02f) p.vel = V2(0, 0);
    }
    float cap = std::max(5.9f, wishSpeed + 0.5f);
    float sp = Len2(p.vel);
    if (sp > cap) p.vel = p.vel * (cap / sp);

    if (jump && p.onGround && !p.planting && !p.defusing) {
        p.vy = 5.35f;
        p.onGround = false;
    }
    if (!p.onGround) {
        p.height += p.vy * dt;
        p.vy -= 15.5f * dt;
        if (p.height <= 0.0f) { p.height = 0.0f; p.vy = 0.0f; p.onGround = true; }
    } else {
        p.height = 0.0f; p.vy = 0.0f;
    }

    Vector2 old = p.pos;
    p.pos = p.pos + p.vel * dt;
    world->ResolveCircle(p.pos, kPlayerRadius);
    if (dt > 1e-4f) {
        Vector2 actual = (p.pos - old) / dt;
        p.vel = actual;
    }
}

// ===========================================================================
// Weapons & combat
// ===========================================================================
int Match::CurMag(const Player& p) const {
    if (p.curWeapon == p.load.primary) return p.magPrimary;
    if (p.curWeapon == p.load.secondary) return p.magSecondary;
    return 0;
}

int Match::CurReserve(const Player& p) const {
    if (p.curWeapon == p.load.primary) return p.resPrimary;
    if (p.curWeapon == p.load.secondary) return p.resSecondary;
    return 0;
}

float Match::CurrentSpread(const Player& p) const {
    int w = p.curWeapon;
    if (w < 0 || w >= WPN_COUNT || !IsGun(w)) return 0.0f;
    const WeaponDef& d = kWeapons[w];
    float speed = Len2(p.vel);
    float moveFactor = Clampf(speed / 5.0f, 0.0f, 1.25f);
    if (d.cls == WCLS_SNIPER) {
        if (p.scoped) {
            float s = 0.035f + moveFactor * 1.5f + p.spreadBloom * 0.5f + (p.onGround ? 0.0f : 2.5f);
            if (p.crouching) s *= 0.8f;
            return s;
        }
        return 5.8f + moveFactor * 2.4f + p.spreadBloom * 1.0f + (p.onGround ? 0.0f : 3.0f);
    }
    float bloomMul = 0.0f;
    switch (d.cls) {
        case WCLS_PISTOL: bloomMul = 0.55f; break;
        case WCLS_SMG: bloomMul = 0.60f; break;
        case WCLS_RIFLE: bloomMul = 1.05f; break;
        case WCLS_SHOTGUN: bloomMul = 1.05f; break;
        default: bloomMul = 0.5f; break;
    }
    float s = d.spreadBase + p.spreadBloom * bloomMul + moveFactor * d.spreadMove + (p.onGround ? 0.0f : d.spreadAir);
    if (p.crouching) s *= 0.82f;
    if (d.cls == WCLS_SHOTGUN) s = d.spreadBase + p.spreadBloom * 0.9f + moveFactor * d.spreadMove + (p.onGround ? 0.0f : d.spreadAir);
    return std::max(0.0f, s);
}

void Match::GiveWeapon(Player& p, int weapon, bool equipNow) {
    if (weapon < 0 || weapon >= WPN_COUNT) return;
    const WeaponDef& d = kWeapons[weapon];
    if (d.slot == 1) {
        p.load.primary = weapon;
        p.magPrimary = d.magSize; p.resPrimary = d.reserve;
    } else if (d.slot == 2) {
        p.load.secondary = weapon;
        p.magSecondary = d.magSize; p.resSecondary = d.reserve;
    } else return;
    if (equipNow) SwitchWeapon(p, weapon, true);
}

void Match::SwitchWeapon(Player& p, int weapon, bool instant) {
    if (weapon < 0 || weapon >= WPN_COUNT) return;
    if (weapon == p.curWeapon) return;
    if (weapon != WPN_KNIFE && weapon != p.load.primary && weapon != p.load.secondary) {
        if (!IsGrenade(weapon) || GrenadeCount(p, weapon - WPN_HE) <= 0) return;
    }
    if (p.planting) CancelPlant(p);
    if (p.defusing) CancelDefuse(p);
    p.prevWeapon = p.curWeapon;
    p.curWeapon = weapon;
    p.reloading = false;
    p.scoped = false;
    p.recoilIndex = 0;
    float eq = kWeapons[weapon].equipTime;
    p.equipEnd = instant ? 0.0f : matchTime + std::max(0.12f, eq);
    if (!instant && p.isHuman && !IsAutoControlled(*this, p)) SfxOne(gAudio.weaponSwitch, 0.35f);
}

void Match::StartReload(Player& p) {
    if (!p.alive || p.reloading) return;
    int w = p.curWeapon;
    if (!IsGun(w)) return;
    if (p.planting) CancelPlant(p);
    if (p.defusing) CancelDefuse(p);
    const WeaponDef& d = kWeapons[w];
    int mag = CurMag(p), res = CurReserve(p);
    if (mag >= d.magSize || res <= 0) return;
    p.reloading = true;
    p.reloadEnd = matchTime + d.reloadTime;
    p.scoped = false;
    bool manual = p.isHuman && !IsAutoControlled(*this, p);
    if (manual) SfxOne(gAudio.reloadStart, 0.5f);
    else SfxSpatial(gAudio.reloadStart, EyePos(p), 0.32f, 22.0f);
}

void Match::FinishReload(Player& p) {
    if (!p.reloading) return;
    int w = p.curWeapon;
    if (IsGun(w)) {
        const WeaponDef& d = kWeapons[w];
        int* mag = nullptr; int* res = nullptr;
        if (w == p.load.primary) { mag = &p.magPrimary; res = &p.resPrimary; }
        else if (w == p.load.secondary) { mag = &p.magSecondary; res = &p.resSecondary; }
        if (mag && res) {
            int need = d.magSize - *mag;
            int take = std::min(need, *res);
            *mag += take; *res -= take;
        }
        bool manual = p.isHuman && !IsAutoControlled(*this, p);
        if (manual) SfxOne(gAudio.reloadEnd, 0.5f);
        else SfxSpatial(gAudio.reloadEnd, EyePos(p), 0.3f, 20.0f);
    }
    p.reloading = false;
}

void Match::FireWeapon(Player& p, Vector3 aimDir, bool playerSpread) {
    if (!p.alive) return;
    if (phase != PHASE_LIVE && phase != PHASE_PLANTED) return;
    int w = p.curWeapon;
    if (w == WPN_KNIFE) {
        if (matchTime >= p.nextFire && matchTime >= p.equipEnd) MeleeAttack(p);
        return;
    }
    if (IsGrenade(w)) return;
    if (!IsGun(w)) return;
    if (matchTime < p.equipEnd || matchTime < p.nextFire || p.reloading) return;
    if (p.planting || p.defusing) return;
    const WeaponDef& d = kWeapons[w];
    int mag = CurMag(p);
    if (mag <= 0) {
        if (CurReserve(p) > 0) StartReload(p);
        else {
            bool manual = p.isHuman && !IsAutoControlled(*this, p);
            if (manual) SfxOne(gAudio.dryFire, 0.45f); else SfxSpatial(gAudio.dryFire, EyePos(p), 0.3f, 15.0f);
            p.nextFire = matchTime + 0.25f;
        }
        return;
    }
    SetCurMag(p, w, mag - 1);
    p.nextFire = matchTime + 60.0f / std::max(1.0f, d.rpm);
    p.lastShotTime = matchTime;
    p.shotsFired++;
    float bloomAdd = (d.cls == WCLS_SNIPER || d.cls == WCLS_SHOTGUN) ? 0.6f : (d.cls == WCLS_PISTOL ? 0.22f : 0.13f);
    p.spreadBloom = std::min(1.0f, p.spreadBloom + bloomAdd);

    float cone = CurrentSpread(p);
    Vector3 right = YawRight(p.yaw).x * V3(1, 0, 0) + YawRight(p.yaw).y * V3(0, 0, 1);
    Vector3 origin = EyePos(p) + right * 0.10f + V3(0, -0.08f, 0);
    if (d.cls == WCLS_SNIPER && !p.scoped) cone = 6.4f + Len2(p.vel) * 0.4f;
    int pellets = d.cls == WCLS_SHOTGUN ? 9 : 1;

    static const float pelletOff[9][2] = {
        { 0.0f, 0.0f }, { 0.5f, 0.25f }, { -0.48f, 0.18f }, { 0.22f, -0.55f }, { -0.28f, -0.5f },
        { 0.72f, -0.2f }, { -0.7f, -0.15f }, { 0.12f, 0.7f }, { -0.15f, 0.68f }
    };
    for (int i = 0; i < pellets; i++) {
        Vector3 dir = aimDir;
        if (d.cls == WCLS_SHOTGUN) {
            float r = std::sqrt(Rand01()) * cone * 0.58f;
            float ang = Rand01() * 2.0f * kPi;
            float rx = std::cos(ang) * r, ry = std::sin(ang) * r;
            Vector2 r2d = YawRight(p.yaw);
            Vector3 rightV = V3(r2d.x, 0, r2d.y);
            Vector3 upV = Norm3D(Cross3(rightV, aimDir));
            dir = Norm3D(aimDir + rightV * (rx * kDeg2Rad) + upV * (ry * kDeg2Rad));
            (void)pelletOff;
        } else {
            dir = ApplySpread(aimDir, cone);
        }
        bool anyHit = false;
        FireBullet(p, origin, dir, w, anyHit);
    }

    if (playerSpread) {
        float up = d.recoilUp * (0.78f + 0.34f * Rand01());
        int ri = p.recoilIndex++;
        float side = std::sin(ri * 0.85f + 0.6f) * d.recoilSide * (0.3f + 0.5f * std::min(1.0f, ri / 7.0f)) + RandRange(-0.22f, 0.22f) * d.recoilSide;
        p.pitch = Clampf(p.pitch + up, -89.0f, 89.0f);
        p.yaw = WrapAngle(p.yaw + side);
        p.recoilDebtPitch += up;
        p.recoilDebtYaw += side;
        float sh = d.cls == WCLS_SNIPER ? 0.42f : (d.cls == WCLS_SHOTGUN ? 0.4f : (d.cls == WCLS_RIFLE ? 0.12f : 0.07f));
        shake = std::max(shake, sh);
    }

    bool manual = p.isHuman && !IsAutoControlled(*this, p);
    SfxShot(w, EyePos(p), 0.95f, playerSpread && manual);
    float noiseR = 24.0f;
    switch (d.cls) {
        case WCLS_PISTOL: noiseR = 20.0f; break;
        case WCLS_SMG: noiseR = 21.0f; break;
        case WCLS_RIFLE: noiseR = 30.0f; break;
        case WCLS_SHOTGUN: noiseR = 26.0f; break;
        case WCLS_SNIPER: noiseR = 38.0f; break;
        default: break;
    }
    NotifyNoise(EyePos(p), noiseR, p.team);
}

void Match::MeleeAttack(Player& p) {
    if (!p.alive) return;
    p.nextFire = matchTime + 0.55f;
    p.lastShotTime = matchTime;
    bool manual = p.isHuman && !IsAutoControlled(*this, p);
    if (manual) SfxOne(gAudio.gun[WPN_KNIFE].snd[RandInt(3)], 0.55f);
    else SfxSpatial(gAudio.gun[WPN_KNIFE].snd[RandInt(3)], EyePos(p), 0.35f, 18.0f);

    Vector3 origin = EyePos(p);
    Vector3 dir = DirFromYawPitch(p.yaw, p.pitch);
    RayHit wh = world->Raycast(origin, dir, 2.4f, true);
    float limit = wh.hit ? wh.t : 2.4f;
    int victim = -1, group = 0; float t = limit; Vector3 pt = origin + dir * limit;
    if (RaycastPlayers(origin, dir, limit, p.team, p.id, victim, t, group, pt)) {
        Player& v = players[victim];
        float dmg = 55.0f;
        Vector2 vf = YawForward(v.yaw);
        if (Dot2(vf, V2(dir.x, dir.z)) > 0.45f) dmg = 180.0f;
        if (v.load.armor > 0.0f) { v.load.armor = std::max(0.0f, v.load.armor - 25.0f); dmg *= 0.85f; }
        SpawnBlood(pt, dir);
        DamagePlayer(victim, p.id, dmg, 0, WPN_KNIFE, pt, dir);
        SfxSpatial(gAudio.knifeHit, pt, 0.6f, 18.0f);
    }
    NotifyNoise(origin, 4.0f, p.team);
}

void Match::ThrowGrenade(Player& p, Vector3 velocity) {
    int sel = p.grenadeSel;
    // Find an available grenade if the selected slot is empty.
    if (GrenadeCount(p, sel) <= 0) {
        sel = -1;
        for (int k = 0; k < 3; k++) if (GrenadeCount(p, k) > 0) { sel = k; break; }
        if (sel < 0) return;
    }
    int w = WPN_HE + sel;
    if (sel == 0) p.load.he--; else if (sel == 1) p.load.flash--; else p.load.smoke--;
    Grenade g;
    Vector3 fwd = DirFromYawPitch(p.yaw, 0.0f);
    g.pos = EyePos(p) + fwd * 0.35f + V3(0, -0.05f, 0);
    g.vel = velocity;
    g.weapon = w;
    g.fuse = (w == WPN_HE) ? 1.9f : (w == WPN_FLASH ? 1.6f : 2.0f);
    g.owner = p.id;
    g.active = true;
    grenades.push_back(g);
    p.lastThrowTime = matchTime;
    p.nextFire = matchTime + 0.65f;
    bool manual = p.isHuman && !IsAutoControlled(*this, p);
    if (manual) SfxOne(gAudio.weaponSwitch, 0.35f);
    int best = p.load.primary != WPN_NONE ? p.load.primary : p.load.secondary;
    if (best != WPN_NONE) SwitchWeapon(p, best, false);
    NotifyNoise(g.pos, 5.0f, p.team);
}

// ===========================================================================
// Projectiles, effects, damage
// ===========================================================================
void Match::UpdateProjectiles(float dt) {
    for (auto& g : grenades) {
        if (!g.active) continue;
        g.fuse -= dt;
        g.spin += dt * 9.0f;
        g.vel.y -= 12.5f * dt;
        Vector3 step = g.vel * dt;
        float len = Len3D(step);
        if (len > 1e-5f) {
            Vector3 dir = step * (1.0f / len);
            RayHit hit = world->Raycast(g.pos, dir, len + 0.03f, true);
            if (hit.hit) {
                Vector3 n = hit.normal;
                float vn = Dot3(g.vel, n);
                if (vn < 0.0f) {
                    g.vel = g.vel - n * (vn * 1.42f);
                    Vector3 tangent = g.vel - n * Dot3(g.vel, n);
                    g.vel = g.vel - tangent * 0.38f;
                }
                g.pos = hit.point + n * 0.08f;
                if (n.y > 0.5f && std::fabs(g.vel.y) < 1.3f) {
                    g.vel.y = 0.0f; g.vel.x *= 0.76f; g.vel.z *= 0.76f;
                }
            } else {
                g.pos = g.pos + step;
            }
        }
        if (g.pos.y < 0.06f) { g.pos.y = 0.06f; g.vel.y = std::fabs(g.vel.y) * 0.34f; g.vel.x *= 0.8f; g.vel.z *= 0.8f; }
        if (!world->InBounds((int)std::floor(g.pos.x), (int)std::floor(g.pos.z))) {
            g.pos.x = Clampf(g.pos.x, 1.0f, (float)world->w - 1.0f);
            g.pos.z = Clampf(g.pos.z, 1.0f, (float)world->h - 1.0f);
            g.vel.x *= -0.3f; g.vel.z *= -0.3f;
        }
        if (g.fuse <= 0.0f) {
            DetonateGrenade(g);
            g.active = false;
        }
    }
    grenades.erase(std::remove_if(grenades.begin(), grenades.end(), [](const Grenade& g) { return !g.active; }), grenades.end());
}

void Match::DetonateGrenade(Grenade& g) {
    Vector3 c = g.pos + V3(0, 0.15f, 0);
    if (g.weapon == WPN_HE) {
        SfxSpatial(gAudio.explosion, c, 0.62f, 65.0f);
        Player* viewer = Spectated();
        if (viewer) {
            float dl = Len3D(EyePos(*viewer) - c);
            shake = std::max(shake, Clampf(1.0f - dl / 16.0f, 0.0f, 1.0f) * 0.85f);
        }
        int guard = 0;
        while (particles.size() < 560 && guard++ < 26) {
            Particle p;
            float ang = Rand01() * 2.0f * kPi;
            float upv = RandRange(0.5f, 5.5f);
            float sp = RandRange(2.0f, 9.0f);
            p.pos = c + V3(RandRange(-0.2f, 0.2f), RandRange(-0.1f, 0.25f), RandRange(-0.2f, 0.2f));
            p.vel = V3(std::cos(ang) * sp, upv, std::sin(ang) * sp);
            p.life = p.maxLife = RandRange(0.28f, 0.65f);
            p.size = RandRange(0.09f, 0.26f);
            p.color = (guard % 3 == 0) ? Col(255, 232, 150) : (guard % 3 == 1 ? Col(255, 142, 48) : Col(255, 92, 32));
            p.gravity = 4.5f; p.kind = 4;
            particles.push_back(p);
        }
        guard = 0;
        while (particles.size() < 580 && guard++ < 12) {
            Particle p;
            float ang = Rand01() * 2.0f * kPi;
            p.pos = c + V3(std::cos(ang) * RandRange(0.2f, 1.0f), RandRange(0.2f, 1.2f), std::sin(ang) * RandRange(0.2f, 1.0f));
            p.vel = V3(std::cos(ang) * RandRange(0.4f, 1.6f), RandRange(0.6f, 1.8f), std::sin(ang) * RandRange(0.4f, 1.6f));
            p.life = p.maxLife = RandRange(0.9f, 1.6f);
            p.size = RandRange(0.35f, 0.7f);
            p.color = Col(92, 84, 78, 150);
            p.gravity = -0.3f; p.kind = 2;
            particles.push_back(p);
        }
        if (decals.size() < 80) { Decal d; d.pos = V3(g.pos.x, 0.012f, g.pos.z); d.normal = V3(0, 1, 0); d.expire = matchTime + 22.0f; decals.push_back(d); }

        for (int i = 0; i < kMaxPlayers; i++) {
            Player& v = players[i];
            if (!v.alive) continue;
            if (g.owner >= 0 && g.owner < kMaxPlayers && g.owner != i && players[g.owner].team == v.team) continue;
            Vector3 target = ChestPos(v);
            float dist = Len3D(target - c);
            if (dist > 8.6f) continue;
            if (world->LineBlocked(c, target)) continue;
            float f = 1.0f - dist / 8.6f;
            float dmg = 112.0f * std::pow(f, 1.15f) + 6.0f;
            if (v.load.armor > 0.0f) {
                v.load.armor = std::max(0.0f, v.load.armor - 22.0f);
                dmg *= 0.58f;
            }
            DamagePlayer(i, g.owner, dmg, 2, WPN_HE, target, Norm3D(target - c));
        }
    } else if (g.weapon == WPN_FLASH) {
        SfxSpatial(gAudio.flashPop, c, 0.9f, 55.0f);
        for (int i = 0; i < kMaxPlayers; i++) {
            Player& v = players[i];
            if (!v.alive) continue;
            Vector3 eye = EyePos(v);
            float dist = Len3D(eye - c);
            if (dist > 26.0f) continue;
            if (world->LineBlocked(c, eye)) continue;
            Vector3 face = DirFromYawPitch(v.yaw, v.pitch);
            float dot = Dot3(Norm3D(eye - c), face);
            float facing = dot > 0.0f ? (0.30f + 0.70f * dot) : 0.14f;
            float power = (1.0f - dist / 26.0f) * facing;
            if (power < 0.07f) continue;
            float dur = Clampf(power * 4.9f + 0.2f, 0.2f, 5.0f);
            v.flash = std::max(v.flash, dur);
            v.bot.blindUntil = std::max(v.bot.blindUntil, matchTime + dur);
            if (v.isHuman && !IsAutoControlled(*this, v)) {
                flashAmount = std::max(flashAmount, dur);
                SfxOne(gAudio.flashRing, 0.45f + 0.4f * power);
            }
            if (g.owner == humanIndex && v.id != humanIndex) {
                // flashed an enemy: small hit confirmation
                hitmarker = std::max(hitmarker, 0.12f);
                if (hitmarkerKind == 0) hitmarkerKind = 1;
            }
        }
    } else {
        SfxSpatial(gAudio.smokePop, c, 0.8f, 48.0f);
        SmokeCloud s;
        s.pos = V3(c.x, std::max(0.2f, c.y), c.z);
        s.radius = 0.45f; s.maxRadius = 4.3f; s.age = 0.0f; s.timeLeft = 14.0f;
        smokes.push_back(s);
        if (smokes.size() > 8) smokes.erase(smokes.begin());
    }
}

void Match::UpdateEffects(float dt) {
    tracers.erase(std::remove_if(tracers.begin(), tracers.end(), [&](const Tracer& t) { return t.expire <= matchTime; }), tracers.end());
    for (auto& p : particles) {
        p.pos = p.pos + p.vel * dt;
        p.vel.y -= p.gravity * dt;
        float drag = p.kind == 2 ? 1.4f : (p.kind == 4 ? 2.0f : 0.6f);
        p.vel = p.vel * std::max(0.0f, 1.0f - drag * dt);
        if (p.kind == 1 && p.pos.y < 0.02f) { p.pos.y = 0.02f; p.vel = V3(0, 0, 0); p.gravity = 0; p.life -= dt * 2.0f; }
        p.life -= dt;
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return p.life <= 0.0f; }), particles.end());
    if (particles.size() > 620) particles.erase(particles.begin(), particles.begin() + (particles.size() - 620));
    decals.erase(std::remove_if(decals.begin(), decals.end(), [&](const Decal& d) { return d.expire <= matchTime; }), decals.end());
    for (auto& s : smokes) {
        s.age += dt;
        s.timeLeft -= dt;
        float t = Clamp01(s.age / 0.85f);
        s.radius = s.maxRadius * (0.10f + 0.90f * EaseOut(t));
    }
    smokes.erase(std::remove_if(smokes.begin(), smokes.end(), [](const SmokeCloud& s) { return s.timeLeft <= 0.0f; }), smokes.end());
    for (int i = 0; i < kMaxPlayers; i++) if (players[i].flash > 0.0f) players[i].flash = std::max(0.0f, players[i].flash - dt);
}

bool Match::LineOfSight(Vector3 from, Vector3 to) const {
    return !world->LineBlocked(from, to);
}

bool Match::SmokeBlocks(Vector3 from, Vector3 to) const {
    Vector3 d = to - from;
    float a = Dot3(d, d);
    if (a < 1e-6f) return false;
    for (const auto& s : smokes) {
        if (s.radius < 0.7f || s.timeLeft <= 0.0f) continue;
        float r = s.radius * 0.93f;
        Vector3 c = s.pos + V3(0, 1.2f, 0);
        Vector3 f = from - c;
        float b = 2.0f * Dot3(f, d);
        float cc = Dot3(f, f) - r * r;
        float disc = b * b - 4.0f * a * cc;
        if (disc <= 0.0f) continue;
        float sq = std::sqrt(disc);
        float t1 = (-b - sq) / (2.0f * a);
        float t2 = (-b + sq) / (2.0f * a);
        if (t2 > 0.03f && t1 < 0.97f) return true;
    }
    return false;
}

Vector3 Match::EyePos(const Player& p) const {
    return V3(p.pos.x, p.height + EyeHeight(p), p.pos.y);
}

Vector3 Match::ChestPos(const Player& p) const {
    return V3(p.pos.x, p.height + (p.crouching ? 0.78f : 1.14f), p.pos.y);
}

Vector3 Match::HeadPos(const Player& p) const {
    return V3(p.pos.x, p.height + (p.crouching ? 1.14f : 1.57f), p.pos.y);
}

bool Match::RaycastPlayers(Vector3 origin, Vector3 dir, float maxDist, int shooterTeam, int shooterIdx,
                           int& outVictim, float& outT, int& outGroup, Vector3& outPoint) const {
    bool found = false;
    float bestT = maxDist;
    for (int i = 0; i < kMaxPlayers; i++) {
        const Player& q = players[i];
        if (!q.alive || i == shooterIdx || q.team == shooterTeam) continue;
        float hw = 0.29f;
        float legTop = q.height + (q.crouching ? 0.55f : 0.72f);
        float bodyTop = q.height + (q.crouching ? 1.06f : 1.42f);
        AABB legs{ q.pos.x - hw, q.height, q.pos.y - hw, q.pos.x + hw, legTop, q.pos.y + hw, 0 };
        AABB body{ q.pos.x - hw, legTop, q.pos.y - hw, q.pos.x + hw, bodyTop, q.pos.y + hw, 0 };
        float t; Vector3 n;
        if (RayAABB(origin, dir, legs, bestT, t, n) && t > 0.02f && t < bestT) {
            bestT = t; found = true; outVictim = i; outT = t; outGroup = 2; outPoint = origin + dir * t;
        }
        if (RayAABB(origin, dir, body, bestT, t, n) && t > 0.02f && t < bestT) {
            bestT = t; found = true; outVictim = i; outT = t; outGroup = 0; outPoint = origin + dir * t;
        }
        Vector3 head = V3(q.pos.x, q.height + (q.crouching ? 1.14f : 1.57f), q.pos.y);
        float hr = q.crouching ? 0.185f : 0.205f;
        if (RaySphere(origin, dir, head, hr, bestT, t) && t > 0.02f && t < bestT) {
            bestT = t; found = true; outVictim = i; outT = t; outGroup = 1; outPoint = origin + dir * t;
        }
    }
    if (found) { outT = bestT; outPoint = origin + dir * bestT; }
    return found;
}

void Match::SpawnBlood(Vector3 pos, Vector3 dir) {
    int guard = 0;
    int n = 4 + RandInt(3);
    while (guard < n && particles.size() < 600) {
        guard++;
        Particle p;
        p.pos = pos + V3(RandRange(-0.06f, 0.06f), RandRange(-0.06f, 0.06f), RandRange(-0.06f, 0.06f));
        p.vel = dir * RandRange(0.6f, 2.2f) + V3(RandRange(-0.9f, 0.9f), RandRange(0.2f, 1.6f), RandRange(-0.9f, 0.9f));
        p.life = p.maxLife = RandRange(0.25f, 0.5f);
        p.size = RandRange(0.035f, 0.07f);
        p.color = Col(150 + RandInt(40), 24, 26, 230);
        p.gravity = 9.5f; p.kind = 1;
        particles.push_back(p);
    }
}

void Match::SpawnHitEffects(Vector3 pos, int surface, Vector3 normal) {
    bool metal = (surface == M_METAL || surface == M_CONTAINER_RUST || surface == M_CONTAINER_TEAL || surface == M_CONTAINER_BLUE);
    bool wood = (surface == M_WOOD);
    Color dust = metal ? Col(255, 208, 120, 230) : (wood ? Col(182, 146, 102, 220) : Col(205, 190, 164, 210));
    int n = metal ? 5 : 4;
    int guard = 0;
    while (guard < n && particles.size() < 600) {
        guard++;
        Particle p;
        p.pos = pos + normal * 0.03f;
        Vector3 rnd = V3(RandRange(-1, 1), RandRange(-1, 1), RandRange(-1, 1)) * 0.7f;
        p.vel = (normal * RandRange(1.2f, 3.4f) + rnd) * (metal ? 1.5f : 0.8f);
        p.life = p.maxLife = RandRange(0.18f, 0.36f);
        p.size = RandRange(0.025f, 0.055f);
        p.color = metal ? Col(255, 216, 120) : Col(dust.r, dust.g, dust.b, 200);
        p.gravity = metal ? 6.0f : 4.0f; p.kind = 0;
        particles.push_back(p);
    }
    if (particles.size() < 600) {
        Particle p;
        p.pos = pos + normal * 0.05f;
        p.vel = normal * RandRange(0.3f, 0.8f);
        p.life = p.maxLife = RandRange(0.35f, 0.6f);
        p.size = RandRange(0.09f, 0.16f);
        p.color = Col(dust.r, dust.g, dust.b, 120);
        p.gravity = -0.4f; p.kind = 2;
        particles.push_back(p);
    }
    if (decals.size() < 90) {
        Decal d; d.pos = pos + normal * 0.015f; d.normal = normal; d.expire = matchTime + 20.0f;
        decals.push_back(d);
    }
}

void Match::FireBullet(Player& shooter, Vector3 origin, Vector3 dir, int weapon, bool& anyHitPlayer) {
    const float maxRange = 160.0f;
    RayHit wh = world->Raycast(origin, dir, maxRange, true);
    float limit = wh.hit ? wh.t : maxRange;
    int victim = -1, group = 0; float pt = 0.0f; Vector3 ppos{ 0, 0, 0 };
    bool hitP = RaycastPlayers(origin, dir, std::max(0.0f, limit - 0.01f), shooter.team, shooter.id, victim, pt, group, ppos);
    float endT = limit;
    Vector3 endPoint = origin + dir * endT;
    if (hitP) {
        anyHitPlayer = true;
        endPoint = ppos;
        const WeaponDef& W = kWeapons[weapon];
        float dmg = W.damage;
        if (pt > W.falloffStart) {
            float f = (pt - W.falloffStart) / std::max(0.01f, W.falloffEnd - W.falloffStart);
            dmg *= Lerpf(1.0f, W.falloffMin, Clamp01(f));
        }
        if (group == 1) dmg *= W.headMult;
        else if (group == 2) dmg *= W.legMult;
        Player& V = players[victim];
        bool armorApplies = V.load.armor > 0.0f && (group != 1 || V.load.helmet);
        if (armorApplies) {
            float before = dmg;
            dmg *= W.armorPen;
            V.load.armor = std::max(0.0f, V.load.armor - (before - dmg) * 0.5f);
        }
        SpawnBlood(ppos, dir);
        shooter.shotsHit++;
        DamagePlayer(victim, shooter.id, dmg, group, weapon, ppos, dir);
    } else if (wh.hit) {
        SpawnHitEffects(wh.point, wh.surface, wh.normal);
        endPoint = wh.point;
    }

    if (WPN_SHOTGUN == weapon && Rand01() > 0.42f) return;
    if ((int)tracers.size() >= 110) tracers.erase(tracers.begin());
    Vector2 r2d = YawRight(shooter.yaw);
    Vector3 right = V3(r2d.x, 0, r2d.y);
    Tracer tr;
    tr.a = origin + right * 0.14f + V3(0, -0.10f, 0);
    tr.b = endPoint;
    tr.expire = matchTime + 0.085f;
    tr.color = shooter.team == 0 ? Col(255, 226, 150, 225) : Col(255, 190, 128, 225);
    tracers.push_back(tr);
}

void Match::DamagePlayer(int victim, int attacker, float dmg, int hitGroup, int weapon, Vector3 hitPos, Vector3 dir) {
    if (phase != PHASE_LIVE && phase != PHASE_PLANTED) return;
    if (victim < 0 || victim >= kMaxPlayers) return;
    Player& v = players[victim];
    if (!v.alive || dmg <= 0.0f) return;
    bool selfHit = (attacker == victim);
    if (attacker >= 0 && attacker < kMaxPlayers && !selfHit && players[attacker].team == v.team) return;
    float before = v.health;
    float applied = std::min(dmg, before);
    v.health -= dmg;
    v.lastHurtBy = attacker;
    v.lastHurtTime = matchTime;

    if (attacker >= 0 && attacker < kMaxPlayers && !selfHit) {
        Player& a = players[attacker];
        a.damageDealt += applied;
        if (a.isHuman && !IsAutoControlled(*this, a)) {
            hitmarker = 0.17f;
            hitmarkerKind = (hitGroup == 1) ? 2 : 1;
            SfxOne(hitGroup == 1 ? gAudio.headshot : gAudio.hitmarker, 0.48f);
            hitDirectionFlash = 1.0f;
        }
    }
    if (v.isHuman && !IsAutoControlled(*this, v)) {
        damageFlash = std::max(damageFlash, Clampf(0.55f + dmg / 90.0f, 0.5f, 1.0f));
        shake = std::max(shake, Clampf(0.18f + dmg / 110.0f, 0.15f, 0.7f));
        if (attacker >= 0 && attacker < kMaxPlayers && attacker != victim) {
            float toYaw = YawFromTo(v.pos, players[attacker].pos);
            DamageIndicator di;
            di.relAngle = WrapAngle(toYaw - v.yaw);
            di.time = 0.0f;
            di.strength = Clampf(0.55f + dmg / 70.0f, 0.5f, 1.3f);
            damageIndicators.push_back(di);
            if (damageIndicators.size() > 6) damageIndicators.erase(damageIndicators.begin());
        }
    }
    if (v.health <= 0.0f) {
        v.health = 0.0f;
        KillPlayer(victim, attacker, weapon, hitGroup, dir);
    } else {
        SfxSpatial(gAudio.bodyFall, hitPos, 0.22f, 14.0f);
    }
}

void Match::KillPlayer(int victim, int attacker, int weapon, int hitGroup, Vector3 dir) {
    if (victim < 0 || victim >= kMaxPlayers) return;
    Player& v = players[victim];
    if (!v.alive) return;
    int corpseWeapon = v.curWeapon;
    bool wasCrouched = v.crouching;
    if (v.planting) CancelPlant(v);
    if (v.defusing) CancelDefuse(v);
    if (IsBombCarrier(v)) DropBomb(v);

    v.alive = false;
    v.health = 0.0f;
    v.deaths++;
    v.vel = V2(0, 0);
    v.reloading = false; v.scoped = false; v.bot.burstLeft = 0;

    bool validKiller = attacker >= 0 && attacker < kMaxPlayers && attacker != victim;
    if (validKiller) {
        Player& a = players[attacker];
        bool enemy = a.team != v.team;
        // Assist for the previous attacker within the last 9 seconds.
        if (v.lastHurtBy >= 0 && v.lastHurtBy < kMaxPlayers && v.lastHurtBy != attacker && v.lastHurtBy != victim &&
            players[v.lastHurtBy].team != v.team && matchTime - v.lastHurtTime < 9.0f) {
            players[v.lastHurtBy].assists++;
        }
        if (enemy) {
            a.kills++;
            if (hitGroup == 1) a.headshots++;
            if (weapon >= 0 && weapon < WPN_COUNT) a.money = std::min(16000, a.money + kWeapons[weapon].killAward);
        }
        if (a.isHuman && !IsAutoControlled(*this, a) && enemy) {
            hitmarker = 0.34f; hitmarkerKind = 3;
            SfxOne(gAudio.killConfirm, 0.55f);
        }
    } else {
        weapon = -1;
    }
    AddKillfeed(validKiller ? attacker : -1, victim, weapon, hitGroup == 1 && validKiller);

    if (v.isHuman && !IsAutoControlled(*this, v)) {
        damageFlash = 1.0f; shake = std::max(shake, 0.55f);
    }

    Corpse c;
    c.pos = v.pos; c.yaw = v.yaw; c.side = side[v.team]; c.bornAt = matchTime;
    c.fallSign = RandSign(); c.weapon = corpseWeapon; c.crouched = wasCrouched;
    corpses.push_back(c);
    while (corpses.size() > 14) corpses.erase(corpses.begin());

    SfxSpatial(gAudio.bodyFall, V3(v.pos.x, 0.1f, v.pos.y), 0.55f, 26.0f);
    ResetLoadoutOnDeath(v);
    if (victim == humanIndex) spectateIdx = -1;
}

// ===========================================================================
// Bomb logic
// ===========================================================================
bool Match::TryPlantStart(Player& p, float dt) {
    if (!p.alive || !IsAttacker(p) || !IsBombCarrier(p) || bomb.planted || phase != PHASE_LIVE || !world->InAnySite(p.pos)) {
        if (p.planting) CancelPlant(p);
        return false;
    }
    if (!p.planting) {
        p.planting = true;
        p.plantProgress = 0.0f;
        p.scoped = false;
        p.reloading = false;
        p.vel = V2(0, 0);
    }
    float before = p.plantProgress;
    p.plantProgress += dt / 3.2f;
    if ((int)std::floor(p.plantProgress * 6.0f) != (int)std::floor(before * 6.0f)) {
        if (p.isHuman && !IsAutoControlled(*this, p)) SfxOne(gAudio.plantTick, 0.45f);
        else SfxSpatial(gAudio.plantTick, V3(p.pos.x, 0.3f, p.pos.y), 0.45f, 30.0f);
    }
    if (p.plantProgress >= 1.0f) {
        CompletePlant(p);
        return true;
    }
    return false;
}

void Match::CancelPlant(Player& p) {
    p.planting = false;
    p.plantProgress = 0.0f;
    if (p.id == humanIndex) { playerPlanting = false; playerPlantProgress = 0.0f; }
}

void Match::CompletePlant(Player& p) {
    p.planting = false;
    p.plantProgress = 0.0f;
    p.load.bomb = false;
    int site = world->SiteIndexAt(p.pos);
    bomb.planted = true;
    bomb.carrier = -1;
    bomb.dropped = false;
    bomb.pos = p.pos;
    bomb.timer = bomb.total = 40.0f;
    bomb.planter = p.id;
    bomb.nextBeep = 0.25f;
    bomb.defuserId = -1;
    bomb.defuseProgress = 0.0f;
    bombPlantedThisRound = true;
    phase = PHASE_PLANTED;
    eventBombPlanted = true;
    if (site < 0) site = world->IsInsideSite(0, p.pos) ? 0 : 1;
    AddBanner("ЗАРЯД ЗАЛОЖЕН", std::string("Точка ") + SiteLabel(site) + " · 40 секунд до взрыва", Col(255, 140, 82), 3.0f, 0);
    SfxOne(gAudio.plantDone, 0.72f);
    SfxSpatial(gAudio.bombBeep, V3(bomb.pos.x, 0.3f, bomb.pos.y), 0.9f, 55.0f);
    int def = DefendTeam();
    teams[def].siteNoiseAt[site] = matchTime;
    teams[def].siteNoiseCount[site] += 3;
    for (int i = 0; i < kMaxPlayers; i++) {
        Player& q = players[i];
        q.bot.goal = BG_NONE;
        q.bot.objThinkAt = 0.0f;
        q.bot.planting = false;
        q.bot.defusing = false;
    }
}

void Match::DropBomb(const Player& p) {
    if (bomb.planted) return;
    if (bomb.carrier == p.id) {
        bomb.carrier = -1;
        bomb.dropped = true;
        bomb.dropPos = p.pos;
        bomb.dropPos = world->NearestNavPoint(bomb.dropPos, 2.5f);
    }
}

void Match::PickupBomb(Player& p) {
    if (!p.alive || !IsAttacker(p) || bomb.planted || !bomb.dropped) return;
    if (Dist2D(p.pos, bomb.dropPos) > 1.5f) return;
    bomb.dropped = false;
    bomb.carrier = p.id;
    p.load.bomb = true;
    p.bot.goal = BG_NONE;
    p.bot.objThinkAt = 0.0f;
    for (int i = 0; i < kMaxPlayers; i++) players[i].bot.objThinkAt = 0.0f;
    if (p.isHuman && !IsAutoControlled(*this, p)) SfxOne(gAudio.plantTick, 0.4f);
    else SfxSpatial(gAudio.plantTick, V3(p.pos.x, 0.3f, p.pos.y), 0.4f, 25.0f);
}

bool Match::TryDefuse(Player& p, float dt) {
    if (!p.alive || IsAttacker(p) || phase != PHASE_PLANTED || !bomb.planted || Dist2D(p.pos, bomb.pos) > 1.9f) {
        if (p.defusing) CancelDefuse(p);
        return false;
    }
    if (!p.defusing) {
        p.defusing = true;
        p.defuseProgress = 0.0f;
        p.scoped = false;
        p.reloading = false;
        p.vel = V2(0, 0);
    }
    float before = p.defuseProgress;
    float need = p.load.kit ? 5.0f : 10.0f;
    p.defuseProgress += dt / need;
    bomb.defuserId = p.id;
    bomb.defuseProgress = p.defuseProgress;
    if ((int)std::floor(p.defuseProgress * 10.0f) != (int)std::floor(before * 10.0f)) {
        if (p.isHuman && !IsAutoControlled(*this, p)) SfxOne(gAudio.defuseTick, 0.42f);
        else SfxSpatial(gAudio.defuseTick, V3(bomb.pos.x, 0.2f, bomb.pos.y), 0.42f, 20.0f);
    }
    if (p.defuseProgress >= 1.0f) {
        p.defusing = false;
        p.defuseProgress = 0.0f;
        bomb.defuserId = -1;
        bomb.defuseProgress = 0.0f;
        eventBombDefused = true;
        SfxOne(gAudio.defuseDone, 0.75f);
        ResolveRound(DefendTeam(), RER_BOMB_DEFUSED);
        return true;
    }
    return false;
}

void Match::CancelDefuse(Player& p) {
    p.defusing = false;
    p.defuseProgress = 0.0f;
    if (bomb.defuserId == p.id) { bomb.defuserId = -1; bomb.defuseProgress = 0.0f; }
    if (p.id == humanIndex) { playerDefusing = false; playerDefuseProgress = 0.0f; }
}

void Match::ExplodeBomb() {
    if (phase != PHASE_PLANTED) return;
    bomb.timer = 0.0f;
    eventBombExploded = true;
    Vector3 c = V3(bomb.pos.x, 0.45f, bomb.pos.y);
    SfxSpatial(gAudio.explosion, c, 1.15f, 120.0f);
    shake = std::max(shake, 1.9f);
    damageFlash = std::max(damageFlash, 0.85f);

    for (int shell = 0; shell < 2; shell++) {
        for (int k = 0; k < 34 && particles.size() < 590; k++) {
            Particle p;
            float ang = Rand01() * 2.0f * kPi;
            float el = RandRange(-0.4f, 1.5f);
            float sp = RandRange(3.0f, shell == 0 ? 16.0f : 7.0f);
            p.pos = c + V3(RandRange(-0.5f, 0.5f), RandRange(-0.2f, 0.5f), RandRange(-0.5f, 0.5f));
            p.vel = V3(std::cos(ang) * std::cos(el) * sp, std::sin(el) * sp + 2.0f, std::sin(ang) * std::cos(el) * sp);
            p.life = p.maxLife = RandRange(0.5f, 1.4f);
            p.size = RandRange(0.2f, 0.55f);
            int r = RandInt(3);
            p.color = shell == 0 ? (r == 0 ? Col(255, 240, 170) : (r == 1 ? Col(255, 150, 48) : Col(255, 92, 30)))
                                 : Col(74 + r * 10, 68 + r * 8, 64 + r * 8, 170);
            p.gravity = shell == 0 ? 5.0f : -0.6f;
            p.kind = shell == 0 ? 4 : 2;
            particles.push_back(p);
        }
    }

    int att = AttackTeam();
    int def = DefendTeam();
    int planter = bomb.planter;
    for (int i = 0; i < kMaxPlayers; i++) {
        Player& v = players[i];
        if (!v.alive) continue;
        if (v.team == def && Dist2D(v.pos, bomb.pos) < 17.0f) {
            Vector3 dir = Norm3D(V3(v.pos.x - bomb.pos.x, 0.3f, v.pos.y - bomb.pos.y));
            if (dir.x == 0.0f && dir.y == 0.0f && dir.z == 0.0f) dir = V3(0, 1, 0);
            if (v.planting) CancelPlant(v);
            if (v.defusing) CancelDefuse(v);
            KillPlayer(i, planter, WPN_HE, 0, dir);
        }
    }
    ResolveRound(att, RER_BOMB_EXPLODED);
}

// ===========================================================================
// Round resolution
// ===========================================================================
void Match::CheckWinConditions() {
    if (phase != PHASE_LIVE && phase != PHASE_PLANTED) return;
    int att = AttackTeam(), def = DefendTeam();
    int aa = AliveCount(att), da = AliveCount(def);
    if (phase == PHASE_PLANTED) {
        if (da == 0) ResolveRound(att, RER_DEFEND_ELIM);
    } else {
        if (aa == 0) ResolveRound(def, RER_ATTACK_ELIM);
        else if (da == 0) ResolveRound(att, RER_DEFEND_ELIM);
    }
}

void Match::ResolveRound(int winnerTeam, RoundEndReason reason) {
    if (phase == PHASE_ROUND_END || phase == PHASE_MATCH_END || phase == PHASE_HALFTIME) return;
    lastWinner = winnerTeam;
    lastReason = reason;
    teams[winnerTeam].score++;
    roundsPlayed++;

    for (int i = 0; i < kMaxPlayers; i++) {
        Player& p = players[i];
        if (p.planting) { p.planting = false; p.plantProgress = 0.0f; }
        if (p.defusing) { p.defusing = false; p.defuseProgress = 0.0f; }
        p.bot.planting = p.bot.defusing = false;
    }
    if (humanIndex >= 0 && humanIndex < kMaxPlayers) {
        playerPlanting = players[humanIndex].planting; playerPlantProgress = 0.0f;
        playerDefusing = players[humanIndex].defusing; playerDefuseProgress = 0.0f;
    }
    bomb.defuserId = -1;
    bomb.defuseProgress = 0.0f;

    int att = AttackTeam();
    int loseTeam = 1 - winnerTeam;
    int winReward = 3500;
    int lossBonus = std::min(3400, 1500 + 500 * teams[loseTeam].lossStreak);

    for (int i = 0; i < kMaxPlayers; i++) {
        Player& p = players[i];
        if (p.team == winnerTeam) p.money = std::min(16000, p.money + winReward);
        else p.money = std::min(16000, p.money + lossBonus);
        if (bombPlantedThisRound && p.team == att && p.team != winnerTeam) {
            p.money = std::min(16000, p.money + 800);
        }
    }
    teams[winnerTeam].lossStreak = 0;
    teams[loseTeam].lossStreak = std::min(5, teams[loseTeam].lossStreak + 1);

    phase = PHASE_ROUND_END;
    roundEndRemain = 5.2f;
    eventRoundEnded = true;

    bool humanWon = players[humanIndex].team == winnerTeam;
    std::string title = (side[winnerTeam] == SIDE_ATTACK) ? "ШТУРМОВИКИ ПОБЕДИЛИ" : "ОБОРОНА ПОБЕДИЛА";
    AddBanner(title, ReasonText(reason), humanWon ? Col(118, 224, 152) : Col(244, 104, 92), 4.4f, humanWon ? 1 : 2);
    SfxOne(humanWon ? gAudio.roundWin : gAudio.roundLose, 0.7f);

    smokes.clear();
    grenades.clear();
    tracers.clear();
    if (!players[humanIndex].alive) ChooseSpectate();
}

void Match::AdvanceAfterRound() {
    if (teams[0].score >= winRounds || teams[1].score >= winRounds || roundsPlayed >= maxRounds) {
        CommitMatchEnd();
        return;
    }
    if (!halftimeDone && roundsPlayed == halfRounds) {
        BeginHalftime();
        return;
    }
    StartRound();
}

void Match::BeginHalftime() {
    halftimeDone = true;
    std::swap(side[0], side[1]);
    for (int t = 0; t < 2; t++) {
        teams[t].side = side[t];
        teams[t].lossStreak = 0;
        teams[t].siteNoiseAt[0] = teams[t].siteNoiseAt[1] = -100.0f;
        teams[t].siteNoiseCount[0] = teams[t].siteNoiseCount[1] = 0;
    }
    for (int i = 0; i < kMaxPlayers; i++) {
        Player& p = players[i];
        p.money = 800;
        p.load = Loadout{};
        p.load.secondary = WPN_P9;
        p.magPrimary = 0; p.resPrimary = 0;
        p.magSecondary = 12; p.resSecondary = 36;
        p.curWeapon = WPN_P9; p.prevWeapon = WPN_P9;
        p.alive = true; p.health = 100.0f;
        p.pos = SideSpawn(side[p.team], p.slot);
        world->ResolveCircle(p.pos, kPlayerRadius);
        p.yaw = SpawnYaw(p.pos); p.pitch = 0.0f;
        p.vel = V2(0, 0); p.height = 0.0f; p.vy = 0.0f; p.onGround = true; p.crouching = false;
        p.roundKills = 0; p.flash = 0.0f; p.planting = p.defusing = false;
        p.spreadBloom = 0.0f; p.reloading = false; p.scoped = false;
        p.bot = BotBrain{};
        p.bot.target = -1;
        p.bot.nextNadeAt = matchTime + 10.0f;
        p.bot.stuckAnchor = p.pos;
    }
    bomb = BombState{};
    bomb.carrier = -1; bomb.planter = -1; bomb.total = 40.0f;
    tracers.clear(); particles.clear(); decals.clear(); smokes.clear(); grenades.clear(); corpses.clear();
    damageIndicators.clear(); killfeed.clear();
    hitmarker = damageFlash = shake = flashAmount = 0.0f;
    spectateIdx = -1;
    roundInHalf = 0;
    phase = PHASE_HALFTIME;
    halftimeRemain = 5.0f;
    AddBanner("СМЕНА СТОРОН", "Штурм ↔ Оборона · Бюджет и снаряжение сброшены", Col(255, 198, 96), 4.6f, 0);
    SfxOne(gAudio.roundStart, 0.6f);
}

void Match::CommitMatchEnd() {
    for (int i = 0; i < kMaxPlayers; i++) {
        players[i].bot.planting = players[i].bot.defusing = false;
    }
    phase = PHASE_MATCH_END;
    if (teams[0].score == teams[1].score) matchWinner = -1;
    else matchWinner = teams[0].score > teams[1].score ? 0 : 1;
    eventMatchEnded = true;
    bool humanWon = matchWinner == players[humanIndex].team;
    bool draw = matchWinner < 0;
    AddBanner(draw ? "НИЧЬЯ" : (humanWon ? "ПОБЕДА" : "ПОРАЖЕНИЕ"),
              draw ? "Равный счёт" : ("Счёт " + RoundInt(teams[0].score) + " : " + RoundInt(teams[1].score)),
              draw ? Col(230, 196, 100) : (humanWon ? Col(118, 224, 152) : Col(244, 104, 92)), 6.0f, humanWon ? 1 : 2);
    SfxOne(draw ? gAudio.plantDone : (humanWon ? gAudio.roundWin : gAudio.roundLose), 0.8f);
}

// ===========================================================================
// Spectating & audio helpers
// ===========================================================================
Player* Match::Spectated() {
    Player& h = players[humanIndex];
    if (h.alive) return &h;
    if (spectateIdx >= 0 && spectateIdx < kMaxPlayers && players[spectateIdx].alive) return &players[spectateIdx];
    return nullptr;
}

void Match::ChooseSpectate() {
    int h = humanIndex;
    int ht = players[h].team;
    int bestMate = -1, firstAny = -1; float bestD = 1e9f;
    for (int i = 0; i < kMaxPlayers; i++) {
        if (i == h || !players[i].alive) continue;
        if (firstAny < 0) firstAny = i;
        if (players[i].team == ht) {
            float d = DistSq2D(players[h].pos, players[i].pos);
            if (d < bestD) { bestD = d; bestMate = i; }
        }
    }
    spectateIdx = bestMate >= 0 ? bestMate : firstAny;
}

void Match::CycleSpectate() {
    int h = humanIndex;
    int ht = players[h].team;
    int order[kMaxPlayers]; int n = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < kMaxPlayers; i++) {
            if (i == h || !players[i].alive) continue;
            bool mate = players[i].team == ht;
            if ((pass == 0) == mate) order[n++] = i;
        }
    }
    if (n == 0) { spectateIdx = -1; return; }
    int cur = -1;
    for (int k = 0; k < n; k++) if (order[k] == spectateIdx) { cur = k; break; }
    spectateIdx = order[(cur + 1) % n];
}

float Match::SpatialVolume(Vector3 pos, float maxDist) const {
    if (headless) return 0.0f;
    Player* cam = const_cast<Match*>(this)->Spectated();
    Vector3 ear = cam ? EyePos(*cam) : V3(players[humanIndex].pos.x, 1.6f, players[humanIndex].pos.y);
    float d = Len3D(pos - ear);
    float v = Clamp01(1.0f - d / std::max(1.0f, maxDist));
    return v * v;
}

float Match::SpatialPan(Vector3 pos) const {
    Player* cam = const_cast<Match*>(this)->Spectated();
    if (!cam) return 0.0f;
    Vector3 ear = EyePos(*cam);
    Vector3 to = pos - ear;
    float d = std::max(0.5f, std::sqrt(to.x * to.x + to.z * to.z));
    Vector2 right = YawRight(cam->yaw);
    float pan = (to.x * right.x + to.z * right.y) / d;
    return Clampf(pan, -0.85f, 0.85f);
}

void Match::SfxOne(Sound& s, float volume) {
    if (headless) return;
    gAudio.PlayOne(s, Clampf(volume, 0.0f, 1.2f), 0.0f, 1.0f);
}

void Match::SfxSpatial(Sound& s, Vector3 pos, float baseVolume, float maxDist) {
    if (headless) return;
    float vol = baseVolume * SpatialVolume(pos, maxDist);
    if (vol < 0.015f) return;
    gAudio.PlayOne(s, Clampf(vol, 0.0f, 1.2f), SpatialPan(pos), 1.0f);
}

void Match::SfxShot(int weapon, Vector3 pos, float baseVolume, bool isHuman) {
    if (headless) return;
    if (isHuman) {
        gAudio.PlayShot(weapon, Clampf(baseVolume, 0.0f, 1.2f), 0.0f, 1.0f);
    } else {
        float vol = baseVolume * SpatialVolume(pos, 72.0f) * 1.45f;
        if (vol < 0.02f) return;
        gAudio.PlayShot(weapon, Clampf(vol, 0.0f, 1.1f), SpatialPan(pos), 1.0f);
    }
}

// ===========================================================================
// Bot AI — objectives, sensing, combat, movement
// ===========================================================================
void Match::AssignBotGoal(Player& p, float now) {
    if (!world || !map) return;
    BotBrain& b = p.bot;
    int mySite = teams[p.team].attackSite;
    bool setPath = false;
    BotGoal newGoal = b.goal;
    Vector2 newPos = b.goalPos;
    int newSite = b.goalSite;
    auto change = [&](BotGoal g, Vector2 pos, int site) {
        if (g != b.goal || site != b.goalSite || DistSq2D(pos, b.goalPos) > 1.2f) {
            newGoal = g; newPos = pos; newSite = site; setPath = true;
        }
    };
    auto aroundBomb = [&](int idx, float radius) -> Vector2 {
        static const float ox[5] = { 3.9f, -3.9f, 1.8f, -1.8f, 0.4f };
        static const float oz[5] = { 1.9f, 1.6f, -3.4f, -3.4f, 3.8f };
        float k = radius / 4.0f;
        Vector2 pt = V2(bomb.pos.x + ox[idx % 5] * k, bomb.pos.y + oz[idx % 5] * k);
        return world->NearestNavPoint(pt, 5.0f);
    };
    // Spots around a defended site's plant area, one per slot so several rotating
    // defenders don't stack on the same tile.
    auto defendSpot = [&](int targetSite, int slot, float scale = 1.0f) -> Vector2 {
        static const float ox[5] = { 1.9f, -1.9f, 2.7f, -2.7f, 0.0f };
        static const float oz[5] = { 1.9f, 1.6f, -0.3f, -0.5f, 3.2f };
        Vector2 base = world->NearestNavPoint(map->sites[targetSite].preferredPlant, 4.0f);
        Vector2 p2 = V2(base.x + ox[slot % 5] * scale, base.y + oz[slot % 5] * scale);
        return world->NearestNavPoint(p2, 4.5f);
    };

    if (IsAttacker(p)) {
        if (b.assignedSite < 0) b.assignedSite = mySite;
        if (b.isLurker && (bomb.planted || now >= b.lurkerGoAt)) {
            b.isLurker = false;
            b.assignedSite = mySite;
            b.holdSpot = world->RandomSitePoint(mySite, false);
        }
        if (bomb.planted) {
            int bs = world->SiteIndexAt(bomb.pos);
            if (bs < 0) bs = mySite;
            Vector2 hold = aroundBomb(p.slot + 2, 4.2f);
            change(BG_HOLD, hold, 20 + bs);
        } else if (bomb.dropped) {
            int nearest = -1; float bd = 1e9f;
            for (int i = 0; i < kMaxPlayers; i++) {
                const Player& q = players[i];
                if (!q.alive || q.team != p.team || !IsAttacker(q)) continue;
                float d = DistSq2D(q.pos, bomb.dropPos);
                if (d < bd) { bd = d; nearest = i; }
            }
            if (nearest == p.id) {
                change(BG_PICKUP_BOMB, bomb.dropPos, 120);
            } else {
                float sideSign = (p.slot % 2) ? 1.0f : -1.0f;
                Vector2 hold = world->NearestNavPoint(V2(bomb.dropPos.x + 2.2f * sideSign, bomb.dropPos.y + 2.4f), 5.0f);
                change(BG_ATTACK_SITE, hold, 100 + p.slot);
            }
        } else if (IsBombCarrier(p)) {
            int s = b.assignedSite >= 0 ? b.assignedSite : mySite;
            Vector2 plantPos = world->NearestNavPoint(map->sites[s].preferredPlant, 2.0f);
            if (world->IsInsideSite(s, p.pos) || Dist2D(p.pos, plantPos) < 2.2f) change(BG_PLANT, plantPos, s);
            else change(BG_ATTACK_SITE, plantPos, s);
        } else if (b.investigateUntil > now && (now - b.lastSeenEnemyTime) < 6.0f && !b.isLurker &&
                   Dist2D(p.pos, b.investigatePos) > 2.5f) {
            change(BG_INVESTIGATE, world->NearestNavPoint(b.investigatePos, 3.0f), 50);
        } else if (b.isLurker) {
            change(BG_LURK, b.holdSpot, 70 + b.assignedSite);
        } else {
            change(BG_ATTACK_SITE, b.holdSpot, 60 + b.assignedSite);
        }
    } else {
        if (bomb.planted) {
            int bs = world->SiteIndexAt(bomb.pos);
            if (bs < 0) bs = b.assignedSite >= 0 ? b.assignedSite : 0;
            if (b.defusing) {
                change(BG_DEFUSE, bomb.pos, 20 + bs);
            } else {
                int closer = 0;
                float myD = Dist2D(p.pos, bomb.pos);
                for (int i = 0; i < kMaxPlayers; i++) {
                    const Player& q = players[i];
                    if (!q.alive || i == p.id || q.team != p.team || IsAttacker(q)) continue;
                    float d = Dist2D(q.pos, bomb.pos);
                    if (d < myD - 0.05f || (std::fabs(d - myD) <= 0.05f && i < p.id)) closer++;
                }
                if (closer == 0) change(BG_DEFUSE, bomb.pos, 20 + bs);
                else {
                    Vector2 hold = aroundBomb(p.slot + 1, 4.6f);
                    change(BG_RETAKE, hold, 30 + bs);
                }
            }
        } else if (b.investigateUntil > now && (now - b.lastSeenEnemyTime) < 6.0f &&
                   Dist2D(p.pos, b.investigatePos) > 2.0f &&
                   // Defenders never abandon their post to chase before the bomb is down:
                   // anchors only check a contact that is actually on their own site, and the
                   // rotator only looks into something right next to his mid hold.
                   ((!b.isRotator && world->IsInsideSite(b.assignedSite, b.investigatePos) && world->IsInsideSite(b.assignedSite, p.pos)) ||
                    (b.isRotator && Dist2D(world->NearestNavPoint(b.investigatePos, 4.0f), world->NearestNavPoint(map->rotatorHold, 5.0f)) < 9.5f))) {
            change(BG_INVESTIGATE, world->NearestNavPoint(b.investigatePos, 3.0f), 50 + p.slot);
        } else if (b.isRotator) {
            int noisy = -1; float bestT = -1.0f;
            for (int s = 0; s < 2; s++) {
                float t = teams[p.team].siteNoiseAt[s];
                if (now - t < 5.0f && t > 0.0f && t > bestT) { bestT = t; noisy = s; }
            }
            if (noisy >= 0) {
                Vector2 hold;
                if (b.goal == BG_ROTATE && b.goalSite == 30 + noisy) hold = b.goalPos;
                else hold = defendSpot(noisy, p.slot);
                change(BG_ROTATE, hold, 30 + noisy);
            } else {
                if (b.goal != BG_HOLD || b.goalSite != 3) b.holdSpot = world->NearestNavPoint(map->rotatorHold, 5.0f);
                change(BG_HOLD, b.holdSpot, 3);
            }
        } else {
            int s = b.assignedSite >= 0 ? b.assignedSite : 0;
            int other = 1 - s;
            float hotAt = teams[p.team].siteNoiseAt[other];
            int hotCnt = teams[p.team].siteNoiseCount[other];
            bool otherHot = hotAt > 0.0f && (now - hotAt) < 3.5f;
            // The higher-slot defender of the pair leaves first; the anchor follows once
            // the fight is confirmed (second noise event) or when the site is lost.
            int mateSlot = (s == 0) ? 1 : 3;
            int matesAlive = 0;
            for (int i = 0; i < kMaxPlayers; i++) {
                const Player& q = players[i];
                if (q.alive && q.id != p.id && q.team == p.team && !IsAttacker(q) && q.bot.assignedSite == s && !q.bot.isRotator) matesAlive++;
            }
            bool go = otherHot && (p.slot == mateSlot || hotCnt >= 2 || matesAlive == 0);
            if (go) {
                Vector2 hold;
                if (b.goal == BG_ROTATE && b.goalSite == 30 + other) hold = b.goalPos;
                else hold = defendSpot(other, p.slot, 0.92f);
                change(BG_ROTATE, hold, 30 + other);
            } else {
                change(BG_HOLD, b.holdSpot, 40 + s);
            }
        }
    }

    b.goal = newGoal;
    if (setPath) {
        b.goalPos = newPos;
        b.goalSite = newSite;
        Vector2 look = V2(map->w * 0.5f, map->h * 0.5f);
        if (bomb.planted) {
            if (IsAttacker(p)) look = V2(map->w * 0.5f, map->h * 0.5f);
            else if (Dist2D(p.pos, bomb.pos) > 2.5f) look = bomb.pos;
        } else if (!IsAttacker(p) && b.goal != BG_INVESTIGATE && b.goal != BG_PICKUP_BOMB) {
            int s = b.assignedSite >= 0 ? b.assignedSite : 0;
            int pairIdx = (p.slot == 0 || p.slot == 2) ? 0 : 1;
            look = map->defenderLooks[s][pairIdx];
            if (newGoal == BG_ROTATE && newSite >= 30 && newSite <= 31) {
                int rs = newSite - 30;
                look = map->defenderLooks[rs][pairIdx];
            } else if (b.isRotator) look = map->rotatorLook;
        } else if (IsAttacker(p) && b.assignedSite >= 0 && !b.isLurker) {
            look = map->sites[b.assignedSite].center;
        }
        b.holdYaw = YawFromTo(b.goalPos, look);
        ComputeBotPath(p, b.goalPos);
    }
}

void Match::ComputeBotPath(Player& p, Vector2 goal) {
    BotBrain& b = p.bot;
    b.path.clear();
    b.pathIdx = 0;
    b.repathAt = matchTime + RandRange(1.1f, 1.9f);
    if (!world->FindPath(p.pos, goal, b.path)) {
        b.path.clear();
        b.repathAt = matchTime + 0.7f;
        return;
    }
    while (b.pathIdx + 1 < (int)b.path.size() && Dist2D(p.pos, b.path[b.pathIdx]) < 0.7f) b.pathIdx++;
}

void Match::UpdateBotSense(Player& p, float now) {
    BotBrain& b = p.bot;
    if (now < b.blindUntil) { b.hadVisible = false; b.target = -1; return; }
    static const float headProb[4] = { 0.05f, 0.12f, 0.24f, 0.40f };
    static const float react[4] = { 0.46f, 0.32f, 0.20f, 0.12f };
    int diff = difficulty;
    Vector3 eye = EyePos(p);
    Vector3 fwd = DirFromYawPitch(p.yaw, p.pitch);
    int best = -1; float bestScore = 1e9f; float bestDist = 0.0f;

    for (int i = 0; i < kMaxPlayers; i++) {
        const Player& q = players[i];
        if (!q.alive || q.team == p.team) continue;
        Vector3 tc = ChestPos(q), th = HeadPos(q);
        Vector3 to = tc - eye;
        float dist = Len3D(to);
        if (dist > 78.0f) continue;
        float dot = Dot3(Norm3D(to), fwd);
        float fovMin = (i == b.target) ? -0.10f : 0.15f;
        if (dist > 3.4f && dot < fovMin) continue;
        bool seeChest = !world->LineBlocked(eye, tc) && !SmokeBlocks(eye, tc);
        bool seeHead = !world->LineBlocked(eye, th) && !SmokeBlocks(eye, th);
        if (!seeChest && !seeHead) continue;
        float score = dist;
        if (i == b.target) score -= 3.5f;
        if (i == p.lastHurtBy && now - p.lastHurtTime < 3.0f) score -= 6.5f;
        if (q.crouching) score += 1.5f;
        if (score < bestScore) { bestScore = score; best = i; bestDist = dist; }
    }

    if (best >= 0) {
        const Player& q = players[best];
        bool fresh = (best != b.target) || !b.hadVisible || (now - b.targetSeenAt > 0.75f);
        if (fresh) {
            float reactTime = react[diff] + RandRange(0.0f, 0.09f);
            if (bestDist < 7.0f) reactTime *= 0.62f;
            b.reactAt = now + reactTime;
            b.aimHead = (bestDist < 40.0f) && (Rand01() < headProb[diff] * (bestDist < 15.0f ? 0.55f : 1.0f));
            b.errResampleAt = 0.0f;
            b.burstLeft = 0;
            b.burstCooldown = 0.0f;
            if (best != b.target) b.targetFirstSeen = now;
        }
        b.target = best;
        b.hadVisible = true;
        b.targetSeenAt = now;
        b.lastSeenEnemyTime = now;
        b.lastSeenEnemyPos = q.pos;
    } else {
        if (b.target >= 0 && b.hadVisible && (now - b.lastSeenEnemyTime) < 5.0f && !p.planting && !p.defusing) {
            b.investigateUntil = now + 4.0f;
            b.investigatePos = b.lastSeenEnemyPos;
            b.objThinkAt = std::min(b.objThinkAt, now + 0.25f);
        }
        b.hadVisible = false;
        b.target = -1;
    }
}

void Match::MoveBotToward(Player& p, Vector2 dir, float speed, float dt) {
    float l = Len2(dir);
    if (l < 0.001f) {
        UpdateMovement(p, V2(0, 0), 0.0f, false, false, false, dt);
        return;
    }
    dir = dir / l;
    UpdateMovement(p, dir, speed, false, false, false, dt);
}

void Match::UpdateBots(float dt) {
    if (phase != PHASE_LIVE && phase != PHASE_PLANTED) return;
    for (int i = 0; i < kMaxPlayers; i++) {
        Player& p = players[i];
        if (!p.alive) continue;
        if (!IsAutoControlled(*this, p)) continue;
        UpdateBotBrain(p, dt);
        if (phase != PHASE_LIVE && phase != PHASE_PLANTED) return;
    }
}

void Match::NotifyNoise(Vector3 pos, float radius, int sourceTeam) {
    if (phase != PHASE_LIVE && phase != PHASE_PLANTED) return;
    float now = matchTime;
    Vector2 p2 = V2(pos.x, pos.z);
    int defTeam = DefendTeam();
    if (sourceTeam == AttackTeam() && map) {
        for (int s = 0; s < 2; s++) {
            const SiteDef& sd = map->sites[s];
            if (p2.x >= sd.x0 - 3.5f && p2.x <= sd.x1 + 3.5f && p2.y >= sd.z0 - 3.5f && p2.y <= sd.z1 + 3.5f) {
                teams[defTeam].siteNoiseAt[s] = now;
                teams[defTeam].siteNoiseCount[s]++;
            }
        }
    }
    for (int i = 0; i < kMaxPlayers; i++) {
        Player& q = players[i];
        if (!q.alive || q.team == sourceTeam) continue;
        if (!IsAutoControlled(*this, q)) continue;
        if (q.planting || q.defusing) continue;
        float d = Dist2D(q.pos, p2);
        if (d > radius) continue;
        BotBrain& b = q.bot;
        if (!b.hadVisible && now >= b.investigateUntil - 0.5f) {
            b.investigateUntil = now + RandRange(3.2f, 4.6f);
            Vector2 jitter = V2(RandRange(-1.2f, 1.2f), RandRange(-1.2f, 1.2f));
            b.investigatePos = world->NearestNavPoint(p2 + jitter, 3.0f);
            b.objThinkAt = std::min(b.objThinkAt, now + RandRange(0.18f, 0.36f));
        }
    }
}

void Match::UpdateBotCombat(Player& p, float dt, float now, bool allowStrafe) {
    BotBrain& b = p.bot;
    int diff = difficulty;
    static const float aimErr[4] = { 3.2f, 2.15f, 1.35f, 0.82f };
    static const float turnSpd[4] = { 165.0f, 225.0f, 310.0f, 420.0f };
    static const float basePause[4] = { 0.42f, 0.32f, 0.24f, 0.17f };
    bool sees = b.target >= 0 && b.target < kMaxPlayers && players[b.target].alive && b.hadVisible &&
                (now - b.targetSeenAt) < 0.28f && now >= b.blindUntil;

    if (p.planting || p.defusing) {
        if (sees) {
            const Player& q = players[b.target];
            Vector3 pt = b.aimHead ? HeadPos(q) : ChestPos(q);
            float ty, tp; YawPitchFromDir(pt - EyePos(p), ty, tp);
            p.yaw = MoveTowardAngle(p.yaw, ty, 190.0f * dt);
            p.pitch = MoveTowardAngle(p.pitch, tp, 130.0f * dt);
        }
        UpdateMovement(p, V2(0, 0), 0.0f, false, false, false, dt);
        return;
    }

    if (sees) {
        Player& q = players[b.target];
        Vector3 eye = EyePos(p);
        Vector3 aimPt = b.aimHead ? HeadPos(q) : ChestPos(q);
        Vector3 to = aimPt - eye;
        float dist = Len3D(to);
        float ty, tp; YawPitchFromDir(to, ty, tp);

        if (now >= b.errResampleAt) {
            float speedFactor = 1.0f + 0.35f * Clamp01(Len2(q.vel) / 5.0f) + (q.onGround ? 0.0f : 0.35f);
            b.errYaw = Clampf(RandGauss(), -2.3f, 2.3f) * aimErr[diff] * speedFactor;
            b.errPitch = Clampf(RandGauss(), -2.3f, 2.3f) * aimErr[diff] * 0.62f * speedFactor;
            b.errResampleAt = now + RandRange(0.55f, 0.95f) * (diff == 0 ? 0.85f : 1.0f);
        }
        float wantYaw = ty + b.errYaw;
        float wantPitch = Clampf(tp + b.errPitch, -82.0f, 82.0f);
        float turn = turnSpd[diff];
        p.yaw = MoveTowardAngle(p.yaw, wantYaw, turn * dt);
        p.pitch = MoveTowardAngle(p.pitch, wantPitch, turn * 0.78f * dt);
        float aimRemain = std::fabs(WrapAngle(wantYaw - p.yaw)) + std::fabs(wantPitch - p.pitch);

        // Pick the best usable firearm.
        int want = WPN_KNIFE;
        bool primOk = p.load.primary != WPN_NONE && (p.magPrimary + p.resPrimary) > 0;
        bool secOk = p.load.secondary != WPN_NONE && (p.magSecondary + p.resSecondary) > 0;
        if (primOk) want = p.load.primary; else if (secOk) want = p.load.secondary;
        bool curUsable = IsGun(p.curWeapon) && (CurMag(p) + CurReserve(p)) > 0;
        if (p.curWeapon != want && (!curUsable || IsGrenade(p.curWeapon))) {
            SwitchWeapon(p, want, false);
        }
        int w = p.curWeapon;
        if (w == WPN_KNIFE) {
            // Knife rush is driven by the caller's path follower (see UpdateBotBrain).
            if (dist < 2.0f && now >= b.reactAt && now >= p.equipEnd && p.nextFire <= now)
                FireWeapon(p, DirFromYawPitch(p.yaw, p.pitch), false);
            return;
        }
        if (!IsGun(w)) return;
        const WeaponDef& d = kWeapons[w];

        if (!p.reloading && CurMag(p) <= 0) {
            if (CurReserve(p) > 0) {
                StartReload(p);
            } else {
                int alt = (w == p.load.primary) ? p.load.secondary : p.load.primary;
                if (alt != WPN_NONE && alt != w) SwitchWeapon(p, alt, false);
            }
        }
        if (w == WPN_SNIPER) p.scoped = true;

        float tol = 1.6f + std::atan2(0.30f, std::max(1.0f, dist)) * kRad2Deg;
        bool steady = (d.cls != WCLS_SNIPER) || Len2(p.vel) < 1.15f;
        bool ready = !p.reloading && now >= p.equipEnd && now >= b.reactAt && p.nextFire <= now && aimRemain <= tol && steady;
        if (ready && CurMag(p) > 0) {
            if (d.automatic) {
                if (b.burstLeft <= 0 && now >= b.burstCooldown) {
                    int base = dist < 9.0f ? 4 : (dist < 22.0f ? 3 : 2);
                    b.burstLeft = std::min(8, base + (diff >= 2 ? 1 : 0) + RandInt(2));
                    b.errResampleAt = 0.0f;
                }
                if (b.burstLeft > 0) {
                    FireWeapon(p, DirFromYawPitch(p.yaw, p.pitch), false);
                    b.burstLeft--;
                    if (b.burstLeft <= 0) {
                        float pause = basePause[diff] * (dist < 10.0f ? 0.9f : 1.35f) * RandRange(0.85f, 1.2f);
                        b.burstCooldown = now + pause;
                        b.errResampleAt = std::min(b.errResampleAt, now + pause * 0.5f);
                    }
                }
            } else {
                FireWeapon(p, DirFromYawPitch(p.yaw, p.pitch), false);
            }
        }

        if (!allowStrafe) return; // caller keeps advancing along the objective path while firing
        // Combat strafing.
        bool canStrafe = d.cls != WCLS_SNIPER && d.cls != WCLS_SHOTGUN && (diff >= 1 || d.cls == WCLS_PISTOL);
        if (canStrafe) {
            Vector2 right = YawRight(p.yaw);
            Vector2 probe = p.pos + right * (b.strafeDir * 1.1f);
            if (now >= b.strafeUntil || !world->PathClear(p.pos, probe, 0.40f)) {
                b.strafeDir = -b.strafeDir;
                b.strafeUntil = now + RandRange(0.34f, 0.78f);
            }
            UpdateMovement(p, right * b.strafeDir, 2.85f, false, false, false, dt);
        } else {
            UpdateMovement(p, V2(0, 0), 0.0f, false, false, false, dt);
        }
        return;
    }

    // ---------- No visible target ----------
    b.burstLeft = 0;
    p.scoped = false;
    if ((now - b.targetSeenAt) < 1.2f && (now - b.lastSeenEnemyTime) < 6.0f && now - b.targetSeenAt >= 0.0f) {
        Vector3 lp = V3(b.lastSeenEnemyPos.x, 1.25f, b.lastSeenEnemyPos.y);
        float ty, tp; YawPitchFromDir(lp - EyePos(p), ty, tp);
        p.yaw = MoveTowardAngle(p.yaw, ty, 240.0f * dt);
        p.pitch = MoveTowardAngle(p.pitch, tp, 150.0f * dt);
    }
    int bestGun = p.load.primary != WPN_NONE ? p.load.primary : (p.load.secondary != WPN_NONE ? p.load.secondary : WPN_KNIFE);
    if (IsGrenade(p.curWeapon) && now - p.lastThrowTime > 1.0f) {
        SwitchWeapon(p, bestGun, false);
    } else if (p.curWeapon == WPN_KNIFE && now - p.lastThrowTime > 1.0f && now - p.lastShotTime > 0.8f) {
        if (p.load.primary != WPN_NONE || p.load.secondary != WPN_NONE) SwitchWeapon(p, bestGun, false);
    }
    if (IsGun(p.curWeapon) && !p.reloading && p.equipEnd <= now) {
        if (CurMag(p) == 0) {
            if (CurReserve(p) > 0) StartReload(p);
            else if (p.curWeapon == p.load.primary && p.load.secondary != WPN_NONE) SwitchWeapon(p, p.load.secondary, false);
        } else {
            const WeaponDef& d = kWeapons[p.curWeapon];
            float frac = (float)CurMag(p) / (float)std::max(1, d.magSize);
            if (frac < 0.42f && CurReserve(p) > 0 && now - p.lastShotTime > 1.6f && Rand01() < dt * 1.25f) StartReload(p);
        }
    }

    // Utility grenades: retake smokes/flashes, execute flashes/smokes on site.
    if (now >= b.nextNadeAt && !p.planting && !p.defusing && p.equipEnd <= now) {
        int pick = -1; Vector3 targetPoint{ 0, 0, 0 }; bool hasTarget = false;
        if (bomb.planted && !IsAttacker(p)) {
            float db = Dist2D(p.pos, bomb.pos);
            if (db > 6.5f && db < 27.0f) {
                if (p.load.smoke > 0) { pick = 2; targetPoint = V3(bomb.pos.x, 0.15f, bomb.pos.y); hasTarget = true; }
                else if (p.load.flash > 0) { pick = 1; targetPoint = V3(bomb.pos.x, 1.2f, bomb.pos.y); hasTarget = true; }
                else if (p.load.he > 0) { pick = 0; targetPoint = V3(bomb.pos.x, 0.25f, bomb.pos.y); hasTarget = true; }
            }
        } else if (!bomb.planted && phase == PHASE_LIVE && IsAttacker(p)) {
            int site = teams[p.team].attackSite;
            if (site >= 0 && b.assignedSite == site && !b.isLurker) {
                Vector2 sc = map->sites[site].center;
                float ds = Dist2D(p.pos, sc);
                if (ds > 7.5f && ds < 20.0f && !world->InAnySite(p.pos)) {
                    if (p.load.flash > 0) { pick = 1; targetPoint = V3(sc.x, 1.25f, sc.y); hasTarget = true; }
                    else if (p.load.smoke > 0) { pick = 2; targetPoint = V3(sc.x, 0.15f, sc.y); hasTarget = true; }
                    else if (p.load.he > 0) { pick = 0; targetPoint = V3(sc.x, 0.25f, sc.y); hasTarget = true; }
                }
            }
        }
        if (hasTarget && pick >= 0) {
            Vector3 start = EyePos(p) + V3(0, 0.25f, 0);
            Vector3 flat = V3(targetPoint.x - start.x, 0.0f, targetPoint.z - start.z);
            float d = Len2(V2(flat.x, flat.z));
            float dy = targetPoint.y - start.y;
            const float V = 15.5f, G = 12.0f;
            float disc = V * V * V * V - G * (G * d * d + 2.0f * dy * V * V);
            if (disc >= 0.0f && d > 1.0f) {
                float ang = std::atan((V * V - std::sqrt(disc)) / (G * d));
                Vector2 fh = Norm2D(V2(flat.x, flat.z));
                Vector3 vel = V3(fh.x * V * std::cos(ang), V * std::sin(ang), fh.y * V * std::cos(ang));
                p.grenadeSel = pick;
                ThrowGrenade(p, vel);
                b.nextNadeAt = now + RandRange(9.0f, 16.0f);
                return;
            } else {
                b.nextNadeAt = now + 1.2f;
            }
        } else {
            b.nextNadeAt = now + 0.8f;
        }
    }
}

void Match::UpdateBotBrain(Player& p, float dt) {
    if (phase != PHASE_LIVE && phase != PHASE_PLANTED) return;
    BotBrain& b = p.bot;
    float now = matchTime;

    if (now >= b.objThinkAt) {
        b.objThinkAt = now + RandRange(0.34f, 0.6f);
        AssignBotGoal(p, now);
    }
    if (now >= b.nextSenseAt) {
        b.nextSenseAt = now + RandRange(0.075f, 0.11f);
        UpdateBotSense(p, now);
    }

    if (now < b.blindUntil) {
        if (p.planting) CancelPlant(p);
        if (p.defusing) CancelDefuse(p);
        b.hadVisible = false; b.target = -1;
        UpdateMovement(p, V2(0, 0), 0.0f, false, false, false, dt);
        return;
    }

    bool sees = b.target >= 0 && b.target < kMaxPlayers && players[b.target].alive && b.hadVisible &&
                (now - b.targetSeenAt) < 0.28f;
    float targetDist = sees ? Dist2D(p.pos, players[b.target].pos) : 1e9f;

    // --- Objective action: planting ---
    if (b.goal == BG_PLANT && IsBombCarrier(p) && phase == PHASE_LIVE && !bomb.planted) {
        if (world->InAnySite(p.pos)) {
            if (sees && targetDist < 6.0f && (now - p.lastHurtTime) < 0.65f) {
                CancelPlant(p);
            } else {
                TryPlantStart(p, dt);
                if (phase != PHASE_LIVE) return;
                UpdateBotCombat(p, dt, now, false);
                return;
            }
        } else if (p.planting) CancelPlant(p);
    } else if (p.planting) CancelPlant(p);

    // --- Objective action: defusing ---
    if (b.goal == BG_DEFUSE && !IsAttacker(p) && phase == PHASE_PLANTED && bomb.planted) {
        if (Dist2D(p.pos, bomb.pos) < 1.55f) {
            if (sees && targetDist < 4.2f && (now - p.lastHurtTime) < 0.65f) {
                CancelDefuse(p);
            } else {
                TryDefuse(p, dt);
                if (phase != PHASE_PLANTED) return;
                UpdateBotCombat(p, dt, now, false);
                return;
            }
        } else if (p.defusing) CancelDefuse(p);
    } else if (p.defusing) CancelDefuse(p);

    // --- Objective action: pickup ---
    if (b.goal == BG_PICKUP_BOMB && bomb.dropped && !bomb.planted) {
        if (Dist2D(p.pos, bomb.dropPos) < 1.3f) {
            PickupBomb(p);
            b.objThinkAt = 0.0f;
            UpdateMovement(p, V2(0, 0), 0.0f, false, false, false, dt);
            return;
        }
    }

    // --- Combat: aim & fire. Close-range gunfights strafe; long-range fights and
    //     knife-only rushes keep moving along the path below while still firing. ---
    bool hasUsableGun = (p.load.primary != WPN_NONE && (p.magPrimary + p.resPrimary) > 0) ||
                        (p.load.secondary != WPN_NONE && (p.magSecondary + p.resSecondary) > 0);
    bool chase = sees && !hasUsableGun;
    bool strafe = sees && hasUsableGun && targetDist < 13.5f;
    UpdateBotCombat(p, dt, now, strafe);
    if (phase != PHASE_LIVE && phase != PHASE_PLANTED) return;
    if (sees && strafe) return;

    // --- Stuck nudge escape ---
    if (b.nudgeUntil > now) {
        MoveBotToward(p, b.nudgeDir, 3.2f, dt);
        return;
    }

    // --- Path following ---
    Vector2 navGoal = b.goalPos;
    if (chase && b.target >= 0 && b.target < kMaxPlayers && players[b.target].alive) {
        navGoal = players[b.target].pos;
        if (now >= b.repathAt) ComputeBotPath(p, navGoal);
    }
    float distGoal = chase ? 1e9f : Dist2D(p.pos, navGoal);
    while (b.pathIdx < (int)b.path.size() && Dist2D(p.pos, b.path[b.pathIdx]) < 0.52f) b.pathIdx++;
    Vector2 moveDir = V2(0, 0);
    if (distGoal > 0.85f) {
        if (b.pathIdx < (int)b.path.size()) {
            Vector2 to = b.path[b.pathIdx] - p.pos;
            float d = Len2(to);
            if (d > 0.05f) moveDir = to / d;
        } else if (world->PathClear(p.pos, navGoal, 0.36f) && world->NavLineClear(p.pos, navGoal)) {
            moveDir = Norm2D(navGoal - p.pos);
        }
        if (Len2(moveDir) < 0.01f && now >= b.repathAt) ComputeBotPath(p, navGoal);
    }

    if (Len2(moveDir) > 0.01f) {
        Vector2 sep = V2(0, 0);
        for (int i = 0; i < kMaxPlayers; i++) {
            if (i == p.id || !players[i].alive) continue;
            Vector2 d = p.pos - players[i].pos;
            float dl = Len2(d);
            if (dl < 1.05f && dl > 0.001f) sep = sep + d * ((1.05f - dl) / 1.05f);
        }
        moveDir = Norm2D(moveDir + sep * 0.55f);
        if (!sees) {
            // Not aiming at an enemy: face where we are going (or keep watching the last contact).
            float desiredYaw = YawFromDir(moveDir);
            if ((now - b.targetSeenAt) < 1.3f && (now - b.lastSeenEnemyTime) < 5.0f) {
                desiredYaw = YawFromDir(Norm2D(b.lastSeenEnemyPos - p.pos));
            }
            p.yaw = MoveTowardAngle(p.yaw, desiredYaw, 310.0f * dt);
            p.pitch = MoveTowardAngle(p.pitch, 0.0f, 140.0f * dt);
            p.scoped = false;
        }
        float speed = 4.9f;
        if (b.goal == BG_LURK) speed = 3.9f;
        else if (b.goal == BG_DEFUSE || b.goal == BG_PICKUP_BOMB || b.goal == BG_INVESTIGATE) speed = 5.1f;
        else if (b.goal == BG_ROTATE || b.goal == BG_RETAKE) speed = 5.05f;
        if (sees) speed *= chase ? 1.0f : 0.84f; // steady while firing on the move
        MoveBotToward(p, moveDir, speed, dt);

        if (now >= b.stuckCheckAt) {
            float moved = Dist2D(p.pos, b.stuckAnchor);
            if (b.stuckCheckAt > 0.0f && moved < 0.26f) b.stuckTimer += 0.55f;
            else b.stuckTimer = 0.0f;
            b.stuckAnchor = p.pos;
            b.stuckCheckAt = now + 0.55f;
            if (b.stuckTimer >= 1.1f) {
                float sgn = RandSign();
                Vector2 right = YawRight(YawFromDir(moveDir));
                b.nudgeDir = Norm2D(right * sgn - moveDir * 0.2f);
                b.nudgeUntil = now + 0.42f;
                b.stuckTimer = 0.0f;
                b.repathAt = 0.0f;
                ComputeBotPath(p, navGoal);
                b.pathIdx = 0;
            }
        }
    } else {
        // At goal: hold the angle and scan slowly.
        float desiredYaw = b.holdYaw + std::sin(now * 0.72f + p.id * 1.9f) * 26.0f;
        float desiredPitch = 0.0f;
        if ((now - b.targetSeenAt) < 1.3f && (now - b.lastSeenEnemyTime) < 5.0f && now - b.targetSeenAt >= 0.0f) {
            Vector3 to = V3(b.lastSeenEnemyPos.x, 1.25f, b.lastSeenEnemyPos.y) - EyePos(p);
            float ty, tp; YawPitchFromDir(to, ty, tp);
            desiredYaw = ty; desiredPitch = tp;
        }
        p.yaw = MoveTowardAngle(p.yaw, desiredYaw, 190.0f * dt);
        p.pitch = MoveTowardAngle(p.pitch, desiredPitch, 140.0f * dt);
        UpdateMovement(p, V2(0, 0), 0.0f, false, false, false, dt);
        if (distGoal > 0.85f && now >= b.repathAt) ComputeBotPath(p, b.goalPos);
    }
}

} // namespace bp
