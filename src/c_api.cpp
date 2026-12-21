#include "rubik/c_api.h"

#include <chrono>
#include <random>
#include <stdexcept>
#include <string>

#include "rubik/coord.hpp"
#include "rubik/cubie.hpp"
#include "rubik/solver.hpp"

namespace {

std::string g_out;  // result buffer, valid until the next call

std::string jsonEscape(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if (static_cast<unsigned char>(c) < 0x20) o += ' ';
        else o += c;
    }
    return o;
}

const char* fail(const std::string& message) {
    g_out = "{\"ok\":false,\"error\":\"" + jsonEscape(message) + "\"}";
    return g_out.c_str();
}

const char* facelets(const std::string& f) {
    g_out = "{\"ok\":true,\"facelets\":\"" + f + "\"}";
    return g_out.c_str();
}

}  // namespace

extern "C" {

RUBIK_API int rubik_init(void) {
    rubik::Tables::get();
    return 1;
}

RUBIK_API const char* rubik_solve(const char* f, int timeout_ms, int target) {
    try {
        const rubik::CubieCube cube = rubik::fromFacelets(f ? f : "");
        rubik::SolveOptions opt;
        opt.timeoutMs = timeout_ms < 0 ? 0 : timeout_ms;
        opt.targetLength = target < 0 ? 0 : target;
        const rubik::SolveResult r = rubik::solve(cube, opt);
        if (!r.ok) return fail(r.error);
        g_out = "{\"ok\":true,\"moves\":\"" + r.text() + "\",\"count\":" + std::to_string(r.moves.size()) +
                ",\"phase1\":" + std::to_string(r.phase1Length) + ",\"ms\":" + std::to_string(r.elapsedMs) + "}";
        return g_out.c_str();
    } catch (const std::exception& e) {
        return fail(e.what());
    }
}

RUBIK_API const char* rubik_apply(const char* f, const char* moves) {
    try {
        const rubik::CubieCube cube = rubik::fromFacelets(f ? f : "");
        const std::string problem = cube.verify();
        if (!problem.empty()) return fail("this cube is not valid: " + problem);
        return facelets(rubik::toFacelets(cube.applied(rubik::parseMoves(moves ? moves : ""))));
    } catch (const std::exception& e) {
        return fail(e.what());
    }
}

RUBIK_API const char* rubik_random(void) {
    static std::mt19937_64 rng{std::random_device{}()};
    return facelets(rubik::toFacelets(rubik::randomCube(rng)));
}

}  // extern "C"
