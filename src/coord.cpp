#include "rubik/coord.hpp"

#include <algorithm>

namespace rubik {

const std::array<int, kPhase2MoveCount> kPhase2Moves = {
    0, 1, 2,      // U U2 U'
    9, 10, 11,    // D D2 D'
    4, 13, 7, 16  // R2 L2 F2 B2
};

int binomial(int n, int k) {
    static const auto table = [] {
        std::array<std::array<int, 13>, 13> t{};
        for (int i = 0; i < 13; ++i) {
            t[i][0] = 1;
            for (int j = 1; j <= i; ++j) t[i][j] = t[i - 1][j - 1] + (j <= i - 1 ? t[i - 1][j] : 0);
        }
        return t;
    }();
    return (k < 0 || n < 0 || k > n) ? 0 : table[n][k];
}

// ---------------------------------------------------------------------------
// Orientation coordinates: the cube's twists are a base-3 / base-2 number.
// The last piece is determined by the others (sum rule), so it is not stored.
// ---------------------------------------------------------------------------
int getTwist(const CubieCube& c) {
    int t = 0;
    for (int i = 0; i < 7; ++i) t = 3 * t + c.co[i];
    return t;
}

void setTwist(CubieCube& c, int v) {
    int sum = 0;
    for (int i = 6; i >= 0; --i) { c.co[i] = static_cast<int8_t>(v % 3); sum += c.co[i]; v /= 3; }
    c.co[7] = static_cast<int8_t>((3 - sum % 3) % 3);
}

int getFlip(const CubieCube& c) {
    int f = 0;
    for (int i = 0; i < 11; ++i) f = 2 * f + c.eo[i];
    return f;
}

void setFlip(CubieCube& c, int v) {
    int sum = 0;
    for (int i = 10; i >= 0; --i) { c.eo[i] = static_cast<int8_t>(v % 2); sum += c.eo[i]; v /= 2; }
    c.eo[11] = static_cast<int8_t>(sum % 2);
}

// ---------------------------------------------------------------------------
// Slice coordinate: a 4-element subset of 12 positions -> 0..494.
// Combinatorial number system: positions p1<p2<p3<p4  ->  C(p1,1)+C(p2,2)+C(p3,3)+C(p4,4).
// ---------------------------------------------------------------------------
int getSlice(const CubieCube& c) {
    int rank = 0, k = 0;
    for (int p = 0; p < kNumEdges; ++p)
        if (c.ep[p] >= FR) rank += binomial(p, ++k);
    return rank;
}

void setSlice(CubieCube& c, int v) {
    std::array<bool, 12> occupied{};
    int k = 4;
    for (int p = 11; p >= 0 && k > 0; --p) {
        if (v >= binomial(p, k)) { occupied[p] = true; v -= binomial(p, k); --k; }
    }
    int nextSlice = FR, nextOther = 0;
    for (int p = 0; p < kNumEdges; ++p) c.ep[p] = static_cast<int8_t>(occupied[p] ? nextSlice++ : nextOther++);
}

// ---------------------------------------------------------------------------
// Permutation coordinates: Lehmer code (factorial number system).
// digit_i = how many later elements are smaller than p[i];  rank = sum digit_i * (n-1-i)!
// ---------------------------------------------------------------------------
int rankPermutation(const int8_t* p, int n) {
    int r = 0;
    for (int i = 0; i < n; ++i) {
        int smallerAfter = 0;
        for (int j = i + 1; j < n; ++j)
            if (p[j] < p[i]) ++smallerAfter;
        r = r * (n - i) + smallerAfter;  // Horner evaluation of the mixed-radix number
    }
    return r;
}

void unrankPermutation(int rank, int8_t* p, int n) {
    int digit[12];
    for (int i = n - 1; i >= 0; --i) { digit[i] = rank % (n - i); rank /= (n - i); }
    std::array<int8_t, 12> avail{};
    for (int i = 0; i < n; ++i) avail[i] = static_cast<int8_t>(i);
    for (int i = 0; i < n; ++i) {
        p[i] = avail[digit[i]];
        for (int j = digit[i]; j < n - 1 - i; ++j) avail[j] = avail[j + 1];  // erase the chosen element
    }
}

int getCornerPerm(const CubieCube& c) { return rankPermutation(c.cp.data(), 8); }
void setCornerPerm(CubieCube& c, int v) { unrankPermutation(v, c.cp.data(), 8); }

int getUEdgePerm(const CubieCube& c) { return rankPermutation(c.ep.data(), 8); }
void setUEdgePerm(CubieCube& c, int v) {
    unrankPermutation(v, c.ep.data(), 8);
    for (int i = 8; i < 12; ++i) c.ep[i] = static_cast<int8_t>(i);
}

int getSlicePerm(const CubieCube& c) {
    int8_t t[4];
    for (int i = 0; i < 4; ++i) t[i] = static_cast<int8_t>(c.ep[8 + i] - 8);
    return rankPermutation(t, 4);
}
void setSlicePerm(CubieCube& c, int v) {
    int8_t t[4];
    unrankPermutation(v, t, 4);
    for (int i = 0; i < 8; ++i) c.ep[i] = static_cast<int8_t>(i);
    for (int i = 0; i < 4; ++i) c.ep[8 + i] = static_cast<int8_t>(t[i] + 8);
}

// ---------------------------------------------------------------------------
// Table construction
// ---------------------------------------------------------------------------
namespace {

template <typename Get, typename Set>
std::vector<uint16_t> buildMoveTable(int count, int moveCount, const int* moves, Get get, Set set) {
    std::vector<uint16_t> t(static_cast<size_t>(count) * moveCount);
    for (int v = 0; v < count; ++v) {
        CubieCube c;
        set(c, v);
        for (int k = 0; k < moveCount; ++k) t[static_cast<size_t>(v) * moveCount + k] = static_cast<uint16_t>(get(c.applied(moves[k])));
    }
    return t;
}

// Breadth-first search over the product of two coordinates, starting at the goal.
// Because every move set is closed under inversion, distance-from-goal equals
// distance-to-goal, so the result is an exact, admissible lower bound.
std::vector<uint8_t> buildPruneTable(int nA, int nB, int moveCount, const std::vector<uint16_t>& moveA,
                                     const std::vector<uint16_t>& moveB, int goalA, int goalB) {
    std::vector<uint8_t> dist(static_cast<size_t>(nA) * nB, 255);
    dist[static_cast<size_t>(goalA) * nB + goalB] = 0;
    for (int depth = 0;; ++depth) {
        bool grew = false;
        for (size_t idx = 0; idx < dist.size(); ++idx) {
            if (dist[idx] != depth) continue;
            const int a = static_cast<int>(idx / nB), b = static_cast<int>(idx % nB);
            for (int m = 0; m < moveCount; ++m) {
                const size_t next = static_cast<size_t>(moveA[static_cast<size_t>(a) * moveCount + m]) * nB +
                                    moveB[static_cast<size_t>(b) * moveCount + m];
                if (dist[next] == 255) { dist[next] = static_cast<uint8_t>(depth + 1); grew = true; }
            }
        }
        if (!grew) break;
    }
    return dist;
}

Tables build() {
    Tables t;
    int all[kNumMoves];
    for (int i = 0; i < kNumMoves; ++i) all[i] = i;
    t.twistMove = buildMoveTable(kTwistCount, kNumMoves, all, getTwist, setTwist);
    t.flipMove = buildMoveTable(kFlipCount, kNumMoves, all, getFlip, setFlip);
    t.sliceMove = buildMoveTable(kSliceCount, kNumMoves, all, getSlice, setSlice);
    t.cornerPermMove = buildMoveTable(kPermCount, kPhase2MoveCount, kPhase2Moves.data(), getCornerPerm, setCornerPerm);
    t.uedgePermMove = buildMoveTable(kPermCount, kPhase2MoveCount, kPhase2Moves.data(), getUEdgePerm, setUEdgePerm);
    t.slicePermMove = buildMoveTable(kSlicePermCount, kPhase2MoveCount, kPhase2Moves.data(), getSlicePerm, setSlicePerm);

    t.prune1Twist = buildPruneTable(kTwistCount, kSliceCount, kNumMoves, t.twistMove, t.sliceMove, 0, kSliceSolved);
    t.prune1Flip = buildPruneTable(kFlipCount, kSliceCount, kNumMoves, t.flipMove, t.sliceMove, 0, kSliceSolved);
    t.prune2Corner = buildPruneTable(kPermCount, kSlicePermCount, kPhase2MoveCount, t.cornerPermMove, t.slicePermMove, 0, 0);
    t.prune2UEdge = buildPruneTable(kPermCount, kSlicePermCount, kPhase2MoveCount, t.uedgePermMove, t.slicePermMove, 0, 0);
    return t;
}

}  // namespace

const Tables& Tables::get() {
    static const Tables tables = build();
    return tables;
}

}  // namespace rubik
