#pragma once
#include "core.hpp"
#include "world.hpp"
#include <deque>
#include <string>

namespace bp {

enum RoundPhase { PHASE_FREEZE = 0, PHASE_LIVE, PHASE_PLANTED, PHASE_ROUND_END, PHASE_HALFTIME, PHASE_MATCH_END };
enum RoundEndReason { RER_NONE = 0, RER_ATTACK_ELIM, RER_DEFEND_ELIM, RER_TIME, RER_BOMB_EXPLODED, RER_BOMB_DEFUSED };
enum BotGoal { BG_NONE = 0, BG_ATTACK_SITE, BG_HOLD, BG_PLANT, BG_PICKUP_BOMB, BG_RETAKE, BG_DEFUSE, BG_INVESTIGATE, BG_LURK, BG_ROTATE };
enum BuyItem {
    BI_MAGNUM = 0, BI_SMG, BI_RIFLE, BI_SHOTGUN, BI_SNIPER,
    BI_ARMOR, BI_KIT, BI_HE, BI_FLASH, BI_SMOKE, BI_COUNT
};

struct BuyOption {
    std::string name;
    std::string sub;
    int price = 0;
    bool owned = false;
    bool allowed = true;
};

struct Loadout {
    int primary = WPN_NONE;
    int secondary = WPN_P9;
    float armor = 0.0f;
    bool helmet = false;
    bool kit = false;
    int he = 0, flash = 0, smoke = 0;
    bool bomb = false;
};

struct BotBrain {
    BotGoal goal = BG_NONE;
    Vector2 goalPos{ 0, 0 };
    int goalSite = -1;
    std::vector<Vector2> path;
    int pathIdx = 0;
    float repathAt = 0.0f;
    float objThinkAt = 0.0f;

    int target = -1;
    bool hadVisible = false;
    float targetSeenAt = -100.0f;
    float targetFirstSeen = -100.0f;
    float reactAt = 0.0f;
    float aimYaw = 0.0f, aimPitch = 0.0f;
    float errYaw = 0.0f, errPitch = 0.0f;
    float noiseUntil = 0.0f;
    bool aimHead = false;
    float burstCooldown = 0.0f;
    int burstLeft = 4;
    float strafeDir = 1.0f;
    float strafeUntil = 0.0f;

    float stuckTimer = 0.0f;
    Vector2 stuckAnchor{ 0, 0 };
    float nudgeUntil = 0.0f;
    Vector2 nudgeDir{ 0, 0 };

    int assignedSite = -1;
    bool isRotator = false;
    bool isLurker = false;
    float lurkerGoAt = 0.0f;
    float actionProgress = 0.0f;
    bool planting = false, defusing = false;
    float lastSeenEnemyTime = -100.0f;
    Vector2 lastSeenEnemyPos{ 0, 0 };
    float investigateUntil = 0.0f;
    Vector2 investigatePos{ 0, 0 };
    float blindUntil = 0.0f;
    float nextHoldShift = 0.0f;
    Vector2 holdSpot{ 0, 0 };
    float lastThink = 0.0f;
    float fireStagger = 0.0f;
    float holdYaw = 0.0f;
    float nextNadeAt = 0.0f;
    float nextSenseAt = 0.0f;
    float errResampleAt = 0.0f;
    float stuckCheckAt = 0.0f;
};

struct Player {
    int id = 0;
    int team = 0;
    int slot = 0;
    bool isHuman = false;
    std::string name;

    Vector2 pos{ 0, 0 };
    Vector2 vel{ 0, 0 };
    float height = 0.0f;
    float vy = 0.0f;
    bool onGround = true;
    bool crouching = false;
    float yaw = 0.0f, pitch = 0.0f;
    float stepAccum = 0.0f;
    bool planting = false;
    float plantProgress = 0.0f;
    bool defusing = false;
    float defuseProgress = 0.0f;
    float lastThrowTime = -10.0f;

    bool alive = false;
    float health = 100.0f;
    Loadout load;
    int money = 800;

