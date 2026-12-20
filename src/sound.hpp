#pragma once
// Chiptune-style effects synthesised at start-up.
#include "raylib.h"
#include <cmath>
#include <cstdlib>
enum { S_SEL, S_MOVE, S_WHOOSH, S_HIT, S_SHATTER, S_BEAM, S_ZAP, S_SLASH, S_STOMP, S_CHECK, S_WIN, S_CHARGE, S_GUILT, S_FORGIVE, S_POP, S_ICE, S_UFO, S_WATER, S_FIRE, S_DRILL, S_BAT, S_COUNT };
static Sound SND[S_COUNT]; static bool gMute = false;
// Slider positions, 0-100. Loudness follows the square, which sounds even to the ear.
static int volMaster = 100, volMusic = 75, volFx = 75;
static float loud(int v) { return v * v / 10000.0f; }
template <class F> static Sound synth(float len, F f) {
    Wave w{}; w.sampleRate = 22050; w.sampleSize = 16; w.channels = 1; w.frameCount = (unsigned)(len * w.sampleRate);
    short* d = (short*)MemAlloc(w.frameCount * 2); w.data = d;
    for (unsigned i = 0; i < w.frameCount; i++) {
        float t = i / 22050.0f, v = f(t), fade = fminf(1, (len - t) * 60);
        v = roundf(v * 24) / 24;  // bit-crush
        d[i] = (short)(fmaxf(-1, fminf(1, v * fade)) * 15000);
    }
    Sound s = LoadSoundFromWave(w); UnloadWave(w); return s;
}
static void initSounds() {
    static float nv, held; static int hc;
    auto noise = [](int hold) { if (--hc <= 0) { hc = hold; held = rand() / (float)RAND_MAX * 2 - 1; } return held; };
    auto sq = [](float ph) { return fmodf(ph, 1.0f) < 0.5f ? 1.0f : -1.0f; };
    auto sweep = [](float f0, float f1, float t, float len) { return f0 * t + (f1 - f0) * t * t / (2 * len); };
    (void)nv;
    SND[S_SEL] = synth(0.06f, [&](float t) { return sq(t * 660) * 0.25f * expf(-t * 40); });
    SND[S_MOVE] = synth(0.12f, [&](float t) { return (sq(sweep(240, 110, t, 0.12f)) * 0.45f + noise(3) * 0.3f) * expf(-t * 30); });
    SND[S_WHOOSH] = synth(0.35f, [&](float t) { return noise(1 + (int)(8 * (1 - t / 0.35f))) * 0.35f * sinf(t / 0.35f * PI); });
    SND[S_HIT] = synth(0.40f, [&](float t) { return (sq(sweep(190, 40, t, 0.4f)) * 0.5f + noise(4) * 0.6f) * expf(-t * 11); });
    SND[S_SHATTER] = synth(0.75f, [&](float t) { return (noise(2 + (int)(t * 14)) * 0.6f + sinf(sweep(130, 30, t, 0.75f) * 2 * PI) * 0.6f) * expf(-t * 5.5f); });
    SND[S_BEAM] = synth(1.0f, [&](float t) { return (sq(t * (520 + 60 * sinf(t * 70))) * 0.22f + sq(t * 1045) * 0.12f) * (t < 0.6f ? 1 : (1 - t) / 0.4f); });
    SND[S_ZAP] = synth(0.8f, [&](float t) { return noise(1 + (int)(fabsf(sinf(t * 90)) * 10)) * 0.6f * expf(-t * 3) * (sinf(t * 130) > -0.3f); });
    SND[S_SLASH] = synth(0.35f, [&](float t) { return (noise(1) * 0.4f + sq(sweep(1500, 300, t, 0.35f)) * 0.25f) * expf(-t * 10); });
    SND[S_STOMP] = synth(0.8f, [&](float t) { return (sinf(sweep(95, 25, t, 0.8f) * 2 * PI) * 0.9f + noise(9) * 0.4f) * expf(-t * 5); });
    SND[S_CHECK] = synth(0.30f, [&](float t) { return sq(t * (t < 0.12f ? 740 : 988)) * 0.3f * expf(-fmodf(t, 0.12f) * 9); });
    SND[S_WIN] = synth(1.6f, [&](float t) { static const float n[8] = {523, 659, 784, 1047, 784, 1047, 1319, 1568}; int i = (int)fminf(7, t / 0.13f); float u = t - i * 0.13f; return (sq(t * n[i]) + sq(t * n[i] * 0.5f)) * 0.16f * expf(-u * (i == 7 ? 3 : 5)); });
    SND[S_GUILT] = synth(0.55f, [&](float t) { return sq(sweep(330, 165, t, 0.55f) + 0.012f * sinf(t * 45)) * 0.26f * expf(-t * 4); });
    SND[S_FORGIVE] = synth(0.9f, [&](float t) { static const float n[4] = {784, 988, 1175, 1568}; int i = (int)fminf(3, t / 0.09f); return sinf(t * n[i] * 2 * PI) * 0.4f * expf(-(t - i * 0.09f) * 4.5f); });
    SND[S_POP] = synth(0.22f, [&](float t) { return (noise(1) * 0.7f * expf(-t * 60) + sq(sweep(900, 200, t, 0.22f)) * 0.3f * expf(-t * 20)); });
    SND[S_ICE] = synth(0.8f, [&](float t) { static const float n[6] = {2093, 2637, 1760, 3136, 2349, 2794}; int i = (int)(t / 0.07f) % 6; return sinf(t * n[i] * 2 * PI) * 0.25f * expf(-fmodf(t, 0.07f) * 30) * (1 - t / 0.8f) + noise(1) * 0.06f * (1 - t / 0.8f); });
    SND[S_UFO] = synth(1.1f, [&](float t) { return sinf(t * 2 * PI * 420 + 9 * sinf(t * 38)) * 0.32f * sinf(t / 1.1f * PI); });
    SND[S_WATER] = synth(1.3f, [&](float t) { return noise(2 + (int)(5 * fabsf(sinf(t * 2.4f)))) * 0.5f * sinf(t / 1.3f * PI); });
    SND[S_FIRE] = synth(1.1f, [&](float t) { return noise(5 + (int)(4 * fabsf(sinf(t * 33)))) * 0.5f * fminf(1, t * 8) * (1 - t / 1.1f); });
    SND[S_DRILL] = synth(0.9f, [&](float t) { return (sq(t * (170 + 60 * t)) * 0.25f + noise(2) * 0.25f) * (0.7f + 0.3f * sinf(t * 160)) * fminf(1, (0.9f - t) * 5); });
    SND[S_BAT] = synth(0.16f, [&](float t) { return (sq(sweep(1100, 500, t, 0.16f)) * 0.4f + noise(1) * 0.5f) * expf(-t * 38); });
    SND[S_CHARGE] = synth(0.9f, [&](float t) { return sq(sweep(70, 420, t, 0.9f)) * 0.22f * t / 0.9f; });
}
static void play(int s, float pitch = 1) { if (gMute || !volFx || !IsAudioDeviceReady()) return; SetSoundVolume(SND[s], 1.7f * loud(volFx)); SetSoundPitch(SND[s], pitch * (0.96f + 0.08f * rand() / RAND_MAX)); PlaySound(SND[s]); }
