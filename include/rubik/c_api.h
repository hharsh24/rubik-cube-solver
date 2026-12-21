/* c_api.h - tiny flat C interface used by the WebAssembly build (and testable natively).
 *
 * Every function that returns text returns a pointer to an internal buffer that stays
 * valid until the next call. Results are small JSON documents so the JavaScript side
 * needs no pointer juggling:
 *
 *   rubik_solve  -> {"ok":true,"moves":"R U2 F'","count":3,"phase1":2,"ms":0.12}
 *                   {"ok":false,"error":"this cube cannot be solved: ..."}
 *   rubik_apply  -> {"ok":true,"facelets":"UUUU..."}  |  {"ok":false,"error":"..."}
 *   rubik_random -> {"ok":true,"facelets":"..."}
 */
#ifndef RUBIK_C_API_H
#define RUBIK_C_API_H

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define RUBIK_API EMSCRIPTEN_KEEPALIVE
#else
#define RUBIK_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Build the lookup tables now (otherwise it happens lazily on the first solve). */
RUBIK_API int rubik_init(void);

/* Solve a 54-sticker cube. timeout_ms: how long to keep improving; target: stop early at this length (0 = off). */
RUBIK_API const char* rubik_solve(const char* facelets, int timeout_ms, int target);

/* Apply a move sequence such as "R U2 F'" to a 54-sticker cube. */
RUBIK_API const char* rubik_apply(const char* facelets, const char* moves);

/* A uniformly random reachable cube. */
RUBIK_API const char* rubik_random(void);

#ifdef __cplusplus
}
#endif

#endif
