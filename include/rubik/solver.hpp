// solver.hpp - Kociemba's two-phase algorithm.
//
//   Phase 1: from ANY cube, reach the subgroup G1 = <U, D, R2, L2, F2, B2>
//            (all corners oriented, all edges oriented, middle-layer edges in the middle layer).
//   Phase 2: solve the cube using only moves that stay inside G1.
//
// Both phases are IDA* searches (iterative-deepening A*) whose heuristics are
// pattern databases (the pruning tables in coord.hpp).
#pragma once

#include <string>
#include <vector>

#include "rubik/cubie.hpp"

namespace rubik {

struct SolveOptions {
    int maxLength = 30;    // never return a solution longer than this
    int targetLength = 0;  // stop early once a solution this short is found (0 = never stop early)
    int timeoutMs = 200;   // after the first solution is found, keep improving for at most this long
                           // (the search also ends sooner if it has proven nothing shorter exists
                           //  within its two-phase search space)
};

struct SolveResult {
    bool ok = false;
    std::string error;        // set when !ok
    std::vector<int> moves;   // move indices (see moveName)
    int phase1Length = 0;     // how many of the moves belong to phase 1
    double elapsedMs = 0;     // wall time of the search (excludes the one-time table build)
    std::string text() const { return formatMoves(moves); }
};

// Solve any legal cube. Returns ok=false with an explanation for illegal cubes.
SolveResult solve(const CubieCube& cube, const SolveOptions& options = {});

}  // namespace rubik
