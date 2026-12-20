// Chess rules + AI. No graphics dependencies.
#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace chess {
enum { EMPTY, PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING };  // white > 0, black < 0
enum { F_EP = 1, F_CASTLE = 2, F_DOUBLE = 4 };

struct Move {
    uint8_t from = 0, to = 0, promo = 0, flags = 0;
    bool operator==(const Move& o) const { return from == o.from && to == o.to && promo == o.promo; }
    bool valid() const { return from != to; }
};

struct Zobrist {
    uint64_t pc[13][64], castle[16], ep[8], side, guilt[64], remorse;
    Zobrist() {
        std::mt19937_64 r(20240607);
        for (auto& a : pc) for (auto& x : a) x = r();
        for (auto& x : castle) x = r();
        for (auto& x : ep) x = r();
        side = r(); for (auto& x : guilt) x = r();
        remorse = r();
    }
};
inline const Zobrist Z;

struct MoveList {
    Move m[256]; int n = 0;
    void add(int f, int t, int p = 0, int fl = 0) { m[n++] = Move{(uint8_t)f, (uint8_t)t, (uint8_t)p, (uint8_t)fl}; }
    Move* begin() { return m; }
    Move* end() { return m + n; }
};

struct Board {
    int8_t sq[64]{};
    int8_t stm = 1;
    uint8_t castle = 0;  // 1 K, 2 Q, 4 k, 8 q
    int8_t ep = -1;
    int half = 0, full = 1;
    int8_t king[2]{0, 0};
    uint64_t key = 0;
    // Remorse Chess: a piece that captures turns guilty. Guilty pieces can't capture or give check;
    // moving a bishop next to them forgives them.
    bool remorse = false; uint64_t guilt = 0;
    bool guilty(int s) const { return guilt >> s & 1; }
    void setGuilt(int s, bool g) { if (guilty(s) != g) { guilt ^= 1ull << s; key ^= Z.guilt[s]; } }
    void setRemorse(bool on) { remorse = on; if (!on) guilt = 0; rekey(); }

