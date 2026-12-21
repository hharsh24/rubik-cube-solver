# How the solver works

This document explains every idea in the solver, in the order you would need them to rebuild it.

## 1. The state: a group element

A 3×3×3 cube has 8 corner cubies and 12 edge cubies that move (the 6 centres never move relative to each other).
A cube is described by four arrays (`include/rubik/cubie.hpp`):

| array | meaning | values |
|---|---|---|
| `cp[i]` | which corner cubie is in corner slot *i* | permutation of 0..7 |
| `co[i]` | twist of that corner | 0, 1, 2 |
| `ep[i]` | which edge cubie is in edge slot *i* | permutation of 0..11 |
| `eo[i]` | flip of that edge | 0, 1 |

A *move* is the same kind of object: the state you get by performing that move on a solved cube.
Performing a move on a state is therefore **group multiplication** (`CubieCube::operator*`):

```
new_cp[c] = cp[move.cp[c]]                       (function composition)
new_co[c] = (co[move.cp[c]] + move.co[c]) mod 3  (a cubie keeps its twist and the move adds its own)
```

The 18 moves are `U R F D L B` × {clockwise, half turn, counter-clockwise}. Only the six clockwise quarter turns are typed in
by hand (`cubie.cpp`); the others are their powers. The tests prove the tables are right by checking facts about a real cube:
each quarter turn has order 4, `R U` has order 105, `R U2 D' B D'` has order 1260 (the largest order in the group),
and a known 20-move sequence produces the superflip.

## 2. How many states? (and why only 1 in 12 arrays is a real cube)

Naively `8! · 3^8 · 12! · 2^12` arrays fit the representation, but a reachable cube must satisfy three invariants,
each preserved by every move:

| invariant | why it holds | reduces the count by |
|---|---|---|
| corner twists sum to 0 mod 3 | every move twists corners by a total of 0 mod 3 | 3 |
| edge flips sum to 0 mod 2 | every move flips an even number of edges | 2 |
| corner permutation parity = edge permutation parity | a quarter turn is a 4-cycle on corners **and** a 4-cycle on edges, both odd | 2 |

```
8! · 3^7 · 12! · 2^11 / 2 = 43,252,003,274,489,856,000
```

`CubieCube::verify()` checks exactly these conditions (plus "is it a permutation at all"), which is how the solver gives
useful error messages such as *"a single corner is twisted"* instead of searching forever.

## 3. Why we cannot just search

From any cube there are 18 moves (≈ 13.35 after removing pointless ones such as `R R'` or `U D U`). A 20-move solution means up to
13^20 ≈ 10^22 sequences. Even a bidirectional BFS cannot cover that. Two ideas make it tractable: **split the problem in two**
and **use heuristics that prune almost everything**.

## 4. Two phases and the subgroup G1

Let **G1 = ⟨U, D, R2, L2, F2, B2⟩**, the set of cubes reachable using only those ten moves. A cube is in G1 exactly when

- every corner is correctly oriented,
- every edge is correctly oriented,
- the four middle-layer edges (FR, FL, BL, BR) are somewhere in the middle layer.

|G1| = 8!·8!·4!/2 = 19,508,428,800. The cosets of G1 number 3^7 · 2^11 · C(12,4) = 2,217,093,120, and 2,217,093,120 × 19,508,428,800 = 43,252,003,274,489,856,000, so the
two phases partition the whole cube space:

- **Phase 1** moves the cube into G1 (searching a space of only 2.2 billion coset states, described by 3 small coordinates).
- **Phase 2** solves the cube while staying inside G1 (a space of 19.5 billion, described by 3 other small coordinates, with only 10 moves).

The product of two small searches replaces one enormous one. The price: the result is not guaranteed to be optimal, because the best
solution may leave G1 after entering it. The solver compensates by continuing to look for shorter combinations.

## 5. Coordinates (`coord.hpp` / `coord.cpp`)

| coordinate | meaning | range | encoding |
|---|---|---|---|
| twist | orientations of 7 corners (the 8th is forced) | 3^7 = 2187 | base-3 number |
| flip | orientations of 11 edges (the 12th is forced) | 2^11 = 2048 | base-2 number |
| slice | positions of the 4 middle-layer edges among 12 slots, order ignored | C(12,4) = 495 | combinatorial number system |
| cperm | permutation of the 8 corners | 8! = 40320 | Lehmer code |
| uedge | permutation of the 8 U/D-layer edges (valid in G1) | 8! = 40320 | Lehmer code |
| sperm | permutation of the 4 middle-layer edges (valid in G1) | 4! = 24 | Lehmer code |

**Combinatorial number system** (slice): sort the occupied positions `p1<p2<p3<p4`; the coordinate is
`C(p1,1) + C(p2,2) + C(p3,3) + C(p4,4)`. This maps every 4-subset of {0..11} to a distinct integer 0..494.
The solved cube has the slice edges in slots 8..11: `C(8,1)+C(9,2)+C(10,3)+C(11,4) = 494`.

