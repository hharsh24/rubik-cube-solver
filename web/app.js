// UI for the Rubik's Cube solver. All cube logic lives in the C++ code (compiled to WebAssembly);
// this file only draws the 54 stickers and calls three functions: solve, apply, random.
(() => {
  'use strict';

  const SOLVED = 'UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB';
  const FACES = 'URFDLB';
  const NET_POS = { U: [3, 0], L: [0, 3], F: [3, 3], R: [6, 3], B: [9, 3], D: [3, 6] }; // [col, row] in 3x3 blocks
  const EFFORT = { fast: { timeout: 0, target: 30 }, balanced: { timeout: 200, target: 0 }, deep: { timeout: 1000, target: 0 } };

  const $ = (id) => document.getElementById(id);
  const el = { cube3d: [], net: [] };
  let api = null;
  let state = SOLVED;
  let solution = null; // { moves: [...], phase1: n, start: facelets, idx: n }
  let timer = null;
  let paintColor = 'R';
  let busy = false;

  // ---------------------------------------------------------------- building the DOM
  function buildCube() {
    const cube = $('cube');
    const net = $('net');
    for (let f = 0; f < 6; f++) {
      const face = document.createElement('div');
      face.className = 'face ' + FACES[f];
      const nface = document.createElement('div');
      nface.className = 'nface';
      nface.style.gridColumn = `${NET_POS[FACES[f]][0] + 1} / span 3`;
      nface.style.gridRow = `${NET_POS[FACES[f]][1] + 1} / span 3`;
      for (let k = 0; k < 9; k++) {
        const i = 9 * f + k;
        const s3 = document.createElement('div');
        s3.className = 'sticker';
        face.appendChild(s3);
        el.cube3d[i] = s3;
        const sn = document.createElement('div');
        sn.className = 'sticker' + (k === 4 ? ' center' : '');
        sn.dataset.index = i;
        nface.appendChild(sn);
        el.net[i] = sn;
      }
      cube.appendChild(face);
      net.appendChild(nface);
    }
  }

  function buildControls() {
    const mv = $('moveButtons');
    for (const f of FACES) for (const suf of ['', "'", '2']) {
      const m = f + suf;
      const b = document.createElement('button');
      b.textContent = m;
      b.addEventListener('click', () => manualMoves(m));
      mv.appendChild(b);
    }
    const pal = $('palette');
    for (const c of FACES) {
      const b = document.createElement('button');
      b.dataset.c = c;
      b.title = 'Paint ' + c;
      b.setAttribute('aria-label', 'Paint colour ' + c);
      b.addEventListener('click', () => { paintColor = c; updatePalette(); });
      pal.appendChild(b);
    }
    updatePalette();
  }

  function updatePalette() {
    for (const b of $('palette').children) b.classList.toggle('active', b.dataset.c === paintColor);
  }

  // ---------------------------------------------------------------- rendering
  function render(prev) {
    for (let i = 0; i < 54; i++) {
      const c = state[i];
      el.cube3d[i].dataset.c = c;
      el.net[i].dataset.c = c;
      if (prev && prev[i] !== c) {
        for (const e of [el.cube3d[i], el.net[i]]) {
          e.classList.remove('flash');
          void e.offsetWidth; // restart the animation
          e.classList.add('flash');
        }
      }
    }
  }

  function setMessage(text, kind) {
    const m = $('message');
    m.textContent = text;
    m.className = 'message' + (kind ? ' ' + kind : '');
  }

  function renderSolution() {
    const card = $('solutionCard');
    if (!solution) { card.hidden = true; return; }
    card.hidden = false;
    const n = solution.moves.length;
    $('solutionCount').textContent = n === 0 ? '— already solved' : `— ${n} moves`;
    $('stats').innerHTML = n === 0 ? '' :
      `<span>Phase 1: <b>${solution.phase1}</b> moves</span><span>Phase 2: <b>${n - solution.phase1}</b> moves</span><span>Search time: <b>${solution.ms.toFixed(1)} ms</b></span>`;
    const chips = $('chips');
    chips.innerHTML = '';
    solution.moves.forEach((m, i) => {
      if (i === solution.phase1 && i > 0) {
        const sep = document.createElement('span');
        sep.className = 'chip-sep';
        sep.textContent = '│ phase 2';
        chips.appendChild(sep);
      }
      const c = document.createElement('span');
      c.className = 'chip' + (i >= solution.phase1 ? ' p2' : '') + (i < solution.idx ? ' done' : '') + (i === solution.idx ? ' current' : '');
      c.textContent = m;
      c.addEventListener('click', () => goTo(i));
      chips.appendChild(c);
    });
    const atEnd = solution.idx >= n;
    $('btnNext').disabled = atEnd;
    $('btnEnd').disabled = atEnd;
    $('btnPrev').disabled = solution.idx === 0;
    $('btnStart').disabled = solution.idx === 0;
    $('btnPlay').disabled = n === 0;
  }

  // ---------------------------------------------------------------- talking to the C++ side
  function call(fn) {
    const r = JSON.parse(fn());
    if (!r.ok) { setMessage(r.error, 'error'); return null; }
    return r;
  }

  function applyRaw(from, moves) {
    return call(() => api.apply(from, moves));
  }

  function setState(next, quiet) {
    const prev = state;
    state = next;
    render(quiet ? null : prev);
  }

  // user-initiated changes invalidate any displayed solution
  function manualMoves(moves) {
    if (!api) return;
    stopPlay();
    const r = applyRaw(state, moves);
    if (!r) return;
    solution = null;
    setMessage('', '');
    setState(r.facelets);
    renderSolution();
  }

  // ---------------------------------------------------------------- solve + playback
  function doSolve() {
    if (!api || busy) return;
    stopPlay();
    busy = true;
    $('btnSolve').disabled = true;
    setMessage('Solving…', '');
    const effort = EFFORT[$('effort').value];
    setTimeout(() => {   // let the browser paint "Solving…" first; the C++ search blocks this thread briefly
      const start = state;
      const r = call(() => api.solve(start, effort.timeout, effort.target));
      busy = false;
      $('btnSolve').disabled = false;
      if (!r) { solution = null; renderSolution(); return; }
      const moves = r.moves ? r.moves.split(' ') : [];
      solution = { moves, phase1: r.phase1, ms: r.ms, start, idx: 0 };
      setMessage(moves.length ? `Solved in ${moves.length} moves. Press Play, or step with ← →.` : 'This cube is already solved.', 'ok');
      renderSolution();
    }, 30);
  }

  function invert(m) { return m.endsWith("'") ? m[0] : m.endsWith('2') ? m : m + "'"; }

  function step(dir) {
    if (!solution) return false;
    const n = solution.moves.length;
    if (dir > 0 && solution.idx < n) {
      const r = applyRaw(state, solution.moves[solution.idx]);
      if (!r) return false;
      solution.idx++;
      setState(r.facelets);
    } else if (dir < 0 && solution.idx > 0) {
      const r = applyRaw(state, invert(solution.moves[solution.idx - 1]));
      if (!r) return false;
      solution.idx--;
      setState(r.facelets);
    } else return false;
    renderSolution();
    return true;
  }

  function goTo(target) {
    if (!solution) return;
    stopPlay();
    const r = applyRaw(solution.start, solution.moves.slice(0, target).join(' '));
    if (!r) return;
    solution.idx = target;
    setState(r.facelets, true);
    renderSolution();
  }

  function stopPlay() {
    if (timer) { clearInterval(timer); timer = null; }
    $('btnPlay').textContent = '▶ Play';
  }

  function togglePlay() {
    if (!solution) return;
    if (timer) { stopPlay(); return; }
    if (solution.idx >= solution.moves.length) goTo(0);
    $('btnPlay').textContent = '⏸ Pause';
    timer = setInterval(() => { if (!step(1)) stopPlay(); }, 450);
  }

  // ---------------------------------------------------------------- events
  function wire() {
    $('btnSolve').addEventListener('click', doSolve);
    $('btnRandom').addEventListener('click', () => {
      if (!api) return;
      stopPlay();
      const r = call(() => api.random());
      if (!r) return;
      solution = null;
      setMessage('', '');
      setState(r.facelets);
      renderSolution();
    });
    $('btnReset').addEventListener('click', () => {
      stopPlay(); solution = null; setMessage('', '');
      setState(SOLVED); renderSolution();
    });
    const apply = () => {
      const t = $('scrambleInput').value.trim();
      if (t) { manualMoves(t); }
    };
    $('btnApply').addEventListener('click', apply);
    $('scrambleInput').addEventListener('keydown', (e) => { if (e.key === 'Enter') apply(); });

    $('btnNext').addEventListener('click', () => { stopPlay(); step(1); });
    $('btnPrev').addEventListener('click', () => { stopPlay(); step(-1); });
    $('btnStart').addEventListener('click', () => goTo(0));
    $('btnEnd').addEventListener('click', () => goTo(solution.moves.length));
    $('btnPlay').addEventListener('click', togglePlay);
    $('btnCopy').addEventListener('click', async () => {
      if (!solution) return;
      try { await navigator.clipboard.writeText(solution.moves.join(' ')); setMessage('Solution copied to the clipboard.', 'ok'); }
      catch { setMessage(solution.moves.join(' '), ''); }
    });

    // painting stickers on the net
    const details = document.querySelector('details.paint');
    details.addEventListener('toggle', () => $('net').classList.toggle('painting', details.open));
    $('net').addEventListener('click', (e) => {
      if (!details.open) return;
      const t = e.target.closest('.sticker');
      if (!t || t.classList.contains('center')) return;
      stopPlay(); solution = null; renderSolution(); setMessage('', '');
      const i = Number(t.dataset.index);
      state = state.slice(0, i) + paintColor + state.slice(i + 1);
      render(null);
    });

    // keyboard: face turns and playback
    document.addEventListener('keydown', (e) => {
      if (e.target.matches('input, select, textarea') || e.ctrlKey || e.metaKey || e.altKey) return;
      const k = e.key.toUpperCase();
      if (e.key === 'ArrowRight') { stopPlay(); step(1); e.preventDefault(); }
      else if (e.key === 'ArrowLeft') { stopPlay(); step(-1); e.preventDefault(); }
      else if (FACES.includes(k) && k.length === 1) manualMoves(k + (e.shiftKey ? "'" : ''));
    });

    // drag to rotate the 3D cube
    const scene = $('scene'), cube = $('cube');
    let rx = -28, ry = -38, drag = null;
    const apply3d = () => { cube.style.setProperty('--rx', rx + 'deg'); cube.style.setProperty('--ry', ry + 'deg'); };
    scene.addEventListener('pointerdown', (e) => { drag = { x: e.clientX, y: e.clientY }; scene.setPointerCapture(e.pointerId); });
    scene.addEventListener('pointermove', (e) => {
      if (!drag) return;
      ry += (e.clientX - drag.x) * 0.6;
      rx = Math.max(-90, Math.min(90, rx - (e.clientY - drag.y) * 0.6));
      drag = { x: e.clientX, y: e.clientY };
      apply3d();
    });
    const end = () => { drag = null; };
    scene.addEventListener('pointerup', end);
    scene.addEventListener('pointercancel', end);
    apply3d();
  }

  // ---------------------------------------------------------------- boot
  buildCube();
  buildControls();
  wire();
  render(null);

  if (typeof createRubik !== 'function') {
    setMessage('The solver module (rubik.js / rubik.wasm) failed to load. See the README for how to build it.', 'error');
    return;
  }
  createRubik().then((M) => {
    const solve = M.cwrap('rubik_solve', 'string', ['string', 'number', 'number']);
    const apply = M.cwrap('rubik_apply', 'string', ['string', 'string']);
    const random = M.cwrap('rubik_random', 'string', []);
    const init = M.cwrap('rubik_init', 'number', []);
    setMessage('Building pruning tables…', '');
    setTimeout(() => {
      const t0 = performance.now();
      init();
      const ms = Math.round(performance.now() - t0);
      api = { solve, apply, random };
      $('btnSolve').disabled = false;
      setMessage(`Solver ready (lookup tables built in ${ms} ms). Scramble the cube and press Solve.`, 'ok');
    }, 30);
  }).catch((err) => setMessage('Could not start the solver: ' + err, 'error'));
})();
