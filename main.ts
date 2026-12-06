// Axis-First Six-View WASM Two-Phase Rubik Solver (largest node budget)
// Rubik's Cube solver for make.fun rubiks-cube-solver-01-run-20261206,
// entry for @syukuran.
//
// Approach: Kociemba two-phase search (phase 1 to the <U,D,R2,L2,F2,B2>
// subgroup, phase 2 inside it) implemented in C (solver.c) and compiled
// to WebAssembly (solver.wasm, shipped in this repository; main.ts only
// loads it with Node built-ins). The same cube is searched in six views:
// the three choices of phase-1 axis (which opposite pair keeps quarter
// turns) times the cube and its inverse, because the shortest two-phase
// decomposition differs a lot between views. Attempts run at a target
// total length with a fixed node budget (never the wall clock, so two
// runs are byte-identical): first a feasible length, then repeatedly
// best-1 with deeper phase-1 limits and heuristic slack pruning.
// This is the strongest of the three entries: identity views first, the
// largest node budget, and an extra deep slack-pruned combo at the end
// of the ladder.
// Anchor: drand quicknet round 34571236 (see .makefun/freshness.json),
// quoted before the first write of this entry.
// MIT licensed, see LICENSE.
import { mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

const INPUT_DIR = process.env.MAKEFUN_INPUT_DIR ?? '/input';
const OUTPUT_DIR = process.env.MAKEFUN_OUTPUT_DIR ?? '/output';
const FACES = 'URFDLB';
const TOTAL_BUDGET = 110000000;
const PER_CUBE_BUDGET = 13000000;
const SEED_BASE = 303;
const VARIANT_ORDER = [0,1,2,3,4,5];
const COMBOS = [[12,99,800000],[13,3,1500000],[14,2,3000000],[13,99,3000000],[14,3,4500000],[12,99,3500000],[14,2,5000000]];

// --- cubie model (corners URF UFL ULB UBR DFR DLF DBL DRB,
//     edges UR UF UL UB DR DF DL DB FR FL BL BR) ---
const CORNER_FACELET = [[8,9,20],[6,18,38],[0,36,47],[2,45,11],[29,26,15],[27,44,24],[33,53,42],[35,17,51]];
const EDGE_FACELET = [[5,10],[7,19],[3,37],[1,46],[32,16],[28,25],[30,43],[34,52],[23,12],[21,41],[50,39],[48,14]];
const CORNER_COLOR = ['URF','UFL','ULB','UBR','DFR','DLF','DBL','DRB'];
const EDGE_COLOR = ['UR','UF','UL','UB','DR','DF','DL','DB','FR','FL','BL','BR'];
function fromFacelets(s) {
  const c = { cp: [], co: [], ep: [], eo: [] };
  for (let i = 0; i < 8; i++) {
    let ori = 0;
    while (ori < 3 && s[CORNER_FACELET[i][ori]] !== 'U' && s[CORNER_FACELET[i][ori]] !== 'D') ori++;
    const a = s[CORNER_FACELET[i][ori]], b = s[CORNER_FACELET[i][(ori+1)%3]], d = s[CORNER_FACELET[i][(ori+2)%3]];
    c.cp[i] = CORNER_COLOR.findIndex(cc => cc[0] === a && cc[1] === b && cc[2] === d);
    c.co[i] = ori;
  }
  for (let i = 0; i < 12; i++) {
    const a = s[EDGE_FACELET[i][0]], b = s[EDGE_FACELET[i][1]];
    let j = EDGE_COLOR.findIndex(ec => ec[0] === a && ec[1] === b);
    if (j >= 0) { c.ep[i] = j; c.eo[i] = 0; }
    else { c.ep[i] = EDGE_COLOR.findIndex(ec => ec[0] === b && ec[1] === a); c.eo[i] = 1; }
  }
  return c;
}
const BASIC = [
  {cp:[3,0,1,2,4,5,6,7],co:[0,0,0,0,0,0,0,0],ep:[3,0,1,2,4,5,6,7,8,9,10,11],eo:[0,0,0,0,0,0,0,0,0,0,0,0]},
  {cp:[4,1,2,0,7,5,6,3],co:[2,0,0,1,1,0,0,2],ep:[8,1,2,3,11,5,6,7,4,9,10,0],eo:[0,0,0,0,0,0,0,0,0,0,0,0]},
  {cp:[1,5,2,3,0,4,6,7],co:[1,2,0,0,2,1,0,0],ep:[0,9,2,3,4,8,6,7,1,5,10,11],eo:[0,1,0,0,0,1,0,0,1,1,0,0]},
  {cp:[0,1,2,3,5,6,7,4],co:[0,0,0,0,0,0,0,0],ep:[0,1,2,3,5,6,7,4,8,9,10,11],eo:[0,0,0,0,0,0,0,0,0,0,0,0]},
  {cp:[0,2,6,3,4,1,5,7],co:[0,1,2,0,0,2,1,0],ep:[0,1,10,3,4,5,9,7,8,2,6,11],eo:[0,0,0,0,0,0,0,0,0,0,0,0]},
  {cp:[0,1,3,7,4,5,2,6],co:[0,0,1,2,0,0,2,1],ep:[0,1,2,11,4,5,6,10,8,9,3,7],eo:[0,0,0,1,0,0,0,1,0,0,1,1]},
];
function applyMove(c, m) {
  const b = BASIC[(m/3)|0];
  for (let k = 0; k <= m % 3; k++) {
    const cp = [], co = [], ep = [], eo = [];
    for (let i = 0; i < 8; i++) { cp[i] = c.cp[b.cp[i]]; co[i] = (c.co[b.cp[i]] + b.co[i]) % 3; }
    for (let i = 0; i < 12; i++) { ep[i] = c.ep[b.ep[i]]; eo[i] = (c.eo[b.ep[i]] + b.eo[i]) % 2; }
    c.cp = cp; c.co = co; c.ep = ep; c.eo = eo;
  }
  return c;
}
function isSolved(c) {
  for (let i = 0; i < 8; i++) if (c.cp[i] !== i || c.co[i] !== 0) return false;
  for (let i = 0; i < 12; i++) if (c.ep[i] !== i || c.eo[i] !== 0) return false;
  return true;
}
function clone(c) { return { cp: c.cp.slice(), co: c.co.slice(), ep: c.ep.slice(), eo: c.eo.slice() }; }
function toFacelets(c) {
  const out = new Array(54);
  for (let i = 0; i < 6; i++) out[9*i+4] = FACES[i];
  for (let i = 0; i < 8; i++) for (let n = 0; n < 3; n++) out[CORNER_FACELET[i][(n+c.co[i])%3]] = CORNER_COLOR[c.cp[i]][n];
  for (let i = 0; i < 12; i++) for (let n = 0; n < 2; n++) out[EDGE_FACELET[i][(n+c.eo[i])%2]] = EDGE_COLOR[c.ep[i]][n];
  return out.join('');
}
// --- six views: rotations bringing the R or F axis to U, plus inverse ---
const NORM = {U:[0,1,0],R:[1,0,0],F:[0,0,1],D:[0,-1,0],L:[-1,0,0],B:[0,0,-1]};
function faceletPos(face, i) {
  const r = (i/3)|0, col = i % 3, a = col - 1, b = 1 - r;
  if (face === 'U') return [a,1,r-1];
  if (face === 'D') return [a,-1,1-r];
  if (face === 'R') return [1,b,1-col];
  if (face === 'L') return [-1,b,col-1];
  if (face === 'F') return [a,b,1];
  return [1-col,b,-1];
}
const IDX = new Map();
for (const f of FACES) for (let i = 0; i < 9; i++)
  IDX.set(faceletPos(f,i).join(',') + '|' + NORM[f].join(','), 9*FACES.indexOf(f)+i);
const rotVec = (v,R) => [R[0][0]*v[0]+R[0][1]*v[1]+R[0][2]*v[2],
                         R[1][0]*v[0]+R[1][1]*v[1]+R[1][2]*v[2],
                         R[2][0]*v[0]+R[2][1]*v[1]+R[2][2]*v[2]];
const faceOfVec = v => [...FACES].find(f => NORM[f].join() === v.join());
const ROTS = [[[1,0,0],[0,1,0],[0,0,1]], [[0,-1,0],[1,0,0],[0,0,1]], [[1,0,0],[0,0,1],[0,-1,0]]];
function transform(s, R) {
  const out = new Array(54);
  for (const f of FACES) for (let i = 0; i < 9; i++) {
    const p = rotVec(faceletPos(f,i), R), n = rotVec(NORM[f], R);
    out[IDX.get(p.join(',') + '|' + n.join(','))] = faceOfVec(rotVec(NORM[s[9*FACES.indexOf(f)+i]], R));
  }
  return out.join('');
}
function inverseCubie(c) {
  const inv = { cp: [], co: [], ep: [], eo: [] };
  for (let i = 0; i < 8; i++) { inv.cp[c.cp[i]] = i; inv.co[c.cp[i]] = (3 - c.co[i]) % 3; }
  for (let i = 0; i < 12; i++) { inv.ep[c.ep[i]] = i; inv.eo[c.ep[i]] = c.eo[i]; }
  return inv;
}
function mapBack(mv, R, inv) {
  if (inv) mv = mv.slice().reverse().map(m => { const f = (m/3)|0, p = m % 3; return f*3 + (p === 1 ? 1 : 2 - p); });
  return mv.map(m => {
    const fp = FACES[(m/3)|0];
    const f = [...FACES].find(x => faceOfVec(rotVec(NORM[x], R)) === fp);
    return FACES.indexOf(f)*3 + (m % 3);
  });
}
function simplify(mv) {
  const out = [];
  for (const m of mv) {
    const f = (m/3)|0, p = (m % 3) + 1;
    if (out.length && ((out[out.length-1]/3)|0) === f) {
      const q = (out[out.length-1] % 3) + 1 + p;
      out.pop();
      if (q % 4 !== 0) out.push(f*3 + (q % 4) - 1);
    } else out.push(m);
  }
  return out;
}
// --- WebAssembly search core ---
const wasmPath = fileURLToPath(new URL('./solver.wasm', import.meta.url));
const { instance } = await WebAssembly.instantiate(readFileSync(wasmPath), {});
const ex = instance.exports;
ex.init_tables();
function attempt(cube, L, d1, cap, seed, slack) {
  const mem = new Uint8Array(ex.memory.buffer);
  mem.set(cube.cp, ex.inbuf.value); mem.set(cube.co, ex.inbuf.value + 8);
  mem.set(cube.ep, ex.inbuf.value + 16); mem.set(cube.eo, ex.inbuf.value + 28);
  const ok = ex.attempt(L, d1, cap, seed, slack);
  const out = new Int32Array(ex.memory.buffer, ex.outbuf.value, 64);
  return { ok: !!ok, len: out[0], nodes: out[1], spent: out[4],
           sol: ok ? [...out.slice(5, 5 + out[0])] : null };
}
let totalUsed = 0;
function solveCube(facelets, cubesLeft) {
  const cube = fromFacelets(facelets);
  if (isSolved(cube)) return [];
  const variants = [];
  for (const R of ROTS) for (const inv of [false, true]) {
    const rotated = fromFacelets(transform(facelets, R));
    variants.push({ R, inv, cube: inv ? inverseCubie(rotated) : rotated });
  }
  let best = 99, bestSol = null, used = 0;
  const budget = Math.max(6000000, Math.min(PER_CUBE_BUDGET, TOTAL_BUDGET - totalUsed - 7000000 * (cubesLeft - 1)));
  const exhausted = new Set();
  const tryRound = (L, d1, cap, slack, seedBase) => {
    if (L >= best || used >= budget) return;
    for (const vi of VARIANT_ORDER) {
      if (used >= budget || L >= best) return;
      const key = vi + '|' + L + '|' + d1 + '|' + slack;
      if (exhausted.has(key)) continue;
      const v = variants[vi];
      const r = attempt(v.cube, L, d1, Math.min(cap, budget - used), SEED_BASE + seedBase + vi, slack);
      used += r.nodes;
      if (!r.ok && !r.spent) exhausted.add(key);
      if (r.ok) {
        const mv = simplify(mapBack(r.sol, v.R, v.inv));
        const chk = clone(cube);
        for (const m of mv) applyMove(chk, m);
        if (isSolved(chk) && mv.length < best) { best = mv.length; bestSol = mv; }
      }
    }
  };
  tryRound(21, 12, 400000, 99, 0);
  tryRound(20, 12, 600000, 99, 0);
  if (best === 99) tryRound(22, 12, 1500000, 99, 0);
  if (best === 99) tryRound(24, 12, 3000000, 99, 0);
  for (const [d1, slack, cap] of COMBOS) {
    if (best <= 16 || used >= budget) break;
    tryRound(best - 1, d1, cap, slack, cap % 97);
  }
  totalUsed += used;
  return bestSol ?? [];
}
const ids = readdirSync(INPUT_DIR).sort();
for (let idx = 0; idx < ids.length; idx++) { const id = ids[idx];
  const facelets = readFileSync(join(INPUT_DIR, id, 'cube.txt'), 'utf8').trim();
  const sol = solveCube(facelets, ids.length - idx);
  mkdirSync(join(OUTPUT_DIR, id), { recursive: true });
  writeFileSync(join(OUTPUT_DIR, id, 'solution.txt'),
    sol.map(m => FACES[(m/3)|0] + ['', '2', "'"][m % 3]).join(' ') + '\n');
}