**Lehmer code** (permutation ranking): for each position count the later elements that are smaller; read the counts as digits of a
mixed-radix (factorial-base) number. Identity ↦ 0, and `unrankPermutation` reverses it. Round-tripping all 40,320 values is
part of the test suite.

## 6. Move tables

`moveTable[coordinate][move]` = the coordinate after the move. It is built once by decoding a coordinate to a cube, applying the move
with real group multiplication, and encoding again. After that, a move costs one memory read instead of a 40-element permutation product,
and the tests compare thousands of table lookups against real cube moves.

| table | size |
|---|---|
| twist × 18 moves | 2187 × 18 |
| flip × 18 | 2048 × 18 |
| slice × 18 | 495 × 18 |
| cperm × 10 (phase-2 moves) | 40320 × 10 |
| uedge × 10 | 40320 × 10 |
| sperm × 10 | 24 × 10 |

## 7. Pruning tables = pattern databases

A single coordinate is a weak heuristic; a **pair** is strong. For each pair the solver stores the *exact* minimum number of moves
needed to reach the goal for that pair alone:

| table | states | deepest entry |
|---|---|---|
| (twist, slice) | 1,082,565 | 9 moves |
| (flip, slice) | 1,013,760 | 9 moves |
| (cperm, sperm) | 967,680 | 14 moves |
| (uedge, sperm) | 967,680 | 12 moves |

Each is built by a breadth-first search from the goal over the *product* of two move tables (`buildPruneTable`).
Because the set of moves is closed under inversion, distance-from-goal equals distance-to-goal.

**Admissibility.** The true number of moves needed is at least the distance in any projection of the cube (projections only lose
information, never add constraints), so `h = max(table₁, table₂)` never overestimates. The tests check this empirically:
after an n-move random walk the heuristic is always ≤ n. Admissibility is exactly the property IDA\* needs.

## 8. IDA\* search (`solver.cpp`)

IDA\* (iterative-deepening A\*) runs a depth-first search with a depth bound, and abandons a branch as soon as
`depth_so_far + h(state) > bound`. Raising the bound step by step gives A\*'s guarantee with DFS's tiny memory.

- **Phase 1** iterates over the number of moves `d1 = 0, 1, 2, …`. At each node `h = max(prune1[twist,slice], prune1[flip,slice])`.
  Whenever the cube reaches G1 at exactly depth `d1`, phase 2 is launched.
- **Phase 2** runs IDA\* on `(cperm, uedge, sperm)` with only the 10 G1 moves. It must finish within `bestLength - 1 - d1` moves,
  so it can only produce a strictly better total solution.
- **Keep improving.** After the first solution the search continues with a tighter limit until the time budget expires (or `--target`
  is reached), or until phase 1 has been exhausted. That is how the average falls from 23 moves (first solution) to about 20.

### Pruning tricks that matter

- **Redundant moves:** never turn the same face twice in a row (`R R'` / `R R2` merge into one move), and for opposite faces allow only one
  order (`U D` ≡ `D U`). This cuts the branching factor from 18 to about 13.35.
- **Phase-1 tail rule:** a phase-1 path must not end with a move that also belongs to G1, because then a shorter phase 1 would already exist.
  This removes duplicates.
- **Bounded phase-2 probes:** in the fast first pass each phase-2 attempt is limited to 200,000 nodes. A pathological phase-1 candidate that
  would need a very deep phase 2 is skipped. If *no* solution is found that way, a second, unrestricted pass runs, so the search is still complete.
- **Self-check:** before returning, the solver applies its answer to the input cube and verifies the result is solved.

## 9. Correctness strategy

Every layer has tests that check a mathematical fact rather than a hard-coded answer (`tests/test_main.cpp`):

1. Group axioms (identity, inverse, associativity on random cubes) and known orders (6, 105, 1260, superflip).
2. Physical sanity of the facelet view (after `U`, the front's top row shows the right face's colour; after `R`, the front's right column moves to the top).
3. All coordinate encode/decode round trips, exhaustively.
4. Move tables match real cube moves on random cubes.
5. Pruning tables contain exactly one zero (the goal), have no unreachable entries, and never overestimate.
6. The solver solves 300 random cubes, every single move, and several scrambles in ≤ their own length; every answer is verified by applying it.
7. Illegal cubes and malformed input produce errors, not crashes.

## 10. Where to go next

- **Symmetry reduction** (the cube has 48 symmetries) shrinks the pruning tables 16× and deepens the heuristic.
- **Full optimal solving** (Korf's IDA\* with corner pattern databases) finds shortest solutions but needs minutes per cube.
- **Multi-threading:** different phase-1 candidates are independent and parallelise cleanly.
- **A Web Worker** so the browser's UI thread never blocks during a long search.

## References

- Herbert Kociemba, *Two-Phase Algorithm* — https://kociemba.org/cube.htm
- Richard Korf, *Finding Optimal Solutions to Rubik's Cube Using Pattern Databases* (AAAI 1997)
- Tomas Rokicki et al., *The Diameter of the Rubik's Cube Group Is Twenty* (SIAM Review 2014)