    int magPrimary = 0, resPrimary = 0;
    int magSecondary = 12, resSecondary = 36;
    int curWeapon = WPN_P9;
    int prevWeapon = WPN_P9;
    int grenadeSel = 0; // 0 HE, 1 flash, 2 smoke
    float nextFire = 0.0f;
    bool reloading = false;
    float reloadEnd = 0.0f;
    float equipEnd = 0.0f;
    float spreadBloom = 0.0f;
    float lastShotTime = -10.0f;
    float recoilDebtPitch = 0.0f, recoilDebtYaw = 0.0f;
    int recoilIndex = 0;
    bool scoped = false;
    float throwCooldown = 0.0f;
    float flash = 0.0f;

    // per-match stats
    int kills = 0, deaths = 0, assists = 0, headshots = 0;
    int shotsFired = 0, shotsHit = 0;
    float damageDealt = 0.0f;
    int roundKills = 0;

    int lastHurtBy = -1;
    float lastHurtTime = -100.0f;

    BotBrain bot;
};

struct Tracer {
    Vector3 a{ 0, 0, 0 }, b{ 0, 0, 0 };
    float expire = 0.0f;
    Color color{ 255, 230, 160, 255 };
};

struct Particle {
    Vector3 pos{ 0, 0, 0 }, vel{ 0, 0, 0 };
    float life = 0.0f, maxLife = 0.5f;
    float size = 0.05f;
    Color color{ 255, 255, 255, 255 };
    float gravity = 9.0f;
    int kind = 0; // 0 spark, 1 blood, 2 smoke, 3 debris, 4 explosion
};

struct Decal {
    Vector3 pos{ 0, 0, 0 };
    Vector3 normal{ 0, 1, 0 };
    float expire = 0.0f;
};

struct SmokeCloud {
    Vector3 pos{ 0, 0, 0 };
    float radius = 0.0f;
    float maxRadius = 4.2f;
    float age = 0.0f;
    float timeLeft = 15.0f;
};

struct Grenade {
    Vector3 pos{ 0, 0, 0 }, vel{ 0, 0, 0 };
    int weapon = WPN_HE;
    float fuse = 2.0f;
    int owner = -1;
    bool active = false;
    float spin = 0.0f;
};

struct Corpse {
    Vector2 pos{ 0, 0 };
    float yaw = 0.0f;
    int side = SIDE_ATTACK;
    float bornAt = 0.0f;
    float fallSign = 1.0f;
    int weapon = WPN_P9;
    bool crouched = false;
};

struct DamageIndicator {
    float relAngle = 0.0f; // degrees relative to view yaw, 0 = front
    float time = 0.0f;
    float strength = 1.0f;
};

struct KillEntry {
    std::string killer;
    std::string victim;
    int killerTeam = 0;
    int weapon = WPN_P9;
    bool headshot = false;
    bool involvesHuman = false;
    float bornAt = 0.0f;
};

struct BombState {
    bool planted = false;
    Vector2 pos{ 0, 0 };
    float timer = 0.0f;
    float total = 40.0f;
    int carrier = -1;
    bool dropped = false;
    Vector2 dropPos{ 0, 0 };
    int defuserId = -1;
    float defuseProgress = 0.0f;
    int planter = -1;
    float nextBeep = 0.0f;
    float plantTime = 0.0f;
};

struct PlayerInput {
    float moveForward = 0.0f, moveRight = 0.0f;
    float lookDx = 0.0f, lookDy = 0.0f;
    bool jump = false, crouch = false, walk = false;
    bool fireHeld = false, firePressed = false;
    bool altHeld = false;
    bool reload = false;
    bool useHeld = false;
    int selectSlot = -1; // 1 primary, 2 secondary, 3 knife, 4 cycle grenade
    float wheel = 0.0f;
};

struct TeamState {
    int side = SIDE_ATTACK;
    int score = 0;
    int lossStreak = 0;
    int attackSite = 0;
    int lastAttackSite = -1;
    float siteNoiseAt[2] = { -100.0f, -100.0f };
    int siteNoiseCount[2] = { 0, 0 };
};

class Match {
public:
    World* world = nullptr;
    int mapIndex = 0;
    const MapDef* map = nullptr;

