#pragma once
// Every mesh in the game is generated here from code: no asset files.
#include "raylib.h"
#include "raymath.h"
#include "chess.hpp"
#include <cmath>
#include <functional>
#include <vector>

static const float VX = 1.0f / 16.0f;  // voxel size in board squares
struct Voxel { Vector3 p; Color c; };

static float hash3(int x, int y, int z) { unsigned h = x * 374761393u + y * 668265263u + z * 2147483647u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.0f; }
static Color shade(Color c, float f) { auto k = [&](int v) { return (unsigned char)Clamp(v * f, 0, 255); }; return {k(c.r), k(c.g), k(c.b), c.a}; }

struct MeshBuilder {
    std::vector<float> v, n; std::vector<unsigned char> c;
    // faces bitmask: +x -x +y -y +z -z
    // `light`, if given, returns a brightness for the corner u*a + w*b of the face with normal n
    using CornerLight = std::function<float(Vector3 n, Vector3 u, Vector3 w, int a, int b)>;
    void box(Vector3 o, Vector3 h, Color col, int faces = 63, const CornerLight& light = nullptr) {
        static const Vector3 N[6] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
        for (int f = 0; f < 6; f++) {
            if (!(faces >> f & 1)) continue;
            Vector3 nn = N[f], u = fabsf(nn.y) > 0.5f ? Vector3{1,0,0} : Vector3{0,1,0}, w = Vector3CrossProduct(nn, u);
            auto P = [&](float a, float b) { Vector3 d = Vector3Add(nn, Vector3Add(Vector3Scale(u, a), Vector3Scale(w, b))); return Vector3{o.x + d.x * h.x, o.y + d.y * h.y, o.z + d.z * h.z}; };
            Vector3 q[6] = {P(-1,-1), P(1,-1), P(1,1), P(-1,-1), P(1,1), P(-1,1)};
            static const int AB[6][2] = {{-1,-1}, {1,-1}, {1,1}, {-1,-1}, {1,1}, {-1,1}};
            for (int k = 0; k < 6; k++) {
                Vector3 p = q[k]; Color cc = light ? shade(col, light(nn, u, w, AB[k][0], AB[k][1])) : col;
                v.insert(v.end(), {p.x, p.y, p.z}); n.insert(n.end(), {nn.x, nn.y, nn.z}); c.insert(c.end(), {cc.r, cc.g, cc.b, cc.a});
            }
        }
    }
    Mesh build(bool dynamic = false) {
        Mesh m{}; m.vertexCount = (int)v.size() / 3; m.triangleCount = m.vertexCount / 3;
        m.vertices = (float*)MemAlloc(v.size() * 4); memcpy(m.vertices, v.data(), v.size() * 4);
        m.normals = (float*)MemAlloc(n.size() * 4); memcpy(m.normals, n.data(), n.size() * 4);
        m.colors = (unsigned char*)MemAlloc(c.size()); memcpy(m.colors, c.data(), c.size());
        UploadMesh(&m, dynamic); return m;
    }
};

struct Palette { Color body, dark, accent, glow; };
static const Palette PAL[2] = {
    {{238, 220, 186, 255}, {206, 172, 128, 255}, {244, 168, 36, 255}, {250, 200, 92, 170}},
    {{100, 68, 144, 255}, {60, 38, 94, 255}, {236, 44, 84, 255}, {255, 78, 130, 170}}};

struct PieceModel { Mesh mesh; std::vector<Voxel> vox; float h; };

