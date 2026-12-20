#pragma once
// Original chiptune loop (32 bars, A minor, 100 BPM), sequenced at start-up into two seamless layers:
// 0 = calm (pad, bass, lead), 1 = action (drums, arpeggio). The audio callback mixes them live.
#include "raylib.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>
namespace music {
constexpr int SR = 32000, BARS = 32, S16 = SR * 60 / 100 / 4, LEN = S16 * 16 * BARS;  // S16 = samples per sixteenth
static std::vector<int16_t> layer[2];  // interleaved stereo
static std::atomic<float> gainT[2] = {0.0f, 0.0f}, muffleT{0.0f};
static AudioStream stream{}; static bool ready = false, on = true;

enum { Am, F, C, G, Dm, E };
static const int ROOT[6] = {45, 41, 48, 43, 50, 40}, TRIAD[6][3] = {{57, 60, 64}, {57, 60, 65}, {55, 60, 64}, {55, 59, 62}, {57, 62, 65}, {56, 59, 64}};
static const int CH[BARS] = {Am, F, C, G, Am, F, Dm, E, Am, F, C, G, Am, F, Dm, E, F, G, Am, Am, F, G, C, E, Am, G, F, E, Am, G, F, E};
// Eighth notes as MIDI numbers; 0 = hold, -1 = rest.
static const int LEAD[BARS][8] = {
    {76,0,0,72,74,0,76,0}, {77,0,76,0,72,0,69,0}, {72,0,0,76,79,0,76,0}, {74,0,0,0,71,0,74,0},
    {76,0,0,72,74,0,76,0}, {81,0,79,0,77,0,76,0}, {77,0,76,0,74,0,69,0}, {71,0,0,0,68,0,71,0},
    {76,0,0,72,74,0,76,0}, {77,0,76,0,72,0,69,0}, {72,0,0,76,79,0,76,0}, {79,0,77,74,71,0,74,0},
    {76,0,0,72,74,0,76,0}, {81,0,79,0,77,0,76,0}, {77,0,76,0,74,0,69,0}, {76,0,74,0,71,0,68,0},
    {81,0,0,77,84,0,81,0}, {83,0,0,79,86,0,83,0}, {84,0,83,81,76,0,0,0}, {-1,0,76,0,81,0,83,0},
    {84,0,0,81,77,0,81,0}, {83,0,0,79,74,0,79,0}, {79,0,76,0,72,0,76,0}, {80,0,0,0,76,0,71,0},
    {69,0,0,0,0,0,72,0}, {71,0,0,0,0,0,67,0}, {69,0,0,0,0,0,65,0}, {68,0,0,0,71,0,0,0},
    {69,0,0,0,0,0,72,0}, {71,0,0,0,0,0,67,0}, {69,0,0,0,0,0,65,0}, {64,0,68,0,71,0,74,0}};

using Buf = std::vector<float>;
static float blep(float t, float dt) { if (t < dt) { t /= dt; return t + t - t * t - 1; } if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; } return 0; }
// Adds one note; writes wrap round the end so tails run into the start of the loop.
static void note(Buf& b, int at, int len, float midi, float vol, float pan, int wave, float duty, float decay, float vib = 0) {
    float ph = 0, f = 440 * powf(2, (midi - 69) / 12); int rel = SR / 25, n = len + rel;
    float l = vol * sqrtf(0.5f - pan / 2), r = vol * sqrtf(0.5f + pan / 2);
    for (int i = 0; i < n; i++) {
        float t = i / (float)SR, dt = f * (1 + vib * 0.006f * sinf(t * 34) * std::min(1.0f, t * 4)) / SR, s;
        if (wave == 0) { float q = fmodf(ph + 1 - duty, 1.0f); s = (ph < duty ? 1.0f : -1.0f) + blep(ph, dt) - blep(q, dt) - (2 * duty - 1); }
        else s = roundf((4 * fabsf(ph - 0.5f) - 1) * 8) / 8;  // stepped triangle, NES style
        float e = std::min(1.0f, i / (SR * 0.004f)) * expf(-t * decay) * (i > len ? 1 - (i - len) / (float)rel : 1);
        int k = (at + i) % LEN; b[k * 2] += s * e * l; b[k * 2 + 1] += s * e * r;
        ph += dt; if (ph >= 1) ph -= 1;
    }
}
static void drum(Buf& b, int at, int kind, float vol) {  // 0 kick, 1 snare, 2 hat
    static uint32_t lfsr = 0xACE1; float held = 0; int n = (int)(SR * (kind == 0 ? 0.22f : kind == 1 ? 0.18f : 0.05f)), hold = kind == 1 ? 3 : 1; float ph = 0;
    for (int i = 0; i < n; i++) {
        float t = i / (float)SR, s; if (i % hold == 0) { lfsr ^= lfsr << 13; lfsr ^= lfsr >> 17; lfsr ^= lfsr << 5; held = (lfsr & 0xFFFF) / 32768.0f - 1; }
        if (kind == 0) { ph += (45 + 130 * expf(-t * 32)) / SR; s = sinf(ph * 2 * PI) * expf(-t * 15); }
        else if (kind == 1) s = held * expf(-t * 22) * 0.8f + sinf(t * 190 * 2 * PI) * expf(-t * 30) * 0.5f;
        else s = held * expf(-t * 90);
        s *= vol * std::min(1.0f, (n - i) / (SR * 0.005f)); int k = (at + i) % LEN; b[k * 2] += s; b[k * 2 + 1] += s;
    }
}
static void compose() {
    for (int L = 0; L < 2; L++) {
        Buf b(LEN * 2);
        for (int bar = 0; bar < BARS; bar++) {
            int at = bar * 16 * S16, c = CH[bar], sec = bar / 8;
            if (L == 0) {
                for (int i = 0; i < 3; i++) note(b, at, 16 * S16, TRIAD[c][i], 0.055f, (i - 1) * 0.6f, 0, 0.5f, 0.35f);
                static const int bs[5] = {0, 6, 8, 12, 14}, bl[5] = {5, 2, 4, 2, 2}, bo[5] = {0, 0, 0, 7, 12};
                for (int i = 0; i < 5; i++) note(b, at + bs[i] * S16, bl[i] * S16, ROOT[c] + bo[i], 0.30f, 0, 1, 0.5f, 1.2f);
            } else {
                for (int s = 0; s < 16; s++) note(b, at + s * S16, S16 * 3 / 4, TRIAD[c][s % 3] + 12 + (s % 6 >= 3 ? 12 : 0), 0.075f, s & 1 ? 0.5f : -0.5f, 0, 0.125f, 9);
                for (int s = 0; s < 16; s++) {
                    if (s == 0 || s == 8 || (s == 10 && sec != 3) || (s == 6 && sec == 2)) drum(b, at + s * S16, 0, 0.50f);
                    if (s == 4 || s == 12 || (bar % 8 == 7 && s >= 13)) drum(b, at + s * S16, 1, 0.26f);
                    if (s % 2 == 0 || sec == 2) drum(b, at + s * S16, 2, s % 4 == 2 ? 0.12f : 0.06f);
                }
            }
        }
        if (L == 0) for (int i = 0; i < BARS * 8;) {
            int m = LEAD[i / 8][i % 8], j = i + 1; while (j < BARS * 8 && LEAD[j / 8][j % 8] == 0) j++;
            if (m > 0) note(b, i * 2 * S16, (j - i) * 2 * S16 - S16 / 4, m, 0.17f, 0.1f, 0, i / 64 == 2 ? 0.5f : 0.25f, 1.6f, 1);
            i = j;
        }
        // Ping-pong echo, three sixteenths long. Two passes make the feedback circular.
        Buf w = b; int d = 3 * S16; float fb = L ? 0.18f : 0.32f;
        for (int pass = 0; pass < 2; pass++) for (int i = 0; i < LEN; i++) { int k = (i - d + LEN) % LEN; w[i * 2] = b[i * 2] + fb * w[k * 2 + 1]; w[i * 2 + 1] = b[i * 2 + 1] + fb * w[k * 2]; }
        layer[L].resize(LEN * 2); for (int i = 0; i < LEN * 2; i++) layer[L][i] = (int16_t)(tanhf(w[i]) * 32000);
    }
}
static void mix(void* out, unsigned frames) {  // audio thread
    static int pos = 0; static float g[2]{}, muf = 0, lp[2]{}; auto* o = (float*)out;
    float t0 = gainT[0], t1 = gainT[1], tm = muffleT;
    for (unsigned i = 0; i < frames; i++) {
        g[0] += (t0 - g[0]) * 0.00008f; g[1] += (t1 - g[1]) * 0.00005f; muf += (tm - muf) * 0.0006f;
        for (int c = 0; c < 2; c++) {
            float s = (layer[0][pos * 2 + c] * g[0] + layer[1][pos * 2 + c] * g[1]) / 32768.0f;
            lp[c] += (s - lp[c]) * (1 - 0.94f * muf); o[i * 2 + c] = lp[c];
        }
        if (++pos >= LEN) pos = 0;
    }
}
static void start() {
    compose(); SetAudioStreamBufferSizeDefault(2048); stream = LoadAudioStream(SR, 32, 2);
    SetAudioStreamCallback(stream, mix); PlayAudioStream(stream); ready = true;
}
static void stop() { if (ready) { StopAudioStream(stream); UnloadAudioStream(stream); ready = false; } }
// volume 0..1, action 0..1, muffled during slow motion
static void set(float volume, float action, bool slow) { gainT[0] = volume; gainT[1] = volume * action; muffleT = slow ? 1.0f : 0.0f; }
static void exportWav(const char* f) {  // calm loop, then both layers
    compose(); std::vector<int16_t> d(layer[0]); for (int i = 0; i < LEN * 2; i++) d.push_back((int16_t)std::clamp((layer[0][i] + layer[1][i]) / 2, -32768, 32767));
    Wave w{(unsigned)LEN * 2, SR, 16, 2, d.data()}; ExportWave(w, f);
}
}  // namespace music
