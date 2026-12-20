// Capture animations 7-25 (1-6 live in main.cpp). Included by main.cpp after Anim, Pose and the effect helpers.
// Any piece can use any style. Timeline: t = 0 start, hitT = the victim is struck, hitT + burst = second beat, endT = done.
#pragma once
enum Style { ST_UPPERCUT = 1, ST_STOMP, ST_BEAM, ST_RAM, ST_BLACKHOLE, ST_SWORD, ST_METEOR, ST_FREEZE, ST_TORNADO, ST_SCAN, ST_ANVIL, ST_PORTAL, ST_ROCKET,
             ST_BLASTER, ST_UFO, ST_HOMERUN, ST_SPIKES, ST_BALLOON, ST_FIRE, ST_CLONES, ST_DRILL, ST_GLITCH, ST_BOWLING, ST_SAW, ST_TSUNAMI, ST_COUNT };
struct StyleInfo { const char* name; float hit, end, burst; int sound; float pitch; };
static const StyleInfo STYLES[ST_COUNT] = {{"", 0, 0, 99, 0, 1},
    {"UPPERCUT", 0.72f, 1.9f, 0.55f, S_WHOOSH, 0.9f}, {"SKY STOMP", 1.05f, 2.0f, 99, S_WHOOSH, 0.9f}, {"HOLY BEAM", 1.15f, 2.9f, 99, S_CHARGE, 0.9f}, {"BATTERING RAM", 0.95f, 1.9f, 99, S_WHOOSH, 0.9f},
    {"BLACK HOLE", 1.35f, 3.5f, 1.05f, S_CHARGE, 0.9f}, {"SWORD SLASH", 0.90f, 2.3f, 0.74f, S_WHOOSH, 0.9f},
    {"METEOR", 1.00f, 2.4f, 99, S_FIRE, 0.8f}, {"DEEP FREEZE", 1.25f, 2.5f, 99, S_ICE, 1.0f}, {"TORNADO", 0.70f, 3.0f, 99, S_WATER, 0.7f}, {"DELETED", 0.70f, 2.6f, 99, S_UFO, 1.6f},
    {"ANVIL", 1.00f, 2.6f, 0.60f, S_WHOOSH, 0.6f}, {"PORTAL", 0.80f, 3.0f, 0.85f, S_UFO, 0.8f}, {"LIFTOFF", 0.80f, 3.1f, 1.15f, S_FIRE, 1.0f}, {"PIXEL BLASTER", 0.50f, 2.6f, 99, S_CHARGE, 1.8f},
    {"ABDUCTED", 1.00f, 3.3f, 1.10f, S_UFO, 1.0f}, {"HOME RUN", 0.75f, 2.6f, 0.95f, S_WHOOSH, 0.8f}, {"EARTH SPIKES", 0.80f, 2.5f, 99, S_STOMP, 0.6f}, {"BALLOON POP", 1.30f, 2.6f, 99, S_CHARGE, 1.2f},
    {"DRAGON FIRE", 1.10f, 2.8f, 99, S_FIRE, 0.9f}, {"SHADOW CLONES", 0.90f, 2.5f, 99, S_WHOOSH, 1.3f}, {"DRILL", 0.85f, 2.7f, 99, S_WHOOSH, 0.7f}, {"GLITCH", 0.60f, 2.5f, 99, S_ZAP, 1.6f},
    {"BOWLING", 0.80f, 2.5f, 0.75f, S_WHOOSH, 0.7f}, {"BUZZSAW", 0.90f, 2.6f, 99, S_DRILL, 1.3f}, {"TSUNAMI", 0.90f, 2.7f, 99, S_WATER, 0.9f}};

static int forceStyle = 0;  // set by tests
static int nextStyle() {    // dealt from a shuffled deck: all 25 appear before any repeats
    static std::vector<int> deck; static int last = 0;
    if (forceStyle) return forceStyle;
    if (deck.empty()) {
        for (int i = 1; i < ST_COUNT; i++) deck.push_back(i);
        for (int i = (int)deck.size() - 1; i > 0; i--) std::swap(deck[i], deck[rand() % (i + 1)]);
        if (deck.back() == last) std::swap(deck.front(), deck.back());
    }
    last = deck.back(); deck.pop_back(); return last;
}
static void bang(Vector3 p, float s, Vector3 light);
static const Vector3 UP{0, 1, 0};
static float vicH() { return gPiece[A.vside][A.vic].h; }
static float atkH() { return gPiece[A.side][A.atk].h; }
static float tumbleLift(float a, float h) { return fmaxf(0, -h * cosf(a)) + 0.33f * fabsf(sinf(a)); }  // keeps a rotating piece above the floor
static void block(Vector3 p, Vector3 s, Color c, float yaw = 0) { drawMesh(gCube, MatrixMultiply(MatrixMultiply(MatrixScale(s.x, s.y, s.z), MatrixRotateY(yaw)), MatrixTranslate(p.x, p.y, p.z)), c); }
static float sawPos() { return -3.6f + 4.0f * A.t; }
static float waveStart() { return -fmaxf(4.0f, Vector3Distance(A.A, A.V) + 1.0f); }
static float wavePos() { return waveStart() * (1 - A.t / A.hitT); }

