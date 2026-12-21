// Pixel Gambit - voxel chess rendered at low resolution, with destructible pieces.
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#define GLFW_INCLUDE_NONE
#include "GLFW/glfw3.h"
#include "chess.hpp"
#include "models.hpp"
#include "shaders.hpp"
#include "sound.hpp"
#include "music.hpp"
#include "lessons.hpp"
#include "settings.hpp"
#include "worker.hpp"
#include <cstdarg>
#include <functional>
#include <memory>
#include <sstream>
#include <thread>
#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall MessageBoxA(void*, const char*, const char*, unsigned);  // windows.h clashes with raylib
#endif
using namespace chess;

// ------------------------------------------------------------------ helpers
static float frnd(float a = 0, float b = 1) { return a + (b - a) * (rand() / (float)RAND_MAX); }
static Vector3 rdir() { float y = frnd(-1, 1), a = frnd(0, 2 * PI), r = sqrtf(1 - y * y); return {r * cosf(a), y, r * sinf(a)}; }
static float sm(float a, float b, float x) { x = Clamp((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
static float ramp(float a, float b, float x) { return Clamp((x - a) / (b - a), 0, 1); }
static Vector3 sqPos(int s) { return {(s & 7) - 3.5f, 0, 3.5f - (s >> 3)}; }
static const Vector3 SUN = Vector3Normalize({0.50f, 1.0f, 0.32f});

// ------------------------------------------------------------------ render state
static PieceModel gPiece[2][7];
static Mesh gTile[3][4], gFrame, gIsland, gCube, gPartMesh;
static Shader gScene, gShadow, gPost;
static Material gMat;
static RenderTexture2D gRT{}, gUI{}, gShadowRT{};
static int iw = 640, ih = 360, gScale = 2, gPixelMode = 2;  // internal resolution
static int lWash, lReceive, lEye, lLpos, lLcol, lShadowTex, pDepth, pRes, pTime, pShockC, pShockR, pShockA, pFlash, pFlashCol, pVig;
static bool gShadowPass = false;

static RenderTexture2D makeRT(int w, int h) {  // like LoadRenderTexture, but with a samplable depth texture
    RenderTexture2D t{}; t.id = rlLoadFramebuffer(); rlEnableFramebuffer(t.id);
    t.texture = {rlLoadTexture(nullptr, w, h, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    t.depth = {rlLoadTextureDepth(w, h, false), w, h, 1, 19};
    rlFramebufferAttach(t.id, t.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    rlFramebufferAttach(t.id, t.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    rlFramebufferComplete(t.id); rlDisableFramebuffer();
    SetTextureFilter(t.texture, TEXTURE_FILTER_POINT); SetTextureWrap(t.texture, TEXTURE_WRAP_CLAMP); SetTextureWrap(t.depth, TEXTURE_WRAP_CLAMP);
    return t;
}
static void resizeRT(int w, int h) {
    static const int base[3] = {180, 240, 360};
    gScale = std::max(1, (int)roundf(h / (float)base[gPixelMode]));
    int nw = std::max(320, (w + gScale - 1) / gScale), nh = std::max(170, (h + gScale - 1) / gScale);
    if (gRT.id && nw == iw && nh == ih) return;
    if (gRT.id) { rlUnloadTexture(gRT.texture.id); rlUnloadFramebuffer(gRT.id); UnloadRenderTexture(gUI); }
    iw = nw; ih = nh; gRT = makeRT(iw, ih); gUI = LoadRenderTexture(iw, ih); SetTextureFilter(gUI.texture, TEXTURE_FILTER_POINT);
}
static void drawMesh(const Mesh& m, Matrix t, Color tint = WHITE) {
    gMat.shader = gShadowPass ? gShadow : gScene; gMat.maps[0].color = tint; DrawMesh(m, gMat, t);
}
static void glowCube(Vector3 p, float s, Color c) { if (gShadowPass) return; c.a = 0; drawMesh(gCube, MatrixMultiply(MatrixScale(s, s, s), MatrixTranslate(p.x, p.y, p.z)), c); }
static void bar(Vector3 a, Vector3 b, float w, Color c) {
    if (gShadowPass) return;
    Vector3 d = b - a; float len = Vector3Length(d); if (len < 0.001f) return; d = d * (1 / len);
    Vector3 u = Vector3Normalize(Vector3CrossProduct(fabsf(d.y) > 0.9f ? Vector3{1,0,0} : Vector3{0,1,0}, d)), v = Vector3CrossProduct(d, u), o = (a + b) * 0.5f;
    Matrix m = {u.x*w, v.x*w, d.x*len, o.x, u.y*w, v.y*w, d.y*len, o.y, u.z*w, v.z*w, d.z*len, o.z, 0, 0, 0, 1};
    drawMesh(gCube, m, c);
}
static void glowBar(Vector3 a, Vector3 b, float w, Color c) { c.a = 0; bar(a, b, w, c); }

// ------------------------------------------------------------------ effects
struct Wave3 { Vector3 c; float t, amp; };
struct Light { Vector3 p; Vector3 c; float t, len; };
struct Ring { Vector3 c; float t, len, speed; Color col; };
struct Particle {
    Vector3 p, v, axis, hv, c; float ang, spin, size, life, delay, hold, vort, vt, r0, a0, y0, grav; Color col; bool bounce, funnel;
};
static std::vector<Particle> parts; static const size_t MAXP = 5000;
static std::vector<Wave3> waves; static std::vector<Light> lights; static std::vector<Ring> rings;
static float gShake = 0, gFlash = 0, gSlow = 0, shockT = 9, shockAmp = 0; static Vector3 gFlashCol{1,1,1}, shockP{};
static float gTime = 0;

static float tileY(float x, float z) {
    float y = 0;
    for (auto& w : waves) { float r = hypotf(x - w.c.x, z - w.c.z), ph = r - 7 * w.t; if (fabsf(ph) < 1.2f) y += w.amp * cosf(ph / 1.2f * PI / 2) * expf(-r * 0.28f); }
    return y;
}
static void addLight(Vector3 p, Vector3 c, float len) { lights.push_back({p, c, 0, len}); if (lights.size() > 4) lights.erase(lights.begin()); }
static void shock(Vector3 p, float a) { shockP = p; shockT = 0; shockAmp = a; }
static Particle basePart(Vector3 p, Color c, float size) {
    Particle q{}; q.p = p; q.col = c; q.size = size; q.axis = rdir(); q.spin = frnd(-9, 9); q.life = frnd(2.6f, 4.6f); q.grav = 11; q.bounce = true; return q;
}
static void addPart(const Particle& q) { if (parts.size() < MAXP) parts.push_back(q); }
static void spark(Vector3 p, Color c, int n, float sp, float up = 1, float life = 0.7f) {
    c.a = 0;
    for (int i = 0; i < n; i++) { Particle q = basePart(p, c, frnd(0.03f, 0.07f)); q.v = rdir() * frnd(sp * 0.3f, sp); q.v.y = fabsf(q.v.y) * up; q.life = frnd(life * 0.4f, life); q.grav = 6; addPart(q); }
}
static void dust(Vector3 p, int n, float sp) {
    for (int i = 0; i < n; i++) { float a = frnd(0, 2 * PI); Particle q = basePart(p + Vector3{cosf(a) * 0.3f, 0.05f, sinf(a) * 0.3f}, {190, 180, 200, 255}, frnd(0.04f, 0.10f)); q.v = {cosf(a) * frnd(0.4f, 1) * sp, frnd(0.4f, 1.6f), sinf(a) * frnd(0.4f, 1) * sp}; q.grav = 2.5f; q.life = frnd(0.3f, 0.8f); addPart(q); }
}
using Init = std::function<void(Particle&, Vector3 local)>;
static void shatter(int type, int side, Matrix pose, const Init& f) {
    for (auto& v : gPiece[side][type].vox) { Particle q = basePart(Vector3Transform(v.p, pose), v.c, VX); f(q, v.p); addPart(q); }
}
static void updateFx(float dt) {
    for (auto& q : parts) {
        if (q.delay > 0) { q.delay -= dt; continue; }
        if (q.vort > 0 && q.funnel) {
            q.vort -= dt; float k = 1 - fmaxf(0, q.vort) / q.vt, y = q.y0 * (1 - k) + 2.6f * k, r = Lerp(q.r0, 0.18f + 0.34f * y, sm(0, 0.35f, k)); q.a0 += dt * 13; q.ang += q.spin * dt;
            q.p = {q.c.x + r * cosf(q.a0) + 0.1f * sinf(gTime * 5 + y * 2), y, q.c.z + r * sinf(q.a0)}; if (q.vort <= 0) q.v = q.v * 0.4f + Vector3{-sinf(q.a0) * 4.5f, 1.5f, cosf(q.a0) * 4.5f};
            continue;
        }
        if (q.vort > 0) {
            q.vort -= dt; float k = 1 - fmaxf(0, q.vort) / q.vt, r = q.r0 * (1 - k * k) + 0.04f; q.a0 += dt * (3 + 22 * k);
            Vector3 n{q.c.x + r * cosf(q.a0), q.y0 + (q.c.y - q.y0) * sm(0, 0.9f, k), q.c.z + r * sinf(q.a0)}; q.p = n; q.ang += q.spin * dt;
            continue;
        }
        if (q.hold > 0) { q.hold -= dt; q.p = q.p + q.hv * dt; continue; }
        q.life -= dt; q.v.y -= q.grav * dt; q.p = q.p + q.v * dt; q.ang += q.spin * dt;
        if (q.bounce && q.p.y < q.size / 2 + 0.01f && q.p.y > -0.35f && fabsf(q.p.x) < 4.5f && fabsf(q.p.z) < 4.5f && q.v.y < 0) {
            q.p.y = q.size / 2 + 0.01f; q.v.y *= -frnd(0.25f, 0.5f); q.v.x *= 0.68f; q.v.z *= 0.68f; q.spin *= 0.55f;
            if (fabsf(q.v.y) < 0.45f) { q.v.y = 0; q.spin = 0; }
        }
    }
    std::erase_if(parts, [](const Particle& q) { return q.life <= 0 || q.p.y < -14; });
    for (auto& w : waves) w.t += dt;
    std::erase_if(waves, [](const Wave3& w) { return w.t > 2; });
    for (auto& l : lights) l.t += dt;
    std::erase_if(lights, [](const Light& l) { return l.t > l.len; });
    for (auto& r : rings) r.t += dt;
    std::erase_if(rings, [](const Ring& r) { return r.t > r.len; });
    shockT += dt;
}
static void buildParticles() {
    static std::vector<float> v(MAXP * 108), n(MAXP * 108); static std::vector<unsigned char> c(MAXP * 144);
    static const std::vector<float> cv(gCube.vertices, gCube.vertices + 108), cn(gCube.normals, gCube.normals + 108);
    int k = 0;
    for (auto& q : parts) {
        float s = q.size * Clamp(q.life * 2.5f, 0, 1); Matrix R = MatrixRotate(q.axis, q.ang);
        for (int i = 0; i < 36; i++) {
            Vector3 a = Vector3Transform({cv[i*3], cv[i*3+1], cv[i*3+2]}, R), b = Vector3Transform({cn[i*3], cn[i*3+1], cn[i*3+2]}, R);
            int o = (k * 36 + i) * 3, u = (k * 36 + i) * 4;
            v[o] = a.x * s + q.p.x; v[o+1] = a.y * s + q.p.y; v[o+2] = a.z * s + q.p.z; n[o] = b.x; n[o+1] = b.y; n[o+2] = b.z;
            c[u] = q.col.r; c[u+1] = q.col.g; c[u+2] = q.col.b; c[u+3] = q.col.a;
        }
        k++;
    }
    gPartMesh.vertexCount = k * 36; gPartMesh.triangleCount = k * 12;
    if (k) { UpdateMeshBuffer(gPartMesh, 0, v.data(), k * 432, 0); UpdateMeshBuffer(gPartMesh, 2, n.data(), k * 432, 0); UpdateMeshBuffer(gPartMesh, 3, c.data(), k * 144, 0); }
}

// ------------------------------------------------------------------ game state
enum { M_CPU, M_TWO, M_WATCH, M_LEARN };
struct Game {
    Board b = Board::start(); std::vector<Board> hist; std::vector<Move> moves; std::vector<std::string> sans; std::vector<Move> legal;
    int mode = M_CPU, human = 1, level = 1; int sel = -1, hover = -1; Move promo{}; bool promoting = false;
    bool over = false; std::string result; int winner = 0; float overT = 0; bool kingGone = false;
} G;
static int optSide = 0, optLevel = 1, optMode = M_CPU; static bool optRemorse = false;
static std::string toastMsg; static float toastT = 9; static Color toastCol{};
static void toast(const std::string& s, Color c) { toastMsg = s; toastT = 0; toastCol = c; }
static const Color C_GUILT{110, 205, 255, 255}, C_GRACE{160, 255, 190, 255}; static bool gCine = true, gMenu = true, gOptions = false, gCheckSaid = false;

// Tutorial: state 0 = playing, 1 = solved, 2 = wrong move (resets shortly)
static struct { int i = 0, state = 0; float t = 0; Game stash; } T;
static bool learning() { return G.mode == M_LEARN; }

struct Anim {
    bool on = false, hit = false, burst = false, vicGone = false, landed = false, cap = false; Move m; Board prev; int atk = 0, vic = 0, side = 0, vside = 0, vicSq = 0;
    float t = 0, hitT = 0, endT = 0.4f, sparkAcc = 0, lift = 0; int style = 0, tick = 0; Vector3 A, B, V, dir, perp;
} A;
struct Pose { Vector3 p; float yaw = 0, tilt = 0, sx = 1, sy = 1; Vector3 axis{1, 0, 0}; };
static float faceYaw(int side) { return side == 0 ? PI : 0; }
static Matrix poseM(const Pose& o) {
    Matrix m = MatrixMultiply(MatrixScale(o.sx, o.sy, o.sx), MatrixRotateY(o.yaw));
    if (o.tilt) m = MatrixMultiply(m, MatrixRotate(o.axis, o.tilt));
    return MatrixMultiply(m, MatrixTranslate(o.p.x, o.p.y, o.p.z));
}

static Pose attackerPose(); static Pose victimPose(); static Vector3 headOf(const Pose& o, int side, int type);
#include "captures.hpp"

static Pose attackerPose() {
    Pose o; o.yaw = faceYaw(A.side); o.axis = A.perp; float t = A.t, h = A.hitT; Vector3 d = A.dir;
    if (!A.cap) {
        float k = sm(0, A.endT, t), H = A.atk == KNIGHT ? 1.3f : 0.45f; o.p = Vector3Lerp(A.A, A.B, k); o.p.y = H * 4 * k * (1 - k);
        o.tilt = 0.25f * sinf(k * 2 * PI); return o;
    }
    Vector3 strike = A.V - d * 0.62f;
    switch (A.style) {
        default: newAttackerPose(o); break;
        case ST_UPPERCUT: {
            float c = sm(0, 0.35f, t), k = powf(ramp(0.35f, h, t), 2);
            o.p = Vector3Lerp(A.A - d * (0.22f * c), strike, k); o.sy = 1 - 0.3f * c * (1 - k); o.tilt = 0.35f * c * (1 - ramp(h - 0.08f, h, t));
            if (t > h) { float u = ramp(h, h + 0.35f, t); o.tilt = -0.7f * sinf(u * PI); o.p.y = 0.35f * sinf(u * PI); o.sy = 1 + 0.2f * sinf(u * PI); float g = sm(h + 0.5f, h + 0.95f, t); o.p = o.p + (A.B - strike) * g; o.p.y += 0.3f * sinf(g * PI); }
            break; }
        case ST_STOMP: {
            float c = sm(0, 0.3f, t), k = ramp(0.3f, h, t); o.p = Vector3Lerp(A.A, A.B, k); o.p.y = 3.2f * 4 * k * (1 - k); if (k > 0.5f) o.p.y = 3.2f * (1 - powf(2 * k - 1, 3));
            o.sy = t < 0.3f ? 1 - 0.3f * c : 1 + 0.15f * sinf(k * PI); o.tilt = 2 * PI * sm(0.1f, 0.85f, k);
            if (t > h) { float u = t - h; o.p.y = 0; o.tilt = 0; o.sy = 1 - 0.35f * expf(-u * 7) * cosf(u * 22); o.sx = 1 + 0.25f * expf(-u * 7) * cosf(u * 22); }
            break; }
        case ST_BEAM: {
            float up = sm(0, 0.6f, t), k = sm(h + 0.75f, h + 1.35f, t); o.p = Vector3Lerp(A.A, A.B, k); o.p.y = 0.9f * up * (1 - sm(h + 1.2f, h + 1.6f, t)) + 0.04f * sinf(t * 9) * up * (1 - k);
            if (t > h && t < h + 0.6f) o.p = o.p - d * 0.1f + rdir() * 0.015f;
            o.tilt = 0.28f * up * (1 - k); break; }
        case ST_RAM: {
            float c = sm(0, 0.45f, t), k = powf(ramp(0.45f, h, t), 2.2f); o.p = Vector3Lerp(A.A - d * (0.35f * c), strike, k); o.tilt = -0.18f * c * (1 - k) + 0.25f * k;
            if (t < 0.45f) o.p = o.p + A.perp * (0.03f * sinf(t * 95));
            if (t > h) { float u = sm(h, h + 0.35f, t); o.p = Vector3Lerp(strike, A.B, u); o.tilt = 0.25f * (1 - u) - 0.12f * sinf(ramp(h + 0.3f, h + 0.6f, t) * PI); }
            break; }
        case ST_BLACKHOLE: {
            float up = sm(0, 0.7f, t), k = sm(h + 1.15f, h + 1.75f, t); o.p = Vector3Lerp(A.A, A.B, k); o.p.y = 1.25f * up * (1 - sm(h + 1.5f, h + 1.95f, t)) + 0.05f * sinf(t * 7) * up * (1 - k);
            o.yaw += 2 * PI * 3 * sm(0, h + 1.9f, t); break; }
        case ST_SWORD: {
            float c = sm(0, 0.5f, t), k = powf(ramp(0.5f, h, t), 2); o.p = Vector3Lerp(A.A, strike, k); o.p.y = 0.5f * c * (1 - k); o.tilt = -0.4f * c * (1 - k) + 0.45f * k;
            if (t > h) { o.tilt = 0.45f * (1 - sm(h, h + 0.4f, t)); o.yaw += 2 * PI * sm(h - 0.02f, h + 0.45f, t); float g = sm(h + 0.75f, h + 1.25f, t); o.p = Vector3Lerp(strike, A.B, g); o.p.y = 0.35f * sinf(g * PI); }
            break; }
    }
    return o;
}
static Pose victimPose() {
    Pose o; o.p = A.V; o.yaw = faceYaw(A.vside); o.axis = A.perp; float t = A.t, h = A.hitT;
    float fear = sm(0.1f, h, t) * 0.025f; o.p.x += fear * sinf(t * 70); o.p.z += fear * cosf(t * 83);
    if (A.style == ST_UPPERCUT && t > h) { float u = t - h; o.p = A.V + A.dir * (0.9f * u); o.p.y = 5.6f * u - 4.2f * u * u; o.tilt = 13 * u; }
    if (A.style == ST_STOMP) o.sy = 1 - 0.75f * ramp(h - 0.05f, h, t), o.sx = 1 + 0.6f * ramp(h - 0.05f, h, t);
    if (A.style == ST_BLACKHOLE) { o.p.y = 0.8f * sm(0.5f, h, t); o.tilt = 0.5f * sm(0.5f, h, t); o.yaw += 3 * sm(0.5f, h, t); }
    newVictimPose(o);
    return o;
}
static Vector3 headOf(const Pose& o, int side, int type) { return Vector3Transform({0, gPiece[side][type].h * 0.9f, 0}, poseM(o)); }

static void bang(Vector3 p, float s, Vector3 light) { gShake = fmaxf(gShake, 0.22f * s); gFlash = fmaxf(gFlash, 0.45f * s); gFlashCol = light; gSlow = 0.38f; shock(p, s); addLight(p + Vector3{0, 0.6f, 0}, light * (6 * s), 0.6f); }

static void onHit() {
    Vector3 V = A.V, mid = V + Vector3{0, 0.6f, 0}, d = A.dir; Matrix P = poseM(victimPose()); float H = gPiece[A.vside][A.vic].h;
    switch (A.style) {
        default: newOnHit(); break;
        case ST_UPPERCUT: play(S_HIT, 1.2f); spark(mid, {255, 230, 140, 0}, 24, 4); gShake = 0.10f; gSlow = 0.15f; addLight(mid, {4, 3, 1.5f}, 0.3f); break;  // launches, bursts later
        case ST_STOMP:
            A.vicGone = true; play(S_STOMP); play(S_SHATTER, 0.9f); bang(V, 1.2f, {1, 0.85f, 0.6f}); waves.push_back({V, 0, 0.55f}); dust(V, 60, 4); rings.push_back({V, 0, 0.7f, 7, {255, 220, 130, 0}});
            shatter(A.vic, A.vside, P, [&](Particle& q, Vector3) { Vector3 r = q.p - V; r.y = 0; r = Vector3Normalize(r + rdir() * 0.05f); q.v = r * frnd(2, 7); q.v.y = frnd(1, 5.5f); });
            break;
        case ST_BEAM:
            A.vicGone = true; play(S_BEAM); gFlash = 0.35f; gFlashCol = {1, 1, 0.85f}; gShake = 0.08f; gSlow = 0.3f; shock(mid, 0.7f);
            shatter(A.vic, A.vside, P, [&](Particle& q, Vector3 l) { q.delay = 0.08f + 0.75f * (1 - l.y / H) + frnd(0, 0.07f); q.v = d * frnd(0.2f, 1.1f) + rdir() * 0.45f; q.v.y = frnd(0.3f, 1.2f); q.grav = -frnd(1.2f, 3.0f); q.life = frnd(0.9f, 1.9f); q.bounce = false; if (frnd() < 0.45f) { q.col = {255, 236, 150, 30}; } });
            break;
        case ST_RAM:
            A.vicGone = true; play(S_STOMP, 1.2f); play(S_SHATTER); bang(mid, 1.15f, {1, 0.7f, 0.45f}); dust(V, 30, 2.5f);
            shatter(A.vic, A.vside, P, [&](Particle& q, Vector3 l) { float k = frnd(0.25f, 1); q.v = d * (9.5f * k) + rdir() * (1.8f + 1.5f * (1 - k)) + A.perp * (l.x * 5); q.v.y += frnd(0.5f, 4.0f); });
            break;
        case ST_BLACKHOLE:
            A.vicGone = true; play(S_ZAP); gFlash = 0.5f; gFlashCol = {0.85f, 0.6f, 1}; gShake = 0.10f; gSlow = 0.2f;
            shatter(A.vic, A.vside, P, [&](Particle& q, Vector3) { Vector3 r = q.p - V; q.c = V + Vector3{0, 1.35f, 0}; q.vt = q.vort = 1.05f + frnd(0, 0.04f); q.r0 = hypotf(r.x, r.z) + frnd(0.1f, 1.0f); q.a0 = atan2f(r.z, r.x); q.y0 = q.p.y; q.v = rdir() * frnd(2.5f, 8); q.life = frnd(1.2f, 2.8f); if (frnd() < 0.35f) q.col = {200, 110, 255, 20}; });
            break;
        case ST_SWORD: {
            A.vicGone = true; play(S_SLASH); bang(mid, 0.8f, {1, 0.9f, 0.5f}); float ps = frnd() < 0.5f ? -1 : 1;
            shatter(A.vic, A.vside, P, [&](Particle& q, Vector3 l) { bool top = l.y - H * 0.5f + 0.75f * ps * (q.p.x - V.x) * A.perp.x + 0.75f * ps * (q.p.z - V.z) * A.perp.z > 0;
                q.hold = top ? 0.70f : 0.78f; q.hv = top ? A.perp * (-ps * 0.62f) + Vector3{0, -0.42f * 0.9f + 0.12f, 0} : Vector3{}; q.v = top ? A.perp * (-ps * frnd(0.8f, 2.2f)) + rdir() * 0.8f : rdir() * frnd(0.5f, 2.0f); if (!top) q.v.y = fabsf(q.v.y); if (fabsf(l.y - H * 0.5f + 0.75f * ps * ((q.p.x - V.x) * A.perp.x + (q.p.z - V.z) * A.perp.z)) < 0.05f) q.col = {255, 220, 110, 0}; });
            break; }
    }
}
static void onBurst() {  // second beat of the capture
    Vector3 c;
    if (A.style == ST_UPPERCUT) {
        Pose vp = victimPose(); c = vp.p + Vector3{0, 0.4f, 0}; A.vicGone = true; play(S_SHATTER, 1.15f); bang(c, 1, {1, 0.75f, 0.4f});
        shatter(A.vic, A.vside, poseM(vp), [&](Particle& q, Vector3) { q.v = Vector3Normalize(q.p - c + rdir() * 0.1f) * frnd(2, 6.5f); q.v.y += 1.5f; });
        spark(c, {255, 200, 90, 0}, 60, 7, 1, 0.9f);
    } else if (A.style == ST_BLACKHOLE) { c = A.V + Vector3{0, 1.35f, 0}; play(S_SHATTER, 0.8f); bang(c, 1.2f, {0.8f, 0.45f, 1}); spark(c, {210, 130, 255, 0}, 90, 8, 1, 1); waves.push_back({A.V, 0, 0.25f}); rings.push_back({A.V, 0, 0.6f, 7, {200, 110, 255, 0}}); }
    else if (A.style > ST_SWORD) newOnBurst();
    else if (A.style == ST_SWORD) { play(S_HIT, 0.7f); gShake = 0.12f; dust(A.V, 25, 2); }
}

static std::vector<uint64_t> pastKeys() { std::vector<uint64_t> k; for (auto& h : G.hist) k.push_back(h.key); k.push_back(G.b.key); return k; }
struct Brain {
    Search s; Worker th; std::atomic<bool> done{false}; bool busy = false; Move result;
    void start() { cancel(); s.stop = false; done = false; busy = true; th.start([this, b = G.b, k = pastKeys(), l = G.level] { result = s.think(b, k, l); done = true; }); }
    void cancel() { if (th.joinable()) { s.stop = true; th.join(); } busy = false; done = false; }
    ~Brain() { cancel(); }
};
static std::unique_ptr<Brain> brain;

static float yawGoal = 0;  // camera yaw target; newGame points it at the human side
static bool humanTurn() { if (learning()) return !G.over && !T.state && LESSONS[T.i].goal != READ; return !G.over && (G.mode == M_TWO || (G.mode == M_CPU && G.b.stm == G.human)); }
static void finish(int w, const char* why) { G.over = true; G.winner = w; G.result = why; G.overT = 0; }
static void refreshLesson() {  // the learner keeps moving until the goal is met
    const Goal goal = LESSONS[T.i].goal; Board& b = G.b; G.sel = -1; G.promoting = false; T.t = 0;
    if (!G.moves.empty()) {
        Move m = G.moves.back(); bool left = false; for (int8_t p : b.sq) left |= p < 0 && p != -KING;
        bool mate = b.inCheck(b.stm) && b.legal().empty();
        bool ok = goal == CAPTURE_ALL ? !left : goal == ANY_MOVE ? true : goal == MATE ? mate : goal == CASTLE ? (m.flags & F_CASTLE) != 0 : goal == PROMOTE ? m.promo != 0 : (m.flags & F_EP) != 0;
        if (ok) { T.state = 1; if (mate) finish(1, "CHECKMATE"); return; }
        if (goal != CAPTURE_ALL && goal != PROMOTE) { T.state = 2; return; }
        b.stm = 1; b.ep = -1; b.rekey(); G.sel = m.to;
    } else if (LESSONS[T.i].hero[0]) G.sel = (LESSONS[T.i].hero[0] - 'a') + 8 * (LESSONS[T.i].hero[1] - '1');
    G.legal = b.legal(); gCheckSaid = !b.inCheck(b.stm);
    if (G.legal.empty() && goal != READ) T.state = 2;
}
static void refresh() {
    if (learning()) { refreshLesson(); return; }
    G.legal = G.b.legal(); G.sel = -1; G.promoting = false; bool chk = G.b.inCheck(G.b.stm); auto k = pastKeys();
    if (G.legal.empty()) finish(chk ? -G.b.stm : 0, chk ? "CHECKMATE" : "STALEMATE");
    else if (G.b.insufficient()) finish(0, "DRAW: MATERIAL");
    else if (G.b.half >= 100) finish(0, "DRAW: 50 MOVES");
    else if (std::count(k.begin(), k.end(), G.b.key) >= 3) finish(0, "DRAW: REPETITION");
    else { G.over = false; G.kingGone = false; }
    gCheckSaid = !chk;
}
static void clearFx() { parts.clear(); waves.clear(); rings.clear(); lights.clear(); A.on = false; gSlow = gFlash = gShake = 0; shockT = 9; }
static void newGame(const Board& b = Board::start()) {
    brain->cancel(); clearFx(); G.b = b; if (optRemorse) G.b.setRemorse(true); G.hist.clear(); G.moves.clear(); G.sans.clear(); G.mode = optMode; G.level = optLevel;
    G.human = optSide == 0 ? 1 : optSide == 1 ? -1 : (rand() & 1 ? 1 : -1); yawGoal = (G.mode == M_CPU && G.human < 0) ? PI : 0; refresh();
}
static void loadLesson(int i) {
    if (!learning()) { brain->cancel(); T.stash = G; }  // keep the current game for later
    clearFx(); G = Game{}; G.mode = M_LEARN; G.b = Board::fromFen(LESSONS[i].fen); T.i = i; toastT = 9;
    if (LESSONS[i].remorse) { G.b.setRemorse(true); if (const char* q = LESSONS[i].guilty; *q) G.b.setGuilt(q[0] - 'a' + 8 * (q[1] - '1'), true); } T.state = 0; yawGoal = 0; refresh();
}
static void leaveLessons() { if (!learning()) return; clearFx(); G = T.stash; G.sel = -1; G.promoting = false; T.state = 0; yawGoal = (G.mode == M_CPU && G.human < 0) ? PI : 0; gMenu = true; }
static void doMove(Move m) {
    G.sans.push_back(san(G.b, m)); G.hist.push_back(G.b); G.moves.push_back(m);
    A = Anim{}; A.on = true; A.m = m; A.prev = G.b; int p = G.b.sq[m.from]; A.atk = abs(p); A.side = p > 0 ? 0 : 1;
    A.vicSq = (m.flags & F_EP) ? m.to - 8 * G.b.stm : m.to; int v = G.b.sq[A.vicSq]; A.cap = v != 0; A.vic = abs(v); A.vside = v > 0 ? 0 : 1;
    A.A = sqPos(m.from); A.B = sqPos(m.to); A.V = sqPos(A.vicSq); Vector3 toV = (A.cap ? A.V : A.B) - A.A; A.dir = Vector3Normalize(toV); A.perp = Vector3CrossProduct({0, 1, 0}, A.dir);
    if (A.cap) { A.style = nextStyle(); const StyleInfo& st = STYLES[A.style]; A.hitT = st.hit; A.endT = st.end; play(st.sound, st.pitch); }
    else A.endT = A.atk == KNIGHT ? 0.5f : 0.38f;
    G.b.play(m); refresh();
}
static void undo() {
    if (A.on || G.hist.empty() || learning()) return;
    brain->cancel(); clearFx();
    int n = (G.mode == M_CPU && G.b.stm == G.human && G.hist.size() >= 2) ? 2 : 1;
    if (G.mode == M_CPU && n == 1 && G.b.stm == G.human) return;
    while (n--) { G.b = G.hist.back(); G.hist.pop_back(); G.moves.pop_back(); G.sans.pop_back(); }
    G.over = false; G.kingGone = false; refresh(); play(S_SEL, 0.7f);
}

// ------------------------------------------------------------------ camera
static float camYaw = 0, camPitch = 0.95f, camDist = 12.4f, cineK = 0, cineYaw = 0; static Vector3 cineT{}; static Camera3D cam{};
static float wrapPi(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
static void updateCamera(float dt) {
    camYaw += wrapPi(yawGoal - camYaw) * (1 - expf(-dt * 5));
    bool c = gCine && !gMenu && !learning() && ((A.on && A.cap) || (G.over && G.winner && G.overT < 3.2f && !A.on));
    if (c && cineK < 0.02f) { float y1 = atan2f(A.perp.x, A.perp.z), y2 = y1 + PI; cineYaw = fabsf(wrapPi(y1 - camYaw)) < fabsf(wrapPi(y2 - camYaw)) ? y1 : y2; cineYaw = camYaw + wrapPi(cineYaw - camYaw) * 0.6f; }
    if (c) { if (A.on && !A.vicGone) A.lift = fmaxf(Clamp(victimPose().p.y * 0.55f, 0, 2), A.style == ST_UFO ? 0.9f : A.style == ST_PORTAL && A.hit ? 0.8f : A.style == ST_METEOR || A.style == ST_ANVIL ? 0.5f : 0); Vector3 t = A.on ? Vector3Lerp(A.V, A.A, 0.2f) + Vector3{0, 0.55f + A.lift, 0} : sqPos(G.b.king[G.winner > 0 ? 1 : 0]) + Vector3{0, 0.6f, 0}; cineT = cineK < 0.02f ? t : Vector3Lerp(cineT, t, 1 - expf(-dt * 6)); cineYaw += dt * 0.16f; }
    bool want = c && !(A.on && A.t > A.endT - 0.35f); cineK += ((want ? 1.0f : 0.0f) - cineK) * (1 - expf(-dt * (want ? 5 : 4)));
    float k = cineK, yaw = camYaw + wrapPi(cineYaw - camYaw) * k, pitch = Lerp(camPitch, 0.62f, k), dist = Lerp(camDist, 6.2f, k);
    Vector3 t = Vector3Lerp({0.55f * sinf(camYaw), -0.1f, 0.55f * cosf(camYaw)}, cineT, k);
    if (learning() && !gMenu) { Vector3 right{cosf(yaw), 0, -sinf(yaw)}; 
        // Centre the board in the space right of the 162px lesson panel, backing off until it fits.
        float f = 162.0f / iw, perUnit = tanf(21 * DEG2RAD) * iw / ih, need = fmaxf(14, 5.9f / (1 - f) / perUnit);
        dist = need * camDist / 12.4f; t = t - right * (f * need * perUnit); }
    if (gMenu) { yaw = gTime * 0.15f; pitch = 0.5f; dist = 11.5f; Vector3 r{cosf(yaw), 0, -sinf(yaw)}; t = Vector3{0, 0.2f, 0} - r * 2.2f; }
    cam.position = t + Vector3{cosf(pitch) * sinf(yaw), sinf(pitch), cosf(pitch) * cosf(yaw)} * dist;
    Vector3 j = rdir() * gShake; cam.position = cam.position + j; cam.target = t + j * 0.6f; cam.up = {0, 1, 0}; cam.fovy = 42; cam.projection = CAMERA_PERSPECTIVE;
}

// ------------------------------------------------------------------ simulation
static void updateGame(float dt, float real) {
    if (A.on) {
        A.t += dt; float h = A.hitT;
        if (A.cap) {
            if (!A.hit && A.t >= h) { A.hit = true; onHit(); }
            float bt = h + STYLES[A.style].burst;
            if (A.hit && !A.burst && A.t >= bt) { A.burst = true; onBurst(); }
            A.sparkAcc += dt;
            while (A.sparkAcc > 0.02f) {
                A.sparkAcc -= 0.02f; newTick(); Pose o = attackerPose(); Vector3 hd = headOf(o, A.side, A.atk);
                if ((A.style == ST_BEAM || A.style == ST_BLACKHOLE) && A.t < h) { Vector3 r = rdir() * 0.8f; Color c = A.style == ST_BEAM ? Color{255, 240, 150, 0} : Color{200, 110, 255, 0}; Particle q = basePart(hd + r, c, 0.05f); q.v = r * -2.6f; q.grav = 0; q.life = 0.32f; q.bounce = false; addPart(q); }
                if (A.style == ST_RAM && A.t > 0.45f && A.t < h) dust(o.p, 2, 0.9f);
                if (A.style == ST_STOMP && A.t > 0.3f && A.t < h) { Particle q = basePart(o.p + rdir() * 0.2f, PAL[A.side].accent, 0.06f); q.grav = 1; q.life = 0.5f; q.col.a = 60; addPart(q); }
                if (A.style == ST_BEAM && A.t > h && A.t < h + 0.6f) spark(A.V + Vector3{0, 0.6f, 0}, {255, 245, 180, 0}, 2, 4, 1, 0.4f);
                if (A.style == ST_BLACKHOLE && A.t > h && A.t < h + 1.0f) { if (rand() % 6 == 0) addLight(A.V + Vector3{0, 1.35f, 0}, {3, 1.2f, 5}, 0.15f); }
            }
            if ((A.style == ST_BEAM) && A.t > h && A.t < h + 0.6f && lights.size() < 3) addLight(A.V + Vector3{0, 0.8f, 0}, {4, 3.6f, 2}, 0.2f);
        }
        if (A.t >= A.endT) {
            A.on = false; if (!A.cap || A.style != ST_STOMP) play(S_MOVE, A.atk == PAWN ? 1.2f : 1 - A.atk * 0.04f);
            dust(A.B, 8, 1);
            if (G.b.remorse) {
                static const char* NM[7] = {"", "PAWN", "KNIGHT", "BISHOP", "ROOK", "QUEEN", "KING"}; int freed = 0;
                if (A.cap) { toast(TextFormat("THE %s FEELS GUILTY", NM[A.atk]), C_GUILT); play(S_GUILT); }
                for (int s = 0; s < 64; s++) if (A.prev.guilty(s) && s != A.m.from && s != A.vicSq && !G.b.guilty(s)) {
                    Vector3 p = sqPos(s); freed++; spark(p + Vector3{0, 0.5f, 0}, {255, 240, 170, 0}, 40, 3, 1.6f, 1.0f); rings.push_back({p, 0, 0.6f, 1.6f, {255, 240, 170, 0}}); addLight(p + Vector3{0, 1, 0}, {4, 4, 2.5f}, 0.9f);
                }
                if (freed) { toast(freed > 1 ? TextFormat("%d PIECES FORGIVEN", freed) : "FORGIVEN!", C_GRACE); play(S_FORGIVE); }
            }
            if (A.m.promo) { play(S_WIN, 1.4f); spark(A.B + Vector3{0, 0.6f, 0}, {255, 220, 110, 0}, 90, 5, 1.6f, 1.1f); addLight(A.B + Vector3{0, 1, 0}, {6, 5, 2}, 0.8f); rings.push_back({A.B, 0, 0.6f, 4, {255, 220, 110, 0}}); }
        }
    } else {
        if (learning() && T.state) {
            if (T.t == 0) play(T.state == 1 ? S_CHECK : S_HIT, T.state == 1 ? 1.3f : 0.6f);
            T.t += dt; if (T.state == 2 && T.t > 1.3f) loadLesson(T.i);
        }
        if (!gCheckSaid) { gCheckSaid = true; play(S_CHECK); }
        if (G.over) {
            float p = G.overT; G.overT += dt;
            if (G.winner) {
                int ls = G.winner > 0 ? 1 : 0; Vector3 k = sqPos(G.b.king[ls]);
                if (p < 1.5f && G.overT >= 1.5f) {
                    G.kingGone = true; play(S_STOMP, 0.8f); play(S_SHATTER, 0.7f); bang(k, 1.4f, {1, 0.5f, 0.4f}); waves.push_back({k, 0, 0.5f}); rings.push_back({k, 0, 0.9f, 7, {255, 90, 90, 0}});
                    Pose o; o.p = k; o.yaw = faceYaw(ls); o.tilt = 1.45f; shatter(KING, ls, poseM(o), [&](Particle& q, Vector3) { q.v = rdir() * frnd(2, 7); q.v.y = fabsf(q.v.y) + 2; });
                }
                if (p < 2.3f && G.overT >= 2.3f) play(S_WIN);
                if (G.overT > 2.2f && G.overT < 9 && frnd() < real * 2.2f) { Color cs[5] = {{255,200,80,0},{255,90,130,0},{110,220,255,0},{150,255,140,0},{200,130,255,0}}; Color c = cs[rand() % 5]; Vector3 q{frnd(-5, 5), frnd(2.2f, 4.5f), frnd(-5, 5)}; spark(q, c, 55, 4, 1, 1.3f); addLight(q, {c.r / 90.f, c.g / 90.f, c.b / 90.f}, 0.4f); play(S_HIT, 1.7f); }
            }
        } else if (!gMenu && !learning() && !humanTurn() && !brain->busy) brain->start();
        if (!gMenu && brain->busy && brain->done) { Move m = brain->result; brain->cancel(); if (m.valid()) doMove(m); }
    }
    if (A.on && !gMenu && !learning() && !humanTurn() && !G.over && !brain->busy) brain->start();  // think during the animation
    if (!A.on && G.b.guilt) for (int s = 0; s < 64; s++) if (G.b.guilty(s) && frnd() < real * 1.6f) {  // tears
        float a = frnd(0, 2 * PI); Particle q = basePart(sqPos(s) + Vector3{0.2f * cosf(a), gPiece[G.b.sq[s] > 0 ? 0 : 1][abs(G.b.sq[s])].h * 0.8f, 0.2f * sinf(a)}, {90, 200, 255, 40}, 0.06f);
        q.v = {0.5f * cosf(a), 0.5f, 0.5f * sinf(a)}; q.grav = 5; q.life = 0.9f; addPart(q);
    }
    updateFx(dt);
    gShake *= expf(-real * 5); gFlash *= expf(-real * 9); gSlow = fmaxf(0, gSlow - real);
}

// ------------------------------------------------------------------ 3D drawing
static void drawPiece(int code, const Pose& o, Color tint = WHITE) { drawMesh(gPiece[code > 0 ? 0 : 1][abs(code)].mesh, poseM(o), tint); }
static void drawGuilt(Pose& o, Color& tint) {  // slumped, gloomy, with a slow blue ring round its feet
    o.sy *= 0.93f + 0.015f * sinf(gTime * 2 + o.p.x); tint = {178, 170, 205, tint.a};
    for (int i = 0; i < 12; i++) { float a = i * PI / 6 + gTime * 0.5f; glowCube(o.p + Vector3{0.45f * cosf(a), 0.09f, 0.45f * sinf(a)}, i % 3 ? 0.08f : 0.13f, {60, 190, 255, 0}); }
}
static void drawPieces() {
    const Board& b = A.on ? A.prev : G.b;
    for (int s = 0; s < 64; s++) {
        int p = b.sq[s]; if (!p) continue;
        if (A.on && (s == A.m.from || (A.cap && s == A.vicSq))) continue;
        Pose o; o.p = sqPos(s); o.yaw = faceYaw(p > 0 ? 0 : 1); o.p.y = tileY(o.p.x, o.p.z); Color tint = WHITE;
        if (A.on && (A.m.flags & F_CASTLE)) { int base = A.m.to & 56; bool ks = (A.m.to & 7) == 6; if (s == base + (ks ? 7 : 0)) { float k = sm(0.05f, A.endT, A.t); o.p = Vector3Lerp(o.p, sqPos(base + (ks ? 5 : 3)), k); } }
        if (!A.on && G.over && G.winner && abs(p) == KING && (p > 0) != (G.winner > 0)) { if (G.kingGone) continue; float k = ramp(0.5f, 1.1f, G.overT); o.tilt = 1.45f * k * k; o.p.x += 0.02f * sinf(G.overT * 60) * (1 - k); }
        if (s == G.sel && !A.on) { o.p.y += 0.16f + 0.05f * sinf(gTime * 5); tint = {255, 255, 255, 235}; }
        else if (!A.on && G.sel >= 0 && s == G.hover) for (auto& m : G.legal) if (m.from == G.sel && m.to == s) { o.p.x += 0.02f * sinf(gTime * 60); break; }
        if (b.guilty(s)) drawGuilt(o, tint);
        drawPiece(p, o, tint);
    }
    if (A.on) { Pose ap = attackerPose(); Color tint = WHITE; if (A.prev.guilty(A.m.from)) drawGuilt(ap, tint); drawPiece(A.side ? -A.atk : A.atk, ap, tint); if (A.cap && !A.vicGone) { Vector4 w = victimWash(), none{}; SetShaderValue(gScene, lWash, &w, SHADER_UNIFORM_VEC4); drawPiece(A.vside ? -A.vic : A.vic, victimPose(), victimTint()); SetShaderValue(gScene, lWash, &none, SHADER_UNIFORM_VEC4); } }
    if (!parts.empty()) drawMesh(gPartMesh, MatrixIdentity());
}
static void lightning(Vector3 a, Vector3 b, unsigned seed) {
    Vector3 prev = a; const int N = 9;
    for (int i = 1; i <= N; i++) { Vector3 p = Vector3Lerp(a, b, i / (float)N); if (i < N) p = p + Vector3{hash3(seed, i, 1) - 0.5f, hash3(seed, i, 2) - 0.5f, hash3(seed, i, 3) - 0.5f} * 0.55f; glowBar(prev, p, 0.05f, {225, 170, 255, 0}); prev = p; }
}
static void drawFxGlow() {
    float t = A.t, h = A.hitT;
    if (A.on && A.cap) {
        Pose o = attackerPose(); Vector3 hd = headOf(o, A.side, A.atk);
        newProps();
        if (A.style == ST_BEAM) { float k = sm(0.2f, h, t); if (t < h) glowCube(hd, 0.28f * k + 0.03f * sinf(t * 60), {255, 240, 160, 0}); else if (t < h + 0.65f) { float w = (0.17f + 0.04f * sinf(t * 90)) * (1 - ramp(h + 0.5f, h + 0.65f, t)); Vector3 e = A.V + Vector3{0, 0.5f, 0}; glowBar(hd, e, w, {255, 250, 215, 0}); for (int i = 0; i < 14; i++) { float u = i / 14.0f, a = u * 14 - t * 24; Vector3 c = Vector3Lerp(hd, e, u); glowCube(c + A.perp * (cosf(a) * 0.2f) + Vector3{0, sinf(a) * 0.2f, 0}, 0.055f, {255, 205, 90, 0}); } glowCube(e, 0.3f, {255, 250, 215, 0}); } }
        if (A.style == ST_BLACKHOLE) {
            float k = sm(0.2f, h, t); Vector3 c = A.V + Vector3{0, 1.35f, 0};
            if (t < h) glowCube(hd + Vector3{0, 0.2f, 0}, 0.24f * k, {205, 120, 255, 0});
            else if (t < h + 1.05f) { unsigned s = (unsigned)(t * 28); lightning(hd, c, s); if (s % 3) lightning(hd, c + Vector3{0, -0.5f, 0}, s + 99); if (s % 2) lightning(c + Vector3{0, 4.5f, 0}, c, s + 7); glowCube(c, 0.10f + 0.28f * ramp(h, h + 1.0f, t), {70, 10, 110, 0}); for (int i = 0; i < 18; i++) { float a = i * 0.349f + t * 7, r = 0.95f - 0.45f * ramp(h, h + 1.0f, t); glowCube(c + Vector3{cosf(a) * r, sinf(a * 2) * 0.08f, sinf(a) * r}, 0.06f, {205, 120, 255, 0}); } }
        }
        if (A.style == ST_SWORD) { if (t < h && t > 0.2f) glowBar(hd, hd + Vector3{0, 0.9f * sm(0.2f, 0.5f, t), 0} - A.dir * 0.5f, 0.08f, {255, 225, 120, 0}); float u = ramp(h - 0.05f, h + 0.28f, t); if (u > 0 && u < 1) for (int i = 0; i < 26; i++) { float v = i / 25.0f; if (v > u * 2.2f || v < u * 2.2f - 1.2f) continue; float a = -1.5f + 3.0f * v; Vector3 c = A.V + Vector3{0, 0.65f + 0.8f * sinf(a), 0} + A.perp * (1.25f * sinf(a)) - A.dir * (0.45f * cosf(a)); glowCube(c, 0.17f * sinf(v * PI) + 0.03f, {255, 235, 150, 0}); } }
    }
    for (auto& r : rings) { float R = 0.4f + r.speed * r.t, k = 1 - r.t / r.len; int n = (int)(R * 14) + 8; for (int i = 0; i < n; i++) { float a = i * 2 * PI / n, x = r.c.x + R * cosf(a), z = r.c.z + R * sinf(a); if (fabsf(x) < 4.5f && fabsf(z) < 4.5f) glowCube({x, 0.08f + tileY(x, z), z}, 0.11f * k + 0.02f, r.col); } }
}
static void drawBoard() {
    float one = 1, zero = 0; SetShaderValue(gScene, lReceive, &one, SHADER_UNIFORM_FLOAT);
    int chk = (!A.on && G.b.inCheck(G.b.stm)) ? G.b.king[G.b.stm > 0 ? 0 : 1] : -1; Move last = G.moves.empty() ? Move{} : G.moves.back();
    for (int s = 0; s < 64; s++) {
        int tile = !(((s & 7) + (s >> 3)) & 1); Vector3 p = sqPos(s); Color tint = WHITE; const bool dk = tile;
        if (!gMenu) {
            if (last.valid() && (s == last.from || s == last.to)) { tint = dk ? Color{196, 138, 58, 255} : Color{238, 190, 92, 255}; tile = 2; }
            if (s == G.sel) { tint = dk ? Color{84, 176, 118, 255} : Color{136, 240, 164, 255}; tile = 2; }
            if (learning() && G.sel >= 0 && !A.on) for (auto& m : G.legal) if (m.from == G.sel && m.to == s) { tint = dk ? Color{110, 196, 140, 255} : Color{176, 255, 190, 255}; tile = 2; break; }
            if (s == chk) { int k = (int)(90 + 60 * sinf(gTime * 8)); tint = {255, (unsigned char)k, (unsigned char)k, 170}; tile = 2; }
            if (s == G.hover && humanTurn() && !A.on) tint = ColorBrightness(tint, -0.14f);
        }
        drawMesh(gTile[tile][(s * 7 + (s >> 3)) & 3], MatrixTranslate(p.x, tileY(p.x, p.z), p.z), tint);
    }
    SetShaderValue(gScene, lReceive, &one, SHADER_UNIFORM_FLOAT); drawMesh(gFrame, MatrixIdentity());
    SetShaderValue(gScene, lReceive, &zero, SHADER_UNIFORM_FLOAT); drawMesh(gIsland, MatrixIdentity());
    if (G.sel >= 0 && !A.on) for (auto& m : G.legal) if (m.from == G.sel && (!m.promo || m.promo == QUEEN)) {
        Vector3 p = sqPos(m.to); bool cap = G.b.sq[m.to] || (m.flags & F_EP); float b = 0.02f * sinf(gTime * 5 + m.to);
        if (!cap) glowCube({p.x, 0.07f + b, p.z}, m.to == G.hover ? 0.28f : 0.17f, {120, 245, 160, 0});
        else for (int i = 0; i < 4; i++) { float sx = i & 1 ? 1 : -1, sz = i & 2 ? 1 : -1, o = 0.40f + b; Color c{255, 80, 80, 0}; glowBar({p.x + sx * o, 0.05f, p.z + sz * o}, {p.x + sx * (o - 0.2f), 0.05f, p.z + sz * o}, 0.07f, c); glowBar({p.x + sx * o, 0.05f, p.z + sz * o}, {p.x + sx * o, 0.05f, p.z + sz * (o - 0.2f)}, 0.07f, c); }
    }
}
static void drawDecor() {  // drifting rocks around the island
    for (int i = 0; i < 26; i++) {
        float a = i * 2.4f + gTime * (0.02f + 0.02f * hash3(i, 1, 1)), r = 9 + 9 * hash3(i, 2, 2), y = -5 + 7 * hash3(i, 3, 3) + 0.3f * sinf(gTime * 0.7f + i), s = 0.15f + 0.55f * hash3(i, 4, 4);
        Matrix m = MatrixMultiply(MatrixMultiply(MatrixScale(s, s, s), MatrixRotate(Vector3Normalize({1, hash3(i, 5, 5), 0.5f}), gTime * 0.3f + i)), MatrixTranslate(r * cosf(a), y, r * sinf(a)));
        drawMesh(gCube, m, i % 5 ? Color{96, 84, 122, 255} : Color{90, 230, 225, 40});
    }
}
static void render3D() {
    buildParticles();
    gShadowPass = true; BeginTextureMode(gShadowRT); ClearBackground(BLACK); rlDrawRenderBatchActive(); rlDisableBackfaceCulling(); rlDisableColorBlend(); drawPieces(); rlEnableColorBlend(); rlEnableBackfaceCulling(); EndTextureMode(); gShadowPass = false;
    Vector3 lp[4]{}, lc[4]{}; for (size_t i = 0; i < lights.size() && i < 4; i++) { lp[i] = lights[i].p; lc[i] = lights[i].c * (1 - lights[i].t / lights[i].len); }
    SetShaderValueV(gScene, lLpos, lp, SHADER_UNIFORM_VEC3, 4); SetShaderValueV(gScene, lLcol, lc, SHADER_UNIFORM_VEC3, 4); SetShaderValue(gScene, lEye, &cam.position, SHADER_UNIFORM_VEC3);
    BeginTextureMode(gRT); ClearBackground({0, 0, 0, 255}); BeginMode3D(cam); rlDisableColorBlend();
    drawBoard(); drawPieces(); drawFxGlow(); drawDecor();
    EndMode3D(); rlEnableColorBlend(); EndTextureMode();
}

// ------------------------------------------------------------------ UI (drawn in low-res pixels)
static int optW = 1280, optH = 720, askW = 0, askH = 0; static bool optFull = false;  // askW/askH: requested window size
static Vector2 uiMouse; static bool uiClick = false, uiDown = false, uiHot = false, gQuit = false, gFullReq = false;
static const Color C_TXT{236, 228, 214, 255}, C_DIM{150, 140, 172, 255}, C_GOLD{255, 202, 92, 255}, C_PANEL{24, 18, 40, 225}, C_EDGE{98, 78, 138, 255};
static void text(const char* s, int x, int y, Color c = C_TXT, int size = 10) { int o = std::max(1, size / 10); DrawText(s, x + o, y + o, size, {10, 6, 20, 255}); DrawText(s, x, y, size, c); }
static void panel(int x, int y, int w, int h) { DrawRectangle(x + 2, y + 2, w, h, {8, 5, 16, 130}); DrawRectangle(x, y, w, h, C_PANEL); DrawRectangleLines(x, y, w, h, C_EDGE); if (CheckCollisionPointRec(uiMouse, {(float)x, (float)y, (float)w, (float)h})) uiHot = true; }
static bool button(const char* s, int x, int y, int w, int h = 14, bool on = false) {
    bool hot = CheckCollisionPointRec(uiMouse, {(float)x, (float)y, (float)w, (float)h}); if (hot) uiHot = true;
    DrawRectangle(x, y, w, h, on ? Color{126, 78, 160, 255} : hot ? Color{78, 60, 116, 255} : Color{46, 35, 74, 255});
    DrawRectangle(x, y, w, 1, on || hot ? C_GOLD : C_EDGE); DrawRectangle(x, y + h - 1, w, 1, {14, 10, 26, 255});
    text(s, x + (w - MeasureText(s, 10)) / 2, y + (h - 10) / 2 + 1, on || hot ? C_GOLD : C_TXT);
    if (hot && uiClick) { uiClick = false; play(S_SEL); return true; }
    return false;
}
static void icon(int type, int x, int y, Color c) {
    static const unsigned char I[7][8] = {{}, {0,24,60,60,24,24,60,126}, {16,56,124,236,28,60,60,126}, {16,40,108,124,56,16,56,124}, {0,90,126,60,60,60,126,126}, {145,82,84,124,124,56,56,124}, {16,56,16,84,254,124,56,124}};
    for (int r = 0; r < 8; r++) for (int k = 0; k < 8; k++) if (I[type][r] >> (7 - k) & 1) { DrawPixel(x + k + 1, y + r + 1, {10, 6, 20, 255}); }
    for (int r = 0; r < 8; r++) for (int k = 0; k < 8; k++) if (I[type][r] >> (7 - k) & 1) DrawPixel(x + k, y + r, c);
}
static void drawToast() {
    if (toastT > 2.4f || A.on) return;
    int w = MeasureText(toastMsg.c_str(), 10) + 16, x = learning() ? iw - w - 6 : (iw - w) / 2, y = 26 - (int)(22 * powf(fmaxf(0, 1 - toastT * 5), 2));
    if (toastT > 2.0f && (int)(toastT * 20) % 2) return;
    DrawRectangle(x, y, w, 15, C_PANEL); DrawRectangleLines(x, y, w, 15, toastCol); text(toastMsg.c_str(), x + 8, y + 3, toastCol);
}
static const char* LV[4] = {"EASY", "NORMAL", "HARD", "MASTER"};
static int* activeSlider = nullptr; static Rectangle sliderBox[3];
static void slider(int id, int* v, int x, int y, int w) {  // drag anywhere on the bar; steps of 5
    Rectangle box{(float)x, (float)y, (float)w, 14}; sliderBox[id] = box; bool hot = CheckCollisionPointRec(uiMouse, box); if (hot) uiHot = true;
    if (hot && uiClick) { activeSlider = v; uiClick = false; }
    if (activeSlider == v) {
        int n = std::clamp((int)roundf((uiMouse.x - x - 3) / (w - 6) * 20), 0, 20) * 5;
        if (n != *v) { *v = n; gMute = false; if (v == &volMusic) music::on = true; }
        if (!uiDown) { activeSlider = nullptr; if (v != &volMusic) play(S_BAT); }  // let go: hear the new level
    }
    bool on = !gMute && (v != &volMusic || music::on), act = hot || activeSlider == v; int fill = (w - 6) * *v / 100;
    DrawRectangle(x, y + 4, w, 6, {14, 10, 26, 255}); DrawRectangle(x + 1, y + 5, w - 2, 4, {46, 35, 74, 255}); DrawRectangle(x + 1, y + 5, fill + 2, 4, on ? Color{126, 78, 160, 255} : Color{70, 62, 88, 255});
    DrawRectangle(x + fill, y + 1, 6, 12, {14, 10, 26, 255}); DrawRectangle(x + fill + 1, y + 2, 4, 10, act ? C_GOLD : on ? C_TXT : C_DIM);
    const char* s = on ? TextFormat("%d%%", *v) : "OFF"; text(s, x + w + 32 - MeasureText(s, 10), y + 3, on ? C_TXT : C_DIM);
}
static int optionsBottom = 0;
static void drawOptions() {
    const int x = 14, w = 206, off = x + 56, bw = 150; int y = std::max(6, (ih - 156) / 2);
    panel(x - 6, y - 4, w + 12, 162); optionsBottom = y + 158;
    text("OPTIONS", x + (w - MeasureText("OPTIONS", 10)) / 2, y + 1, C_GOLD); y += 15;
    text("SCREEN", x, y + 3, C_DIM);
    if (button("WINDOWED", off, y, 73, 14, !optFull) && optFull) gFullReq = true;
    if (button("FULLSCREEN", off + 75, y, 73, 14, optFull) && !optFull) gFullReq = true;
    y += 17; text("SIZE", x, y + 3, C_DIM);
    {   // window sizes that fit this monitor; fullscreen always uses the monitor's own resolution
        static const int R[][2] = {{640, 360}, {960, 540}, {1280, 720}, {1366, 768}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3440, 1440}, {3840, 2160}}; int m = GetCurrentMonitor(), mw = GetMonitorWidth(m), mh = GetMonitorHeight(m), up = -1, dn = -1;
        for (int i = 0; i < (int)(sizeof R / sizeof *R); i++) { if (R[i][0] > mw || R[i][1] > mh) continue; if (R[i][0] < optW) dn = i; else if (R[i][0] > optW && up < 0) up = i; }
        if (optFull) { dn = up = -1; }
        const char* s = optFull ? TextFormat("%d x %d", mw, mh) : TextFormat("%d x %d", optW, optH);
        if (dn >= 0 && button("<", off, y, 18)) { askW = R[dn][0]; askH = R[dn][1]; }
        if (up >= 0 && button(">", off + bw - 20, y, 18)) { askW = R[up][0]; askH = R[up][1]; }
        s = optFull ? TextFormat("%d x %d", mw, mh) : TextFormat("%d x %d", optW, optH); text(s, off + (bw - 2 - MeasureText(s, 10)) / 2, y + 3, optFull ? C_DIM : C_TXT);
    }
    y += 17; text("PIXELS", x, y + 3, C_DIM); const char* px[3] = {"CHUNKY", "MEDIUM", "FINE"}; for (int i = 0; i < 3; i++) if (button(px[i], off + i * 50, y, 48, 14, gPixelMode == i)) gPixelMode = i;
    y += 17; text("CAMERA", x, y + 3, C_DIM);
    if (button("CINEMATIC", off, y, 73, 14, gCine)) gCine = true;
    if (button("STILL", off + 75, y, 73, 14, !gCine)) gCine = false;
    y += 19; text("MASTER", x, y + 3, C_DIM); slider(0, &volMaster, off, y, 114);
    y += 17; text("MUSIC", x, y + 3, C_DIM); slider(1, &volMusic, off, y, 114);
    y += 17; text("EFFECTS", x, y + 3, C_DIM); slider(2, &volFx, off, y, 114);
    y += 20; if (button(gMute ? "UNMUTE" : "MUTE ALL", x, y, 73, 15, gMute)) gMute = !gMute;
    if (button("BACK", x + 75, y, w - 77, 15)) gOptions = false;
}
static void drawMenu() {
    const int x = 14, w = 206, lab = 56, bw = 50, off = x + lab; int y = std::max(6, (ih - 152) / 2); const Color no{80, 72, 100, 255};
    panel(x - 6, y - 4, w + 12, 158);
    text("PIXEL", x + 26, y, C_TXT, 20); text("GAMBIT", x + 90, y, C_GOLD, 20); y += 26;
    text("MODE", x, y + 3, C_DIM); const char* md[3] = {"CPU", "2P", "WATCH"}; for (int i = 0; i < 3; i++) if (button(md[i], off + i * bw, y, bw - 2, 14, optMode == i)) optMode = i;
    y += 17; text("RULES", x, y + 3, C_DIM);
    if (button("CLASSIC", off, y, 73, 14, !optRemorse)) optRemorse = false;
    if (button("REMORSE", off + 75, y, 73, 14, optRemorse)) optRemorse = true;
    y += 17; text("YOU PLAY", x, y + 3, optMode == M_CPU ? C_DIM : no); const char* sd[3] = {"WHITE", "BLACK", "RANDOM"}; for (int i = 0; i < 3; i++) if (button(sd[i], off + i * bw, y, bw - 2, 14, optSide == i && optMode == M_CPU)) optSide = i;
    y += 17; text("CPU SKILL", x, y + 3, optMode != M_TWO ? C_DIM : no);
    for (int i = 0; i < 4; i++) if (button(LV[i], off + (i & 1) * 75, y + (i / 2) * 15, 73, 13, optLevel == i && optMode != M_TWO)) optLevel = i;
    y += 35; bool can = !G.hist.empty();
    if (button("NEW GAME", x, y, can ? 124 : w - 2, 16)) { newGame(); gMenu = false; camYaw = yawGoal; return; }
    if (can && button("RESUME", x + 126, y, w - 128, 16)) gMenu = false;
    y += 18;
    if (button("HOW TO PLAY", x, y, 88)) { loadLesson(optRemorse && T.i < REMORSE_LESSON ? REMORSE_LESSON : T.i == NLESSONS - 1 ? 0 : T.i); camYaw = yawGoal; gMenu = false; return; }
    if (button("OPTIONS", x + 90, y, 62)) gOptions = true;
    if (button("QUIT", x + 154, y, w - 156)) gQuit = true;
}
static int wrapped(const char* s, int x, int y, int w, Color c, bool draw = true) {  // returns the y below the text
    std::string line; auto flush = [&] { if (draw) text(line.c_str(), x, y, c); y += 10; line.clear(); };
    for (const char* p = s; *p;) {
        if (*p == '\n') { flush(); y += 2; p++; continue; }
        const char* e = p; while (*e && *e != ' ' && *e != '\n') e++;
        std::string word(p, e), t = line.empty() ? word : line + " " + word;
        if (!line.empty() && MeasureText(t.c_str(), 10) > w) { flush(); line = word; } else line = t;
        p = e; while (*p == ' ') p++;
    }
    if (!line.empty()) flush();
    return y;
}
static int lessonBottom = 0;
static void drawPromotion();
static void drawLesson() {
    const Lesson& l = LESSONS[T.i]; const int x = 10, w = 146; bool shown = !A.on, won = T.state == 1 && shown, bad = T.state == 2 && shown, last = T.i == NLESSONS - 1, saved = last && !T.stash.hist.empty() && !T.stash.over;
    const char* task = won ? "Well done! Press NEXT." : bad ? "Not quite, try again!" : saved ? "Your game is waiting!" : l.task;
    int h = wrapped(l.text, 0, 0, w, C_TXT, false) + 4 + std::max(wrapped(l.task, 0, 0, w, C_TXT, false), 10) + 52, y = std::max(2, (ih - h) / 2);
    panel(x - 6, y, w + 12, h); lessonBottom = y + h; y += 5;
    const char* n = TextFormat("%d/%d", T.i + 1, NLESSONS); text(l.title, x, y, C_GOLD); text(n, x + w - MeasureText(n, 10), y, C_DIM); y += 13;
    y = wrapped(l.text, x, y, w, C_TXT) + 4; wrapped(task, x, y, w, won ? Color{140, 250, 160, 255} : bad ? Color{255, 120, 120, 255} : C_GOLD);
    y = lessonBottom - 32; int i = T.i;
    if (T.i > 0 && button("BACK", x, y, 46, 13)) loadLesson(i - 1);
    else if (l.goal != READ && button("RESET", x + 49, y, 46, 13)) loadLesson(i);
    else if (button(saved ? "RESUME" : last ? "PLAY!" : "NEXT", x + 98, y, 48, 13, won || l.goal == READ) || (IsKeyPressed(KEY_ENTER) && !last && (won || l.goal == READ))) {
        if (!last) loadLesson(i + 1);
        else if (saved) { leaveLessons(); gMenu = false; return; }
        else { leaveLessons(); optMode = M_CPU; optLevel = 0; optSide = 0; optRemorse = false; newGame(); gMenu = false; return; }
    }
    if (button("MENU", x, y + 15, w, 13)) { leaveLessons(); return; }
    drawPromotion();
}
static void drawHud() {
    // status
    const char* st; char buf[64]; int lvl = (int)(gTime * 3) % 4;
    if (G.over && !A.on) st = G.result.c_str();
    else if (brain->busy && !humanTurn()) { snprintf(buf, sizeof buf, "%s THINKS%.*s", G.b.stm > 0 ? "WHITE" : "BLACK", lvl, "..."); st = buf; }
    else st = G.b.stm > 0 ? "WHITE TO MOVE" : "BLACK TO MOVE";
    int w = std::max(92, MeasureText(st, 10) + 24); panel(4, 4, w, 16); DrawRectangle(9, 9, 6, 6, G.b.stm > 0 ? PAL[0].body : PAL[1].accent); text(st, 20, 8, !A.on && G.b.inCheck(G.b.stm) ? Color{255, 110, 110, 255} : C_TXT);
    // captured pieces
    const Board& b = (A.on && !A.vicGone) ? A.prev : G.b; int cnt[2][7]{}, mat = 0; static const int full[7] = {0, 8, 2, 2, 2, 1, 1}, val[7] = {0, 1, 3, 3, 5, 9, 0};
    for (int s = 0; s < 64; s++) if (b.sq[s]) { cnt[b.sq[s] > 0 ? 0 : 1][abs(b.sq[s])]++; mat += b.sq[s] > 0 ? val[b.sq[s]] : -val[-b.sq[s]]; }
    for (int side = 0; side < 2; side++) {
        int x = 6, y = 25 + side * 11; for (int t = QUEEN; t >= PAWN; t--) for (int i = cnt[!side][t]; i < full[t]; i++) { icon(t, x, y, side ? PAL[0].body : Color{156, 124, 220, 255}); x += t == PAWN ? 6 : 8; }
        int d = side ? -mat : mat; if (d > 0) { snprintf(buf, sizeof buf, "+%d", d); text(buf, x + 4, y, C_DIM); }
    }
    // moves
    int rows = std::clamp((ih - 70) / 10, 4, 14), n = (int)G.sans.size(), first = std::max(0, (n + 1) / 2 - rows);
    if (n) { panel(iw - 92, 4, 88, 8 + 10 * std::min(rows, (n + 1) / 2 - first)); for (int i = first; i < (n + 1) / 2; i++) { int y = 8 + (i - first) * 10; snprintf(buf, sizeof buf, "%d", i + 1); text(buf, iw - 88, y, C_DIM); text(G.sans[i * 2].c_str(), iw - 71, y, i * 2 == n - 1 ? C_GOLD : C_TXT); if (i * 2 + 1 < n) text(G.sans[i * 2 + 1].c_str(), iw - 37, y, i * 2 + 1 == n - 1 ? C_GOLD : C_TXT); } }
    // buttons
    int y = ih - 18, x = 4;
    if (button("MENU", x, y, 36)) gMenu = true;
    if (button("UNDO", x + 39, y, 36)) undo();
    if (button("FLIP", x + 78, y, 34)) yawGoal = wrapPi(yawGoal + PI);
    if (button("CINEMA", x + 115, y, 48, 14, gCine)) gCine = !gCine;
    if (button("MUSIC", x + 211, y, 40, 14, music::on && !gMute)) { if (gMute) { gMute = false; music::on = true; } else music::on = !music::on; }
    if (button("SOUND", x + 166, y, 42, 14, !gMute)) gMute = !gMute;
    drawPromotion();
    if (G.over && !A.on && G.overT > (G.winner ? 3.2f : 0.6f)) {
        int px = iw / 2 - 70, py = 28; panel(px, py, 140, 50); const char* t = !G.winner ? "DRAW" : G.mode == M_CPU ? (G.winner == G.human ? "YOU WIN!" : "YOU LOSE") : G.winner > 0 ? "WHITE WINS" : "BLACK WINS";
        text(t, px + (140 - MeasureText(t, 20)) / 2, py + 5, C_GOLD, 20); if (button("REMATCH", px + 8, py + 30, 60)) newGame(); if (button("MENU", px + 72, py + 30, 60)) gMenu = true;
    }
}

static void drawPromotion() {
    if (G.promoting) {
        int px = iw / 2 - 62, py = ih / 2 - 20; panel(px, py, 124, 40); text("PROMOTE TO", px + 30, py + 4, C_GOLD); static const int pt[4] = {QUEEN, ROOK, BISHOP, KNIGHT};
        for (int i = 0; i < 4; i++) { if (button("", px + 5 + i * 29, py + 17, 27, 18)) { Move m = G.promo; m.promo = pt[i]; G.promoting = false; doMove(m); break; } icon(pt[i], px + 14 + i * 29, py + 22, C_TXT); }
    }
}

// ------------------------------------------------------------------ input
static int pick() {
    Ray r = GetScreenToWorldRayEx(uiMouse, cam, iw, ih); float best = 1e9f; int hit = -1;
    for (int s = 0; s < 64; s++) { int p = G.b.sq[s]; if (!p) continue; Vector3 c = sqPos(s); float h = gPiece[p > 0 ? 0 : 1][abs(p)].h; auto q = GetRayCollisionBox(r, {{c.x - 0.24f, 0, c.z - 0.24f}, {c.x + 0.24f, h, c.z + 0.24f}}); if (q.hit && q.distance < best) { best = q.distance; hit = s; } }
    if (r.direction.y < 0) { float t = -r.position.y / r.direction.y; Vector3 q = r.position + r.direction * t; if (t < best && fabsf(q.x) < 4 && fabsf(q.z) < 4) hit = (int)floorf(q.x + 4) + 8 * (int)floorf(4 - q.z); }
    return hit >= 0 && hit < 64 ? hit : -1;
}
static void clickSquare(int s) {
    if (s < 0 || !humanTurn() || A.on) { G.sel = -1; return; }
    if (G.sel >= 0) for (auto& m : G.legal) if (m.from == G.sel && m.to == s) { if (m.promo) { G.promo = m; G.promoting = true; } else doMove(m); return; }
    if (G.b.sq[s] * G.b.stm > 0 && s != G.sel) { G.sel = s; play(S_SEL, 1.1f); if (G.b.guilty(s)) toast("GUILTY: CAN'T CAPTURE", C_GUILT); } else G.sel = -1;
}
static void input(float dt) {
    if (!gMenu) gOptions = false;
    if (IsKeyPressed(KEY_O)) { if (gOptions) gOptions = false; else { if (learning()) leaveLessons(); gMenu = gOptions = true; } }
    if (IsKeyPressed(KEY_ESCAPE)) { if (gOptions) gOptions = false; else if (G.promoting) G.promoting = false; else if (learning()) leaveLessons(); else if (!gMenu || !G.hist.empty()) gMenu = !gMenu; }
    if (IsKeyPressed(KEY_F11) || (IsKeyDown(KEY_LEFT_ALT) && IsKeyPressed(KEY_ENTER))) gFullReq = true;
    if (IsKeyPressed(KEY_M)) gMute = !gMute;
    if (IsKeyPressed(KEY_N)) music::on = !music::on;
    if (IsKeyPressed(KEY_P)) gPixelMode = (gPixelMode + 1) % 3;
    if (gMenu) return;
    if (IsKeyPressed(KEY_U)) undo();
    if (IsKeyPressed(KEY_F)) yawGoal = wrapPi(yawGoal + PI);
    if (IsKeyPressed(KEY_C)) gCine = !gCine;
    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) { Vector2 d = GetMouseDelta(); yawGoal = camYaw = wrapPi(camYaw - d.x * 0.006f); camPitch = Clamp(camPitch + d.y * 0.005f, 0.25f, 1.5f); }
    if (IsKeyDown(KEY_LEFT)) yawGoal = camYaw = wrapPi(camYaw - dt * 1.5f);
    if (IsKeyDown(KEY_RIGHT)) yawGoal = camYaw = wrapPi(camYaw + dt * 1.5f);
    camDist = Clamp(camDist - GetMouseWheelMove() * 0.7f, 6.5f, 17);
    G.hover = (uiHot || G.promoting) ? -1 : pick();
    if (uiClick && !uiHot && !G.promoting && !A.on) clickSquare(G.hover);
}

static bool gSkim = false;  // tests on machines without a GPU: draw the 3D scene only for frames that get saved
static void compose(float) {  // scene -> post -> UI, all at low resolution
    BeginTextureMode(gUI); ClearBackground(BLACK);
    Vector2 res{(float)iw, (float)ih}, sc = GetWorldToScreenEx(shockP, cam, iw, ih); sc = {sc.x / iw, 1 - sc.y / ih}; float sr = shockT * 1.5f, sa = shockAmp * fmaxf(0, 1 - shockT / 0.55f), fl = fminf(gFlash, 0.6f), vg = 0.45f;
    if (!gSkim) { BeginShaderMode(gPost); SetShaderValue(gPost, pRes, &res, SHADER_UNIFORM_VEC2); SetShaderValue(gPost, pTime, &gTime, SHADER_UNIFORM_FLOAT); SetShaderValue(gPost, pShockC, &sc, SHADER_UNIFORM_VEC2); SetShaderValue(gPost, pShockR, &sr, SHADER_UNIFORM_FLOAT); SetShaderValue(gPost, pShockA, &sa, SHADER_UNIFORM_FLOAT); SetShaderValue(gPost, pFlash, &fl, SHADER_UNIFORM_FLOAT); SetShaderValue(gPost, pFlashCol, &gFlashCol, SHADER_UNIFORM_VEC3); SetShaderValue(gPost, pVig, &vg, SHADER_UNIFORM_FLOAT);
    SetShaderValueTexture(gPost, pDepth, gRT.depth);
    DrawTextureRec(gRT.texture, {0, 0, (float)iw, -(float)ih}, {0, 0}, WHITE); EndShaderMode(); }
    float bar = cineK * 12; if (!gMenu && bar > 0.5f) { DrawRectangle(0, 0, iw, (int)bar, BLACK); DrawRectangle(0, ih - (int)bar, iw, (int)bar + 1, BLACK); }
    if (A.on && A.cap && cineK > 0.6f && A.t > 0.25f && !gMenu) { const char* n = STYLES[A.style].name; int c = std::min((int)strlen(n), (int)((A.t - 0.25f) * 40)); text(TextSubtext(n, 0, c), (iw - MeasureText(n, 20)) / 2, ih - 38, C_GOLD, 20); }
    uiHot = false; if (!gOptions || !gMenu) activeSlider = nullptr;
    if (gMenu) { if (gOptions) drawOptions(); else drawMenu(); } else { if (learning()) drawLesson(); else if (cineK < 0.35f) drawHud(); if (!(G.over && !learning())) drawToast(); }
    EndTextureMode();
}
static void step(float real) {
    gTime += real; if (!A.on) toastT += real; float sp = gSlow > 0 ? 0.22f : 1;
    updateGame(fminf(real, 0.05f) * sp, real); updateCamera(real); if (!gSkim) render3D(); compose(real);
}

static void updateMusic(float dt) {  // action layer follows captures, checks and how far the game has thinned out
    static float heat = 0; heat = fmaxf(0, heat - dt / 14);
    if (A.on && A.cap) heat = 1;
    if (!G.over && !gMenu && !learning() && G.b.inCheck(G.b.stm)) heat = 1;
    int men = 0; for (int8_t p : G.b.sq) men += p != 0;
    float act = gMenu ? 0 : Clamp(heat + (men <= 16 && !learning() ? 0.45f : 0), 0, 1), vol = (music::on && !gMute) ? 0.75f * loud(volMusic) : 0; SetMasterVolume(loud(volMaster));
    if (G.over && !A.on && !gMenu) { act = 0; if (G.overT < 4) vol *= 0.25f; }  // leave room for the finale
    music::set(vol, act, gSlow > 0 && !gMenu);
}

static void loadAll() {
    gScene = LoadShaderFromMemory(SCENE_VS, SCENE_FS); gShadow = LoadShaderFromMemory(SHADOW_VS, SHADOW_FS); gPost = LoadShaderFromMemory(nullptr, POST_FS);
    SetShaderValue(gScene, GetShaderLocation(gScene, "sun"), &SUN, SHADER_UNIFORM_VEC3); SetShaderValue(gShadow, GetShaderLocation(gShadow, "sun"), &SUN, SHADER_UNIFORM_VEC3);
    lWash = GetShaderLocation(gScene, "wash"); lReceive = GetShaderLocation(gScene, "receive"); lEye = GetShaderLocation(gScene, "eye"); lLpos = GetShaderLocation(gScene, "lpos"); lLcol = GetShaderLocation(gScene, "lcol"); lShadowTex = GetShaderLocation(gScene, "shadowTex");
    auto P = [](const char* n) { return GetShaderLocation(gPost, n); };
    pDepth = P("depthTex"); pRes = P("res"); pTime = P("time"); pShockC = P("shockC"); pShockR = P("shockR"); pShockA = P("shockA"); pFlash = P("flash"); pFlashCol = P("flashCol"); pVig = P("vig");
    gScene.locs[SHADER_LOC_MAP_EMISSION] = lShadowTex; gShadowRT = LoadRenderTexture(1024, 1024);
    gMat = LoadMaterialDefault(); gMat.maps[MATERIAL_MAP_EMISSION].texture = gShadowRT.texture;  // raylib binds it for us
    for (int s = 0; s < 2; s++) for (int t = 1; t < 7; t++) gPiece[s][t] = makePiece(t, s);
    for (int d = 0; d < 3; d++) for (int v = 0; v < 4; v++) gTile[d][v] = makeTile(d, v);
    gFrame = makeFrame(); gIsland = makeIsland(); MeshBuilder c; c.box({0, 0, 0}, {0.5f, 0.5f, 0.5f}, WHITE); gCube = c.build();
    MeshBuilder pb; for (size_t i = 0; i < MAXP; i++) pb.box({0, 0, 0}, {0, 0, 0}, WHITE); gPartMesh = pb.build(true);
    rlSetClipPlanes(0.5, 80.0);
}
static Settings settings{{{"mode", &optMode, nullptr, 0, 2}, {"side", &optSide, nullptr, 0, 2}, {"skill", &optLevel, nullptr, 0, 3}, {"remorse", nullptr, &optRemorse, 0, 1},
    {"pixel_size", &gPixelMode, nullptr, 0, 2}, {"cinema", nullptr, &gCine, 0, 1}, {"mute", nullptr, &gMute, 0, 1}, {"music", nullptr, &music::on, 0, 1}, {"fullscreen", nullptr, &optFull, 0, 1},
    {"width", &optW, nullptr, 640, 7680}, {"height", &optH, nullptr, 360, 4320}, {"master_volume", &volMaster, nullptr, 0, 100}, {"music_volume", &volMusic, nullptr, 0, 100}, {"fx_volume", &volFx, nullptr, 0, 100}, {"lesson", &T.i, nullptr, 0, NLESSONS - 1}}, ""};
static void saveShot(const std::string& f) {
    if (gSkim) { bool c = uiClick; uiClick = gSkim = false; render3D(); compose(0); uiClick = c; gSkim = true; }
    Image i = LoadImageFromTexture(gUI.texture); ImageFlipVertical(&i); ImageResizeNN(&i, iw * 2, ih * 2); ExportImage(i, f.c_str()); UnloadImage(i); }

static const char* CAPTURE_FEN[7] = {"", "r1bqkbnr/ppp2ppp/2n5/3pp3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 0 1", "r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 0 1", "r1bqkbnr/pppp1ppp/2n5/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 0 1",
    "3q2k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1", "r2qk2r/ppp2ppp/2n5/8/3Q4/8/PPP2PPP/R3K2R b KQkq - 0 1", "4k3/8/8/8/8/5n2/4K3/8 w - - 0 1"};
static const char* CAPTURE_SAN[7] = {"", "exd5", "Nxe5", "Bxc6", "Rxd8#", "Qxd4", "Kxf3"};

// Deterministic rendering for automated checks. Parts k = 0..n-1 of a run are independent, so they can go side by side.
static int headless(const std::string& what, const std::string& dir, int k, int n) {
    SetMasterVolume(0); const float dt = 1 / 60.0f; gMute = true; setvbuf(stdout, nullptr, _IONBF, 0);
    if (what == "play") {
        optMode = M_WATCH; optLevel = 0; int games = 0, plies = 0; size_t peak = 0;
        for (; games < 4; games++) { if (games % n != k) continue; gMenu = false; optRemorse = games >= 2; newGame(); for (int f = 0; f < 60 * 900 && !(G.over && !A.on && G.overT > 3); f++) { step(dt); peak = std::max(peak, parts.size()); while (brain->busy && !brain->done) std::this_thread::yield(); } plies += G.moves.size(); printf("game %d%s: %s after %zu plies\n", games, G.b.remorse ? " (remorse)" : "", G.result.c_str(), G.moves.size()); if (!G.over) return 1; }
        printf("ok, %d plies, peak particles %zu\n", plies, peak); return 0;
    }
    for (int i = 0; i < 40; i++) step(dt);
    saveShot(dir + "/menu.png");
    if (k == 0) {
    // Options: fits at every pixel size, sliders follow a drag and stop at release
    gOptions = true;
    for (int pm = 2; pm >= 0; pm--) { gPixelMode = pm; resizeRT(1280, 720); step(dt); saveShot(dir + TextFormat("/options%d.png", pm)); if (optionsBottom > ih) { printf("options too tall\n"); return 1; } }
    for (int i = 0; i < 3; i++) {
        int* v[3] = {&volMaster, &volMusic, &volFx}; Rectangle b = sliderBox[i]; auto at = [&](float k) { uiMouse = {b.x + 3 + (b.width - 6) * k, b.y + 5}; };
        at(0.5f); uiClick = uiDown = true; step(dt); bool ok = *v[i] == 50; uiClick = false; at(0.2f); step(dt); ok &= *v[i] == 20; at(9); step(dt); ok &= *v[i] == 100; at(-9); step(dt); ok &= *v[i] == 0; at(0.75f); step(dt); uiDown = false; step(dt); at(0.1f); step(dt); ok &= *v[i] == 75;
        if (!ok) { printf("slider %d broken (%d)\n", i, *v[i]); return 1; }
    }
    volMaster = 100; uiMouse = {-9, -9}; gMute = true; gOptions = false; gPixelMode = 2; resizeRT(1280, 720); step(dt); printf("options ok\n");
    gMenu = false; optMode = M_TWO;
    newGame(); for (int i = 0; i < 60; i++) step(dt); clickSquare(6); for (int i = 0; i < 10; i++) step(dt); saveShot(dir + "/board.png");
    int miss = 0;  // mouse picking: aim at every piece's middle / empty tile's centre from both sides
    for (int v = 0; v < 2; v++) { yawGoal = camYaw = v ? PI : 0; step(dt); for (int q = 0; q < 64; q++) { int p = G.b.sq[q]; Vector3 w = sqPos(q); if (p) w.y = gPiece[0][abs(p)].h * 0.6f; uiMouse = GetWorldToScreenEx(w, cam, iw, ih); if (pick() != q) { miss++; printf("pick miss: view %d square %d got %d\n", v, q, pick()); } } }
    uiMouse = {-9, -9}; printf("picking: %d misses of 128\n", miss); if (miss) return 1;
    yawGoal = camYaw = PI; G.sel = -1; step(dt); saveShot(dir + "/board_black.png"); yawGoal = camYaw = 0;
    }
    gMenu = false; optMode = M_TWO; uiMouse = {-9, -9};
    for (int st = 1; st < ST_COUNT; st++) if (st % n == k) for (int t = 1; t <= 6; t++) {  // every style with every piece: smooth path, lands cleanly, victim gone
        forceStyle = st; if (t == 1) printf("%s\n", STYLES[st].name); newGame(Board::fromFen(CAPTURE_FEN[t])); for (auto& m : std::vector<Move>(G.legal)) if (san(G.b, m) == CAPTURE_SAN[t]) { doMove(m); break; }
        Vector3 prev = A.A; float jump = 0, low = 0; Pose o; bool shots = t == 5; int f = 0;
        while (A.on) {
            o = attackerPose(); jump = fmaxf(jump, Vector3Distance(o.p, prev)); low = fminf(low, o.p.y); prev = o.p; Vector3 e = A.B;
            if (A.t > A.endT - 0.011f && (Vector3Distance(o.p, e) > 0.06f || fabsf(sinf(o.tilt / 2)) > 0.05f || fabsf(o.sy - 1) > 0.08f || fabsf(sinf((o.yaw - faceYaw(A.side)) / 2)) > 0.05f || !A.vicGone)) { printf("%s (piece %d) ends badly: off %.2f tilt %.2f sy %.2f yaw %.2f gone %d\n", STYLES[st].name, t, Vector3Distance(o.p, e), o.tilt, o.sy, o.yaw, A.vicGone); return 1; }
            float h = A.hitT, at = A.t; if (shots) step(1 / 100.0f); else updateGame(1 / 100.0f, 1 / 100.0f);
            if (shots) for (int q = 0; q < 4; q++) { const float w[4] = {h * 0.75f, h + 0.06f, h + 0.45f, h + 1.0f}; if (at < w[q] && A.t >= w[q]) saveShot(dir + TextFormat("/style%02d_%d.png", st, q)); }
            if (++f > 3000) { printf("%s never ends\n", STYLES[st].name); return 1; }
        }
        if (jump > 0.75f || low < -0.1f) { printf("%s (piece %d) jumps %.2f low %.2f\n", STYLES[st].name, t, jump, low); return 1; }
    }
    { forceStyle = 0; int seen[ST_COUNT]{}; for (int i = 0; i < 75; i++) seen[nextStyle()]++; for (int i = 1; i < ST_COUNT; i++) if (seen[i] != 3) { printf("deck is uneven\n"); return 1; } }
    printf("capture styles ok\n");
    for (int t = 1; t <= 6; t++) {
        if (t % n != k) continue;
        forceStyle = t; newGame(Board::fromFen(CAPTURE_FEN[t])); cineK = 0; for (int i = 0; i < 20; i++) step(dt);
        for (auto& m : std::vector<Move>(G.legal)) if (san(G.b, m) == CAPTURE_SAN[t]) { doMove(m); break; }
        if (!A.on) { printf("no capture for %d\n", t); return 1; }
        for (int f = 0; f < 340; f++) { step(dt); if (f % 12 == 0 && f < 290) saveShot(dir + TextFormat("/cap%d_%03d.png", t, f)); }
        if (t == 4) saveShot(dir + "/mate.png");
    }
    forceStyle = 0;
    // Tutorial: solve every lesson, check the panel fits, and that the interrupted game comes back.
    newGame(); doMove(G.legal[0]); while (A.on) step(dt); uint64_t key = G.b.key;
    for (int small = 0; small < 3; small++) {
        if (small % n != k) continue;
        gPixelMode = 2 - small; resizeRT(1280, 720);
        for (int i = 0; i < NLESSONS; i++) {
            loadLesson(i); camYaw = 0; for (int f = 0; f < 5; f++) step(dt);
            saveShot(dir + TextFormat("/lesson%d_%02d.png", small, i + 1)); if (lessonBottom > ih) { printf("lesson %d panel too tall: %d > %d\n", i + 1, lessonBottom, ih); return 1; }
            for (int q = 0; q < 64; q++) { Vector2 v = GetWorldToScreenEx(sqPos(q), cam, iw, ih); if (v.x < 166 || v.x > iw || v.y < 0 || v.y > ih) { printf("lesson %d: square %d hidden\n", i + 1, q); return 1; } }
            std::istringstream is(LESSONS[i].solution); std::string mv;
            while (is >> mv) { bool found = false; for (auto& m : std::vector<Move>(G.legal)) { if (san(G.b, m) == mv) { found = true; doMove(m); break; } } if (!found) { printf("lesson %d: %s is not legal\n", i + 1, mv.c_str()); return 1; } while (A.on) step(dt); }
            for (int f = 0; f < 20; f++) step(dt);
            if (LESSONS[i].goal != READ && T.state != 1) { printf("lesson %d not solved\n", i + 1); return 1; }
            if (i == REMORSE_LESSON && !small) saveShot(dir + "/guilty.png");
            if (i == REMORSE_LESSON + 1 && T.state != 1) return 1;
            if (i == 4 && !small) saveShot(dir + "/lesson_won.png");
        }
    }
    gPixelMode = 2; resizeRT(1280, 720); loadLesson(8); doMove(G.legal[0]); while (A.on) step(dt); step(dt); bool wrong = T.state == 2; for (int f = 0; f < 120; f++) step(dt);
    if (!wrong || T.state || !G.moves.empty()) { printf("wrong move did not reset\n"); return 1; }
    leaveLessons(); step(dt); saveShot(dir + "/menu_resume.png"); if (G.b.key != key || G.mode != M_TWO || G.moves.size() != 1) { printf("game not restored\n"); return 1; }
    printf("tutorial ok\n"); gMenu = false; if (k) return 0;
    optRemorse = true; optMode = M_TWO; newGame();
    for (const char* mv : {"e4", "d5", "exd5", "Qxd5", "Nc3", "Nf6", "Nxd5", "Nxd5"}) { for (auto& m : std::vector<Move>(G.legal)) if (san(G.b, m) == mv) { doMove(m); break; } while (A.on) step(dt); for (int f = 0; f < 40; f++) step(dt); }
    for (int f = 0; f < 60; f++) step(dt);
    saveShot(dir + "/remorse.png"); if (G.sans.size() != 8) { printf("remorse line broke at %zu\n", G.sans.size()); return 1; } optRemorse = false;
    newGame(Board::fromFen("8/P6k/8/8/8/8/7K/8 w - - 0 1")); step(dt); clickSquare(48); step(dt); clickSquare(56); step(dt); saveShot(dir + "/promo.png");
    return 0;
}

// True fullscreen at the desktop's own video mode. raylib's borderless toggle gets squeezed by desktop panels,
// and its exclusive toggle would change the monitor's resolution, so talk to GLFW directly.
static void setFullscreen(bool on) {
    static int px = 60, py = 60; GLFWwindow* win = glfwGetCurrentContext(); int n = 0, m = GetCurrentMonitor(); GLFWmonitor** mons = glfwGetMonitors(&n);
    if (on) {
        if (m >= n) return;
        const GLFWvidmode* v = glfwGetVideoMode(mons[m]); if (!v) return;
        glfwGetWindowPos(win, &px, &py); glfwSetWindowAttrib(win, GLFW_AUTO_ICONIFY, GLFW_FALSE);  // stay visible when another screen gets focus
        glfwSetWindowMonitor(win, mons[m], 0, 0, v->width, v->height, v->refreshRate);
    } else glfwSetWindowMonitor(win, nullptr, px, py, optW, optH, 0);
    optFull = glfwGetWindowMonitor(win) != nullptr;
}

// raylib 5.5 carries on without a window when it can't open one, and crashes. Its log is the only place to notice in time.
static bool quietErrors = false, opening = false;
static void onLog(int level, const char* fmt, va_list args) {
    fprintf(stderr, "%s: ", level >= LOG_ERROR ? "ERROR" : "WARNING"); va_list a2; va_copy(a2, args); vfprintf(stderr, fmt, args); fputc('\n', stderr);
    std::string s = fmt; int code = opening && s.rfind("GLFW: Error: %i", 0) == 0 ? va_arg(a2, int) : 0; va_end(a2);
    bool fatal = level >= LOG_FATAL || s.rfind("GLFW: Failed to initialize", 0) == 0 || s.rfind("GLFW: Failed to determine", 0) == 0;
    if (!fatal && code != GLFW_API_UNAVAILABLE && code != GLFW_VERSION_UNAVAILABLE && code != GLFW_FORMAT_UNAVAILABLE) return;
    fprintf(stderr, "Could not open an OpenGL 3.3 window.\n");
#ifdef _WIN32
    if (!quietErrors) MessageBoxA(nullptr, "Pixel Gambit needs OpenGL 3.3. Updating your graphics driver may help.", "Pixel Gambit", 0x10);
#endif
    fflush(nullptr); std::_Exit(1);
}

int main(int argc, char** argv) {
    std::string test = argc > 1 ? argv[1] : "";
    if (test == "--music" && argc > 2) { music::exportWav(argv[2]); return 0; }
    int part = 0, nParts = 1; if (argc > 3 && (sscanf(argv[3], "%d/%d", &part, &nParts) != 2 || nParts < 1 || part < 0 || part >= nParts)) { fprintf(stderr, "The part must look like 0/4.\n"); return 2; }
    bool head = test == "--shots" || test == "--soak";
    SetTraceLogLevel(LOG_WARNING); SetConfigFlags(head ? FLAG_WINDOW_HIDDEN : FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    if (test == "--settings-test") {  // load, report, change everything, save, reload
        settings.load(); printf("%s", settings.text().c_str()); optLevel = 2; optRemorse = !optRemorse; gMute = !gMute; optW = 1111; std::string want = settings.text(); settings.saveIfChanged();
        optLevel = 0; optRemorse = !optRemorse; gMute = !gMute; optW = 640; settings.load(); bool ok = settings.text() == want; printf("round trip %s\n", ok ? "ok" : "FAIL"); return !ok;
    }
    gSkim = (head || test == "--display-test") && getenv("SKIM");
    const bool game = !head && test != "--icon"; if (game) settings.load();
    quietErrors = !game; SetTraceLogCallback(onLog); opening = true; InitWindow(optW, optH, "Pixel Gambit"); opening = false;
    SetWindowMinSize(640, 360); SetExitKey(KEY_NULL); srand((unsigned)time(nullptr)); SetRandomSeed((unsigned)time(nullptr));
    Image ic = GenImageColor(64, 64, BLANK); { static const unsigned char K[8] = {16,56,124,236,28,60,60,126}; for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) ImageDrawRectangle(&ic, c * 8, r * 8, 8, 8, K[r] >> (7 - c) & 1 ? Color{255, 202, 92, 255} : Color{46, 32, 78, 255}); SetWindowIcon(ic); }
    if (test == "--icon" && argc > 2) { ImageResizeNN(&ic, 256, 256); ExportImage(ic, argv[2]); CloseWindow(); return 0; }
    UnloadImage(ic); if (!head) { InitAudioDevice(); if (IsAudioDeviceReady()) { initSounds(); music::start(); } }
    loadAll(); brain = std::make_unique<Brain>(); refresh(); resizeRT(1280, 720); updateCamera(0);
    int rc = 0; gFullReq = game && optFull; optFull = optFull && !gFullReq;
    if (head) rc = headless(test == "--soak" ? "play" : "shots", argc > 2 ? argv[2] : ".", part, nParts);
    int settle = 0;
    if (!head) while (!WindowShouldClose() && !gQuit) {
        float dt = fminf(GetFrameTime(), 0.1f); resizeRT(GetScreenWidth(), GetScreenHeight());
        uiMouse = GetMousePosition() * (1.0f / gScale); uiClick = IsMouseButtonPressed(MOUSE_BUTTON_LEFT); uiDown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        if (A.on && !gMenu && (uiClick || IsKeyPressed(KEY_SPACE)) && !uiHot) { A.sparkAcc = 0; gSlow = 0; gTime += 0; for (int i = 0; i < 400 && A.on; i++) updateGame(1 / 60.0f, 1 / 60.0f); uiClick = false; }  // skip
        input(dt); step(dt); updateMusic(dt);
        BeginDrawing(); ClearBackground(BLACK); DrawTexturePro(gUI.texture, {0, 0, (float)iw, -(float)ih}, {0, 0, (float)iw * gScale, (float)ih * gScale}, {0, 0}, 0, WHITE); EndDrawing();
        if (gFullReq) { gFullReq = false; setFullscreen(!optFull); settle = 30; }
        else if (settle > 0) settle--;  // let the desktop finish resizing before trusting the size
        else if (!optFull && !IsWindowMaximized() && !IsWindowMinimized()) { optW = GetScreenWidth(); optH = GetScreenHeight(); }
        if (askW) {
            if (IsWindowMaximized()) RestoreWindow();
            Vector2 at = GetWindowPosition(); int m = GetCurrentMonitor(); Vector2 mp = GetMonitorPosition(m); SetWindowPosition((int)fmaxf(mp.x, at.x + (GetScreenWidth() - askW) / 2), (int)fmaxf(mp.y, at.y + (GetScreenHeight() - askH) / 2));
            SetWindowSize(askW, askH); settle = 30; optW = askW; optH = askH; askW = askH = 0;
        }
        if (test == "--display-test") {  // drive the real window through every transition
            static int n = 0; n++; auto rep = [&](const char* s) { printf("%s (monitor %dx%d): window %dx%d, scene %dx%d x%d, saved %dx%d full=%d\n", s, GetMonitorWidth(GetCurrentMonitor()), GetMonitorHeight(GetCurrentMonitor()), GetScreenWidth(), GetScreenHeight(), iw, ih, gScale, optW, optH, optFull); fflush(stdout); };
            if (n == 40) { rep("start"); askW = 960; askH = 540; } if (n == 100) { rep("after 960x540"); gFullReq = true; } if (n == 180) { rep("fullscreen"); gFullReq = true; } if (n == 260) { rep("back to window"); break; }
        }
        else settings.saveIfChanged();
    }
    brain.reset(); music::stop(); if (IsAudioDeviceReady()) CloseAudioDevice(); CloseWindow(); return rc;
}
