// rubik - command line front-end for the two-phase solver.
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "rubik/coord.hpp"
#include "rubik/cubie.hpp"
#include "rubik/solver.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX  // keep std::min / std::max usable
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

using namespace rubik;

namespace {

const char* kUsage = R"(rubik - Rubik's Cube solver (Kociemba two-phase algorithm)

USAGE
  rubik solve <cube> [options]    solve a cube
  rubik random [options]          generate a uniformly random cube and solve it
  rubik show <cube>               draw a cube
  rubik bench [N] [options]       solve N random cubes (default 100) and print statistics
  rubik help

<cube> is either
  * a scramble:      "R U R' U' F2 D L'"         (moves U R F D L B, suffix 2 or ')
  * 54 stickers:     UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB
                     (faces in the order U R F D L B, each read row by row, as seen from outside)

OPTIONS
  --timeout MS   keep looking for shorter solutions for up to MS milliseconds (default 200)
  --target N     stop early once a solution of N moves or fewer is found      (default: off)
  --plain        no ANSI colors
  --seed N       seed for `random` / `bench`

EXAMPLES
  rubik solve "R U R' U' R' F R2 U' R' U' R U R' F'"
  rubik random
  rubik bench 500 --timeout 50
)";

struct Args {
    std::vector<std::string> positional;
    SolveOptions opt;
    bool color = true;
    unsigned long long seed = 0;
    bool hasSeed = false;
};

Args parseArgs(int argc, char** argv, int from) {
    Args a;
    for (int i = from; i < argc; ++i) {
        const std::string s = argv[i];
        auto next = [&]() -> const char* {
            if (i + 1 >= argc) { std::fprintf(stderr, "missing value after %s\n", s.c_str()); std::exit(2); }
            return argv[++i];
        };
        if (s == "--target") a.opt.targetLength = std::atoi(next());
        else if (s == "--timeout") a.opt.timeoutMs = std::atoi(next());
        else if (s == "--plain") a.color = false;
        else if (s == "--seed") { a.seed = std::strtoull(next(), nullptr, 10); a.hasSeed = true; }
        else a.positional.push_back(s);
    }
    return a;
}

CubieCube readCube(const std::string& text) {
    std::string t = text;
    t.erase(std::remove_if(t.begin(), t.end(), [](unsigned char c) { return std::isspace(c); }), t.end());
    if (t.size() == 54 && t.find_first_not_of("URFDLB") == std::string::npos) return fromFacelets(t);
    return CubieCube().applied(parseMoves(text));  // otherwise treat it as a scramble
}

void report(const CubieCube& cube, const Args& a) {
    std::cout << renderNet(toFacelets(cube), a.color) << "\n";
    const auto r = solve(cube, a.opt);
    if (!r.ok) {
        std::cout << "error: " << r.error << "\n";
        std::exit(1);
    }
    if (r.moves.empty()) {
        std::cout << "Already solved.\n";
        return;
    }
    std::cout << "Solution (" << r.moves.size() << " moves, phase 1: " << r.phase1Length << ", phase 2: "
              << r.moves.size() - r.phase1Length << ", " << r.elapsedMs << " ms):\n  " << r.text() << "\n";
}

int bench(const Args& a) {
    const int n = !a.positional.empty() ? std::atoi(a.positional[0].c_str()) : 100;
    std::mt19937_64 rng(a.hasSeed ? a.seed : std::random_device{}());
    std::vector<int> hist(40, 0);
    double totalMs = 0, maxMs = 0, totalLen = 0;
    int maxLen = 0, failures = 0;
    for (int i = 0; i < n; ++i) {
        const CubieCube c = randomCube(rng);
        const auto r = solve(c, a.opt);
        if (!r.ok || !c.applied(r.moves).isSolved()) { ++failures; continue; }
        const int len = static_cast<int>(r.moves.size());
        ++hist[std::min(len, 39)];
        totalLen += len;
        maxLen = std::max(maxLen, len);
        totalMs += r.elapsedMs;
        maxMs = std::max(maxMs, r.elapsedMs);
    }
    const int ok = n - failures;
    std::printf("solved %d/%d random cubes (target %d moves, timeout %d ms)\n", ok, n, a.opt.targetLength, a.opt.timeoutMs);
    if (ok > 0) {
        std::printf("average length %.2f moves, longest %d\n", totalLen / ok, maxLen);
        std::printf("average time %.1f ms, slowest %.1f ms\n", totalMs / ok, maxMs);
        std::printf("length histogram:\n");
        for (int l = 0; l < 40; ++l)
            if (hist[l]) std::printf("  %2d moves | %-40s %d\n", l, std::string(std::min(40, hist[l] * 40 / ok + 1), '#').c_str(), hist[l]);
    }
    return failures == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);  // enable ANSI colors in the Windows console
    DWORD mode = 0;
    if (GetConsoleMode(h, &mode)) SetConsoleMode(h, mode | 0x0004);
#endif
    if (argc < 2 || !std::strcmp(argv[1], "help") || !std::strcmp(argv[1], "--help") || !std::strcmp(argv[1], "-h")) {
        std::cout << kUsage;
        return 0;
    }
    const std::string cmd = argv[1];
    const Args a = parseArgs(argc, argv, 2);
    try {
        if (cmd == "solve" || cmd == "show") {
            if (a.positional.empty()) { std::cerr << "error: missing <cube>\n\n" << kUsage; return 2; }
            std::string text;
            for (const auto& p : a.positional) text += p + " ";
            const CubieCube cube = readCube(text);
            if (cmd == "show") { std::cout << renderNet(toFacelets(cube), a.color); return 0; }
            report(cube, a);
        } else if (cmd == "random") {
            std::mt19937_64 rng(a.hasSeed ? a.seed : std::random_device{}());
            const CubieCube cube = randomCube(rng);
            std::cout << "Facelets: " << toFacelets(cube) << "\n\n";
            report(cube, a);
        } else if (cmd == "bench") {
            return bench(a);
        } else {
            std::cerr << "unknown command '" << cmd << "'\n\n" << kUsage;
            return 2;
        }
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