    static Board fromFen(const std::string& fen) {
        Board b; b.king[0] = b.king[1] = -1; std::istringstream is(fen); std::string p, s, c, e;
        is >> p >> s >> c >> e >> b.half >> b.full;
        int r = 7, f = 0;
        for (char ch : p) {
            if (ch == '/') { r--; f = 0; }
            else if (ch >= '1' && ch <= '8') f += ch - '0';
            else {
                int t = (int)(std::string(" pnbrqk").find((char)tolower(ch)));
                int i = r * 8 + f++;
                b.sq[i] = isupper(ch) ? t : -t;
                if (t == KING) b.king[isupper(ch) ? 0 : 1] = i;
            }
        }
        b.stm = s == "b" ? -1 : 1;
        for (char ch : c) { if (ch == 'K') b.castle |= 1; if (ch == 'Q') b.castle |= 2; if (ch == 'k') b.castle |= 4; if (ch == 'q') b.castle |= 8; }
        if (e.size() == 2) b.ep = (e[0] - 'a') + (e[1] - '1') * 8;
        b.rekey();
        return b;
    }
    static Board start() { return fromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"); }
    void rekey() {
        key = 0;
        for (int i = 0; i < 64; i++) if (sq[i]) key ^= Z.pc[sq[i] + 6][i];
        key ^= Z.castle[castle];
        if (ep >= 0) key ^= Z.ep[ep & 7];
        if (stm < 0) key ^= Z.side;
        if (remorse) key ^= Z.remorse;
        for (int i = 0; i < 64; i++) if (guilty(i)) key ^= Z.guilt[i];
    }

    bool attacked(int s, int by) const {
        int f = s & 7, r = s >> 3;
        for (int d : {-1, 1}) {  // pawns
            int nf = f + d, nr = r - by;
            if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8 && sq[nr * 8 + nf] == by * PAWN && !guilty(nr * 8 + nf)) return true;
        }
        static const int kn[8][2] = {{1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1}};
        for (auto& d : kn) {
            int nf = f + d[0], nr = r + d[1];
            if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8 && sq[nr * 8 + nf] == by * KNIGHT && !guilty(nr * 8 + nf)) return true;
        }
        for (int df = -1; df <= 1; df++) for (int dr = -1; dr <= 1; dr++) {
            if (!df && !dr) continue;
            int slider = (df && dr) ? BISHOP : ROOK;
            for (int nf = f + df, nr = r + dr, k = 1; nf >= 0 && nf < 8 && nr >= 0 && nr < 8; nf += df, nr += dr, k++) {
                int p = sq[nr * 8 + nf] * by;
                if (!p) continue;
                if (((p == slider || p == QUEEN) && !guilty(nr * 8 + nf)) || (k == 1 && p == KING)) return true;  // kings always stay apart
                break;
            }
        }
        return false;
    }
    bool inCheck(int side) const { int k = king[side > 0 ? 0 : 1]; return k >= 0 && attacked(k, -side); }  // tutorial boards may lack a king

    void gen(MoveList& l, bool caps = false) const {
        static const int kn[8][2] = {{1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1}};
        for (int s = 0; s < 64; s++) {
            int p = sq[s] * stm;
            if (p <= 0) continue;
            int f = s & 7, r = s >> 3; const bool g = guilty(s);
            if (p == PAWN) {
                int last = stm > 0 ? 7 : 0, home = stm > 0 ? 1 : 6, nr = r + stm;
                auto push = [&](int t, int fl) {
                    if (nr == last) { for (int q : {QUEEN, KNIGHT, ROOK, BISHOP}) l.add(s, t, q, fl); }
                    else l.add(s, t, 0, fl);
                };
                int t = nr * 8 + f;
                if (!sq[t] && (!caps || nr == last)) {
                    push(t, 0);
                    if (r == home && !sq[t + 8 * stm] && !caps) l.add(s, t + 8 * stm, 0, F_DOUBLE);
                }
                if (!g) for (int d : {-1, 1}) {
                    int nf = f + d; if (nf < 0 || nf > 7) continue;
                    int u = nr * 8 + nf;
                    if (sq[u] * stm < 0) push(u, 0);
                    else if (u == ep) l.add(s, u, 0, F_EP);
                }
            } else if (p == KNIGHT) {
                for (auto& d : kn) {
                    int nf = f + d[0], nr = r + d[1];
                    if (nf < 0 || nf > 7 || nr < 0 || nr > 7) continue;
                    int c = sq[nr * 8 + nf] * stm;
                    if ((c < 0 && !g) || (!c && !caps)) l.add(s, nr * 8 + nf);
                }
            } else {
                for (int df = -1; df <= 1; df++) for (int dr = -1; dr <= 1; dr++) {
                    if (!df && !dr) continue;
                    bool diag = df && dr;
                    if ((p == BISHOP && !diag) || (p == ROOK && diag)) continue;
                    for (int nf = f + df, nr = r + dr; nf >= 0 && nf < 8 && nr >= 0 && nr < 8; nf += df, nr += dr) {
                        int c = sq[nr * 8 + nf] * stm;
                        if (c > 0) break;
                        if (c < 0 ? !g : !caps) l.add(s, nr * 8 + nf);
                        if (c < 0 || p == KING) break;
                    }
                }
                if (p == KING && !caps) {
                    int base = stm > 0 ? 0 : 56, sh = stm > 0 ? 0 : 2;
                    if (s == base + 4 && (castle >> sh & 3) && !attacked(s, -stm)) {
                        if ((castle >> sh & 1) && !sq[base + 5] && !sq[base + 6] && sq[base + 7] == stm * ROOK && !attacked(base + 5, -stm)) l.add(s, base + 6, 0, F_CASTLE);
                        if ((castle >> sh & 2) && !sq[base + 3] && !sq[base + 2] && !sq[base + 1] && sq[base] == stm * ROOK && !attacked(base + 3, -stm)) l.add(s, base + 2, 0, F_CASTLE);
                    }
                }
            }
        }
    }
    void put(int s, int p) {
        if (sq[s]) key ^= Z.pc[sq[s] + 6][s];
        sq[s] = p;
        if (p) key ^= Z.pc[p + 6][s];
    }
    // Plays the move; returns false if it leaves own king in check (board is then garbage).
    bool play(Move m) {
        int p = sq[m.from], cap = sq[m.to], side = stm;
        key ^= Z.castle[castle];
        if (ep >= 0) key ^= Z.ep[ep & 7];
        ep = -1;
        half = (abs(p) == PAWN || cap) ? 0 : half + 1;
        if (remorse) {
            bool g = guilty(m.from) || cap || (m.flags & F_EP); setGuilt(m.from, false); setGuilt(m.to, g);
            if (m.flags & F_EP) setGuilt(m.to - 8 * side, false);
        }
        put(m.from, 0);
        put(m.to, m.promo ? side * m.promo : p);
        if (m.flags & F_EP) put(m.to - 8 * side, 0);
        if (guilt && abs(p) == BISHOP) {  // absolution: every ally beside the bishop's new square
            int f = m.to & 7, r = m.to >> 3;
            for (int nf = std::max(0, f - 1); nf <= std::min(7, f + 1); nf++) for (int nr = std::max(0, r - 1); nr <= std::min(7, r + 1); nr++) { int s = nr * 8 + nf; if (s != m.to && sq[s] * side > 0) setGuilt(s, false); }
        }
        if (m.flags & F_CASTLE) {
            bool ks = (m.to & 7) == 6; int base = m.to & 56;
            put(base + (ks ? 7 : 0), 0); put(base + (ks ? 5 : 3), side * ROOK);
        }
        if (m.flags & F_DOUBLE) {  // only record ep when capturable, keeps repetition detection honest
            int f = m.to & 7;
            if ((f > 0 && sq[m.to - 1] == -side * PAWN && !guilty(m.to - 1)) || (f < 7 && sq[m.to + 1] == -side * PAWN && !guilty(m.to + 1))) ep = m.from + 8 * side;
        }
        if (abs(p) == KING) king[side > 0 ? 0 : 1] = m.to;
        auto lose = [&](int s) { switch (s) { case 0: castle &= ~2; break; case 7: castle &= ~1; break; case 4: castle &= ~3; break;
                                              case 56: castle &= ~8; break; case 63: castle &= ~4; break; case 60: castle &= ~12; break; } };
        lose(m.from); lose(m.to);
        key ^= Z.castle[castle];
        if (ep >= 0) key ^= Z.ep[ep & 7];
        stm = -side; key ^= Z.side;
        if (side < 0) full++;
        return !inCheck(side);
    }
    std::vector<Move> legal() const {
        MoveList l; gen(l); std::vector<Move> v;
        for (auto m : l) { Board c = *this; if (c.play(m)) v.push_back(m); }
        return v;
    }
    bool insufficient() const {
        if (remorse) { for (int8_t p : sq) if (p && abs(p) != KING) return false; return true; }  // bare kings only
        int minors = 0, knights = 0, colours = 0;
        for (int s = 0; s < 64; s++) {
            int p = abs(sq[s]);
            if (p == PAWN || p == ROOK || p == QUEEN) return false;
            if (p == KNIGHT) { minors++; knights++; }
            if (p == BISHOP) { minors++; colours |= 1 << (((s & 7) + (s >> 3)) & 1); }
        }
        return minors <= 1 || (!knights && colours != 3);
    }
};

