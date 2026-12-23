#include "audio.hpp"
#include <functional>

namespace bp {

AudioBank gAudio;

namespace {

constexpr int SR = 44100;

inline float FastTanh(float x) {
    if (x > 4.0f) return 1.0f;
    if (x < -4.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

struct NoiseRng {
    uint32_t s;
    explicit NoiseRng(uint32_t seed) : s(seed ? seed : 1u) {}
    float Next() {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (int32_t)s * (1.0f / 2147483648.0f);
    }
};

std::vector<float> MakeBuf(float durSec) {
    return std::vector<float>((size_t)std::max(1, (int)(durSec * SR)), 0.0f);
}

inline void AddAt(std::vector<float>& b, int idx, float v, bool wrap) {
    int n = (int)b.size();
    if (wrap) { idx %= n; if (idx < 0) idx += n; b[(size_t)idx] += v; }
    else if (idx >= 0 && idx < n) b[(size_t)idx] += v;
}

// Filtered noise layer: lowpass sweep + optional highpass, power envelope.
void AddNoise(std::vector<float>& b, int start, float durSec, float amp, float lpStart, float lpEnd, float hpHz, float decayPow, uint32_t seed, float attackSec = 0.0015f, bool wrap = false) {
    int n = (int)(durSec * SR);
    if (n <= 0) return;
    NoiseRng rng(seed);
    float lp = 0.0f, hpState = 0.0f;
    float ratio = Clampf(hpHz / (float)SR, 0.0001f, 0.45f);
    float aHp = 1.0f - std::exp(-2.0f * kPi * ratio);
    int attackN = std::max(1, (int)(attackSec * SR));
    for (int i = 0; i < n; i++) {
        float t = (float)i / (float)n;
        float fc = lpStart + (lpEnd - lpStart) * t;
        float ratioLp = Clampf(fc / (float)SR, 0.0005f, 0.49f);
        float a = 1.0f - std::exp(-2.0f * kPi * ratioLp);
        float w = rng.Next();
        lp += a * (w - lp);
        float high = lp - hpState;
        hpState += aHp * (lp - hpState);
        float sig = hpHz > 20.0f ? high : lp;
        float env = std::pow(1.0f - t, decayPow);
        env *= (float)std::min(1, i) * std::min(1.0f, (float)i / (float)attackN);
        AddAt(b, start + i, sig * env * amp * 2.4f, wrap);
    }
}

// Tonal layer with frequency sweep, several waveforms.
void AddTone(std::vector<float>& b, int start, float durSec, float f0, float f1, float amp, float decayPow, int wave = 0, float attackSec = 0.002f, bool wrap = false, float tremoloHz = 0.0f, float tremoloAmt = 0.0f) {
    int n = (int)(durSec * SR);
    if (n <= 0) return;
    double phase = 0.0;
    int attackN = std::max(1, (int)(attackSec * SR));
    for (int i = 0; i < n; i++) {
        float t = (float)i / (float)n;
        float f = f0 * std::pow(f1 / std::max(f0, 1.0f), t);
        phase += 2.0 * (double)kPi * (double)f / (double)SR;
        float s = (float)std::sin(phase);
        float sig = s;
        if (wave == 1) sig = FastTanh(s * 3.0f);                       // soft square
        else if (wave == 2) sig = FastTanh((float)(2.0 * (phase / (2.0 * kPi) - std::floor(phase / (2.0 * kPi) + 0.5))) * 2.0f); // soft saw
        else if (wave == 3) sig = (2.0f / kPi) * std::asin(s);        // triangle
        float env = std::pow(1.0f - t, decayPow);
        env *= std::min(1.0f, (float)i / (float)attackN);
        if (tremoloAmt > 0.0f) {
            float tm = 0.5f + 0.5f * std::sin(2.0f * kPi * tremoloHz * t * durSec);
            env *= (1.0f - tremoloAmt) + tremoloAmt * tm;
        }
        AddAt(b, start + i, sig * env * amp, wrap);
    }
}

void Normalize(std::vector<float>& b, float peak = 0.92f) {
    float mx = 0.0001f;
    for (float v : b) mx = std::max(mx, std::fabs(v));
    float k = peak / mx;
    for (float& v : b) v *= k;
}

void SoftClip(std::vector<float>& b, float drive = 1.2f) {
    for (float& v : b) v = FastTanh(v * drive);
}

void AddDelay(std::vector<float>& b, float delaySec, float gain, bool wrap = false) {
    int d = (int)(delaySec * SR);
    int n = (int)b.size();
    if (wrap) {
        std::vector<float> copy = b;
        for (int i = 0; i < n; i++) b[(size_t)((i + d) % n)] += copy[(size_t)i] * gain;
    } else {
        for (int i = n - 1; i >= d; i--) b[(size_t)i] += b[(size_t)(i - d)] * gain;
    }
}

Sound MakeSound(const std::vector<float>& b, float gain = 1.0f) {
    Sound snd{};
    if (!IsAudioDeviceReady() || b.empty()) return snd;
    Wave w{};
    w.frameCount = (unsigned int)b.size();
    w.sampleRate = SR;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = MemAlloc((unsigned int)b.size() * 2);
    int16_t* out = (int16_t*)w.data;
    for (size_t i = 0; i < b.size(); i++) {
        float v = Clampf(b[i] * gain, -1.0f, 1.0f);
        out[i] = (int16_t)(v * 32767.0f);
    }
    snd = LoadSoundFromWave(w);
    MemFree(w.data);
    return snd;
}

// ---------------------------------------------------------------------------
// Generators
// ---------------------------------------------------------------------------
std::vector<float> GenGunshot(int weapon, int variant) {
    struct P { float dur, thumpF0, thumpF1, thumpAmp, bodyLp0, bodyLp1, bodyAmp, tailAmp, crackAmp, drive; };
    P p{};
    switch (weapon) {
        case WPN_P9:      p = { 0.34f, 210, 95, 0.55f, 3600, 900, 0.52f, 0.20f, 0.85f, 1.4f }; break;
        case WPN_MAGNUM:  p = { 0.52f, 170, 62, 0.85f, 3000, 600, 0.75f, 0.28f, 1.0f, 1.6f }; break;
        case WPN_SMG:     p = { 0.26f, 260, 120, 0.42f, 4200, 1300, 0.45f, 0.14f, 0.72f, 1.3f }; break;
        case WPN_AK:      p = { 0.52f, 155, 58, 0.90f, 3000, 650, 0.80f, 0.30f, 1.0f, 1.7f }; break;
        case WPN_M4:      p = { 0.42f, 200, 80, 0.62f, 4600, 950, 0.62f, 0.22f, 0.86f, 1.5f }; break;
        case WPN_SHOTGUN: p = { 0.85f, 125, 38, 1.05f, 2200, 380, 0.95f, 0.36f, 1.0f, 1.9f }; break;
        case WPN_SNIPER:  p = { 1.05f, 118, 40, 1.00f, 3200, 420, 0.95f, 0.40f, 1.15f, 1.9f }; break;
        default:          p = { 0.35f, 190, 80, 0.6f, 3500, 800, 0.6f, 0.2f, 0.8f, 1.4f }; break;
    }
    float pitch = 1.0f + (variant - 1) * 0.035f + RandRange(-0.015f, 0.015f);
    std::vector<float> b = MakeBuf(p.dur);
    uint32_t seed = 1000u + (uint32_t)weapon * 97u + (uint32_t)variant * 13u;
    // Initial crack
    AddNoise(b, 0, 0.075f, p.crackAmp, 10000.0f * pitch, 3200.0f, 500.0f, 5.0f, seed + 1, 0.0005f);
    // Mid body
    AddNoise(b, 0, p.dur * 0.62f, p.bodyAmp, p.bodyLp0 * pitch, p.bodyLp1, 90.0f, 3.4f, seed + 2, 0.0008f);
    // Sub thump
    AddTone(b, 0, std::min(0.42f, p.dur * 0.8f), p.thumpF0 * pitch, p.thumpF1, p.thumpAmp, 2.6f, 0, 0.0008f);
    // Tail / echo
    AddNoise(b, (int)(0.028f * SR), p.dur * 0.85f, p.tailAmp, 950.0f, 240.0f, 60.0f, 2.2f, seed + 3, 0.008f);
    AddNoise(b, (int)(0.095f * SR), p.dur * 0.65f, p.tailAmp * 0.45f, 650.0f, 180.0f, 50.0f, 2.4f, seed + 4, 0.015f);
    SoftClip(b, p.drive);
    Normalize(b, 0.93f);
    return b;
}

std::vector<float> GenClick(float freq, float dur, float amp = 0.6f) {
    std::vector<float> b = MakeBuf(dur + 0.03f);
    AddNoise(b, 0, 0.02f, amp, 6500.0f, 2500.0f, 700.0f, 3.0f, (uint32_t)(freq * 7.0f), 0.0003f);
    AddTone(b, 0, dur, freq, freq * 0.72f, amp * 0.45f, 2.5f, 0);
    Normalize(b, 0.8f);
    return b;
}

std::vector<float> GenReload(bool end) {
    std::vector<float> b = MakeBuf(end ? 0.34f : 0.52f);
    if (!end) {
        AddNoise(b, 0, 0.05f, 0.5f, 3000, 1200, 300, 2.5f, 77, 0.001f);
        AddTone(b, 0, 0.08f, 140, 75, 0.4f, 2.2f, 0);
        AddNoise(b, (int)(0.22f * SR), 0.06f, 0.42f, 4200, 1600, 500, 2.2f, 78, 0.001f);
        AddTone(b, (int)(0.26f * SR), 0.05f, 1100, 700, 0.18f, 3.0f, 0);
    } else {
        AddNoise(b, 0, 0.045f, 0.6f, 5000, 1800, 400, 2.2f, 79, 0.0006f);
        AddNoise(b, (int)(0.085f * SR), 0.06f, 0.6f, 3800, 1100, 350, 2.4f, 80, 0.0006f);
        AddTone(b, (int)(0.085f * SR), 0.08f, 190, 90, 0.45f, 2.0f, 0);
    }
    Normalize(b, 0.75f);
    return b;
}

std::vector<float> GenFootstep(int variant) {
    std::vector<float> b = MakeBuf(0.19f);
    uint32_t seed = 500u + (uint32_t)variant * 37u;
    AddNoise(b, 0, 0.11f, 0.55f, 1600.0f + variant * 180.0f, 350.0f, 70.0f, 2.6f, seed, 0.002f);
    AddNoise(b, (int)(0.015f * SR), 0.06f, 0.22f, 4200.0f, 1600.0f, 800.0f, 3.5f, seed + 5, 0.002f);
    AddTone(b, 0, 0.08f, 82.0f - variant * 4.0f, 48.0f, 0.42f, 2.5f, 0, 0.002f);
    Normalize(b, 0.62f);
    return b;
}

std::vector<float> GenExplosion() {
    std::vector<float> b = MakeBuf(2.0f);
    AddNoise(b, 0, 0.08f, 1.2f, 9000, 2500, 400, 3.0f, 901, 0.0004f);
    AddNoise(b, 0, 1.25f, 1.0f, 1800, 140, 30, 2.3f, 902, 0.002f);
    AddNoise(b, (int)(0.05f * SR), 1.8f, 0.38f, 500, 70, 25, 1.7f, 903, 0.02f);
    AddTone(b, 0, 0.95f, 105, 27, 1.15f, 2.1f, 0, 0.001f);
    AddTone(b, (int)(0.04f * SR), 0.6f, 62, 24, 0.7f, 2.4f, 1, 0.004f);
    SoftClip(b, 1.7f);
    Normalize(b, 0.96f);
    return b;
}

std::vector<float> GenFlashPop() {
    std::vector<float> b = MakeBuf(0.55f);
    AddNoise(b, 0, 0.035f, 1.0f, 10000, 4000, 800, 3.5f, 1201, 0.0003f);
    AddNoise(b, 0, 0.32f, 0.8f, 3200, 350, 90, 3.0f, 1202, 0.0006f);
    AddTone(b, 0, 0.30f, 190, 55, 0.85f, 2.4f, 0, 0.001f);
    SoftClip(b, 1.5f);
    Normalize(b, 0.9f);
    return b;
}

std::vector<float> GenFlashRing() {
    std::vector<float> b = MakeBuf(2.6f);
    AddTone(b, 0, 2.6f, 4100, 3820, 0.5f, 1.1f, 0, 0.03f, false, 5.5f, 0.6f);
    AddTone(b, 0, 2.4f, 6150, 5800, 0.22f, 1.4f, 0, 0.04f, false, 7.0f, 0.5f);
    AddNoise(b, 0, 0.4f, 0.18f, 6000, 1500, 400, 2.0f, 1203, 0.002f);
    Normalize(b, 0.5f);
    return b;
}

std::vector<float> GenSmokePop() {
    std::vector<float> b = MakeBuf(1.1f);
    AddNoise(b, 0, 1.0f, 0.8f, 5200, 1200, 500, 1.6f, 1301, 0.03f);
    AddTone(b, 0, 0.25f, 260, 100, 0.35f, 2.5f, 0, 0.002f);
    Normalize(b, 0.72f);
    return b;
}

std::vector<float> GenMelody(const std::vector<std::pair<float, float>>& notes, float noteDur, float wave, bool rising) {
    float total = noteDur * (float)notes.size() + 0.65f;
    std::vector<float> b = MakeBuf(total);
    for (size_t i = 0; i < notes.size(); i++) {
        int start = (int)(i * notes[i].first * SR);
        float f = notes[i].second;
        AddTone(b, start, noteDur * 1.3f, f, f, wave == 0 ? 0.42f : 0.3f, 1.6f, wave, 0.004f);
        if (wave != 0) AddTone(b, start, noteDur * 1.3f, f * 0.5f, f * 0.5f, 0.22f, 1.8f, 0, 0.006f);
    }
    AddDelay(b, 0.16f, 0.28f);
    AddDelay(b, 0.32f, 0.14f);
    SoftClip(b, 1.1f);
    Normalize(b, 0.82f);
    (void)rising;
    return b;
}

std::vector<float> GenMenuMusic() {
    // 90 BPM, 4 bars of 4/4 = 64 sixteenth notes, seamless loop.
    const float bpm = 90.0f;
    const float beat = 60.0f / bpm;
    const float step = beat * 0.25f;
    const int steps = 64;
    const float total = step * steps;
    const int N = (int)(total * SR);
    std::vector<float> b((size_t)N, 0.0f);
    auto addTone = [&](int stepIdx, float dur, float f0, float f1, float amp, float decay, int wave, float attack = 0.004f, float sub = 0.0f) {
        int start = (int)(stepIdx * step * SR);
        AddTone(b, start, dur, f0, f1, amp, decay, wave, attack, true);
        if (sub > 0.0f) AddTone(b, start, dur, f0 * 0.5f, f1 * 0.5f, amp * sub, decay, 0, attack, true);
    };
    auto addNoise = [&](int stepIdx, float dur, float amp, float lp0, float lp1, float hp, float decay, uint32_t seed) {
        int start = (int)(stepIdx * step * SR);
        AddNoise(b, start, dur, amp, lp0, lp1, hp, decay, seed, 0.001f, true);
    };
    // Chord progression per bar (D minor): Dm, Dm, Bb, C.
    const float roots[4] = { 73.42f, 73.42f, 58.27f, 65.41f };         // D2, D2, Bb1, C2
    const float padChords[4][3] = {
        { 146.83f, 174.61f, 220.00f }, // D3 F3 A3
        { 146.83f, 174.61f, 220.00f },
        { 116.54f, 146.83f, 174.61f }, // Bb2 D3 F3
        { 130.81f, 164.81f, 196.00f }, // C3 E3 G3
    };
    const float arp[4][4] = {
        { 293.66f, 349.23f, 440.00f, 349.23f },
        { 293.66f, 440.00f, 523.25f, 440.00f },
        { 233.08f, 293.66f, 349.23f, 293.66f },
        { 261.63f, 329.63f, 392.00f, 329.63f },
    };
    for (int bar = 0; bar < 4; bar++) {
        int base = bar * 16;
        // Pad: layered detuned saw-ish tones, soft attack, sustained through bar.
        for (int c = 0; c < 3; c++) {
            float f = padChords[bar][c];
            addTone(base, beat * 4.0f, f, f, 0.06f, 0.25f, 3, 0.35f);
            addTone(base, beat * 4.0f, f * 1.004f, f * 1.004f, 0.05f, 0.25f, 2, 0.45f);
            addTone(base, beat * 4.0f, f * 0.996f, f * 0.996f, 0.04f, 0.25f, 0, 0.5f);
        }
        // Bass pulse on 8ths, accents.
        for (int e = 0; e < 8; e++) {
            float amp = (e == 0 || e == 4) ? 0.32f : (e == 3 || e == 6 ? 0.24f : 0.18f);
            float r = roots[bar];
            float fmult = (e == 7 && bar == 3) ? 1.5f : 1.0f;
            addTone(base + e * 2, beat * 0.48f, r * fmult, r * fmult * 0.98f, amp, 1.7f, 2, 0.006f, 0.55f);
        }
        // Kick on 4-on-floor (soft), snare-ish noise on 2 & 4, hats on offbeats.
        for (int q = 0; q < 4; q++) {
            int s = base + q * 4;
            addTone(s, 0.26f, 120.0f, 42.0f, 0.5f, 2.6f, 0, 0.002f);
            if (q == 1 || q == 3) addNoise(s, 0.16f, 0.24f, 3200.0f, 900.0f, 300.0f, 3.0f, 2000u + (uint32_t)(bar * 4 + q));
            addNoise(s + 2, 0.06f, 0.11f, 9000.0f, 5000.0f, 3500.0f, 3.5f, 2100u + (uint32_t)(bar * 4 + q));
        }
        // Sparse arpeggio, 8th notes with rests.
        for (int i = 0; i < 8; i++) {
            if (i % 2 == 0 || i == 5) {
                float f = arp[bar][(i + bar) % 4];
                addTone(base + i * 2, beat * 0.42f, f, f, 0.085f, 2.2f, 3, 0.004f);
            }
        }
    }
    // Subtle noise wash, wrapped.
    addNoise(0, total, 0.045f, 700.0f, 700.0f, 180.0f, 0.0f, 2222u);
    // Gentle delay (wrapped to keep loop seamless).
    AddDelay(b, beat * 0.75f, 0.26f, true);
    AddDelay(b, beat * 1.5f, 0.12f, true);
    SoftClip(b, 1.15f);
    Normalize(b, 0.80f);
    return b;
}

} // namespace

void AudioBank::Init() {
    SeedRng(0xC0FFEEu);
    if (!IsAudioDeviceReady()) InitAudioDevice();
    ready = IsAudioDeviceReady();
    if (!ready) return;

    for (int w = 0; w < WPN_COUNT; w++) {
        if (w == WPN_KNIFE || w == WPN_HE || w == WPN_FLASH || w == WPN_SMOKE) continue;
        for (int v = 0; v < 3; v++) gun[w].snd[v] = MakeSound(GenGunshot(w, v));
    }
    // Knife swing pooled in gun[WPN_KNIFE]
    for (int v = 0; v < 3; v++) {
        std::vector<float> b = MakeBuf(0.22f);
        AddNoise(b, 0, 0.20f, 0.8f, 1400.0f + v * 220.0f, 5200.0f, 500.0f, 1.4f, 3100u + (uint32_t)v, 0.02f);
        AddTone(b, 0, 0.2f, 500.0f + v * 90.0f, 900.0f, 0.15f, 1.5f, 0, 0.02f);
        Normalize(b, 0.6f);
        gun[WPN_KNIFE].snd[v] = MakeSound(b);
    }

    uiClick = MakeSound(GenClick(1100.0f, 0.045f, 0.6f));
    uiHover = MakeSound(GenClick(1500.0f, 0.022f, 0.25f));
    buy = MakeSound(GenClick(1750.0f, 0.06f, 0.7f));
    {
        std::vector<float> b = MakeBuf(0.22f);
        AddTone(b, 0, 0.09f, 190.0f, 130.0f, 0.5f, 1.6f, 1);
        AddTone(b, (int)(0.1f * SR), 0.1f, 150.0f, 100.0f, 0.42f, 1.8f, 1);
        Normalize(b, 0.6f);
        deny = MakeSound(b);
    }
    {
        std::vector<float> b = MakeBuf(0.09f);
        AddTone(b, 0, 0.055f, 1650.0f, 1500.0f, 0.55f, 2.3f, 0);
        AddTone(b, (int)(0.02f * SR), 0.05f, 2350.0f, 2150.0f, 0.4f, 2.5f, 0);
        AddNoise(b, 0, 0.02f, 0.2f, 8000, 4000, 1200, 3.0f, 41);
        Normalize(b, 0.72f);
        hitmarker = MakeSound(b);
    }
    {
        std::vector<float> b = MakeBuf(0.2f);
        AddTone(b, 0, 0.16f, 2700.0f, 2350.0f, 0.6f, 2.0f, 0);
        AddTone(b, (int)(0.035f * SR), 0.14f, 3500.0f, 3100.0f, 0.45f, 2.3f, 0);
        AddNoise(b, 0, 0.025f, 0.35f, 9000, 3500, 1500, 3.0f, 42);
        Normalize(b, 0.8f);
        headshot = MakeSound(b);
        killConfirm = headshot;
    }
    dryFire = MakeSound(GenClick(780.0f, 0.035f, 0.5f));
    reloadStart = MakeSound(GenReload(false));
    reloadEnd = MakeSound(GenReload(true));
    weaponSwitch = MakeSound(GenClick(520.0f, 0.05f, 0.45f));
    for (int i = 0; i < 4; i++) footstep[i] = MakeSound(GenFootstep(i));
    bombBeep = MakeSound(GenClick(1040.0f, 0.085f, 0.85f));
    plantTick = MakeSound(GenClick(690.0f, 0.055f, 0.6f));
    defuseTick = MakeSound(GenClick(900.0f, 0.045f, 0.42f));
    explosion = MakeSound(GenExplosion());
    flashPop = MakeSound(GenFlashPop());
    flashRing = MakeSound(GenFlashRing());
    smokePop = MakeSound(GenSmokePop());
    {
        std::vector<float> b = MakeBuf(0.3f);
        AddNoise(b, 0, 0.12f, 0.7f, 900, 280, 60, 2.4f, 91, 0.002f);
        AddTone(b, 0, 0.24f, 88, 42, 0.85f, 2.2f, 0, 0.001f);
        AddNoise(b, (int)(0.05f * SR), 0.16f, 0.3f, 2200, 700, 200, 2.8f, 92, 0.002f);
        Normalize(b, 0.74f);
        bodyFall = MakeSound(b);
        knifeHit = MakeSound(b);
    }
    {
        // Round start stinger: firm two-note radio-like call
        std::vector<float> b = MakeBuf(1.0f);
        AddTone(b, 0, 0.24f, 220.0f, 220.0f, 0.42f, 1.0f, 2, 0.01f);
        AddTone(b, 0, 0.24f, 110.0f, 110.0f, 0.3f, 1.0f, 0, 0.01f);
        AddTone(b, (int)(0.22f * SR), 0.5f, 329.63f, 329.63f, 0.42f, 1.3f, 2, 0.01f);
        AddTone(b, (int)(0.22f * SR), 0.5f, 164.81f, 164.81f, 0.3f, 1.3f, 0, 0.01f);
        AddNoise(b, 0, 0.05f, 0.25f, 3000, 1200, 300, 2.5f, 61);
        AddDelay(b, 0.14f, 0.22f);
        Normalize(b, 0.7f);
        roundStart = MakeSound(b);
    }
    roundWin = MakeSound(GenMelody({ {0.0f, 440.0f}, {0.14f, 554.37f}, {0.28f, 659.25f}, {0.46f, 880.0f} }, 0.26f, 1, true));
    roundLose = MakeSound(GenMelody({ {0.0f, 392.0f}, {0.16f, 311.13f}, {0.32f, 261.63f} }, 0.34f, 2, false));
    plantDone = MakeSound(GenMelody({ {0.0f, 392.0f}, {0.12f, 523.25f} }, 0.25f, 1, true));
    defuseDone = MakeSound(GenMelody({ {0.0f, 659.25f}, {0.1f, 880.0f} }, 0.25f, 0, true));

    menuMusic = MakeSound(GenMenuMusic(), 1.0f);
}

void AudioBank::Shutdown() {
    if (!ready) return;
    for (int w = 0; w < WPN_COUNT; w++) for (int v = 0; v < 3; v++) if (gun[w].snd[v].frameCount > 0) UnloadSound(gun[w].snd[v]);
    auto unload = [](Sound& s) { if (s.frameCount > 0) { UnloadSound(s); s.frameCount = 0; } };
    unload(uiClick); unload(uiHover); unload(buy); unload(deny);
    unload(hitmarker); unload(headshot); unload(dryFire); unload(reloadStart); unload(reloadEnd); unload(weaponSwitch); unload(knifeHit);
    for (auto& s : footstep) unload(s);
    unload(bombBeep); unload(plantTick); unload(defuseTick); unload(explosion); unload(flashPop); unload(flashRing); unload(smokePop); unload(bodyFall);
    unload(roundStart); unload(roundWin); unload(roundLose); unload(plantDone); unload(defuseDone);
    unload(menuMusic);
    ready = false;
}

void AudioBank::Play(SoundSlot& slot, float volume, float pan, float pitch) {
    if (!ready) return;
    float now = (float)GetTime();
    int best = 0;
    float bestT = 1e9f;
    for (int i = 0; i < 3; i++) {
        if (slot.snd[i].frameCount == 0) continue;
        if (!IsSoundPlaying(slot.snd[i])) { best = i; break; }
        if (slot.lastStart[i] < bestT) { bestT = slot.lastStart[i]; best = i; }
    }
    Sound& s = slot.snd[best];
    if (s.frameCount == 0) return;
    slot.lastStart[best] = now;
    SetSoundVolume(s, Clampf(volume, 0.0f, 1.5f));
    SetSoundPan(s, Clampf(pan, -1.0f, 1.0f));
    SetSoundPitch(s, pitch);
    PlaySound(s);
}

void AudioBank::PlayOne(Sound& s, float volume, float pan, float pitch) {
    if (!ready || s.frameCount == 0) return;
    SetSoundVolume(s, Clampf(volume, 0.0f, 1.5f));
    SetSoundPan(s, Clampf(pan, -1.0f, 1.0f));
    SetSoundPitch(s, Clampf(pitch, 0.3f, 3.0f));
    PlaySound(s);
}

void AudioBank::PlayShot(int weapon, float volume, float pan, float pitch) {
    if (weapon < 0 || weapon >= WPN_COUNT) return;
    if (weapon == WPN_HE || weapon == WPN_FLASH || weapon == WPN_SMOKE) return;
    Play(gun[weapon], volume, pan, pitch * RandRange(0.975f, 1.025f));
}

void AudioBank::PlayFootstep(float volume, float pan, int variant) {
    if (!ready) return;
    if (variant < 0) variant = RandInt(4);
    PlayOne(footstep[variant & 3], volume, pan, RandRange(0.92f, 1.08f));
}

void AudioBank::SetMusic(bool on) {
    musicWanted = on;
    if (!ready || menuMusic.frameCount == 0) return;
    if (on) {
        if (!IsSoundPlaying(menuMusic)) { SetSoundVolume(menuMusic, musicVolume); SetSoundPan(menuMusic, 0.0f); SetSoundPitch(menuMusic, 1.0f); PlaySound(menuMusic); }
    } else {
        if (IsSoundPlaying(menuMusic)) StopSound(menuMusic);
    }
}

void AudioBank::Update(float dt) {
    if (!ready || menuMusic.frameCount == 0) return;
    if (musicWanted) {
        SetSoundVolume(menuMusic, musicVolume);
        if (!IsSoundPlaying(menuMusic)) { SetSoundPan(menuMusic, 0.0f); PlaySound(menuMusic); }
    } else if (IsSoundPlaying(menuMusic)) {
        StopSound(menuMusic);
    }
}

} // namespace bp