static PieceModel makePiece(int type, int side) {
    constexpr int W = 15, H = 30, C = 7; static int g[W][H][W]; memset(g, 0, sizeof g);
    const Palette& P = PAL[side];
    std::vector<float> r; std::vector<int> mat;  // radius + material (1 body, 2 dark, 3 accent, 4 glow) per layer
    auto L = [&](std::initializer_list<float> rs, int m = 1) { for (float x : rs) { r.push_back(x); mat.push_back(m); } };
    using namespace chess;
    switch (type) {
        case PAWN: L({5.3f, 5.3f}, 2); L({4.5f}, 3); L({3.4f, 2.6f, 2.3f, 2.3f}); L({3.4f}, 3); L({2.4f, 3.3f, 3.7f, 3.7f, 3.3f, 2.2f}); break;
        case ROOK: L({6.1f, 6.1f}, 2); L({5.2f}, 3); L({4.4f, 4.0f, 3.7f, 3.6f, 3.6f, 3.6f, 3.7f}); L({4.7f}, 3); L({5.2f, 5.2f, 5.2f, 5.2f}); break;
        case KNIGHT: L({6.1f, 6.1f}, 2); L({5.2f}, 3); L({4.4f}); break;
        case BISHOP: L({5.8f, 5.8f}, 2); L({4.8f}, 3); L({3.6f, 2.9f, 2.5f, 2.3f, 2.3f, 2.3f}); L({3.8f}, 3); L({2.5f, 3.4f, 3.9f, 4.1f, 3.9f, 3.4f, 2.7f, 2.0f}); L({1.2f, 1.2f}, 3); break;
        case QUEEN: L({6.3f, 6.3f}, 2); L({5.3f}, 3); L({4.3f, 3.5f, 3.0f, 2.7f, 2.5f, 2.4f, 2.4f, 2.5f}); L({4.2f}, 3); L({2.8f, 3.0f, 3.5f, 4.1f, 4.7f}); L({4.9f, 5.1f}, 3); L({2.6f, 1.5f}); L({1.5f, 1.1f}, 4); break;
        case KING: L({6.3f, 6.3f}, 2); L({5.3f}, 3); L({4.4f, 3.7f, 3.3f, 3.1f, 3.0f, 2.9f, 2.9f, 3.0f}); L({4.5f}, 3); L({3.2f, 3.5f, 3.9f, 4.3f, 4.6f}); L({4.7f}, 3); L({3.4f, 2.0f}); break;
    }
    int top = (int)r.size();
    for (int y = 0; y < top; y++) for (int x = 0; x < W; x++) for (int z = 0; z < W; z++)
        if ((x - C) * (x - C) + (z - C) * (z - C) <= r[y] * r[y]) g[x][y][z] = mat[y];
    if (type == ROOK) for (int y = top - 3; y < top; y++) for (int x = 0; x < W; x++) for (int z = 0; z < W; z++) {
        int dx = x - C, dz = z - C; bool in = dx * dx + dz * dz <= 3.3f * 3.3f;
        if (in) g[x][y][z] = y == top - 3 ? 2 : 0;
        else if (y >= top - 2 && (abs(dx) <= 1 || abs(dz) <= 1)) g[x][y][z] = 0;
    }
    if (type == BISHOP) for (int k = 0; k < 4; k++) for (int x = 0; x < W; x++) g[x][13 + k][C + 1 + k] = g[x][13 + k][C + 1 + k] ? (k == 0 ? 3 : 0) : 0;  // mitre slit
    if (type == QUEEN) for (int x = 0; x < W; x++) for (int z = 0; z < W; z++) {  // crown points
        int dx = x - C, dz = z - C; float d = sqrtf(dx * dx + dz * dz); if (d < 3.9f || d > 5.2f) continue;
        bool pt = (dx == 0 || dz == 0 || abs(dx) == abs(dz)); if (pt) { g[x][19][z] = 3; g[x][20][z] = 4; }
    }
    if (type == KING) { for (int y = top; y < top + 5; y++) for (int z = 0; z < 2; z++) g[C][y][C + z] = 4; for (int x = -2; x <= 2; x++) for (int z = 0; z < 2; z++) g[C + x][top + 2][C + z] = 4; top += 5; }
    if (type == KNIGHT) {
        static const char* S[15] = {"....3.2......", "...331.......", "..33111......", ".33111111....", ".331114111...", ".3311111111..", "33311111111..", "3331111..111.",
                                    "3331111..22..", "33311111.....", ".3331111.....", ".33311111....", "..3311111....", "..33111111...", "..33111111..."};
        for (int i = 0; i < 15; i++) { int y = top + 14 - i; for (int a = 0; a < 13; a++) { char ch = S[i][a]; if (ch == '.') continue;
            int m = ch - '0', hw = i == 0 ? 1 : (m == 3 ? 1 : (a >= 8 ? 1 : (i > 11 ? 3 : 2)));
            for (int x = -hw; x <= hw; x++) { if (i <= 1 && x == 0 && m != 3) continue; g[C + x][y][1 + a] = (m == 4 && abs(x) < hw) ? 1 : m; } } }
        top += 15;
    }
    PieceModel out; out.h = top * VX; MeshBuilder mb;
    auto at = [&](int x, int y, int z) { return x >= 0 && x < W && y >= 0 && y < H && z >= 0 && z < W && g[x][y][z]; };
    for (int x = 0; x < W; x++) for (int y = 0; y < top; y++) for (int z = 0; z < W; z++) {
        int m = g[x][y][z]; if (!m) continue;
        int f = (!at(x+1,y,z)) | (!at(x-1,y,z)) << 1 | (!at(x,y+1,z)) << 2 | (!at(x,y-1,z)) << 3 | (!at(x,y,z+1)) << 4 | (!at(x,y,z-1)) << 5;
        if (!f) continue;
        Color c = m == 1 ? P.body : m == 2 ? P.dark : m == 3 ? P.accent : P.glow;
        c = shade(c, (0.97f + 0.05f * hash3(x, y, z)) * (0.88f + 0.14f * y / top));
        Vector3 p{(x - C) * VX, (y + 0.5f) * VX, (z - C) * VX};
        mb.box(p, {VX / 2, VX / 2, VX / 2}, c, f, [&](Vector3 n, Vector3 u, Vector3 w, int a, int b) {
            // baked ambient occlusion in creases, highlight along upper rims
            auto solid = [&](int ka, int kb) { return at(x + (int)(n.x + u.x * a * ka + w.x * b * kb), y + (int)(n.y + u.y * a * ka + w.y * b * kb), z + (int)(n.z + u.z * a * ka + w.z * b * kb)) ? 1 : 0; };
            int s1 = solid(1, 0), s2 = solid(0, 1), occ = s1 && s2 ? 3 : s1 + s2 + solid(1, 1);
            float k = 1 - 0.19f * occ; if (n.y > 0.5f) k *= 1.06f; else if (!at(x, y + 1, z)) k *= 1.14f; return k; }); out.vox.push_back({p, c});
    }
    out.mesh = mb.build(); return out;
}