    int mode = 0;        // 0 quick (MR6), 1 competitive (MR12)
    int halfRounds = 6;
    int winRounds = 7;
    int maxRounds = 12;
    int difficulty = 1;  // 0..3
    int humanIndex = 0;
    bool humanControlled = true;
    bool autopilot = false;
    bool headless = false;

    Player players[kMaxPlayers];
    TeamState teams[2];
    int side[2] = { SIDE_ATTACK, SIDE_DEFEND };

    RoundPhase phase = PHASE_FREEZE;
    float matchTime = 0.0f;
    float phaseTime = 0.0f; // counts down for freeze, round end, halftime; counts up for live
    float freezeRemain = 4.0f;
    float liveTime = 0.0f;
    float roundEndRemain = 0.0f;
    float halftimeRemain = 0.0f;
    float buyTimeRemain = 20.0f;
    int roundInHalf = 0;
    int roundsPlayed = 0;
    int roundNumber = 0;
    bool roundWasStarted = false;
    bool halftimeDone = false;
    bool bombPlantedThisRound = false;
    float roundDuration = 115.0f;

    BombState bomb;
    std::vector<Tracer> tracers;
    std::vector<Particle> particles;
    std::vector<Decal> decals;
    std::vector<SmokeCloud> smokes;
    std::vector<Grenade> grenades;
    std::vector<Corpse> corpses;
    std::vector<DamageIndicator> damageIndicators;
    std::deque<KillEntry> killfeed;

    // results
    int lastWinner = -1;
    RoundEndReason lastReason = RER_NONE;
    int matchWinner = -1; // -1 draw, 0 player team, 1 enemy
    bool statsCommitted = false;

    // human feedback
    float hitmarker = 0.0f;
    int hitmarkerKind = 0;
    float flashAmount = 0.0f;
    float shake = 0.0f;
    float damageFlash = 0.0f;
    float hitDirectionFlash = 0.0f;
    int spectateIdx = -1;
    bool playerPlanting = false;
    float playerPlantProgress = 0.0f;
    bool playerDefusing = false;
    float playerDefuseProgress = 0.0f;

    // banner
    std::string bannerTitle;
    std::string bannerSub;
    Color bannerColor{ 255, 180, 84, 255 };
    float bannerTime = 0.0f;
    float bannerDuration = 2.0f;
    int bannerStyle = 0; // 0 neutral, 1 good, 2 bad

    // events for UI
    bool eventBombPlanted = false;
    bool eventBombDefused = false;
    bool eventBombExploded = false;
    bool eventRoundEnded = false;
    bool eventMatchEnded = false;

    // ---------------------------------------------------------------
    void Init(World* w, int mapIdx, int gameMode, int diff, bool isHeadless, bool autoPilot, uint32_t seed);
    void StartRound();
    void Update(float dt, const PlayerInput& in);
    void UpdateBots(float dt);
    void UpdateBotBrain(Player& p, float dt);

    // helpers used by bots, render, UI
    int AttackTeam() const { return side[0] == SIDE_ATTACK ? 0 : 1; }
    int DefendTeam() const { return 1 - AttackTeam(); }
    bool IsAttacker(const Player& p) const { return side[p.team] == SIDE_ATTACK; }
    int AliveCount(int team) const;
    int TotalAlive() const;
    Player* Human() { return players[humanIndex].isHuman ? &players[humanIndex] : nullptr; }
    const Player* Human() const { return players[humanIndex].isHuman ? &players[humanIndex] : nullptr; }
    Player* Spectated();
    void CycleSpectate();
    void ChooseSpectate();
    Vector3 EyePos(const Player& p) const;
    Vector3 ChestPos(const Player& p) const;
    Vector3 HeadPos(const Player& p) const;
    float EyeHeight(const Player& p) const { return p.crouching ? kEyeCrouch : kEyeStand; }
    bool CanBuyNow(const Player& p) const;
    bool IsBombCarrier(const Player& p) const { return bomb.carrier == p.id && !bomb.planted; }
    bool LineOfSight(Vector3 from, Vector3 to) const;
    bool SmokeBlocks(Vector3 from, Vector3 to) const;