static void newAttackerPose(Pose& o) {
    float t = A.t, h = A.hitT, e = A.endT; Vector3 d = A.dir, strike = A.V - d * 0.75f;
    switch (A.style) {
        case ST_HOMERUN: {
            float k = sm(0.05f, 0.45f, t), g = sm(e - 0.7f, e - 0.15f, t); o.p = Vector3Lerp(Vector3Lerp(A.A, strike, k), A.B, g); o.p.y = 0.4f * sinf(k * PI) + 0.35f * sinf(g * PI);
            o.yaw += -1.2f * sm(0.35f, h - 0.15f, t) + (1.2f + 2 * PI) * sm(h - 0.13f, h + 0.45f, t); break; }
        case ST_CLONES: {
            float k = sm(h - 0.22f, h + 0.02f, t), g = sm(e - 0.7f, e - 0.15f, t); Vector3 far = A.V + d * 0.9f; o.p = Vector3Lerp(Vector3Lerp(A.A, far, k), A.B, g);
            o.sy = 1 - 0.25f * sm(0.05f, 0.5f, t) * (1 - k); o.tilt = 0.4f * sinf(k * PI) - 0.2f * sinf(g * PI); o.p.y = 0.3f * sinf(g * PI); break; }
        case ST_DRILL: {
            float H = atkH(), up = sm(0.05f, 0.6f, t), dn = ramp(h - 0.12f, h + 0.75f, t), out = sm(h + 0.9f, e - 0.1f, t); float tip = Lerp(Lerp(0, 1.9f, up), 0.02f, dn), a = PI * up + PI * out;
            o.p = Vector3Lerp(Vector3Lerp(A.A, A.V, up), A.B, out); o.tilt = a; o.yaw += 2 * PI * 12 * sm(0.3f, h + 1.2f, t);
            o.p.y = (tip + 1.3f * sinf(out * PI)) * (1 - out) + tumbleLift(a, H) * (1 - 0.15f * sinf(up * PI)); if (out > 0) o.p.y = fmaxf(o.p.y, tumbleLift(a, H)); break; }
        case ST_BOWLING: {
            float c = sm(0, 0.25f, t), k = powf(ramp(0.25f, h, t), 1.6f), g = sm(e - 0.7f, e - 0.15f, t); o.p = Vector3Lerp(Vector3Lerp(A.A - d * (0.3f * c), strike, k), A.B, g);
            o.tilt = 4 * PI * k; o.p.y = tumbleLift(o.tilt, atkH()) * (k < 1 ? 1 : 0) + 0.35f * sinf(g * PI); break; }
        case ST_TSUNAMI: {  // surfs to the target
            float d0 = Vector3Distance(A.A, A.V), s = Clamp(wavePos(), -d0, 0), k = d0 > 0 ? 1 + s / d0 : 1, ride = sm(-d0 - 1.2f, -d0, wavePos()) * (1 - sm(h + 0.45f, h + 1.0f, t)), g = sm(h + 0.5f, e - 0.1f, t);
            o.p = Vector3Lerp(Vector3Lerp(A.A, A.V, k), A.B, g); o.p.y = ride * (1.35f + 0.08f * sinf(t * 12)); o.tilt = -0.25f * ride; break; }
        default: {  // casters: wind up, throw, then hop over
            float w = sm(0.05f, h * 0.7f, t), cast = sm(h - 0.15f, h, t), g = sm(e - 0.75f, e - 0.15f, t), live = 1 - sm(h + 0.3f, h + 0.7f, t); o.p = Vector3Lerp(A.A, A.B, g); o.p.y = 0.6f * sinf(g * PI);
            o.tilt = (-0.35f * w * (1 - cast) + 0.3f * cast) * live; o.sy = 1 - 0.12f * w * (1 - cast);
            if (A.style == ST_METEOR || A.style == ST_ANVIL || A.style == ST_SPIKES) { float j = ramp(0.1f, h, t); o.p.y += 0.7f * 4 * j * (1 - j); }  // jump, land on the beat
            if (A.style == ST_TORNADO) o.yaw += 2 * PI * 4 * sm(0, h + 0.8f, t);
            if (A.style == ST_BLASTER && t > h && t < h + 1) o.p = o.p - d * (0.14f * (1 - fmodf((t - h) / 0.16f, 1.0f)));
            if (A.style == ST_FREEZE || A.style == ST_UFO || A.style == ST_PORTAL || A.style == ST_SCAN) o.p.y += 0.3f * w * live + 0.04f * sinf(t * 8) * w * live;
            if (A.style == ST_BALLOON && t < h) o.sy = 1 + 0.12f * sinf(t * 22) * w;  // pumping
        }
    }
}
static void newVictimPose(Pose& o) {
    float t = A.t, h = A.hitT, u = t - h; Vector3 d = A.dir;
    switch (A.style) {
        case ST_ANVIL: if (u > 0) { o.p = A.V; o.sy = 0.10f; o.sx = 1.5f; } break;
        case ST_PORTAL: if (u > 0) { o.p = A.V; o.p.y = -5.5f * u * u; o.yaw += 5 * u; o.sy = 1 + fminf(u, 0.6f); o.sx = 1 - 0.5f * fminf(u, 0.8f); } break;
        case ST_ROCKET: { float r = sm(0.4f, h, t); o.p = A.V + rdir() * (0.03f * r); o.p.y = fabsf(o.p.y); if (u > 0) { o.p.y = 2.5f * u * u; o.yaw += 8 * u * u; } break; }
        case ST_UFO: if (u > 0) { float k = sm(0, 1.05f, u); o.p = A.V; o.p.y = 2.1f * k; o.yaw += 6 * u; o.sx = o.sy = 1 - 0.75f * k; o.tilt = 0.5f * sinf(u * 5); } break;
        case ST_HOMERUN: if (u > 0) { o.p = A.V + d * (5.5f * u) + A.perp * (0.6f * u); o.p.y = 5.2f * u - 1.6f * u * u; o.tilt = 15 * u; o.yaw += 4 * u; o.sx = o.sy = 1 - 0.35f * ramp(0.3f, 0.95f, u); } break;
        case ST_BALLOON: { float k = sm(0.3f, h, t); o.sx = 1 + 1.15f * k + 0.05f * sinf(t * 40) * k; o.sy = 1 + 0.45f * k; o.p.y = 0.35f * k; break; }
        case ST_BOWLING: if (u > 0) { float k = ramp(0, 0.6f, u); o.p = A.V + d * (1.1f * (1 - (1 - k) * (1 - k))); o.tilt = 1.5f * sm(0, 0.35f, u); o.p.y = 0.5f * 4 * k * (1 - k) + 0.3f * sm(0, 0.35f, u); } break;
        case ST_GLITCH: { float q = floorf(t * 22); if (t > 0.15f) o.p = A.V + A.perp * ((hash3((int)q, 3, 1) - 0.5f) * 0.5f * ramp(0.15f, h, t)); o.p.y = hash3((int)q, 9, 2) > 0.8f ? 0.15f : 0; break; }
        case ST_FREEZE: if (t < h - 0.3f && t > 0.6f) o.p = A.V; break;
    }
}
static Color victimTint() {
    static const Color c[4] = {WHITE, {60, 255, 120, 90}, {255, 60, 220, 90}, WHITE};
    return A.style == ST_GLITCH && A.t > 0.15f ? c[(int)(A.t * 22) & 3] : WHITE;
}
static Vector4 victimWash() {  // colour the victim is being painted towards, w = how far
    float t = A.t, h = A.hitT;
    switch (A.style) {
        case ST_FREEZE: return {0.50f, 0.86f, 1.0f, 0.9f * ramp(0.35f, 0.95f, t)};
        case ST_FIRE: return {0.10f, 0.08f, 0.08f, 0.92f * ramp(0.5f, h, t)};
        case ST_BALLOON: return {1.0f, 0.42f, 0.55f, 0.75f * ramp(0.3f, h, t)};
        case ST_UFO: return {0.55f, 1.0f, 0.65f, 0.6f * ramp(h, h + 0.4f, t)};
    }
    return {};
}
static void newOnHit() {
    Vector3 V = A.V, mid = V + UP * 0.6f, d = A.dir; Matrix P = poseM(victimPose()); float H = vicH(); int vs = A.vside;
    auto all = [&](const Init& f) { A.vicGone = true; shatter(A.vic, vs, P, f); };
    auto out = [&](Vector3 p) { Vector3 r = p - V; r.y = 0; return Vector3Normalize(r + rdir() * 0.05f); };
    switch (A.style) {
        case ST_METEOR:
            play(S_STOMP, 0.7f); play(S_SHATTER, 0.7f); bang(V, 1.4f, {1, 0.6f, 0.3f}); waves.push_back({V, 0, 0.6f}); rings.push_back({V, 0, 0.8f, 7, {255, 140, 50, 0}}); dust(V, 50, 4);
            all([&](Particle& q, Vector3) { q.v = out(q.p) * frnd(2, 7); q.v.y = frnd(2, 7); if (frnd() < 0.4f) q.col = {255, (unsigned char)frnd(90, 210), 40, 20}; }); spark(mid, {255, 150, 50, 0}, 70, 7); break;
        case ST_FREEZE:
            play(S_ICE, 1.3f); play(S_SHATTER, 1.6f); bang(mid, 0.9f, {0.7f, 0.95f, 1}); spark(mid, {200, 245, 255, 0}, 50, 5);
            all([&](Particle& q, Vector3) { float k = frnd(0.7f, 1); q.col = {(unsigned char)(150 * k), (unsigned char)(225 * k), 255, 150}; q.v = out(q.p) * frnd(1, 4.5f); q.v.y = frnd(0.5f, 4); q.size *= frnd(0.7f, 1.5f); }); break;
        case ST_TORNADO:
            play(S_WATER, 0.6f); gShake = 0.08f;
            all([&](Particle& q, Vector3 l) { Vector3 r = q.p - V; q.delay = 0.5f * (1 - l.y / H) + frnd(0, 0.1f); q.funnel = true; q.vt = q.vort = frnd(0.7f, 1.3f); q.c = V; q.a0 = atan2f(r.z, r.x); q.r0 = hypotf(r.x, r.z); q.y0 = q.p.y; q.v = rdir() * 3; q.life = frnd(1, 2.4f); }); break;
        case ST_SCAN:
            play(S_BEAM, 1.5f); gSlow = 0.1f;
            all([&](Particle& q, Vector3 l) { q.delay = 0.95f * (1 - l.y / H); q.v = out(q.p) * frnd(0.5f, 2.5f); q.v.y = frnd(-0.2f, 0.6f); q.grav = 0; q.spin = 0; q.ang = 0; q.life = frnd(0.3f, 0.8f); q.bounce = false; if (frnd() < 0.5f) q.col = {80, 255, 140, 90}; }); break;
        case ST_ANVIL: play(S_STOMP, 0.8f); play(S_HIT, 2.0f); bang(V, 1.1f, {0.9f, 0.9f, 1}); waves.push_back({V, 0, 0.5f}); dust(V, 50, 3.5f); rings.push_back({V, 0, 0.6f, 6, {220, 220, 240, 0}}); break;
        case ST_PORTAL: play(S_WHOOSH, 0.6f); break;
        case ST_ROCKET: play(S_FIRE, 0.7f); play(S_STOMP, 1.3f); dust(V, 70, 3.5f); gShake = 0.16f; addLight(V + UP * 0.2f, {7, 4, 1.5f}, 0.8f); break;
        case ST_BLASTER:
            all([&](Particle& q, Vector3 l) { int cell = (int)((hash3((int)(l.x * 5 + 9), (int)(l.y * 4), (int)(l.z * 5 + 9)) * 0.5f + 0.5f * (1 - l.y / H)) * 5.99f); q.delay = cell * 0.16f + 0.02f; q.v = d * frnd(1.5f, 6) + rdir() * 2; q.v.y += frnd(0.5f, 3); }); break;
        case ST_UFO: play(S_UFO, 1.4f); addLight(V + UP * 1.5f, {1.5f, 5, 2}, 1.2f); break;
        case ST_HOMERUN: play(S_BAT); play(S_HIT, 1.4f); bang(mid, 0.9f, {1, 0.95f, 0.7f}); spark(mid, {255, 240, 150, 0}, 45, 6); break;
        case ST_SPIKES:
            play(S_STOMP, 1.1f); play(S_SHATTER, 1.0f); bang(V, 1.0f, {0.9f, 0.75f, 0.55f}); waves.push_back({V, 0, 0.35f}); dust(V, 50, 3);
            all([&](Particle& q, Vector3 l) { q.v = out(q.p) * frnd(0.3f, 2.2f); q.v.y = frnd(3, 5) + 4 * l.y; }); break;
        case ST_BALLOON: {
            play(S_POP); gShake = 0.1f; gSlow = 0.2f; shock(mid, 1); static const Color cs[6] = {{255, 80, 110, 160}, {255, 210, 70, 160}, {90, 230, 120, 160}, {80, 190, 255, 160}, {190, 110, 255, 160}, {255, 150, 60, 160}};
            all([&](Particle& q, Vector3) { q.col = cs[rand() % 6]; q.v = Vector3Normalize(q.p - mid + rdir() * 0.1f) * frnd(2, 6); q.v.y += 2; q.grav = 3.2f; q.spin = frnd(-14, 14); }); break; }
        case ST_FIRE:
            play(S_SHATTER, 0.6f); gFlash = 0.3f; gFlashCol = {1, 0.6f, 0.3f}; gShake = 0.08f;
            all([&](Particle& q, Vector3 l) { unsigned char g = (unsigned char)frnd(22, 62); q.col = frnd() < 0.15f ? Color{255, 120, 30, 10} : Color{g, g, g, 255}; q.delay = 0.7f * (1 - l.y / H) + frnd(0, 0.12f); q.v = d * frnd(0.1f, 0.9f) + rdir() * 0.4f; q.v.y = 0; q.grav = 4; q.size *= frnd(0.5f, 1); }); break;
        case ST_CLONES:
            play(S_SLASH, 1.2f); play(S_SLASH, 0.8f); bang(mid, 0.8f, {0.8f, 0.6f, 1});
            all([&](Particle& q, Vector3) { Vector3 r = q.p - V; float a = Vector3DotProduct(r, d), b = Vector3DotProduct(r, A.perp); q.hold = 0.55f; q.hv = (d * (a > 0 ? 1.0f : -1.0f) + A.perp * (b > 0 ? 1.0f : -1.0f)) * 0.45f; q.v = q.hv * 2 + rdir() * 1.2f; if (fminf(fabsf(a), fabsf(b)) < 0.03f) q.col = {200, 140, 255, 0}; }); break;
        case ST_DRILL:
            play(S_DRILL); gShake = 0.12f; gSlow = 0.12f;
            all([&](Particle& q, Vector3 l) { q.delay = 0.72f * (1 - l.y / H); Vector3 r = out(q.p); q.v = Vector3CrossProduct(UP, r) * frnd(2, 5) + r * frnd(1, 3); q.v.y = frnd(0.5f, 3.5f); }); break;
        case ST_GLITCH:
            play(S_ZAP, 2.0f); gFlash = 0.25f; gFlashCol = {0.4f, 1, 0.6f};
            all([&](Particle& q, Vector3 l) { int layer = (int)(l.y * 8); float s = hash3(layer, 5, 5) - 0.5f; q.hold = 0.3f + 0.5f * hash3(layer, 7, 7); q.hv = A.perp * (s * 2.6f); q.v = {}; q.v.y = 0.3f; q.grav = 7; q.spin = 0; q.ang = 0; q.life = frnd(0.6f, 1.6f); if (hash3(layer, 8, 8) > 0.35f) q.col = layer & 1 ? Color{70, 255, 130, 60} : Color{255, 70, 220, 60}; }); break;
        case ST_BOWLING: play(S_BAT, 0.7f); play(S_HIT, 0.8f); bang(mid, 0.7f, {1, 0.9f, 0.8f}); dust(V, 20, 2); break;
        case ST_SAW:
            play(S_SLASH, 0.7f); play(S_SHATTER, 1.4f); bang(mid, 0.6f, {1, 0.9f, 0.6f});
            all([&](Particle& q, Vector3) { float b = Vector3DotProduct(q.p - V, A.perp), s = b > 0 ? 1 : -1; q.hold = 0.6f; q.hv = A.perp * (s * (0.35f + 0.55f * (q.p.y / H))) + UP * (-0.25f * q.p.y); q.v = A.perp * (s * frnd(0.5f, 2)) + rdir() * 0.8f; if (fabsf(b) < 0.03f) q.col = {255, 190, 70, 0}; }); break;
        case ST_TSUNAMI:
            play(S_WATER); gShake = 0.1f;
            all([&](Particle& q, Vector3 l) { q.v = d * frnd(3.2f, 5.5f) + rdir() * 1.2f; q.v.y = frnd(0.5f, 2.5f) + 2 * l.y; q.grav = 6; }); break;
    }
}
static void newOnBurst() {
    Vector3 V = A.V; Pose vp = victimPose(); Matrix P = poseM(vp); A.vicGone = true;
    switch (A.style) {
        case ST_ANVIL: play(S_SHATTER, 1.3f); dust(V, 25, 3); shatter(A.vic, A.vside, P, [&](Particle& q, Vector3) { Vector3 r = q.p - V; r.y = 0; q.v = r * frnd(1, 5); q.v.y = frnd(1, 5); }); break;
        case ST_PORTAL: { play(S_UFO, 1.8f); Vector3 c = V + UP * 2.3f; spark(c, {255, 150, 60, 0}, 40, 3); addLight(c, {5, 3, 1}, 0.8f); Pose o; o.p = c; o.yaw = vp.yaw; shatter(A.vic, A.vside, poseM(o), [&](Particle& q, Vector3 l) { q.delay = 0; q.p = c + rdir() * 0.35f; q.p.y = c.y; q.hold = 0.75f * l.y / vicH(); q.v = rdir() * 0.9f; q.v.y = -2; }); break; }
        case ST_ROCKET: { Vector3 c = vp.p + UP * 0.4f; play(S_SHATTER); play(S_POP, 0.6f); bang(c, 1, {1, 0.7f, 0.9f}); static const Color cs[4] = {{255, 90, 130, 0}, {255, 220, 90, 0}, {110, 220, 255, 0}, {180, 255, 140, 0}}; for (auto k : cs) spark(c, k, 40, 7, 1, 1.3f);
            shatter(A.vic, A.vside, P, [&](Particle& q, Vector3) { q.v = Vector3Normalize(q.p - c + rdir() * 0.1f) * frnd(2, 6); }); break; }
        case ST_UFO: play(S_POP, 1.6f); spark(vp.p, {150, 255, 170, 0}, 40, 3); break;
        case ST_HOMERUN: play(S_FORGIVE, 1.5f); spark(vp.p, {255, 250, 200, 0}, 60, 4, 1, 0.9f); addLight(vp.p, {5, 5, 4}, 0.5f); break;
        case ST_BOWLING: play(S_SHATTER, 1.1f); gShake = 0.14f; dust(vp.p, 25, 2); shatter(A.vic, A.vside, P, [&](Particle& q, Vector3) { q.v = A.dir * frnd(0.5f, 3.5f) + rdir() * 1.8f; q.v.y = fabsf(q.v.y) + 0.5f; }); break;
    }
}
static Vector3 meteorPos() { float k = ramp(0.3f, A.hitT, A.t); return Vector3Lerp(A.V + UP * 7 - A.dir * 4 + A.perp * 2.5f, A.V + UP * 0.4f, k); }
static Vector3 ufoPos() { float t = A.t, h = A.hitT, g = ramp(h + 1.25f, h + 1.95f, t); return A.V + UP * (9 - 6.5f * sm(0.05f, 0.85f, t) + 5 * g * g) + A.perp * (14 * g * g * g) + A.perp * (0.08f * sinf(t * 4)); }
static void newTick() {  // every 20 ms of animation time
    float t = A.t, h = A.hitT; Vector3 V = A.V, d = A.dir, hd = headOf(attackerPose(), A.side, A.atk);
    auto puff = [&](Vector3 p, Vector3 v, Color c, float size, float life, float grav) { Particle q = basePart(p, c, size); q.v = v; q.life = life; q.grav = grav; q.bounce = false; addPart(q); };
    auto flame = [&] { return Color{255, (unsigned char)frnd(80, 220), 40, 0}; };
    switch (A.style) {
        case ST_METEOR: if (t > 0.3f && t < h) for (int i = 0; i < 3; i++) puff(meteorPos() + rdir() * 0.3f, rdir() * 0.6f, flame(), frnd(0.08f, 0.2f), 0.6f, -1); break;
        case ST_FREEZE: if (t > 0.25f && t < 0.95f) for (int i = 0; i < 3; i++) puff(hd + rdir() * 0.1f, Vector3Normalize(V + UP * 0.5f - hd + rdir() * 0.15f) * 6, {200, 245, 255, 0}, 0.06f, Vector3Distance(V, hd) / 6, 0); break;
        case ST_TORNADO: if (t < h + 1.5f) for (int i = 0; i < 6; i++) { float a = frnd(0, 2 * PI); Particle q = basePart(V + Vector3{0.2f * cosf(a), 0.1f, 0.2f * sinf(a)}, {(unsigned char)frnd(150, 220), 205, 225, 255}, frnd(0.06f, 0.13f)); q.funnel = true; q.vt = q.vort = 0.9f; q.c = V; q.a0 = a; q.r0 = 0.15f; q.y0 = 0; q.life = 0.3f; q.grav = 0; addPart(q); } break;
        case ST_PORTAL: if (t > 0.3f && t < h + 0.6f) { float a = frnd(0, 2 * PI); puff(V + Vector3{0.48f * cosf(a), 0.05f, 0.48f * sinf(a)}, UP * frnd(0.5f, 1.5f), {180, 90, 255, 0}, 0.05f, 0.5f, 0); } break;
        case ST_ROCKET: if (t > 0.35f && !A.vicGone) { Vector3 p = victimPose().p; for (int i = 0; i < 4; i++) puff(p + rdir() * 0.12f, rdir() * 0.8f - UP * 2.5f, i ? flame() : Color{150, 145, 150, 255}, frnd(0.07f, 0.16f), 0.45f, 0); } break;
        case ST_BLASTER: while (A.tick < 6 && t > h + A.tick * 0.16f) { play(S_ZAP, 1.7f + 0.1f * A.tick); spark(V + UP * frnd(0.2f, 1) - d * 0.2f, {120, 230, 255, 0}, 14, 4); gShake = 0.07f; addLight(V + UP * 0.6f, {2, 4, 5}, 0.15f); A.tick++; } break;
        case ST_UFO: if (t > h && t < h + 1.1f) puff(V + rdir() * 0.35f, UP * 2.5f, {150, 255, 170, 0}, 0.05f, 0.9f, 0); break;
        case ST_HOMERUN: if (t > h && !A.vicGone) puff(victimPose().p, rdir() * 0.2f, {240, 240, 255, 60}, 0.1f, 0.5f, 0); break;
        case ST_SPIKES: if (t > 0.3f && t < h) dust(V, 2, 0.8f); break;
        case ST_FIRE: if (t > 0.35f && t < h + 0.35f) { for (int i = 0; i < 6; i++) { float sp = frnd(5, 7); puff(hd + rdir() * 0.08f, Vector3Normalize(V + UP * 0.45f - hd + rdir() * 0.28f) * sp, flame(), frnd(0.07f, 0.17f), (Vector3Distance(V, hd) + 0.3f) / sp, 0); } if (lights.size() < 3) addLight(V + UP * 0.8f, {5, 2.5f, 0.8f}, 0.2f); }
            if (t > h && t < h + 0.9f) puff(V + rdir() * 0.25f + UP * 0.4f, UP * 1.2f, {90, 85, 90, 255}, 0.12f, 0.8f, -0.5f); break;
        case ST_DRILL: if (t > h && t < h + 0.75f) { spark(V + UP * (vicH() * (1 - (t - h) / 0.75f)), {255, 220, 120, 0}, 3, 5, 1, 0.4f); gShake = fmaxf(gShake, 0.05f); } break;
        case ST_SAW: if (fabsf(sawPos()) < 0.45f) { spark(V + UP * 0.5f, {255, 200, 80, 0}, 5, 6, 1, 0.5f); } break;
        case ST_TSUNAMI: if (t > 0.1f && t < h + 0.9f) for (int i = 0; i < 3; i++) { Vector3 p = V + d * (wavePos() + 0.2f) + A.perp * frnd(-2.2f, 2.2f) + UP * frnd(0.8f, 1.3f); if (fabsf(p.x) < 4.4f && fabsf(p.z) < 4.4f) puff(p, d * frnd(1, 3) + UP * frnd(0.5f, 2), {210, 240, 255, 120}, 0.07f, 0.6f, 7); } break;
        case ST_BOWLING: if (t > 0.25f && t < h) dust(attackerPose().p, 1, 0.7f); break;
    }
}
static void newProps() {
    float t = A.t, h = A.hitT; Vector3 V = A.V, d = A.dir, hd = headOf(attackerPose(), A.side, A.atk); float yaw = atan2f(d.x, d.z);
    auto ring = [&](Vector3 c, float r, float s, int n, Color col, float spin) { for (int i = 0; i < n; i++) { float a = i * 2 * PI / n + spin; glowCube(c + Vector3{r * cosf(a), 0, r * sinf(a)}, s, col); } };
    switch (A.style) {
        case ST_METEOR: if (t > 0.3f && t < h) { Vector3 p = meteorPos(); for (int i = 0; i < 14; i++) { Vector3 o{hash3(i, 1, 4) - 0.5f, hash3(i, 2, 4) - 0.5f, hash3(i, 3, 4) - 0.5f}; block(p + o * 0.6f, {0.36f, 0.36f, 0.36f}, i % 3 ? Color{92, 58, 52, 255} : Color{255, 130, 40, 20}, t * 5 + i); } } ring(V + UP * 0.05f, 0.5f * (1.4f - 0.4f * ramp(0, h, t)), 0.07f * (t < h), 16, {255, 90, 50, 0}, t * 3); break;
        case ST_FREEZE: if (t > 0.35f && t < h) { float k = ramp(0.35f, 1.0f, t); for (int i = 0; i < 10; i++) { float a = i * 0.628f, r = 0.36f + 0.08f * hash3(i, 4, 4), H = (0.25f + 0.6f * hash3(i, 5, 5)) * k; block(V + Vector3{r * cosf(a), H / 2, r * sinf(a)}, {0.14f, H, 0.14f}, {150, 225, 255, 130}, a); } } break;
        case ST_SCAN: if (t > 0.25f && t < h + 1.0f) { float y = t < h ? vicH() + 0.15f : vicH() * (1 - (t - h) / 0.95f), r = 0.46f * ramp(0.25f, 0.5f, t); y = fmaxf(y, 0.03f); for (int i = 0; i < 4; i++) { float a = i * PI / 2 + PI / 4, b = a + PI / 2; r = fabsf(r); Vector3 p = V + Vector3{1.4f * r * cosf(a), y, 1.4f * r * sinf(a)}, q = V + Vector3{1.4f * r * cosf(b), y, 1.4f * r * sinf(b)}; glowBar(p, q, 0.05f, {80, 255, 140, 0}); if (t > 0.5f) glowBar(hd, p, 0.018f, {80, 255, 140, 0}); } } break;
        case ST_ANVIL: { float y = t < h ? 8 * (1 - powf(ramp(0.5f, h, t), 2)) : t < h + 0.6f ? 0 : 14 * powf(t - h - 0.6f, 2); if (t < 0.5f || y > 9) break; Vector3 p = V + UP * (y + 0.12f); Color c{84, 88, 104, 255}, c2{118, 124, 144, 255};
            block(p + UP * 0.10f, {0.66f, 0.2f, 0.50f}, c, yaw); block(p + UP * 0.32f, {0.34f, 0.26f, 0.28f}, c, yaw); block(p + UP * 0.58f, {0.95f, 0.28f, 0.48f}, c2, yaw); block(p + UP * 0.62f + A.perp * 0.6f, {0.34f, 0.16f, 0.24f}, c2, yaw); break; }
        case ST_PORTAL: { float r = 0.5f * sm(0.1f, 0.5f, t) * (1 - sm(h + 0.6f, h + 0.85f, t)); if (r > 0.02f) { for (int i = 0; i < 3; i++) block(V + UP * 0.015f, {r * 1.6f, 0.02f, r * 1.6f}, {46, 8, 84, 0}, i * 0.52f); ring(V + UP * 0.05f, r, 0.10f, 18, {180, 90, 255, 0}, t * 4); }
            float r2 = 0.5f * sm(h + 0.55f, h + 0.8f, t) * (1 - sm(h + 1.6f, h + 1.85f, t)); if (r2 > 0.02f) { ring(V + UP * 2.35f, r2, 0.10f, 18, {255, 150, 60, 0}, -t * 4); for (int i = 0; i < 3; i++) block(V + UP * 2.38f, {r2 * 1.6f, 0.02f, r2 * 1.6f}, {90, 36, 8, 0}, i * 0.52f); } break; }
        case ST_BLASTER: for (int i = 0; i < 6; i++) { float u = ramp(h + i * 0.16f - 0.16f, h + i * 0.16f, t); if (u > 0 && u < 1) { Vector3 p = Vector3Lerp(hd, V + UP * (0.2f + 0.8f * hash3(i, 6, 6)), u); glowBar(p, p - Vector3Normalize(V - hd) * 0.35f, 0.10f, {120, 230, 255, 0}); if (u < 0.35f) glowCube(hd, 0.25f, {220, 250, 255, 0}); } } break;
        case ST_UFO: { Vector3 p = ufoPos(); if (p.y > 8.9f) break; for (int i = 0; i < 16; i++) { float a = i * PI / 8 + t * 2; block(p + Vector3{0.75f * cosf(a), 0, 0.75f * sinf(a)}, {0.34f, 0.14f, 0.34f}, {150, 156, 178, 255}, -a); glowCube(p + Vector3{0.92f * cosf(a), -0.02f, 0.92f * sinf(a)}, 0.09f, (i + (int)(t * 12)) & 1 ? Color{255, 90, 110, 0} : Color{120, 255, 160, 0}); } for (int i = 0; i < 3; i++) block(p, {1.1f, 0.2f, 1.1f}, {120, 126, 150, 255}, i * 0.52f + t * 2); block(p + UP * 0.22f, {0.6f, 0.3f, 0.6f}, {110, 230, 255, 90}, t * 2); block(p + UP * 0.40f, {0.38f, 0.14f, 0.38f}, {170, 245, 255, 90}, t * 2);
            if (t > h - 0.1f && t < h + 1.15f) for (int i = 0; i < 14; i++) { float a = i * 0.449f + t * 3; glowBar(p + Vector3{0.35f * cosf(a), -0.1f, 0.35f * sinf(a)}, V + Vector3{0.55f * cosf(a), 0.03f, 0.55f * sinf(a)}, 0.03f, {120, 255, 160, 0}); } break; }
        case ST_HOMERUN: if (t > 0.3f && t < h + 0.45f) { float a = -2.4f + 3.4f * sm(h - 0.14f, h + 0.1f, t); Pose o = attackerPose(); Vector3 dir = d * cosf(a) + A.perp * sinf(a), s = o.p + UP * 0.55f; Color w{196, 138, 80, 255}; bar(s + dir * 0.25f, s + dir * 0.6f, 0.08f, w); bar(s + dir * 0.55f, s + dir * 1.15f, 0.16f, w); } break;
        case ST_SPIKES: { float k = ramp(h - 0.03f, h + 0.06f, t) * (1 - sm(h + 0.6f, h + 0.9f, t)); if (k > 0) for (int i = 0; i < 9; i++) { float a = i * 0.785f, r = i == 8 ? 0 : 0.32f, H = (i == 8 ? 1.5f : 0.7f + 0.5f * hash3(i, 7, 1)) * k; Vector3 b = V + Vector3{r * cosf(a), 0, r * sinf(a)}, e = V + Vector3{r * 1.7f * cosf(a), H, r * 1.7f * sinf(a)}; Color c = i & 1 ? Color{136, 120, 112, 255} : Color{108, 94, 98, 255}; bar(b, Vector3Lerp(b, e, 0.5f), 0.22f, c); bar(Vector3Lerp(b, e, 0.45f), Vector3Lerp(b, e, 0.8f), 0.14f, c); bar(Vector3Lerp(b, e, 0.75f), e, 0.07f, c); } break; }
        case ST_BALLOON: if (t < h) { Vector3 a = hd, b = V + UP * 0.3f; Vector3 p = a; for (int i = 1; i <= 8; i++) { float u = i / 8.0f; Vector3 q = Vector3Lerp(a, b, u) - UP * (0.25f * sinf(u * PI)); bar(p, q, 0.05f + 0.04f * (fabsf(fmodf(t * 3, 1.0f) - u) < 0.15f), {240, 90, 110, 255}); p = q; } } break;
        case ST_CLONES: if (t > 0.15f && t < h + 0.12f) { float in = sm(0.15f, 0.4f, t), k = sm(h - 0.2f, h + 0.08f, t); for (int i = 0; i < 5; i++) { float a = yaw + (i + 1) * PI / 3; Vector3 r{sinf(a), 0, cosf(a)}; Pose o; o.p = V + r * (1.5f - 3.0f * k); o.yaw = a + PI; o.sx = in * (1 - ramp(h, h + 0.12f, t)); o.sy = o.sx; drawMesh(gPiece[A.side][A.atk].mesh, poseM(o), {120, 70, 190, 90}); } }
            if (t > h - 0.04f && t < h + 0.2f) for (int i = 0; i < 3; i++) { float a = yaw + i * PI / 3; Vector3 r{sinf(a), 0, cosf(a)}; glowBar(V + UP * (0.3f + 0.3f * i) - r * 1.3f, V + UP * (0.9f - 0.25f * i) + r * 1.3f, 0.07f * (1 - ramp(h, h + 0.2f, t)) + 0.005f, {225, 180, 255, 0}); } break;
        case ST_GLITCH: if (t > 0.2f && t < h + 0.8f) for (int i = 0; i < 9; i++) { int q = (int)(t * 18) * 10 + i; if (hash3(q, 1, 9) < 0.4f) continue; Vector3 p = V + A.perp * ((hash3(q, 2, 9) - 0.5f) * 1.4f) + UP * (1.3f * hash3(q, 3, 9)); glowBar(p, p + A.perp * (0.15f + 0.5f * hash3(q, 4, 9)), 0.05f, i % 3 == 0 ? Color{255, 70, 220, 0} : i % 3 == 1 ? Color{70, 255, 130, 0} : Color{90, 220, 255, 0}); } break;
        case ST_SAW: { float s = sawPos(); if (s > 5) break; Vector3 c = V + d * s + UP * (0.55f + 2.5f * ramp(1.2f, 4.5f, s) + 2.0f * ramp(-1.5f, -3.6f, s)); float sp = t * 30; for (int i = 0; i < 10; i++) { float a = sp + i * PI / 10; Vector3 r = d * cosf(a) + UP * sinf(a); bar(c - r * 0.62f, c + r * 0.62f, i & 1 ? 0.19f : 0.21f, i & 1 ? Color{176, 184, 204, 255} : Color{158, 166, 188, 255}); } for (int i = 0; i < 18; i++) { float a = sp + i * PI / 9; Vector3 r = d * cosf(a) + UP * sinf(a); bar(c + r * 0.56f, c + r * (i & 1 ? 0.80f : 0.66f), 0.15f, i & 1 ? Color{235, 240, 250, 255} : Color{150, 158, 180, 255}); } glowCube(c, 0.26f, {255, 80, 60, 0}); break; }
        case ST_TSUNAMI: { float s = wavePos(), fade = 1 - ramp(h + 0.5f, h + 1.1f, t); if (fade <= 0) break; fade *= ramp(0, 0.25f, t); for (int i = -9; i <= 9; i++) for (int j = 0; j < 4; j++) { float x = i * 0.25f, H = (1.15f - 0.28f * j + 0.12f * sinf(i * 1.3f + t * 9)) * fade * (1 - 0.35f * fabsf(i) / 9); Vector3 p = V + d * (s - j * 0.25f) + A.perp * x; if (fabsf(p.x) > 4.35f || fabsf(p.z) > 4.35f || H < 0.03f) continue; block(p + UP * (H / 2), {0.26f, H, 0.26f}, (i + j) & 1 ? Color{40, 110, 210, 190} : Color{54, 134, 230, 190}, yaw); if (j < 2) block(p + UP * (H + 0.04f) + d * 0.08f, {0.26f, 0.12f, 0.3f}, {225, 244, 255, 190}, yaw); } break; }
        default: break;
    }
}