inline uint64_t perft(const Board& b, int d) {
    if (!d) return 1;
    MoveList l; b.gen(l); uint64_t n = 0;
    for (auto m : l) { Board c = b; if (c.play(m)) n += perft(c, d - 1); }
    return n;
}

inline std::string san(const Board& b, Move m) {
    static const char* L = " PNBRQK";
    std::string s; int p = abs(b.sq[m.from]);
    auto name = [](int q) { return std::string{(char)('a' + (q & 7)), (char)('1' + (q >> 3))}; };
    if (m.flags & F_CASTLE) s = (m.to & 7) == 6 ? "O-O" : "O-O-O";
    else {
        bool cap = b.sq[m.to] || (m.flags & F_EP);
        if (p == PAWN) { if (cap) s += (char)('a' + (m.from & 7)); }
        else {
            s += L[p]; bool amb = false, sameF = false, sameR = false;
            for (auto o : b.legal()) if (o.to == m.to && o.from != m.from && b.sq[o.from] == b.sq[m.from]) {
                amb = true; if ((o.from & 7) == (m.from & 7)) sameF = true; if ((o.from >> 3) == (m.from >> 3)) sameR = true;
            }
            if (amb) { if (!sameF) s += name(m.from)[0]; else if (!sameR) s += name(m.from)[1]; else s += name(m.from); }
        }
        if (cap) s += 'x';
        s += name(m.to);
        if (m.promo) { s += '='; s += L[m.promo]; }
    }
    Board c = b; c.play(m);
    if (c.inCheck(c.stm)) s += c.legal().empty() ? '#' : '+';
    return s;
}