    // weapons / combat
    int CurMag(const Player& p) const;
    int CurReserve(const Player& p) const;
    float CurrentSpread(const Player& p) const;
    void GiveWeapon(Player& p, int weapon, bool equipNow = true);
    void SwitchWeapon(Player& p, int weapon, bool instant = false);
    void StartReload(Player& p);
    void FinishReload(Player& p);
    void FireWeapon(Player& p, Vector3 aimDir, bool playerSpread);
    void MeleeAttack(Player& p);
    void ThrowGrenade(Player& p, Vector3 dir);
    void DetonateGrenade(Grenade& g);
    void DamagePlayer(int victim, int attacker, float dmg, int hitGroup, int weapon, Vector3 hitPos, Vector3 dir);
    void KillPlayer(int victim, int attacker, int weapon, int hitGroup, Vector3 dir);
    void ExplodeBomb();
    bool TryPlantStart(Player& p, float dt);
    void CancelPlant(Player& p);
    void CompletePlant(Player& p);
    void DropBomb(const Player& p);
    void PickupBomb(Player& p);
    bool TryDefuse(Player& p, float dt);
    void CancelDefuse(Player& p);
    void ResolveRound(int winnerTeam, RoundEndReason reason);

    // buy
    BuyOption GetBuyOption(const Player& p, int item) const;
    bool TryBuy(Player& p, int item, bool silent = false);
    void BotBuy(Player& p);

    // bot helpers
    int PickSiteForAttack(int team);
    void PlanRound();
    void AssignBotGoal(Player& p, float now);
    void ComputeBotPath(Player& p, Vector2 goal);
    void UpdateBotSense(Player& p, float now);
    void UpdateBotCombat(Player& p, float dt, float now, bool allowStrafe = true);
    void MoveBotToward(Player& p, Vector2 dir, float speed, float dt);
    void NotifyNoise(Vector3 pos, float radius, int sourceTeam);
    void AddBanner(const std::string& title, const std::string& sub, Color color, float duration, int style = 0);
    void AddKillfeed(int killer, int victim, int weapon, bool headshot);

    // audio helpers (no-op in headless)
    void SfxOne(Sound& s, float volume = 1.0f);
    void SfxSpatial(Sound& s, Vector3 pos, float baseVolume, float maxDist = 55.0f);
    void SfxShot(int weapon, Vector3 pos, float baseVolume, bool isHuman);
    float SpatialVolume(Vector3 pos, float maxDist) const;
    float SpatialPan(Vector3 pos) const;

private:
    void UpdateHuman(float dt, const PlayerInput& in);
    void UpdatePlayerCommon(Player& p, float dt);
    void UpdateMovement(Player& p, Vector2 wishDir, float wishSpeed, bool jump, bool crouch, bool walk, float dt);
    void UpdateProjectiles(float dt);
    void UpdateEffects(float dt);
    void CheckWinConditions();
    void AdvanceAfterRound();
    void BeginHalftime();
    void CommitMatchEnd();
    void FireBullet(Player& shooter, Vector3 origin, Vector3 dir, int weapon, bool& anyHitPlayer);
    bool RaycastPlayers(Vector3 origin, Vector3 dir, float maxDist, int shooterTeam, int shooterIdx, int& outVictim, float& outT, int& outGroup, Vector3& outPoint) const;
    void SpawnHitEffects(Vector3 pos, int surface, Vector3 normal);
    void SpawnBlood(Vector3 pos, Vector3 dir);
    float SpawnYaw(const Vector2& pos) const;
    Vector2 SideSpawn(int sideIndex, int slot) const;
    void ResetLoadoutOnDeath(Player& p);
    void RefillAmmo(Player& p);
};

const char* PhaseDebugName(RoundPhase p);

} // namespace bp