static Mesh makeTile(int kind, int variant) {  // 0 light, 1 dark, 2 neutral (tinted for highlights)
    MeshBuilder b; Color base = kind == 2 ? Color{196, 196, 196, 255} : kind ? Color{62, 86, 120, 255} : Color{138, 156, 178, 255};
    const int N = 16; float s = 1.0f / N;
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) {
        bool edge = !i || !j || i == N - 1 || j == N - 1;
        bool hi = !edge && (i == 1 || j == 1), lo = !edge && !hi && (i == N - 2 || j == N - 2);  // chiselled border
        float f = (edge ? 0.74f : hi ? 1.10f : lo ? 0.91f : 1.0f) * (0.985f + 0.03f * hash3(i / 2 + variant * 17, kind, j / 2 + variant * 31));
        b.box({(i + 0.5f) * s - 0.5f, -0.15f, (j + 0.5f) * s - 0.5f}, {s / 2, 0.15f, s / 2}, shade(base, f), 4);
    }
    b.box({0, -0.15f, 0}, {0.5f, 0.15f, 0.5f}, shade(base, 0.6f), 63 & ~4);
    return b.build();
}

static Mesh makeFrame() {  // rim with coordinates
    MeshBuilder b; Color wood{74, 48, 78, 255}, gold{236, 178, 74, 255};
    for (int i = -19; i < 19; i++) for (int k = 0; k < 2; k++) for (int s = -1; s <= 1; s += 2) {
        float t = (i + 0.5f) * 0.25f, o = s * (4.125f + k * 0.25f), h = 0.16f + 0.01f * (k == 1);
        if (fabsf(t) > 4.5f) continue;
        Color c = shade(wood, 0.9f + 0.2f * hash3(i, k, s)); if (k == 1 && (i & 3) == 0) c = shade(wood, 1.35f);
        b.box({t, -h + 0.02f, o}, {0.125f, h, 0.125f}, c);
        if (fabsf(t) < 4.0f) b.box({o, -h + 0.02f, t}, {0.125f, h, 0.125f}, c);
    }
    static const int GL[16][5] = {{2,5,7,5,5},{6,5,6,5,6},{3,4,4,4,3},{6,5,5,5,6},{7,4,6,4,7},{7,4,6,4,4},{3,4,5,5,3},{5,5,7,5,5},
                                  {2,6,2,2,7},{6,1,2,4,7},{6,1,2,1,6},{5,5,7,1,1},{7,4,6,1,6},{3,4,6,5,2},{7,1,2,2,2},{2,5,2,5,2}};
    const float q = 0.055f;
    auto glyph = [&](int id, float cx, float cz, bool flip) {
        for (int r = 0; r < 5; r++) for (int c = 0; c < 3; c++) if (GL[id][r] >> (2 - c) & 1) {
            float dx = (c - 1) * q, dz = (r - 2) * q; if (flip) { dx = -dx; dz = -dz; }
            b.box({cx + dx, 0.035f, cz + dz}, {q / 2, 0.015f, q / 2}, gold);
        } };
    for (int i = 0; i < 8; i++) { glyph(i, i - 3.5f, 4.25f, false); glyph(i, i - 3.5f, -4.25f, true); glyph(8 + i, -4.25f, 3.5f - i, false); glyph(8 + i, 4.25f, 3.5f - i, true); }
    return b.build();
}

