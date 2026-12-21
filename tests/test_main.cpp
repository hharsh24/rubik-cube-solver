// Dependency-free test runner. Every test checks a *mathematical fact*, so a passing
// suite is strong evidence that the hand-written move tables and coordinates are right.
#include <algorithm>
#include <cstdio>
#include <functional>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "rubik/c_api.h"
#include "rubik/coord.hpp"
#include "rubik/cubie.hpp"
#include "rubik/solver.hpp"

using namespace rubik;

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond)                                                                   \
    do {                                                                              \
        ++g_checks;                                                                   \
        if (!(cond)) {                                                                \
            ++g_failures;                                                             \
            std::printf("    FAILED %s:%d  %s\n", __FILE__, __LINE__, #cond);         \
        }                                                                             \
    } while (0)

static CubieCube make(const char* moves) { return CubieCube().applied(parseMoves(moves)); }

// ---------------------------------------------------------------------------------------------
// Group theory
// ---------------------------------------------------------------------------------------------
static void testGroupAxioms() {
    for (int f = 0; f < 6; ++f) {
        CHECK(order(moveCube(3 * f)) == 4);      // quarter turn
        CHECK(order(moveCube(3 * f + 1)) == 2);  // half turn
        CHECK(order(moveCube(3 * f + 2)) == 4);
    }
    for (int m = 0; m < kNumMoves; ++m) {
        const std::vector<int> inv = invertMoves({m});
        CHECK(moveCube(m).applied(inv).isSolved());
        CHECK(moveCube(m).verify().empty());
    }
    std::mt19937_64 rng(1);
    for (int i = 0; i < 100; ++i) {
        const CubieCube a = randomCube(rng), b = randomCube(rng), c = randomCube(rng);
        CHECK((a * b) * c == a * (b * c));  // associativity
        CHECK(a * CubieCube() == a);        // identity
    }
    CHECK(make("R U") != make("U R"));  // not commutative
    CHECK(make("U D") == make("D U"));  // opposite faces commute
    CHECK(make("R L") == make("L R"));
    CHECK(make("F B") == make("B F"));
}

static void testKnownFacts() {
    CHECK(order(make("R U R' U'")) == 6);
    CHECK(order(make("R U")) == 105);
    CHECK(order(make("R U2 D' B D'")) == 1260);  // largest order in the cube group
    CHECK(order(make("R2 L2 U2 D2")) == 2);
    // The superflip (all 12 edges flipped in place) is reached by this 20-move sequence.
    CubieCube superflip;
    for (int i = 0; i < 12; ++i) superflip.eo[i] = 1;
    CHECK(superflip.verify().empty());
    CHECK(make("U R2 F B R B2 R U2 L B2 R U' D' R2 F R' L B2 U2 F2") == superflip);
    // scramble + inverse = identity
    const auto seq = parseMoves("R U2 F' D L B2 U' R2 F D' L'");
    CHECK(CubieCube().applied(seq).applied(invertMoves(seq)).isSolved());
}

static void testVerify() {
    std::mt19937_64 rng(2);
    for (int i = 0; i < 200; ++i) CHECK(randomCube(rng).verify().empty());
    CubieCube c; c.co[0] = 1;                  CHECK(!c.verify().empty());  // one twisted corner
    c = CubieCube(); c.eo[3] = 1;              CHECK(!c.verify().empty());  // one flipped edge
    c = CubieCube(); std::swap(c.ep[0], c.ep[1]); CHECK(!c.verify().empty());  // swapped edges only
    c = CubieCube(); c.cp[0] = 1;              CHECK(!c.verify().empty());  // duplicated corner
}

// ---------------------------------------------------------------------------------------------
// Facelets
// ---------------------------------------------------------------------------------------------
static void testFacelets() {
    CHECK(toFacelets(CubieCube()) == kSolvedFacelets);
    std::mt19937_64 rng(3);
    for (int i = 0; i < 200; ++i) {
        const CubieCube c = randomCube(rng);
        CHECK(fromFacelets(toFacelets(c)) == c);
    }
    // Physical sanity: after a clockwise U, F's top row shows R's colour, R's shows B's, ...
    const std::string u = toFacelets(moveCube(3 * U));
    CHECK(u.substr(18, 3) == "RRR" && u.substr(9, 3) == "BBB" && u.substr(45, 3) == "LLL" && u.substr(36, 3) == "FFF");
    // Clockwise R: F's right column goes up to U, U's goes back, B's goes down, D's goes front.
    const std::string r = toFacelets(moveCube(3 * R));
    CHECK(r[2] == 'F' && r[5] == 'F' && r[8] == 'F');
    CHECK(r[20] == 'D' && r[23] == 'D' && r[26] == 'D');
    CHECK(r[29] == 'B' && r[32] == 'B' && r[35] == 'B');
    CHECK(r[45] == 'U' && r[48] == 'U' && r[51] == 'U');
    // Malformed / impossible input is rejected with an exception, never a crash.
    auto throws = [](const std::string& s) { try { fromFacelets(s); } catch (const std::invalid_argument&) { return true; } return false; };
    CHECK(throws("UUU"));
    CHECK(throws(std::string(54, 'U')));
    CHECK(throws(std::string(kSolvedFacelets).replace(0, 1, "X")));
    std::string swapped = kSolvedFacelets;  // swap two stickers of different colours: impossible piece
    std::swap(swapped[8], swapped[9]);
    CHECK(throws(swapped) || !fromFacelets(swapped).verify().empty());
}

// ---------------------------------------------------------------------------------------------
// Coordinates and tables
// ---------------------------------------------------------------------------------------------
static void testCoordinates() {
    for (int v = 0; v < kTwistCount; ++v) { CubieCube c; setTwist(c, v); CHECK(getTwist(c) == v); CHECK(c.verify().empty()); }
    for (int v = 0; v < kFlipCount; ++v) { CubieCube c; setFlip(c, v); CHECK(getFlip(c) == v); CHECK(c.verify().empty()); }
    for (int v = 0; v < kSliceCount; ++v) { CubieCube c; setSlice(c, v); CHECK(getSlice(c) == v); }
    for (int v = 0; v < kPermCount; ++v) {
        CubieCube c; setCornerPerm(c, v); CHECK(getCornerPerm(c) == v);
        CubieCube e; setUEdgePerm(e, v); CHECK(getUEdgePerm(e) == v);
    }
    for (int v = 0; v < kSlicePermCount; ++v) { CubieCube c; setSlicePerm(c, v); CHECK(getSlicePerm(c) == v); }
    CHECK(getSlice(CubieCube()) == kSliceSolved);
    CHECK(getTwist(CubieCube()) == 0 && getFlip(CubieCube()) == 0);
    CHECK(getCornerPerm(CubieCube()) == 0 && getUEdgePerm(CubieCube()) == 0 && getSlicePerm(CubieCube()) == 0);
    CHECK(binomial(12, 4) == 495 && binomial(5, 2) == 10 && binomial(3, 5) == 0);
}

static void testMoveTables() {
    const Tables& T = Tables::get();
    std::mt19937_64 rng(4);
    for (int i = 0; i < 500; ++i) {
        const CubieCube c = randomCube(rng);
        for (int m = 0; m < kNumMoves; ++m) {
            const CubieCube d = c.applied(m);
            CHECK(T.twistMove[getTwist(c) * kNumMoves + m] == getTwist(d));
            CHECK(T.flipMove[getFlip(c) * kNumMoves + m] == getFlip(d));
            CHECK(T.sliceMove[getSlice(c) * kNumMoves + m] == getSlice(d));
        }
    }
    // Phase-2 tables only apply inside G1: build random G1 states from G1 moves.
    for (int i = 0; i < 300; ++i) {
        CubieCube c;
        for (int j = 0; j < 30; ++j) c = c.applied(kPhase2Moves[rng() % kPhase2MoveCount]);
        for (int k = 0; k < kPhase2MoveCount; ++k) {
            const CubieCube d = c.applied(kPhase2Moves[k]);
            CHECK(T.cornerPermMove[getCornerPerm(c) * kPhase2MoveCount + k] == getCornerPerm(d));
            CHECK(T.uedgePermMove[getUEdgePerm(c) * kPhase2MoveCount + k] == getUEdgePerm(d));
            CHECK(T.slicePermMove[getSlicePerm(c) * kPhase2MoveCount + k] == getSlicePerm(d));
        }
    }
}

static void testPruningTables() {
    const Tables& T = Tables::get();
    // Exactly one zero (the goal) in each table, and every entry was reached (no 255 left).
    auto check = [](const char* name, const std::vector<uint8_t>& t, size_t expectedSize, int maxAllowed) {
        CHECK(t.size() == expectedSize);
        size_t zeros = 0; int worst = 0; bool unreached = false;
        for (uint8_t v : t) { if (v == 255) unreached = true; else { if (v == 0) ++zeros; worst = std::max<int>(worst, v); } }
        CHECK(!unreached);
        CHECK(zeros == 1);
        CHECK(worst <= maxAllowed);
        std::printf("    %-22s %8zu entries, deepest = %d moves\n", name, t.size(), worst);
    };
    check("phase 1 (twist,slice)", T.prune1Twist, size_t(kTwistCount) * kSliceCount, 12);
    check("phase 1 (flip,slice)", T.prune1Flip, size_t(kFlipCount) * kSliceCount, 12);
    check("phase 2 (cperm,sperm)", T.prune2Corner, size_t(kPermCount) * kSlicePermCount, 18);
    check("phase 2 (uedge,sperm)", T.prune2UEdge, size_t(kPermCount) * kSlicePermCount, 18);
}

static void testPruningAdmissible() {
    // A heuristic is admissible if it never overestimates. A random walk of n moves can be
    // undone in n moves, so h(state) must be <= n for every state reached after n moves.
    const Tables& T = Tables::get();
    std::mt19937_64 rng(5);
    for (int trial = 0; trial < 300; ++trial) {
        CubieCube c;
        const int n = 1 + static_cast<int>(rng() % 12);
        for (int i = 0; i < n; ++i) c = c.applied(static_cast<int>(rng() % kNumMoves));
        const int h = std::max(T.prune1Twist[getTwist(c) * kSliceCount + getSlice(c)],
                               T.prune1Flip[getFlip(c) * kSliceCount + getSlice(c)]);
        CHECK(h <= n);
    }
    CubieCube c;
    for (int i = 0; i < 40; ++i) c = c.applied(kPhase2Moves[rng() % kPhase2MoveCount]);
    for (int trial = 0; trial < 300; ++trial) {
        CubieCube d;
        const int n = 1 + static_cast<int>(rng() % 12);
        for (int i = 0; i < n; ++i) d = d.applied(kPhase2Moves[rng() % kPhase2MoveCount]);
        const int h = std::max(T.prune2Corner[getCornerPerm(d) * kSlicePermCount + getSlicePerm(d)],
                               T.prune2UEdge[getUEdgePerm(d) * kSlicePermCount + getSlicePerm(d)]);
        CHECK(h <= n);
    }
}

// ---------------------------------------------------------------------------------------------
// The solver
// ---------------------------------------------------------------------------------------------
static void testSolver() {
    SolveOptions fast;  // "good enough" mode for the bulk random test
    fast.timeoutMs = 20;
    fast.targetLength = 24;
    SolveOptions polish;  // default behaviour: keep improving while time remains
    polish.timeoutMs = 100;

    CHECK(solve(CubieCube()).ok && solve(CubieCube()).moves.empty());

    // Every single move is undone by exactly one move.
    for (int m = 0; m < kNumMoves; ++m) {
        const CubieCube c = moveCube(m);
        const auto r = solve(c, polish);
        CHECK(r.ok && c.applied(r.moves).isSolved());
        CHECK(r.moves.size() == 1);
    }

    // Short scrambles are solved in no more moves than the scramble itself.
    CHECK(solve(make("R U R' U'"), polish).moves.size() <= 4);
    CHECK(solve(make("F R U R' U' F'"), polish).moves.size() <= 6);
    CHECK(solve(make("R2 L2 U2 D2 F2 B2"), polish).moves.size() <= 6);

    // 300 uniformly random cubes: always solved, never longer than the cap.
    std::mt19937_64 rng(6);
    size_t longest = 0;
    for (int i = 0; i < 300; ++i) {
        const CubieCube c = randomCube(rng);
        const auto r = solve(c, fast);
        CHECK(r.ok);
        if (!r.ok) continue;
        CHECK(c.applied(r.moves).isSolved());
        CHECK(r.moves.size() <= 30);
        longest = std::max(longest, r.moves.size());
        CHECK(r.phase1Length <= static_cast<int>(r.moves.size()));
    }
    std::printf("    (longest of 300 random solutions: %zu moves)\n", longest);

    // The superflip is the classic hard case. Any valid solution is fine.
    CubieCube superflip;
    for (int i = 0; i < 12; ++i) superflip.eo[i] = 1;
    const auto sf = solve(superflip, fast);
    CHECK(sf.ok && superflip.applied(sf.moves).isSolved());

    // Illegal cubes are rejected with a message instead of looping forever.
    CubieCube bad; bad.co[0] = 1;
    const auto rb = solve(bad);
    CHECK(!rb.ok && !rb.error.empty());
}

// ---------------------------------------------------------------------------------------------
// The flat C API used by the browser build
// ---------------------------------------------------------------------------------------------
static void testCApi() {
    auto has = [](const std::string& s, const char* part) { return s.find(part) != std::string::npos; };
    CHECK(rubik_init() == 1);

    const std::string scrambled = rubik_apply(kSolvedFacelets, "R U R' U'");
    CHECK(has(scrambled, "\"ok\":true"));
    const std::string f = scrambled.substr(scrambled.find("facelets\":\"") + 11, 54);
    CHECK(f == toFacelets(make("R U R' U'")));

    const std::string solved = rubik_solve(f.c_str(), 50, 0);
    CHECK(has(solved, "\"ok\":true") && has(solved, "\"moves\":\"") && has(solved, "\"phase1\":"));

    CHECK(has(rubik_apply(kSolvedFacelets, "R Q"), "\"ok\":false"));            // bad move -> error, no crash
    CHECK(has(rubik_solve("short", 10, 0), "\"ok\":false"));                    // bad facelets -> error
    CHECK(has(rubik_solve(nullptr, 10, 0), "\"ok\":false"));                    // null pointer -> error
    const std::string rnd = rubik_random();
    CHECK(has(rnd, "\"ok\":true"));
    const std::string rf = rnd.substr(rnd.find("facelets\":\"") + 11, 54);
    CHECK(has(rubik_solve(rf.c_str(), 20, 24), "\"ok\":true"));
}

int main() {
    struct T { const char* name; std::function<void()> fn; };
    const std::vector<T> tests = {
        {"group axioms", testGroupAxioms},
        {"known cube facts (orders, superflip)", testKnownFacts},
        {"legality checks", testVerify},
        {"facelet view", testFacelets},
        {"coordinates round-trip", testCoordinates},
        {"move tables match real cube moves", testMoveTables},
        {"pruning tables are complete", testPruningTables},
        {"pruning tables are admissible", testPruningAdmissible},
        {"two-phase solver", testSolver},
        {"C API (browser interface)", testCApi},
    };
    for (const auto& t : tests) {
        const int before = g_failures;
        std::printf("[ RUN  ] %s\n", t.name);
        t.fn();
        std::printf("[ %s ] %s\n", g_failures == before ? " OK " : "FAIL", t.name);
    }
    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