// ---------------------------------------------------------------- search
constexpr int VAL[7] = {0, 100, 320, 330, 500, 900, 0};
// Tables are written from White's side with rank 8 first.
constexpr int8_t PST[7][64] = {{},
 {0,0,0,0,0,0,0,0, 50,50,50,50,50,50,50,50, 10,10,20,30,30,20,10,10, 5,5,10,25,25,10,5,5, 0,0,0,20,20,0,0,0, 5,-5,-10,0,0,-10,-5,5, 5,10,10,-20,-20,10,10,5, 0,0,0,0,0,0,0,0},
 {-50,-40,-30,-30,-30,-30,-40,-50, -40,-20,0,0,0,0,-20,-40, -30,0,10,15,15,10,0,-30, -30,5,15,20,20,15,5,-30, -30,0,15,20,20,15,0,-30, -30,5,10,15,15,10,5,-30, -40,-20,0,5,5,0,-20,-40, -50,-40,-30,-30,-30,-30,-40,-50},
 {-20,-10,-10,-10,-10,-10,-10,-20, -10,0,0,0,0,0,0,-10, -10,0,5,10,10,5,0,-10, -10,5,5,10,10,5,5,-10, -10,0,10,10,10,10,0,-10, -10,10,10,10,10,10,10,-10, -10,5,0,0,0,0,5,-10, -20,-10,-10,-10,-10,-10,-10,-20},
 {0,0,0,0,0,0,0,0, 5,10,10,10,10,10,10,5, -5,0,0,0,0,0,0,-5, -5,0,0,0,0,0,0,-5, -5,0,0,0,0,0,0,-5, -5,0,0,0,0,0,0,-5, -5,0,0,0,0,0,0,-5, 0,0,0,5,5,0,0,0},
 {-20,-10,-10,-5,-5,-10,-10,-20, -10,0,0,0,0,0,0,-10, -10,0,5,5,5,5,0,-10, -5,0,5,5,5,5,0,-5, 0,0,5,5,5,5,0,-5, -10,5,5,5,5,5,0,-10, -10,0,5,0,0,0,0,-10, -20,-10,-10,-5,-5,-10,-10,-20},
 {-30,-40,-40,-50,-50,-40,-40,-30, -30,-40,-40,-50,-50,-40,-40,-30, -30,-40,-40,-50,-50,-40,-40,-30, -30,-40,-40,-50,-50,-40,-40,-30, -20,-30,-30,-40,-40,-30,-30,-20, -10,-20,-20,-20,-20,-20,-20,-10, 20,20,0,0,0,0,20,20, 20,30,10,0,0,10,30,20}};
constexpr int8_t KEND[64] = {-50,-40,-30,-20,-20,-30,-40,-50, -30,-20,-10,0,0,-10,-20,-30, -30,-10,20,30,30,20,-10,-30, -30,-10,30,40,40,30,-10,-30, -30,-10,30,40,40,30,-10,-30, -30,-10,20,30,30,20,-10,-30, -30,-30,0,0,0,0,-30,-30, -50,-30,-30,-30,-30,-30,-30,-50};

