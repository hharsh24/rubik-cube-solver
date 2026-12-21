#include "rubik/solver.hpp"

#include <algorithm>
#include <chrono>

#include "rubik/coord.hpp"

namespace rubik {
namespace {

using Clock = std::chrono::steady_clock;

constexpr int kMaxPhase1Depth = 12;           // every cube can be brought into G1 in <= 12 moves
constexpr uint64_t kProbeNodeLimit = 200000;  // per phase-2 attempt, in the fast first pass

// Two moves in a row on the same face merge into one move, and moves on opposite
// faces commute (U D == D U), so we only allow one canonical order of them.
bool redundant(int move, int lastMove) {
    if (lastMove < 0) return false;
    const int face = move / 3, last = lastMove / 3;
    return face == last || (face % 3 == last % 3 && face < last);
}

// A move that stays in G1. If phase 1 ended with one, a shorter phase 1 would exist.
bool staysInG1(int move) {
    const int face = move / 3, k = move % 3;
    return face == U || face == D || k == 1;
}

class TwoPhase {
public:
    TwoPhase(const CubieCube& start, const SolveOptions& opt)
        : T_(Tables::get()), start_(start), opt_(opt), bestLength_(opt.maxLength + 1), t0_(Clock::now()) {}

    SolveResult run() {
        SolveResult res;
        const int twist = getTwist(start_), flip = getFlip(start_), slice = getSlice(start_);

        // Pass 1 is fast: cap the work spent on any single phase-2 attempt.
        // Pass 2 (only if pass 1 found nothing) is unrestricted, so the search is still complete.
        for (int pass = 0; pass < 2 && best_.empty(); ++pass) {
            limitPhase2_ = (pass == 0);
            for (int d1 = 0; d1 <= kMaxPhase1Depth && d1 < bestLength_ && !done_; ++d1) {
                path1_.clear();
                searchPhase1(twist, flip, slice, d1, -1);
            }
        }

        res.elapsedMs = std::chrono::duration<double, std::milli>(Clock::now() - t0_).count();
        if (best_.empty()) {
            res.error = "no solution found within " + std::to_string(opt_.maxLength) + " moves";
            return res;
        }
        // Defensive self-check: never hand back a wrong answer.
        if (!start_.applied(best_).isSolved()) {
            res.error = "internal error: computed solution does not solve the cube";
            return res;
        }
        res.ok = true;
        res.moves = best_;
        res.phase1Length = bestPhase1_;
        return res;
    }

private:
    const Tables& T_;
    CubieCube start_;
    SolveOptions opt_;
    int bestLength_;
    int bestPhase1_ = 0;
    std::vector<int> best_;
    std::vector<int> path1_, path2_;
    bool done_ = false;
    bool limitPhase2_ = true;
    bool aborted2_ = false;
    uint64_t nodes2_ = 0, ticks_ = 0;
    Clock::time_point t0_;

    // Called from the hot loops; looks at the clock only once every 4096 nodes.
    void tick() {
        if ((++ticks_ & 4095) != 0 || best_.empty()) return;
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0_).count();
        if (ms >= opt_.timeoutMs) done_ = true;
    }

    // ---- Phase 1: IDA* over (twist, flip, slice) with 18 moves ----------------------------------
    void searchPhase1(int twist, int flip, int slice, int remaining, int lastMove) {
        tick();
        if (done_) return;
        const int h = std::max(T_.prune1Twist[static_cast<size_t>(twist) * kSliceCount + slice],
                               T_.prune1Flip[static_cast<size_t>(flip) * kSliceCount + slice]);
        if (h > remaining) return;  // even the optimistic estimate overshoots the depth bound
        if (remaining == 0) {       // h == 0 here, so we are in G1
            if (lastMove >= 0 && staysInG1(lastMove)) return;
            tryPhase2(lastMove);
            return;
        }
        for (int m = 0; m < kNumMoves; ++m) {
            if (redundant(m, lastMove)) continue;
            path1_.push_back(m);
            searchPhase1(T_.twistMove[static_cast<size_t>(twist) * kNumMoves + m],
                         T_.flipMove[static_cast<size_t>(flip) * kNumMoves + m],
                         T_.sliceMove[static_cast<size_t>(slice) * kNumMoves + m], remaining - 1, m);
            path1_.pop_back();
            if (done_) return;
        }
    }

    // ---- Phase 2: IDA* over (cperm, uedge, sperm) with the 10 G1 moves --------------------------
    void tryPhase2(int lastMove) {
        const int d1 = static_cast<int>(path1_.size());
        const int limit = bestLength_ - 1 - d1;  // only look for strictly shorter total solutions
        if (limit < 0) return;

        const CubieCube c = start_.applied(path1_);
        const int cp = getCornerPerm(c), ue = getUEdgePerm(c), sp = getSlicePerm(c);
        const int h0 = std::max(T_.prune2Corner[static_cast<size_t>(cp) * kSlicePermCount + sp],
                                T_.prune2UEdge[static_cast<size_t>(ue) * kSlicePermCount + sp]);
        aborted2_ = false;
        for (int d2 = h0; d2 <= limit; ++d2) {
            path2_.clear();
            nodes2_ = 0;
            if (searchPhase2(cp, ue, sp, d2, lastMove)) {
                best_ = path1_;
                best_.insert(best_.end(), path2_.begin(), path2_.end());
                bestLength_ = static_cast<int>(best_.size());
                bestPhase1_ = d1;
                if (bestLength_ <= opt_.targetLength) done_ = true;
                return;
            }
            if (aborted2_ || done_) return;
        }
    }

    bool searchPhase2(int cp, int ue, int sp, int remaining, int lastMove) {
        tick();
        if (done_) return false;
        if (limitPhase2_ && ++nodes2_ > kProbeNodeLimit) { aborted2_ = true; return false; }
        const int h = std::max(T_.prune2Corner[static_cast<size_t>(cp) * kSlicePermCount + sp],
                               T_.prune2UEdge[static_cast<size_t>(ue) * kSlicePermCount + sp]);
        if (h > remaining) return false;
        if (remaining == 0) return true;  // h == 0  <=>  cp, ue, sp are all solved
        for (int k = 0; k < kPhase2MoveCount; ++k) {
            const int m = kPhase2Moves[k];
            if (redundant(m, lastMove)) continue;
            path2_.push_back(m);
            if (searchPhase2(T_.cornerPermMove[static_cast<size_t>(cp) * kPhase2MoveCount + k],
                             T_.uedgePermMove[static_cast<size_t>(ue) * kPhase2MoveCount + k],
                             T_.slicePermMove[static_cast<size_t>(sp) * kPhase2MoveCount + k], remaining - 1, m))
                return true;
            path2_.pop_back();
            if (aborted2_ || done_) return false;
        }
        return false;
    }
};

}  // namespace

SolveResult solve(const CubieCube& cube, const SolveOptions& options) {
    SolveResult res;
    const std::string problem = cube.verify();
    if (!problem.empty()) {
        res.error = "this cube cannot be solved: " + problem;
        return res;
    }
    if (cube.isSolved()) {
        res.ok = true;
        return res;
    }
    return TwoPhase(cube, options).run();
}

}  // namespace rubik
