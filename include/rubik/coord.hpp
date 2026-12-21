// coord.hpp - coordinates, move tables and pruning tables.
//
// Searching with 40-number cube states is slow. Kociemba's trick: describe the
// parts of the cube we care about with ONE small integer ("coordinate"), and
// precompute what every move does to every coordinate (a "move table").
// A move then costs one array lookup instead of a 20-element permutation product.
//
//   Phase 1 coordinates (goal: reach the subgroup G1 = <U,D,R2,L2,F2,B2>)
//     twist  0..2186   corner orientations   (3^7)
//     flip   0..2047   edge orientations     (2^11)
//     slice  0..494    WHERE the 4 middle-layer edges are, ignoring which is which  C(12,4)
//
//   Phase 2 coordinates (solve the cube using only the 10 moves of G1)
//     cperm  0..40319  corner permutation        (8!)
//     uedge  0..40319  the 8 U/D-layer edges     (8!)
//     sperm  0..23     the 4 middle-layer edges  (4!)
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "rubik/cubie.hpp"

namespace rubik {

constexpr int kTwistCount = 2187;
constexpr int kFlipCount = 2048;
constexpr int kSliceCount = 495;
constexpr int kSliceSolved = 494;  // C(8,1)+C(9,2)+C(10,3)+C(11,4): edges 8..11 in slots 8..11
constexpr int kPermCount = 40320;
constexpr int kSlicePermCount = 24;
constexpr int kPhase2MoveCount = 10;

// The 10 moves that keep a cube inside G1: U U2 U' D D2 D' R2 L2 F2 B2.
extern const std::array<int, kPhase2MoveCount> kPhase2Moves;

// cube <-> coordinate
int getTwist(const CubieCube& c);
void setTwist(CubieCube& c, int v);
int getFlip(const CubieCube& c);
void setFlip(CubieCube& c, int v);
int getSlice(const CubieCube& c);
void setSlice(CubieCube& c, int v);
int getCornerPerm(const CubieCube& c);
void setCornerPerm(CubieCube& c, int v);
int getUEdgePerm(const CubieCube& c);   // only meaningful when the slice edges are in the slice
void setUEdgePerm(CubieCube& c, int v);
int getSlicePerm(const CubieCube& c);   // only meaningful when the slice edges are in the slice
void setSlicePerm(CubieCube& c, int v);

// Generic Lehmer-code ranking of a permutation of 0..n-1 (identity -> 0).
int rankPermutation(const int8_t* p, int n);
void unrankPermutation(int rank, int8_t* p, int n);

int binomial(int n, int k);

struct Tables {
    // move[coord * moveCount + moveIndex] -> new coord
    std::vector<uint16_t> twistMove, flipMove, sliceMove;                // 18 moves
    std::vector<uint16_t> cornerPermMove, uedgePermMove, slicePermMove;  // 10 moves
    // prune[a * nB + b] = minimum number of moves needed to reach the goal (admissible heuristic)
    std::vector<uint8_t> prune1Twist, prune1Flip;  // (twist, slice) and (flip, slice)
    std::vector<uint8_t> prune2Corner, prune2UEdge;  // (cperm, sperm) and (uedge, sperm)

    static const Tables& get();  // builds everything on first use (~0.1-0.3 s)
};

}  // namespace rubik
