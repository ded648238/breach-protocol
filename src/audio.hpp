#pragma once
#include "core.hpp"

namespace bp {

struct SoundSlot {
    Sound snd[3]{};
    float lastStart[3]{ -100.0f, -100.0f, -100.0f };
};

class AudioBank {
public:
    bool ready = false;
    bool musicWanted = false;
    float musicVolume = 0.35f;

    SoundSlot gun[WPN_COUNT]; // index by weapon id (knife uses slot 0 for swing)
    Sound uiClick, uiHover, buy, deny;
    Sound hitmarker, headshot, killConfirm, dryFire, reloadStart, reloadEnd, weaponSwitch, knifeHit;
    Sound footstep[4];
    Sound bombBeep, plantTick, defuseTick, explosion, flashPop, flashRing, smokePop, bodyFall;
    Sound roundStart, roundWin, roundLose, plantDone, defuseDone;
    Sound menuMusic;

    void Init();
    void Shutdown();
    void Update(float dt);

    // Play a pooled variant. `volume` 0..1, `pan` -1..1.
    void Play(SoundSlot& slot, float volume = 1.0f, float pan = 0.0f, float pitch = 1.0f);
    void PlayOne(Sound& s, float volume = 1.0f, float pan = 0.0f, float pitch = 1.0f);
    void PlayShot(int weapon, float volume, float pan, float pitch = 1.0f);
    void PlayFootstep(float volume, float pan, int variant = -1);

    void SetMusic(bool on);
};

extern AudioBank gAudio;

} // namespace bp
