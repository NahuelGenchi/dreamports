// The Dreamports in C of the PlayStation Portable kit tests' programs (psp-kit/, psp-ge/, psp-sync/, psp-mutex/ and
// psp-vfpu/), each with its made-up program's numbers, lists and instructions where the @ signs are: test:psp-kit
// proves each against PPSSPP, and test:c-kit-computer holds each, built for a computer, to the same C as WebAssembly
// (c-kit/both-ways.mjs). Each takes the program its made-up module made, and `changes`, each [what's there,
// what goes there instead]: made where it first is in the first program's Dreamport, and everywhere it is in the
// others', as a colour is in each of a rectangle's two corners.

import { readFileSync } from 'node:fs';
import { CONSOLES } from '../../kit/consoles.js';
import * as KIT from './made-up-psp.mjs';
import * as GE from './made-up-psp-ge.mjs';
import * as SYNC from './made-up-psp-sync.mjs';
import * as MUTEX from './made-up-psp-mutex.mjs';
import * as VFPU from './made-up-psp-vfpu.mjs';

/** A word, and a list of words, as C has them in a Dreamport. */
export const word = value => `0x${(value >>> 0).toString(16).toUpperCase()}u`;
export const hexWords = words => [...words].map(word).join(', ');

// each of a program's counts of cycles, as C_<name>
const cycles = program => Object.fromEntries(Object.entries(program.CYCLES).map(([name, count]) => [`C_${name}`, count]));
// the bars' edges, as BAR<n>
const bars = (program, count) => Object.fromEntries(Array.from({ length: count }, (_, index) => [`BAR${index}`, program.barEdge(index)]));

// the Dreamport in `folder`, with `numbers` and the lists in `words` where the @ signs are, and `changes`
function filled(folder, numbers, words, changes, everywhere = true) {
  let code = readFileSync(new URL(`./${folder}/main.c`, import.meta.url), 'utf8').replace(/@([A-Z_0-9]+)@/g, (_, key) => {
    if (words[key]) return hexWords(words[key]);
    if (typeof numbers[key] !== 'number') throw new Error(`The program has no ${key}.`);
    return `0x${numbers[key].toString(16).toUpperCase()}`;
  });
  for (const [from, to] of changes) {
    if (!code.includes(from)) throw new Error(`The Dreamport has no "${from}" for the test to change.`);
    code = everywhere ? code.split(from).join(to) : code.replace(from, to);
  }
  return code;
}

/** The first program's (madeUpPsp): a square, a sound thread and the time. */
export const kitDreamport = (program, changes = []) => filled('psp-kit', { ...KIT, WAVE_AT: program.at.wave, PAD_AT: program.at.pad, ...cycles(KIT) }, {}, changes, false);

/** The graphics chip's (madeUpPspGe). */
export function geDreamport(program, changes = []) {
  const [left, right] = GE.squareEdges();
  const numbers = {
    ...GE, MAIN_AT: program.at['main list'], MAIN_END: program.at['main end'], BARS_AT: program.at['bars list'], TINY_AT: program.at['tiny list'],
    SQUARE_LEFT: left, SQUARE_RIGHT: right, ...bars(GE, 4), ...cycles(GE),
  };
  return filled('psp-ge', numbers, { MAIN_WORDS: GE.mainList().words, BARS_WORDS: GE.barsList().words, TINY_WORDS: GE.tinyList().words }, changes);
}

/** The semaphores' and event flags' (madeUpPspSync). */
export function syncDreamport(program, changes = []) {
  const numbers = {
    ...SYNC, BARS_AT: program.at['bars list'], IDS_AT: program.at.ids, FRAME_AT: program.at['frame number'], TIMEOUTS_AT: program.at.timeouts, OUT_AT: program.at.out, RESULT_AT: program.at['worker result'],
    ...bars(SYNC, SYNC.BARS), ...cycles(SYNC),
  };
  return filled('psp-sync', numbers, { BARS_WORDS: SYNC.barsList().words }, changes);
}

/** The mutexes' (madeUpPspMutex). */
export function mutexDreamport(program, changes = []) {
  const numbers = {
    ...MUTEX, BARS_AT: program.at['bars list'], IDS_AT: program.at.ids, FRAME_AT: program.at['frame number'], TIMEOUTS_AT: program.at.timeouts, RESULTS_AT: program.at.results, AREA_AT: program.at['lw area'],
    ...bars(MUTEX, MUTEX.BARS), ...cycles(MUTEX),
  };
  return filled('psp-mutex', numbers, { BARS_WORDS: MUTEX.barsList().words }, changes);
}

/** The vector unit's (madeUpPspVfpu). */
export function vfpuDreamport(program, changes = []) {
  const numbers = {
    ...VFPU, BARS_AT: program.at['bars list'], INPUTS_AT: program.at.inputs, RESULTS_AT: program.at.results, FIRST_EDGE: VFPU.firstEdge(),
    VZERO_C700: VFPU.vzero('q', 7 << 2), ...cycles(VFPU),
  };
  return filled('psp-vfpu', numbers, { BARS_WORDS: VFPU.barsList().words, SUMS_WORDS: VFPU.SUMS, OTHER_WORDS: VFPU.OTHER }, changes);
}

/** The recording the first program is proven with: each of the console's buttons, and each way of its stick, held for
 *  five frames in turn. */
export function padRecording(frames) {
  const held = [[0, []]];
  CONSOLES.psp.buttons.forEach((button, index) => held.push([20 + index * 10, [button]], [25 + index * 10, []]));
  return { about: 'Each button and each way of the stick, in turn.', frames, held };
}