inline int evaluate(const Board& b) {
    int score = 0, phase = 0, bishops[2]{}, pawns[2][8]{}, shame[2]{};
    for (int s = 0; s < 64; s++) {
        int p = b.sq[s]; if (!p) continue;
        int t = abs(p), c = p > 0 ? 0 : 1;
        if (t == PAWN) pawns[c][s & 7]++;
        if (t == BISHOP) bishops[c]++;
        if (b.guilty(s)) shame[c] += VAL[t];
        static const int ph[7] = {0, 0, 1, 1, 2, 4, 0}; phase += ph[t];
        if (t != KING) { int v = VAL[t] + PST[t][p > 0 ? s ^ 56 : s]; score += p > 0 ? v : -v; }
    }
    if (b.remorse) for (int c = 0; c < 2; c++) { int v = bishops[c] * 40 - shame[c] * (bishops[c] ? 12 : 30) / 100; score += c ? -v : v; }  // guilt hurts more with nobody to forgive it
    phase = std::min(phase, 24);
    auto kingv = [&](int s) { return (PST[KING][s] * phase + KEND[s] * (24 - phase)) / 24; };
    score += kingv(b.king[0] ^ 56) - kingv(b.king[1]);
    score += (bishops[0] >= 2) * 30 - (bishops[1] >= 2) * 30;
    for (int s = 8; s < 56; s++) {
        int p = b.sq[s], t = abs(p); if (t != PAWN && t != ROOK) continue;
        int c = p > 0 ? 0 : 1, f = s & 7, v = 0;
        if (t == ROOK) v = !pawns[c][f] ? (pawns[!c][f] ? 10 : 20) : 0;
        else {
            if (pawns[c][f] > 1) v -= 8;
            if (!(f > 0 && pawns[c][f - 1]) && !(f < 7 && pawns[c][f + 1])) v -= 12;
            bool passed = true;
            for (int r = (s >> 3) + (c ? -1 : 1); r > 0 && r < 7 && passed; r += c ? -1 : 1)
                for (int g = std::max(0, f - 1); g <= std::min(7, f + 1); g++) if (b.sq[r * 8 + g] == (c ? PAWN : -PAWN)) passed = false;
            if (passed) { int adv = c ? 7 - (s >> 3) : s >> 3; v += adv * adv * 3; }
        }
        score += c ? -v : v;
    }
    return b.stm > 0 ? score + 8 : -score + 8;
}

struct Search {
    struct TT { uint64_t key; int16_t score; int8_t depth; uint8_t bound; Move m; };
    std::vector<TT> tt = std::vector<TT>(1 << 20);
    std::atomic<bool> stop{false};
    std::vector<uint64_t> line;
    Move killer[128][2]; int hist[13][64];
    uint64_t nodes = 0; std::chrono::steady_clock::time_point deadline;
    static constexpr int MATE = 30000;

