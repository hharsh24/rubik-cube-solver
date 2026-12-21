// Smoke test for the compiled WebAssembly module. Run in CI before deploying:
//   node web/smoke-test.cjs dist/rubik.js
// It exercises exactly the functions the web page calls and verifies the answers independently
// by applying the returned solution back to the cube.
'use strict';
const path = require('path');

const SOLVED = 'UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB';
const createRubik = require(path.resolve(process.argv[2] || 'dist/rubik.js'));

let failures = 0;
function check(cond, label) {
  console.log((cond ? 'PASS  ' : 'FAIL  ') + label);
  if (!cond) failures++;
}

(async () => {
  const M = await createRubik();
  const solve = M.cwrap('rubik_solve', 'string', ['string', 'number', 'number']);
  const apply = M.cwrap('rubik_apply', 'string', ['string', 'string']);
  const random = M.cwrap('rubik_random', 'string', []);
  const init = M.cwrap('rubik_init', 'number', []);
  const J = (s) => JSON.parse(s);

  const t0 = Date.now();
  check(init() === 1, `tables build (${Date.now() - t0} ms)`);

  const scrambled = J(apply(SOLVED, "R U R' U' F2 D L'"));
  check(scrambled.ok && scrambled.facelets.length === 54, 'apply scramble');

  const r = J(solve(scrambled.facelets, 100, 0));
  check(r.ok && r.count > 0 && r.count <= 12, `solve a 7-move scramble -> ${r.moves} (${r.count} moves)`);
  check(J(apply(scrambled.facelets, r.moves)).facelets === SOLVED, 'applying the solution restores the solved cube');

  let allOk = true, longest = 0;
  for (let i = 0; i < 20; i++) {
    const rc = J(random());
    const s = J(solve(rc.facelets, 20, 26));
    if (!rc.ok || !s.ok || J(apply(rc.facelets, s.moves)).facelets !== SOLVED) { allOk = false; break; }
    longest = Math.max(longest, s.count);
  }
  check(allOk, `20 random cubes solved and verified (longest ${longest} moves)`);

  const twisted = SOLVED.split('');
  twisted[8] = 'R'; twisted[9] = 'F'; twisted[20] = 'U'; // a single twisted corner
  check(J(solve(twisted.join(''), 50, 0)).ok === false, 'impossible cube is rejected');
  check(J(apply(SOLVED, 'R Q')).ok === false, 'bad move is rejected');
  check(J(solve('nonsense', 50, 0)).ok === false, 'bad input is rejected');

  console.log(failures === 0 ? '\nAll WebAssembly smoke tests passed.' : `\n${failures} smoke test(s) FAILED.`);
  process.exit(failures === 0 ? 0 : 1);
})().catch((e) => { console.error(e); process.exit(1); });
