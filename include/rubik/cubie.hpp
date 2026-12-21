// cubie.hpp - the cube as a mathematical object (a permutation group element).
//
// A 3x3x3 cube has 8 movable corners and 12 movable edges. The whole state is
// four small arrays:
//   cp[i] : which corner *cubie* sits in corner *slot* i      (permutation of 0..7)
//   co[i] : twist of that corner, 0/1/2                       (sum must be 0 mod 3)
//   ep[i] : which edge cubie sits in edge slot i              (permutation of 0..11)
//   eo[i] : flip of that edge, 0/1                            (sum must be 0 mod 2)
//
// A move is *the same kind of object*: the state you get by applying that move to
// a solved cube. Applying a move to a state is then group multiplication.
#pragma once

#include <array>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace rubik {

enum Face : int { U, R, F, D, L, B };  // face order used everywhere: U R F D L B

enum Corner : int8_t { URF, UFL, ULB, UBR, DFR, DLF, DBL, DRB };
enum Edge : int8_t { UR, UF, UL, UB, DR, DF, DL, DB, FR, FL, BL, BR };

constexpr int kNumCorners = 8;
constexpr int kNumEdges = 12;
constexpr int kNumMoves = 18;  // 6 faces x {clockwise, half turn, counter-clockwise}

class CubieCube {
public:
    std::array<int8_t, kNumCorners> cp, co;
    std::array<int8_t, kNumEdges> ep, eo;

    CubieCube();  // the solved cube = identity element of the group
    CubieCube(const std::array<int8_t, 8>& cp, const std::array<int8_t, 8>& co,
              const std::array<int8_t, 12>& ep, const std::array<int8_t, 12>& eo);

    // Group product: "do *this, then b". O(20).
    CubieCube operator*(const CubieCube& b) const;
    bool operator==(const CubieCube& o) const;
    bool operator!=(const CubieCube& o) const { return !(*this == o); }

    bool isSolved() const;
    CubieCube applied(int move) const;                       // apply one of the 18 moves
    CubieCube applied(const std::vector<int>& moves) const;  // apply a sequence

    // Empty string if the state is reachable with legal moves, otherwise the reason.
    // Checks the 5 invariants: valid permutations, twist sum, flip sum, parity match.
    std::string verify() const;
};

// Move index = 3 * face + k,  k = 0 (clockwise), 1 (half turn), 2 (counter-clockwise).
const CubieCube& moveCube(int move);
std::string moveName(int move);  // 0 -> "U", 1 -> "U2", 2 -> "U'", 3 -> "R" ...

// Parse "R U2 F'" into move indices. Throws std::invalid_argument on a bad token.
std::vector<int> parseMoves(const std::string& text);
std::string formatMoves(const std::vector<int>& moves);
std::vector<int> invertMoves(const std::vector<int>& moves);  // undo sequence

// Smallest n >= 1 with cube^n == solved. (Max over the whole group is 1260.)
int order(const CubieCube& c);

// 0 = even, 1 = odd.
int permutationParity(const int8_t* p, int n);

// 54-sticker view. Faces in order U R F D L B, each read row by row.
// Throws std::invalid_argument with a human-readable message on malformed input.
extern const char* const kSolvedFacelets;
CubieCube fromFacelets(const std::string& s);
std::string toFacelets(const CubieCube& c);

// Uniformly random *reachable* cube state (all 43,252,003,274,489,856,000 equally likely).
CubieCube randomCube(std::mt19937_64& rng);

// Pretty-print the unfolded net. color=true uses ANSI background colors.
std::string renderNet(const std::string& facelets, bool color);

}  // namespace rubik
