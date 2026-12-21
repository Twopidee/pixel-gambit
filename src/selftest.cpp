#include "chess.hpp"
#include "worker.hpp"
#include <cstdio>
using namespace chess;
static int deep(int n) { volatile char pad[6000]; pad[0] = (char)n; return n ? deep(n - 1) + pad[0] - (char)n : 0; }
int main() {
    { Worker w; w.start([] { deep(1000); }); w.join(); printf("worker stack: 6 MB ok\n"); }  // crashes if the thread's stack is too small
    struct { const char* fen; int d; uint64_t n; } t[] = {
        {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 5, 4865609},
        {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 4, 4085603},
        {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624},
        {"r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333},
        {"rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 4, 2103487}};
    int bad = 0;
    for (auto& x : t) { auto n = perft(Board::fromFen(x.fen), x.d); bool ok = n == x.n; bad += !ok; printf("perft %d: %lu %s\n", x.d, (unsigned long)n, ok ? "ok" : "FAIL"); }
    Search s;
    auto mate = [&](const char* fen, const char* want) {
        auto b = Board::fromFen(fen); s.stop = false; auto m = san(b, s.think(b, {b.key}, 2)); bool ok = m == want; bad += !ok;
        printf("mate: %s %s (%lu nodes)\n", m.c_str(), ok ? "ok" : "FAIL", (unsigned long)s.nodes); };
    mate("6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1", "Ra8#");
    mate("r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 0 1", "Qxf7#");
    mate("kbK5/pp6/1P6/8/8/8/8/R7 w - - 0 1", "Ra6");  // mate in 2
    // ---- Remorse Chess
    auto check = [&](bool ok, const char* what) { bad += !ok; printf("remorse: %s %s\n", what, ok ? "ok" : "FAIL"); };
    auto R = [](const char* fen, std::vector<const char*> guilty = {}) { auto b = Board::fromFen(fen); b.setRemorse(true); for (auto g : guilty) b.setGuilt(g[0] - 'a' + 8 * (g[1] - '1'), true); return b; };
    auto can = [](const Board& b, std::string m) { for (auto x : b.legal()) if (san(b, x) == m) return true; return false; };
    auto go = [](Board b, std::string m) { for (auto x : b.legal()) if (san(b, x) == m) { b.play(x); return b; } printf("illegal %s\n", m.c_str()); exit(1); };
    auto at = [](const char* g) { return g[0] - 'a' + 8 * (g[1] - '1'); };
    { auto b = go(R("4k3/8/8/3p4/8/8/8/3RK3 w - - 0 1"), "Rxd5"); check(b.guilty(at("d5")) && !b.guilty(at("d1")), "capturing makes the capturer guilty"); }
    { auto b = R("4k3/3p4/8/8/3R4/8/6B1/4K3 w - - 0 1", {"d4"}); check(!can(b, "Rxd7") && can(b, "Rd6") && can(b, "Ra4"), "guilty piece moves but can't capture");
      auto c = go(b, "Be4"); check(!c.guilty(at("d4")), "bishop move forgives"); c = go(go(b, "Re4"), "Kf8"); check(c.guilty(at("e4")) && !c.guilty(at("d4")), "guilt travels with the piece"); }
    { auto b = R("4k3/8/8/8/8/3B4/8/R3K3 w - - 0 1", {"a1"}); auto c = go(go(b, "Ra3"), "Kf8"); c = go(c, "Rc3"); check(c.guilty(at("c3")), "standing beside a still bishop doesn't forgive"); }
    { auto b = R("4k3/8/8/8/8/8/8/4RK2 b - - 0 1", {"e1"}); check(!b.inCheck(-1), "guilty piece gives no check"); b.setGuilt(at("e1"), false); check(b.inCheck(-1), "forgiven piece checks again"); }
    { auto b = R("3qk3/8/8/8/8/8/8/3QK3 w - - 0 1"); auto c = go(b, "Qxd8"); check(!c.inCheck(-1) && can(c, "Kxd8"), "a capture itself gives no check"); }
    { auto b = R("4k3/8/8/2pP4/8/8/8/4K3 w - c6 0 1"); auto c = go(b, "dxc6"); check(c.guilty(at("c6")), "en passant counts"); b.setGuilt(at("d5"), true); check(!can(b, "dxc6"), "guilty pawn can't take en passant"); }
    { auto b = R("3nk3/4P3/8/8/8/8/8/4K3 w - - 0 1", {"e7"}); check(!can(b, "exd8=Q"), "guilty pawn can't capture-promote"); }
    { auto b = R("8/8/8/3k4/8/3K4/8/8 w - - 0 1", {"d5"}); check(!can(b, "Kd4") && !can(b, "Ke4"), "kings stay apart even when guilty"); }
    { auto b = R("6k1/5ppp/8/8/8/8/5PPP/r3R1K1 w - - 0 1", {"a1"}); check(can(b, "Re8#") && !can(b, "Rxa1") == false, "mate and captures with a guilty attacker"); }
    { std::mt19937 rng(7); bool keys = true, caps = true; int n = 0;  // random games: incremental key stays right, guilty never captures
      for (int g = 0; g < 400; g++) { auto b = Board::start(); b.setRemorse(true); for (int i = 0; i < 200; i++) { auto l = b.legal(); if (l.empty()) break; auto m = l[rng() % l.size()]; if (b.guilty(m.from) && (b.sq[m.to] || (m.flags & F_EP))) caps = false; b.play(m); auto c = b; c.rekey(); if (c.key != b.key) keys = false; for (int s = 0; s < 64; s++) if (b.guilty(s) && !b.sq[s]) keys = false; n++; } }
      check(keys && caps, "random-game invariants"); printf("  (%d random moves)\n", n); }
    // Strength sanity: normal should beat easy
    int w = 0, l = 0, dr = 0;
    for (int g = 0; g < 12; g++) {  // second half plays Remorse
        auto b = Board::start(); b.setRemorse(g >= 6); std::vector<uint64_t> k{b.key};
        for (int i = 0; i < 240; i++) {
            if (b.legal().empty()) { if (b.inCheck(b.stm)) ((b.stm > 0) == (g % 2 == 0) ? l : w)++; else dr++; break; }
            if (b.half >= 100 || b.insufficient() || std::count(k.begin(), k.end(), b.key) >= 3 || i == 239) { dr++; break; }
            s.stop = false; b.play(s.think(b, k, ((b.stm > 0) == (g % 2 == 0)) ? 1 : 0)); k.push_back(b.key);
        }
    }
    printf("normal vs easy: +%d -%d =%d\n", w, l, dr); bad += l > w;
    return bad;
}