    bool timeUp() {
        if ((++nodes & 1023) == 0 && std::chrono::steady_clock::now() > deadline) stop = true;
        return stop;
    }
    void order(const Board& b, MoveList& l, Move best, int ply) {
        int sc[256];
        for (int i = 0; i < l.n; i++) {
            Move m = l.m[i]; int cap = abs(b.sq[m.to]), s;
            if (m == best) s = 1 << 30;
            else if (cap || m.promo) s = (1 << 24) + VAL[cap] * 16 + m.promo * 1000 - VAL[abs(b.sq[m.from])] / 10;
            else if (m == killer[ply][0] || m == killer[ply][1]) s = 1 << 23;
            else s = std::min(hist[b.sq[m.from] + 6][m.to], (1 << 23) - 1);
            int j = i; for (; j > 0 && sc[j - 1] < s; j--) { sc[j] = sc[j - 1]; l.m[j] = l.m[j - 1]; }
            sc[j] = s; l.m[j] = m;
        }
    }
    int quiesce(const Board& b, int alpha, int beta, int ply) {
        if (timeUp()) return 0;
        bool chk = b.inCheck(b.stm); int best = -MATE + ply;
        if (!chk || ply > 100) { best = evaluate(b); if (best >= beta || ply > 100) return best; alpha = std::max(alpha, best); }
        MoveList l; b.gen(l, !chk); order(b, l, Move{}, ply);
        for (auto m : l) {
            Board c = b; if (!c.play(m)) continue;
            int s = -quiesce(c, -beta, -alpha, ply + 1);
            if (stop) return 0;
            if (s > best) { best = s; alpha = std::max(alpha, s); if (s >= beta) break; }
        }
        return best;
    }
    int negamax(const Board& b, int depth, int alpha, int beta, int ply, bool canNull = true) {
        if (timeUp()) return 0;
        if (b.half >= 100 || b.insufficient()) return 0;
        for (int i = (int)line.size() - 2, n = 0; i >= 0 && n < b.half; i--, n++) if (line[i] == b.key) return 0;
        bool chk = b.inCheck(b.stm);
        if (chk) depth++;
        if (depth <= 0 || ply > 90) return quiesce(b, alpha, beta, ply);
        TT& e = tt[b.key & (tt.size() - 1)]; Move best{};
        if (e.key == b.key) {
            best = e.m; int s = e.score;
            if (s > MATE - 200) s -= ply; else if (s < -MATE + 200) s += ply;
            if (e.depth >= depth && (e.bound == 0 || (e.bound == 1 && s >= beta) || (e.bound == 2 && s <= alpha))) return s;
        }
        if (canNull && !chk && depth >= 3 && beta < MATE - 200 && evaluate(b) >= beta) {
            bool piece = false; for (int s = 0; s < 64; s++) { int p = b.sq[s] * b.stm; if (p > PAWN && p < KING) { piece = true; break; } }
            if (piece) {
                Board c = b; c.stm = -c.stm; c.key ^= Z.side; if (c.ep >= 0) { c.key ^= Z.ep[c.ep & 7]; c.ep = -1; } c.half = 0;
                line.push_back(c.key); int s = -negamax(c, depth - 3, -beta, -beta + 1, ply + 1, false); line.pop_back();
                if (stop) return 0;
                if (s >= beta) return beta;
            }
        }
        MoveList l; b.gen(l); order(b, l, best, ply);
        int bs = -MATE * 2, a0 = alpha, n = 0; Move bm{};
        for (auto m : l) {
            Board c = b; if (!c.play(m)) continue;
            n++; bool quiet = !b.sq[m.to] && !m.promo; int s;
            line.push_back(c.key);
            int red = (n > 4 && depth >= 3 && quiet && !chk) ? 1 + (n > 12) : 0;
            if (n == 1) s = -negamax(c, depth - 1, -beta, -alpha, ply + 1);
            else {
                s = -negamax(c, depth - 1 - red, -alpha - 1, -alpha, ply + 1);
                if (s > alpha && (red || s < beta)) s = -negamax(c, depth - 1, -beta, -alpha, ply + 1);
            }
            line.pop_back();
            if (stop) return 0;
            if (s > bs) { bs = s; bm = m; }
            alpha = std::max(alpha, s);
            if (alpha >= beta) {
                if (quiet) { if (!(killer[ply][0] == m)) { killer[ply][1] = killer[ply][0]; killer[ply][0] = m; } hist[b.sq[m.from] + 6][m.to] += depth * depth; }
                break;
            }
        }
        if (!n) return chk ? -MATE + ply : 0;
        int st = bs; if (st > MATE - 200) st += ply; else if (st < -MATE + 200) st -= ply;
        e = TT{b.key, (int16_t)st, (int8_t)depth, (uint8_t)(bs >= beta ? 1 : bs <= a0 ? 2 : 0), bm};
        return bs;
    }
    // level 0..3. `past` = position keys so far, including the current position.
    Move think(const Board& b, const std::vector<uint64_t>& past, int level) {
        static const int DEPTH[4] = {1, 3, 64, 64}, NOISE[4] = {140, 25, 0, 0}, MS[4] = {3000, 4000, 1200, 4000};
        auto moves = b.legal(); if (moves.empty()) return {};
        std::mt19937 rng(std::random_device{}());
        std::shuffle(moves.begin(), moves.end(), rng);
        memset(hist, 0, sizeof hist); for (auto& k : killer) k[0] = k[1] = Move{};
        nodes = 0; line = past; deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(MS[level]);
        Move best = moves[0];
        for (int d = NOISE[level] ? DEPTH[level] : 1; d <= DEPTH[level] && !stop; d++) {
            int alpha = -MATE * 2, bs = -MATE * 2; Move bm{};
            for (auto m : moves) {
                Board c = b; c.play(m); line.push_back(c.key); int s;
                if (NOISE[level]) s = -negamax(c, d - 1, -MATE * 2, MATE * 2, 1) + (int)(rng() % (2 * NOISE[level] + 1)) - NOISE[level];
                else {
                    s = bm.valid() ? -negamax(c, d - 1, -alpha - 1, -alpha, 1) : alpha + 1;
                    if (s > alpha) s = -negamax(c, d - 1, -MATE * 2, -alpha, 1);
                }
                line.pop_back();
                if (stop) break;
                if (s > bs) { bs = s; bm = m; } alpha = std::max(alpha, s);
            }
            if (bm.valid()) { best = bm; auto it = std::find(moves.begin(), moves.end(), bm); std::rotate(moves.begin(), it, it + 1); }
            if (abs(bs) > MATE - 200 && !stop) break;
            if (moves.size() == 1) break;
        }
        return best;
    }
};
}  // namespace chess