static Mesh makeIsland() {
    MeshBuilder b; const float s = 0.5f;
    for (int x = -13; x < 13; x++) for (int z = -13; z < 13; z++) {
        float px = (x + 0.5f) * s, pz = (z + 0.5f) * s, d = sqrtf(px * px + pz * pz) + (hash3(x, 5, z) - 0.5f) * 0.7f;
        bool under = fabsf(px) < 4.5f && fabsf(pz) < 4.5f;
        if (d > 6.35f && !under) continue;
        float top = -0.32f - (under ? 0 : 0.12f * floorf(hash3(x, 9, z) * 2.5f));
        int depth = 1 + (int)(std::max(0.0f, 6.6f - d) * 1.15f + hash3(x, 2, z) * 2.2f);
        for (int y = 0; y < depth; y++) {
            float k = hash3(x, y + 40, z);
            Color c = y == 0 ? Color{78, 150, 92, 255} : y == 1 ? Color{112, 78, 70, 255} : Color{88, 78, 112, 255};
            if (y > 1 && k > 0.965f) c = {90, 240, 230, 30};  // crystals
            b.box({px, top - s / 2 - y * s, pz}, {s / 2, s / 2, s / 2}, shade(c, 0.85f + 0.3f * k), y == 0 ? 63 & ~8 : 63 & ~4);
        }
        if (!under && hash3(x, 77, z) > 0.72f) {  // tufts and flowers
            float k = hash3(x, 78, z); Color c = k > 0.8f ? Color{255, 190, 90, 255} : k > 0.6f ? Color{240, 110, 160, 255} : Color{110, 190, 100, 255};
            b.box({px, top + 0.07f, pz}, {0.035f, 0.07f, 0.035f}, {80, 160, 84, 255}); b.box({px, top + 0.17f, pz}, {0.06f, 0.05f, 0.06f}, c);
        }
    }
    return b.build();
}
