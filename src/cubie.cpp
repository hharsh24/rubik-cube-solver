#include "rubik/cubie.hpp"

#include <algorithm>
#include <sstream>
#include <stdexcept>

namespace rubik {

// ---------------------------------------------------------------------------
// CubieCube basics
// ---------------------------------------------------------------------------
CubieCube::CubieCube() {
    for (int i = 0; i < kNumCorners; ++i) { cp[i] = static_cast<int8_t>(i); co[i] = 0; }
    for (int i = 0; i < kNumEdges; ++i) { ep[i] = static_cast<int8_t>(i); eo[i] = 0; }
}

CubieCube::CubieCube(const std::array<int8_t, 8>& cp_, const std::array<int8_t, 8>& co_,
                     const std::array<int8_t, 12>& ep_, const std::array<int8_t, 12>& eo_)
    : cp(cp_), co(co_), ep(ep_), eo(eo_) {}

// Group product.  After move b, slot c receives the cubie that was in slot b.cp[c];
// that cubie carries its old twist and the move adds the twist b.co[c] of the destination.
CubieCube CubieCube::operator*(const CubieCube& b) const {
    CubieCube r;
    for (int c = 0; c < kNumCorners; ++c) {
        const int src = b.cp[c];
        r.cp[c] = cp[src];
        r.co[c] = static_cast<int8_t>((co[src] + b.co[c]) % 3);
    }
    for (int e = 0; e < kNumEdges; ++e) {
        const int src = b.ep[e];
        r.ep[e] = ep[src];
        r.eo[e] = static_cast<int8_t>((eo[src] + b.eo[e]) % 2);
    }
    return r;
}

bool CubieCube::operator==(const CubieCube& o) const {
    return cp == o.cp && co == o.co && ep == o.ep && eo == o.eo;
}

bool CubieCube::isSolved() const { return *this == CubieCube(); }

CubieCube CubieCube::applied(int move) const { return *this * moveCube(move); }

CubieCube CubieCube::applied(const std::vector<int>& moves) const {
    CubieCube r = *this;
    for (int m : moves) r = r * moveCube(m);
    return r;
}

int permutationParity(const int8_t* p, int n) {
    int inversions = 0;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (p[i] > p[j]) ++inversions;
    return inversions & 1;
}

std::string CubieCube::verify() const {
    std::array<bool, 12> seen{};
    for (int i = 0; i < kNumCorners; ++i) {
        if (cp[i] < 0 || cp[i] >= kNumCorners || seen[cp[i]]) return "some corner pieces are duplicated or missing";
        seen[cp[i]] = true;
    }
    seen.fill(false);
    for (int i = 0; i < kNumEdges; ++i) {
        if (ep[i] < 0 || ep[i] >= kNumEdges || seen[ep[i]]) return "some edge pieces are duplicated or missing";
        seen[ep[i]] = true;
    }
    int ts = 0, fs = 0;
    for (int i = 0; i < kNumCorners; ++i) ts += co[i];
    for (int i = 0; i < kNumEdges; ++i) fs += eo[i];
    if (ts % 3 != 0) return "a single corner is twisted (corner twists must add up to a multiple of 3)";
    if (fs % 2 != 0) return "a single edge is flipped (edge flips must add up to an even number)";
    if (permutationParity(cp.data(), kNumCorners) != permutationParity(ep.data(), kNumEdges))
        return "two pieces are swapped (corner and edge permutation parity must match)";
    return "";
}

// ---------------------------------------------------------------------------
// The six basic clockwise quarter turns, then their squares and inverses.
// Each is (cp, co, ep, eo) of "solved cube after that move".
// ---------------------------------------------------------------------------
namespace {

std::array<CubieCube, kNumMoves> buildMoves() {
    using A8 = std::array<int8_t, 8>;
    using A12 = std::array<int8_t, 12>;
    const A8 zero8{};
    const A12 zero12{};
    std::array<CubieCube, 6> base = {
        CubieCube(A8{UBR, URF, UFL, ULB, DFR, DLF, DBL, DRB}, zero8,
                  A12{UB, UR, UF, UL, DR, DF, DL, DB, FR, FL, BL, BR}, zero12),  // U
        CubieCube(A8{DFR, UFL, ULB, URF, DRB, DLF, DBL, UBR}, A8{2, 0, 0, 1, 1, 0, 0, 2},
                  A12{FR, UF, UL, UB, BR, DF, DL, DB, DR, FL, BL, UR}, zero12),  // R
        CubieCube(A8{UFL, DLF, ULB, UBR, URF, DFR, DBL, DRB}, A8{1, 2, 0, 0, 2, 1, 0, 0},
                  A12{UR, FL, UL, UB, DR, FR, DL, DB, UF, DF, BL, BR},
                  A12{0, 1, 0, 0, 0, 1, 0, 0, 1, 1, 0, 0}),  // F
        CubieCube(A8{URF, UFL, ULB, UBR, DLF, DBL, DRB, DFR}, zero8,
                  A12{UR, UF, UL, UB, DF, DL, DB, DR, FR, FL, BL, BR}, zero12),  // D
        CubieCube(A8{URF, ULB, DBL, UBR, DFR, UFL, DLF, DRB}, A8{0, 1, 2, 0, 0, 2, 1, 0},
                  A12{UR, UF, BL, UB, DR, DF, FL, DB, FR, UL, DL, BR}, zero12),  // L
        CubieCube(A8{URF, UFL, UBR, DRB, DFR, DLF, ULB, DBL}, A8{0, 0, 1, 2, 0, 0, 2, 1},
                  A12{UR, UF, UL, BR, DR, DF, DL, BL, FR, FL, UB, DB},
                  A12{0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 1}),  // B
    };
    std::array<CubieCube, kNumMoves> all;
    for (int f = 0; f < 6; ++f) {
        all[3 * f] = base[f];
        all[3 * f + 1] = base[f] * base[f];
        all[3 * f + 2] = base[f] * base[f] * base[f];
    }
    return all;
}

}  // namespace

const CubieCube& moveCube(int move) {
    static const std::array<CubieCube, kNumMoves> moves = buildMoves();
    return moves[move];
}

std::string moveName(int move) {
    static const char faces[] = "URFDLB";
    std::string s(1, faces[move / 3]);
    if (move % 3 == 1) s += '2';
    if (move % 3 == 2) s += '\'';
    return s;
}

std::vector<int> parseMoves(const std::string& text) {
    std::vector<int> out;
    std::istringstream in(text);
    std::string tok;
    while (in >> tok) {
        const std::string faces = "URFDLB";
        const auto f = faces.find(tok[0]);
        bool ok = f != std::string::npos && tok.size() <= 2;
        int k = 0;
        if (ok && tok.size() == 2) {
            if (tok[1] == '2') k = 1;
            else if (tok[1] == '\'') k = 2;
            else ok = false;
        }
        if (!ok) throw std::invalid_argument("unknown move '" + tok + "' (use U R F D L B with optional 2 or ')");
        out.push_back(3 * static_cast<int>(f) + k);
    }
    return out;
}

std::string formatMoves(const std::vector<int>& moves) {
    std::string s;
    for (size_t i = 0; i < moves.size(); ++i) {
        if (i) s += ' ';
        s += moveName(moves[i]);
    }
    return s;
}

std::vector<int> invertMoves(const std::vector<int>& moves) {
    std::vector<int> out;
    for (auto it = moves.rbegin(); it != moves.rend(); ++it) {
        const int f = *it / 3, k = *it % 3;
        out.push_back(3 * f + (k == 0 ? 2 : k == 2 ? 0 : 1));
    }
    return out;
}

int order(const CubieCube& c) {
    CubieCube cur = c;
    int n = 1;
    while (!cur.isSolved()) { cur = cur * c; ++n; }
    return n;
}

// ---------------------------------------------------------------------------
// Facelet view (54 stickers)
// ---------------------------------------------------------------------------
const char* const kSolvedFacelets =
    "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB";

namespace {

int fi(const char* name) {  // "R3" -> index in the 54-char string
    static const std::string faces = "URFDLB";
    return 9 * static_cast<int>(faces.find(name[0])) + (name[1] - '1');
}

struct FaceletTables {
    int cornerFacelet[8][3];
    int edgeFacelet[12][2];
    char cornerColor[8][3];
    char edgeColor[12][2];
    FaceletTables() {
        const char* cf[8][3] = {{"U9", "R1", "F3"}, {"U7", "F1", "L3"}, {"U1", "L1", "B3"}, {"U3", "B1", "R3"},
                                {"D3", "F9", "R7"}, {"D1", "L9", "F7"}, {"D7", "B9", "L7"}, {"D9", "R9", "B7"}};
        const char* ef[12][2] = {{"U6", "R2"}, {"U8", "F2"}, {"U4", "L2"}, {"U2", "B2"}, {"D6", "R8"}, {"D2", "F8"},
                                 {"D4", "L8"}, {"D8", "B8"}, {"F6", "R4"}, {"F4", "L6"}, {"B6", "L4"}, {"B4", "R6"}};
        const char* cc[8] = {"URF", "UFL", "ULB", "UBR", "DFR", "DLF", "DBL", "DRB"};
        const char* ec[12] = {"UR", "UF", "UL", "UB", "DR", "DF", "DL", "DB", "FR", "FL", "BL", "BR"};
        for (int i = 0; i < 8; ++i)
            for (int k = 0; k < 3; ++k) { cornerFacelet[i][k] = fi(cf[i][k]); cornerColor[i][k] = cc[i][k]; }
        for (int i = 0; i < 12; ++i)
            for (int k = 0; k < 2; ++k) { edgeFacelet[i][k] = fi(ef[i][k]); edgeColor[i][k] = ec[i][k]; }
    }
};

const FaceletTables& ft() {
    static const FaceletTables t;
    return t;
}

}  // namespace

std::string toFacelets(const CubieCube& c) {
    const auto& t = ft();
    std::string f(54, '?');
    for (int face = 0; face < 6; ++face) f[9 * face + 4] = "URFDLB"[face];
    for (int i = 0; i < 8; ++i)
        for (int n = 0; n < 3; ++n) f[t.cornerFacelet[i][(n + c.co[i]) % 3]] = t.cornerColor[c.cp[i]][n];
    for (int i = 0; i < 12; ++i)
        for (int n = 0; n < 2; ++n) f[t.edgeFacelet[i][(n + c.eo[i]) % 2]] = t.edgeColor[c.ep[i]][n];
    return f;
}

CubieCube fromFacelets(const std::string& s) {
    if (s.size() != 54) throw std::invalid_argument("expected 54 stickers, got " + std::to_string(s.size()));
    int counts[6] = {};
    for (char ch : s) {
        const auto p = std::string("URFDLB").find(ch);
        if (p == std::string::npos) throw std::invalid_argument(std::string("invalid sticker '") + ch + "' (use only U R F D L B)");
        ++counts[p];
    }
    for (int i = 0; i < 6; ++i)
        if (counts[i] != 9)
            throw std::invalid_argument(std::string("each color must appear exactly 9 times, but ") + "URFDLB"[i] + " appears " + std::to_string(counts[i]) + " times");
    for (int face = 0; face < 6; ++face)
        if (s[9 * face + 4] != "URFDLB"[face])
            throw std::invalid_argument("centre stickers must be U R F D L B (hold the cube with white on top, green in front)");

    const auto& t = ft();
    CubieCube cube;
    for (int i = 0; i < 8; ++i) {
        int ori = -1;
        for (int k = 0; k < 3; ++k)
            if (s[t.cornerFacelet[i][k]] == 'U' || s[t.cornerFacelet[i][k]] == 'D') { ori = k; break; }
        if (ori < 0) throw std::invalid_argument("a corner has no U/D sticker");
        const char c0 = s[t.cornerFacelet[i][ori]];
        const char c1 = s[t.cornerFacelet[i][(ori + 1) % 3]];
        const char c2 = s[t.cornerFacelet[i][(ori + 2) % 3]];
        int found = -1;
        for (int j = 0; j < 8; ++j)
            if (t.cornerColor[j][0] == c0 && t.cornerColor[j][1] == c1 && t.cornerColor[j][2] == c2) { found = j; break; }
        if (found < 0) throw std::invalid_argument("a corner has an impossible color combination");
        cube.cp[i] = static_cast<int8_t>(found);
        cube.co[i] = static_cast<int8_t>(ori);
    }
    for (int i = 0; i < 12; ++i) {
        const char a = s[t.edgeFacelet[i][0]], b = s[t.edgeFacelet[i][1]];
        int found = -1, flip = 0;
        for (int j = 0; j < 12 && found < 0; ++j) {
            if (a == t.edgeColor[j][0] && b == t.edgeColor[j][1]) { found = j; flip = 0; }
            else if (a == t.edgeColor[j][1] && b == t.edgeColor[j][0]) { found = j; flip = 1; }
        }
        if (found < 0) throw std::invalid_argument("an edge has an impossible color combination");
        cube.ep[i] = static_cast<int8_t>(found);
        cube.eo[i] = static_cast<int8_t>(flip);
    }
    return cube;
}

CubieCube randomCube(std::mt19937_64& rng) {
    CubieCube c;
    std::shuffle(c.cp.begin(), c.cp.end(), rng);
    std::shuffle(c.ep.begin(), c.ep.end(), rng);
    if (permutationParity(c.cp.data(), 8) != permutationParity(c.ep.data(), 12)) std::swap(c.ep[0], c.ep[1]);
    int ts = 0, fs = 0;
    for (int i = 0; i < 7; ++i) { c.co[i] = static_cast<int8_t>(rng() % 3); ts += c.co[i]; }
    c.co[7] = static_cast<int8_t>((3 - ts % 3) % 3);
    for (int i = 0; i < 11; ++i) { c.eo[i] = static_cast<int8_t>(rng() % 2); fs += c.eo[i]; }
    c.eo[11] = static_cast<int8_t>(fs % 2);
    return c;
}

std::string renderNet(const std::string& f, bool color) {
    auto cell = [&](char ch) {
        if (!color) return std::string(" ") + ch + " ";
        const char* code = "47;30";
        switch (ch) {
            case 'R': code = "41;97"; break;
            case 'F': code = "42;30"; break;
            case 'D': code = "43;30"; break;
            case 'L': code = "45;97"; break;
            case 'B': code = "44;97"; break;
            default: break;
        }
        return std::string("\033[") + code + "m " + ch + " \033[0m";
    };
    auto row = [&](int face, int r) {
        std::string s;
        for (int c = 0; c < 3; ++c) s += cell(f[9 * face + 3 * r + c]);
        return s;
    };
    const std::string pad(9, ' ');
    std::string out;
    for (int r = 0; r < 3; ++r) out += pad + row(U, r) + "\n";
    for (int r = 0; r < 3; ++r) out += row(L, r) + row(F, r) + row(R, r) + row(B, r) + "\n";
    for (int r = 0; r < 3; ++r) out += pad + row(D, r) + "\n";
    return out;
}

}  // namespace rubik
