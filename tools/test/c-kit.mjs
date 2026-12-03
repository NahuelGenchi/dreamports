// npm run test:c-kit: tries the Game Boy Advance kit in C (kit/gba/c/) against the JavaScript kit it was written from,
// and the base every console's kit in C shares (kit/c/) on a console with no kit of its own.
// It draws hundreds of made-up scenes, every mode, layer, window, colour effect and kind of sprite, with H-blanks that
// change registers and colours between lines, with the C as WebAssembly and built for this computer, and with
// kit/gba/video.js, and a line at a time as a game on the console's clock draws it, and fails on any pixel that
// differs. Then it builds a new game's starting point in C and runs it
// with a made-up cartridge (made-up-game.mjs), built for this computer and in a real browser, where the proof tools
// play it a frame at a time as they play the JavaScript starting point, and fails on any frame whose picture or video
// hardware differs. It checks that a game in C reads a recording's start point, the words of the page's address, as
// the page's URLSearchParams and Number read them. It needs nothing from any game and no account, so it runs on any
// pull request. Last it builds a game for the made-up console (made-up-game.c) and the starting point there, and on the
// NES kit in C the made-up NES program's Dreamport (made-up-nes.c) and the NES's starting point, for this computer and as
// WebAssembly, and fails on any frame or sound sample that differs between the two.

import { execFileSync, spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { LOCAL, gameFolder } from '../lib/paths.mjs';
import { serveRepository } from '../lib/server.mjs';
import { openChrome, until } from '../lib/chrome.mjs';
import { openDreamport } from '../lib/dreamport.mjs';
import { startingFiles } from '../lib/new-game.mjs';
import { createVideo, color555 } from '../../kit/gba/video.js';
import { C_BASE, buildGame, buildNative, buildWasm, cKit } from '../lib/c.mjs';
import { CONSOLES } from '../../kit/consoles.js';
import { madeUpGame } from './made-up-game.mjs';
import { PALETTE_AT, RAM, START as NES_START, TIMER, madeUpNes } from './made-up-nes.mjs';
import { madeUpGb, numbersFor } from './made-up-gb.mjs';
import { madeUpSongs, playBoth, randomCall, randomTimedCall, SONIC_ADVANCE_TIMING } from './c-kit/songs.mjs';
import { copyOf } from '../lib/copies.mjs';
import { Rom } from '../../kit/gba/rom/rom.js';

const SCENES = Number(process.env.SCENES || 400);
const SEED = Number(process.env.SEED || 0x5EED);
const W = 240, H = 160, IO_BYTES = 0x58;
const HERE = fileURLToPath(new URL('./c-kit/', import.meta.url));
// the Game Boy Advance's kit in C, on the base every console's shares
const GBA = cKit('gba'), C_KIT = GBA.folders[1], KIT_SOURCES = GBA.sources;
const exe = name => join(work, process.platform === 'win32' ? `${name}.exe` : name);
const work = join(LOCAL, 'tmp', 'c-kit');
rmSync(work, { recursive: true, force: true });
mkdirSync(work, { recursive: true });

const failures = [];
const check = (ok, what) => {
  console.log(`  ${ok ? 'ok' : 'FAILED'}: ${what}`);
  if (!ok) failures.push(what);
};

// the same made-up scenes every run, from a seed
function random(seed) {
  let s = seed >>> 0;
  const next = () => {
    s = (s + 0x6D2B79F5) >>> 0;
    let t = s;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
  const int = n => Math.floor(next() * n);
  return { next, int, chance: p => next() < p, pick: list => list[int(list.length)] };
}

// a scene as video.c's test reads it (c-kit/scene.c), and as video.js is given it
function makeScene(r, n) {
  const io = new Uint16Array(IO_BYTES >> 1), pal = new Uint16Array(512), oam = new Uint16Array(512), vram = new Uint8Array(0x18000);
  const reg = (at, value) => { io[at >> 1] = value & 0xFFFF; };
  const any = () => r.int(0x10000);
  const mode = r.pick([0, 0, 0, 1, 1, 2, 2, 4, 3, 5]);
  // the layers on, the sprites mostly on, the windows now and then, and now and then a forced blank
  let dispcnt = mode | (r.int(16) << 8) | (r.chance(0.85) ? 0x1000 : 0) | (r.chance(0.5) ? 0x40 : 0) | (r.chance(0.2) ? 0x20 : 0)
    | (r.chance(0.5) ? 0x10 : 0) | (r.chance(0.3) ? 0x2000 : 0) | (r.chance(0.3) ? 0x4000 : 0) | (r.chance(0.05) ? 0x8000 : 0);
  if (r.chance(0.02)) dispcnt |= 0x80;
  reg(0x00, dispcnt);
  for (let b = 0; b < 4; b++) reg(0x08 + b * 2, any());
  for (let k = 0x10; k < 0x20; k += 2) reg(k, r.chance(0.3) ? r.int(16) : any());
  for (const base of [0x20, 0x30]) {
    // rotations near none, or anything
    const near = r.chance(0.6);
    const p = () => near ? (r.int(64) - 32) & 0xFFFF : any();
    reg(base, near ? 256 + r.int(128) - 64 : any()); reg(base + 2, p()); reg(base + 4, p()); reg(base + 6, near ? 256 + r.int(128) - 64 : any());
    // reference points mostly near the screen, where a picture shows, else anywhere
    for (const k of [8, 12]) {
      const point = r.chance(0.7) ? (r.int(384) - 64) * 256 + r.int(256) : r.int(0x10000000);
      reg(base + k, point & 0xFFFF); reg(base + k + 2, (point >>> 16) & 0xFFFF);
    }
  }
  for (let k = 0x40; k < 0x48; k += 2) reg(k, r.chance(0.7) ? (r.int(256) << 8) | r.int(256) : any());
  reg(0x48, any()); reg(0x4A, any()); reg(0x4C, any());
  reg(0x50, any()); reg(0x52, r.chance(0.1) ? 0x0010 : r.chance(0.7) ? (r.int(17) << 8) | r.int(17) : any()); reg(0x54, r.int(32));
  for (let i = 0; i < 512; i++) pal[i] = any() & 0x7FFF | (r.chance(0.1) ? 0x8000 : 0);
  // sprites mostly where they show, some of them rotated, with rotations near none or anything
  for (let i = 0; i < 128; i++) {
    const y = r.chance(0.8) ? r.int(176) : r.int(256), x = r.chance(0.8) ? (r.int(300) - 40) & 0x1FF : r.int(512);
    const affine = r.chance(0.3), double = affine && r.chance(0.4), hidden = !affine && r.chance(0.1);
    const a = y | (affine ? 0x100 : 0) | (double || hidden ? 0x200 : 0) | (r.pick([0, 0, 0, 1, 1, 2, 3]) << 10) | (r.chance(0.1) ? 0x1000 : 0)
      | (r.chance(0.3) ? 0x2000 : 0) | (r.int(4) << 14);
    const b = x | (affine ? r.int(32) << 9 : (r.int(4) << 12)) | (r.int(4) << 14);
    oam[i * 4] = a; oam[i * 4 + 1] = b; oam[i * 4 + 2] = any();
    oam[i * 4 + 3] = r.chance(0.6) ? (256 + r.int(256) - 128) & 0xFFFF : any();
  }
  // VRAM with clear pixels among the rest, as a scene's tiles have them
  const clear = r.next() * 0.6;
  for (let i = 0; i < vram.length; i++) vram[i] = r.chance(clear) ? 0 : r.int(256);
  // the H-blanks' writes: scrolls, rotations, windows, effects and colours, on lines anywhere
  const writes = [];
  const count = r.chance(0.3) ? 0 : r.int(60);
  for (let i = 0; i < count; i++) {
    const line = r.int(H);
    if (r.chance(0.2)) writes.push({ line, colour: true, at: r.int(512), value: any() & 0x7FFF });
    else writes.push({ line, colour: false, at: r.pick([0x00, 0x08, 0x0A, 0x0C, 0x0E, 0x10, 0x12, 0x14, 0x16, 0x18, 0x1A, 0x1C, 0x1E, 0x20, 0x22, 0x24, 0x26, 0x28, 0x2A, 0x2C, 0x2E, 0x30, 0x36, 0x38, 0x3A, 0x40, 0x42, 0x44, 0x46, 0x48, 0x4A, 0x50, 0x52, 0x54]), value: any() });
  }
  const underlay = r.chance(0.1) ? Uint32Array.from({ length: W * H }, () => r.int(0x1000000) | 0xFF000000) : null;
  return { n, io, pal, oam, vram, writes, underlay };
}

function sceneBytes(s) {
  const head = IO_BYTES + 1024 + 1024 + 0x18000, writes = 4 + s.writes.length * 6;
  const padded = (head + writes + 3) & ~3, size = padded + 4 + (s.underlay ? W * H * 4 : 0);
  const out = Buffer.alloc(size);
  Buffer.from(s.io.buffer).copy(out, 0);
  Buffer.from(s.pal.buffer).copy(out, IO_BYTES);
  Buffer.from(s.oam.buffer).copy(out, IO_BYTES + 1024);
  Buffer.from(s.vram.buffer).copy(out, IO_BYTES + 2048);
  out.writeUInt32LE(s.writes.length, head);
  s.writes.forEach((w, i) => {
    const at = head + 4 + i * 6;
    out[at] = w.line; out[at + 1] = w.colour ? 1 : 0; out.writeUInt16LE(w.at, at + 2); out.writeUInt16LE(w.value, at + 4);
  });
  out[padded] = s.underlay ? 1 : 0;
  if (s.underlay) Buffer.from(s.underlay.buffer).copy(out, padded + 4);
  return out;
}

// what video.js draws of a scene
function drawJs(s) {
  const video = createVideo();
  for (let at = 0; at < IO_BYTES; at += 2) video.write(at, s.io[at >> 1]);
  video.pal.set(s.pal); video.oam.set(s.oam); video.vram.set(s.vram);
  video.underlay = s.underlay;
  const out = new Uint32Array(W * H);
  video.drawFrame(out, y => {
    let colours = false;
    for (const w of s.writes) {
      if (w.line !== y) continue;
      if (w.colour) { video.pal[w.at] = w.value; colours = true; } else video.write(w.at, w.value);
    }
    if (colours) video.updateColors();
  });
  return out;
}

// the first scene each way of drawing it differs on, and where
function compare(what, frames, expected) {
  for (let n = 0; n < expected.length; n++) {
    const ours = frames(n), theirs = expected[n];
    let differ = 0, first = -1;
    for (let i = 0; i < W * H; i++) if (ours[i] !== theirs[i]) { differ++; if (first < 0) first = i; }
    if (differ) {
      check(false, `${what}: scene ${n} differs at ${differ} pixel${differ > 1 ? 's' : ''}, first at x ${first % W}, y ${Math.floor(first / W)} (0x${(ours[first] >>> 0).toString(16)} for 0x${(theirs[first] >>> 0).toString(16)}); SEED=${SEED} SCENES=${n + 1} draws it`);
      return;
    }
  }
  check(true, `${what}: all ${expected.length} scenes drawn exactly as video.js draws them`);
}

console.log('The C kit\'s drawing');
const r = random(SEED);
const scenes = Array.from({ length: SCENES }, (_, n) => makeScene(r, n));
const expected = scenes.map(drawJs);
const file = join(work, 'scenes.bin');
writeFileSync(file, Buffer.concat(scenes.map(sceneBytes)));

// built for this computer
const native = buildNative([join(HERE, 'scene.c'), join(C_KIT, 'video.c')], exe('scene'), GBA);
execFileSync(native, [file, join(work, 'native.out')]);
const nativeFrames = readFileSync(join(work, 'native.out'));
compare('built for this computer', n => new Uint32Array(nativeFrames.buffer, nativeFrames.byteOffset + n * W * H * 4, W * H), expected);

// as WebAssembly
const wasm = await buildWasm([join(HERE, 'scene.c'), join(C_KIT, 'video.c'), join(C_BASE, 'libc.c')], join(work, 'scene.wasm'), GBA);
const { instance } = await WebAssembly.instantiate(readFileSync(wasm), {});
const memory = instance.exports.memory;
const input = instance.exports.input();
const bytes = scenes.map(sceneBytes);
const wasmFrames = bytes.map(b => {
  new Uint8Array(memory.buffer, input, b.length).set(b);
  return new Uint32Array(memory.buffer, instance.exports.draw(), W * H).slice();
});
compare('as WebAssembly', n => wasmFrames[n], expected);
// a line at a time, as a game on the console's clock draws each when its time reaches it, each line's writes made by
// the game after it: the same picture
const lineFrames = bytes.map(b => {
  new Uint8Array(memory.buffer, input, b.length).set(b);
  return new Uint32Array(memory.buffer, instance.exports.drawLines(), W * H).slice();
});
compare('a line at a time, as WebAssembly', n => lineFrames[n], expected);

// the sound: the C engine and the JavaScript one play the same songs with the same calls, a frame at a time, and every
// sample of the console's mix has to be the same. Made-up songs on every pull request, and with a copy of a game here
// whose sound the kit plays, every one of its songs, its copy read where it is and nothing from it kept
console.log('\nThe C kit\'s sound');
const soundModule = new WebAssembly.Module(readFileSync(await buildWasm([join(HERE, 'sound.c'), ...KIT_SOURCES], join(work, 'sound.wasm'), GBA)));
const withCopy = bytes => {
  const nothing = () => {};
  const { exports } = new WebAssembly.Instance(soundModule, { dreamports: { save_read: nothing, save_write: nothing } });
  // room for the copy first, as making it grows the memory, which leaves an earlier view of it empty
  const at = exports.dp_rom(bytes.length);
  new Uint8Array(exports.memory.buffer, at, bytes.length).set(bytes);
  return exports;
};
const SONG_RUNS = Number(process.env.SONG_RUNS || 8), SONG_FRAMES = 900;
const playEach = (bytes, layout, frames, what) => {
  for (let n = 0; n < layout.songs; n++) {
    const at = playBoth(bytes, layout, withCopy(bytes), frames, f => (f === 0 ? [['songStart', n]] : []));
    if (at >= 0) { check(false, `${what}: song ${n} sounds different from frame ${at}`); return; }
  }
  check(true, `${what}: each of its ${layout.songs} songs, ${frames} frames of it, sounds the same to the sample`);
};
const playWithCalls = (bytes, layout, runs, what) => {
  for (let k = 0; k < runs; k++) {
    const r = random(SEED + 200 + k);
    const at = playBoth(bytes, layout, withCopy(bytes), SONG_FRAMES, f => (f === 0 ? [['songStart', k % layout.songs]] : r.chance(0.06) ? [randomCall(r, layout)] : []));
    if (at >= 0) { check(false, `${what}: with a game's calls, run ${k} sounds different from frame ${at}`); return; }
  }
  check(true, `${what}: ${runs} runs of ${SONG_FRAMES} frames with a game's calls between them sound the same to the sample`);
};
// as Sonic Advance's version of the library, with its squares' writes on the original's cycles (#1240): the calls that
// move SoundMain late and turn the H-blank DMA on come among the others
const playTimed = (bytes, layout, runs, what) => {
  for (let k = 0; k < runs; k++) {
    const r = random(SEED + 300 + k);
    const at = playBoth(bytes, layout, withCopy(bytes), SONG_FRAMES, f => (f === 0 ? [['songStart', k % layout.songs]] : r.chance(0.1) ? [randomTimedCall(r, layout)] : []), SONIC_ADVANCE_TIMING);
    if (at >= 0) { check(false, `${what}: timed as Sonic Advance's, run ${k} sounds different from frame ${at}`); return; }
  }
  check(true, `${what}: ${runs} runs of ${SONG_FRAMES} frames timed as Sonic Advance's sound the same to the sample`);
};
for (let k = 0; k < SONG_RUNS; k++) {
  const { rom: songs, layout } = madeUpSongs(random(SEED + 100 + k));
  const bytes = new Uint8Array(songs);
  const at = playBoth(bytes, layout, withCopy(bytes), SONG_FRAMES, f => (f === 0 ? [['songStart', k % layout.songs]] : []));
  if (at >= 0) { check(false, `made-up songs, cartridge ${k}: sounds different from frame ${at}`); break; }
  if (k === SONG_RUNS - 1) check(true, `made-up songs: ${SONG_RUNS} cartridges of them, ${SONG_FRAMES} frames each, sound the same to the sample`);
}
{
  const { rom: songs, layout } = madeUpSongs(random(SEED + 99));
  const bytes = new Uint8Array(songs);
  playEach(bytes, layout, 600, 'made-up songs');
  playWithCalls(bytes, layout, SONG_RUNS, 'made-up songs');
  playTimed(bytes, layout, SONG_RUNS, 'made-up songs');
}
// the games whose sound layout the test knows, with the copy their proof uses
const GAMES_WITH_SOUND = {
  'sonic-advance': { sha1: 'd842afa7dd1e84de08addb94a51506f1bcafd551', async layout(rom) {
    const sound = await import('../../games/sonic-advance/src/rom/sound.js');
    return sound.soundLayout(rom, sound.findMusicPlayers(rom));
  } },
};
for (const [game, { sha1, layout: layoutOf }] of Object.entries(GAMES_WITH_SOUND)) {
  const copy = copyOf(game, sha1);
  if (!copy) { console.log(`  (no copy of ${game} here: its songs aren't tried)`); continue; }
  const bytes = new Uint8Array(readFileSync(copy.path));
  const layout = await layoutOf(new Rom(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.length)));
  playEach(bytes, layout, Number(process.env.COPY_FRAMES || 240), game);
  playWithCalls(bytes, layout, SONG_RUNS, game);
  playTimed(bytes, layout, SONG_RUNS, game);
}

// a new game's starting point in JavaScript, and its version in C in the game's c/, with a second game in C that keeps
// a save, in folders of their own that the test removes after
console.log('A new game\'s starting point in C');
const JS_GAME = 'made-up-game', C_GAME = 'made-up-game/c', SAVES = 'made-up-saves/c', START = 'made-up-start/c';
const FOLDERS = [JS_GAME, 'made-up-saves', 'made-up-start'];
for (const game of FOLDERS) {
  if (existsSync(gameFolder(game))) throw new Error(`games/${game}/ is already there, and this test makes and removes a folder of that name.`);
}
// as big as a real cartridge, as a copy that makes the game's memory grow is what a real game has
const { rom, sha1 } = madeUpGame({ size: 8 << 20 });
const original = { console: 'gba', name: 'Made Up Game (USA)', title: 'MADE UP GAME', code: 'MADE', sha1 };
const copy = join(work, 'made-up.gba');
writeFileSync(copy, rom);
// the buttons held at each frame, by their names in the starting point's layout and as KEYINPUT's bits
const NAMES = ['up', 'down', 'left', 'right', 'a', 'b', 'l', 'r', 'start', 'select'];
const BITS = { a: 0x1, b: 0x2, select: 0x4, start: 0x8, right: 0x10, left: 0x20, up: 0x40, down: 0x80, r: 0x100, l: 0x200 };
const presses = random(SEED + 1);
const frames = Array.from({ length: 240 }, () => presses.chance(0.4) ? [] : NAMES.filter(() => presses.chance(0.2)));
const BLUE = color555(0x7C00), GREEN = color555(0x03E0);
// a start point with every kind of word: numbers of each kind, words with no value or none at all, the same word twice,
// and + and %XX to decode. c-kit/start.c shows what it reads of NUMBERS and WORDS, and readsStart checks it.
const START_POINT = 'proof&unlocked=1&level=-3&name=a%20b+c%C3%A9&x=0x1F&d=5&d=6&f=2.9&bad=abc&e=1.5e2&big=5000000000&small=-7.9e-1&empty=&sp=+7+&o=0o17&b=0b101&&pct=%zz%4';
const NUMBERS = ['unlocked', 'level', 'x', 'd', 'f', 'bad', 'e', 'big', 'small', 'missing', 'empty', 'proof', 'sp', 'o', 'b'];
const WORDS = ['name', 'proof', 'empty', 'pct', 'missing'];
function readsStart(frame) {
  const params = new URLSearchParams(START_POINT), want = [];
  for (const name of NUMBERS) {
    const value = params.has(name) ? Number(params.get(name)) | 0 : 0x1234;
    want.push(value & 0x7FFF, (value >>> 15) & 0x7FFF, value >>> 30);
  }
  for (const name of WORDS) {
    if (!params.has(name)) { want.push(0x7FFF); continue; }
    const bytes = new TextEncoder().encode(params.get(name));
    want.push(bytes.length, ...bytes);
  }
  const wrong = want.findIndex((c, i) => (frame[i] >>> 0) !== ((color555(c) | 0xFF000000) >>> 0));
  if (wrong >= 0) console.log(`    pixel ${wrong} shows 0x${(frame[wrong] >>> 0).toString(16)} for 0x${((color555(want[wrong]) | 0xFF000000) >>> 0).toString(16)}`);
  return wrong < 0;
}

let server = null, page = null;
try {
  for (const [game, language] of [[JS_GAME, 'js'], [C_GAME, 'c'], [SAVES, 'c'], [START, 'c']]) {
    // the game's proof/original.json, which says its console, and so the kit in C it's built on
    mkdirSync(join(gameFolder(game.split('/')[0]), 'proof'), { recursive: true });
    writeFileSync(join(gameFolder(game.split('/')[0]), 'proof', 'original.json'), JSON.stringify(original));
    for (const [path, text] of Object.entries(startingFiles(game.split('/')[0], original, { language }))) {
      mkdirSync(dirname(join(gameFolder(game), path)), { recursive: true });
      writeFileSync(join(gameFolder(game), path), text);
    }
  }
  await buildGame(gameFolder(C_GAME));
  check(true, 'it builds to WebAssembly');
  // a game that counts its starts in its save memory
  writeFileSync(join(gameFolder(SAVES), 'src', 'main.c'), readFileSync(join(HERE, 'saves.c')));
  await buildGame(gameFolder(SAVES));
  // a game that shows the start point it reads (c-kit/start.c)
  writeFileSync(join(gameFolder(START), 'src', 'main.c'), readFileSync(join(HERE, 'start.c')));
  await buildGame(gameFolder(START));
  const red = count => color555(count) & 0xFF;

  // built for this computer: the backdrop blue, and green while a button is held
  const program = buildNative([join(gameFolder(C_GAME), 'src', 'main.c'), ...GBA.native], exe('game'), GBA);
  writeFileSync(join(work, 'buttons'), frames.map(held => held.reduce((bits, b) => bits | BITS[b], 0)).join('\n') + '\n');
  execFileSync(program, [copy, join(work, 'buttons'), join(work, 'game.out')]);
  const out = readFileSync(join(work, 'game.out'));
  const wrong = frames.findIndex((held, n) => {
    const words = new Uint32Array(out.buffer, out.byteOffset + n * W * H * 4, W * H), want = (held.length ? GREEN : BLUE) | 0xFF000000;
    return words.some(w => (w >>> 0) !== (want >>> 0));
  });
  check(out.length === frames.length * W * H * 4 && wrong < 0, `built for this computer, it plays all ${frames.length} frames as it should${wrong < 0 ? '' : `, but not frame ${wrong}`}`);

  const counter = buildNative([join(gameFolder(SAVES), 'src', 'main.c'), ...GBA.native], exe('saves'), GBA);
  writeFileSync(join(work, 'one'), '0\n');
  const counts = [1, 2].map(() => {
    execFileSync(counter, [copy, join(work, 'one'), join(work, 'saves.out')]);
    return readFileSync(join(work, 'saves.out'))[0];
  });
  check(counts[0] === red(1) && counts[1] === red(2), 'built for this computer, its save memory is kept in a file from one run to the next');

  const starter = buildNative([join(gameFolder(START), 'src', 'main.c'), ...GBA.native], exe('start'), GBA);
  execFileSync(starter, [copy, join(work, 'one'), join(work, 'start.out'), START_POINT]);
  const startFrame = readFileSync(join(work, 'start.out'));
  check(readsStart(new Uint32Array(startFrame.buffer, startFrame.byteOffset, W * H)), 'built for this computer, it reads the start point as the page reads it');

  // in the browser, a frame at a time as the proof tools play it: each frame's picture, and what the video hardware
  // holds, as the proof tools compare them with the original's (lib/in-page.js)
  server = await serveRepository();
  page = await openChrome({ profile: join(LOCAL, 'chrome', 'test-c-kit'), headless: true });
  const played = {};
  for (const game of [JS_GAME, C_GAME]) {
    await openDreamport(page, server, game, copy, { query: '?proof' });
    played[game] = await page.evaluate(`(async () => {
      const digest = async parts => {
        const all = new Uint8Array(parts.reduce((n, p) => n + p.byteLength, 0));
        let at = 0;
        for (const p of parts) { all.set(new Uint8Array(p.buffer, p.byteOffset, p.byteLength), at); at += p.byteLength; }
        return [...new Uint8Array(await crypto.subtle.digest('SHA-256', all))].map(b => b.toString(16).padStart(2, '0')).join('');
      };
      const out = [];
      for (const held of ${JSON.stringify(frames)}) {
        const picture = await dreamportsProof.step({ held });
        const v = dreamportsProof.video;
        out.push({ picture: await digest([picture.data]), state: v ? await digest([v.io, v.pal, v.oam, v.vram]) : null });
      }
      return out;
    })()`);
  }
  // and the save memory, kept in the browser from one visit to the next
  const shows = async count => {
    await openDreamport(page, server, SAVES, copy);
    return until(page, `(() => { const s = document.getElementById('screen'); return !document.getElementById('stage').hidden && s.width && s.getContext('2d').getImageData(0, 0, 1, 1).data[0] === ${red(count)}; })()`, `the backdrop to show ${count}`, 5000).then(() => true, () => false);
  };
  check(await shows(1) && await shows(2), 'in the browser, its save memory is kept from one visit to the next');
  // and the start point, under the proof tools, as prove opens a recording with one
  await openDreamport(page, server, START, copy, { query: `?${START_POINT}` });
  const startPicture = await page.evaluate(`dreamportsProof.step({ held: [] }).then(p => [...new Uint32Array(p.data.buffer, p.data.byteOffset, ${W * H})])`);
  check(readsStart(startPicture), 'in the browser, under the proof tools, it reads the start point as the page reads it');
  const [js, c] = [played[JS_GAME], played[C_GAME]];
  const first = js.findIndex((f, n) => f.picture !== c[n]?.picture);
  check(first < 0, `under the proof tools its ${frames.length} frames show the same pictures as the JavaScript starting point's${first < 0 ? '' : `, but not frame ${first}`}`);
  const firstState = js.findIndex((f, n) => !f.state || f.state !== c[n]?.state);
  check(firstState < 0, `and its video hardware holds the same at every frame${firstState < 0 ? '' : `, but not at frame ${firstState}`}`);
  if (page.errors.length) check(false, `the pages reported no errors: ${page.errors.join(' | ')}`);
  else check(true, 'the pages reported no errors');
} finally {
  await page?.close();
  await server?.close();
  for (const game of FOLDERS) rmSync(gameFolder(game), { recursive: true, force: true });
}

// a game built for this computer and as WebAssembly, run in Node as the page runs it, a frame at a time with the same
// buttons and start point: every frame's picture and every sound sample the same. Gives each frame's first word
async function bothWays({ what, name, source, kit, machine, cartridge, words, held, forComputer = source, differs = false }) {
  const step = machine.sound * (machine.frame[0] / machine.frame[1]);
  writeFileSync(join(work, `${name}.copy`), cartridge);
  writeFileSync(join(work, `${name}-buttons`), `${held.join('\n')}\n`);
  const program = buildNative([forComputer, ...kit.native], exe(name), kit);
  execFileSync(program, [join(work, `${name}.copy`), join(work, `${name}-buttons`), join(work, `${name}.out`), words, join(work, `${name}.sound`)]);
  const frames = readFileSync(join(work, `${name}.out`)), heard = readFileSync(join(work, `${name}.sound`));
  const module = new WebAssembly.Module(readFileSync(await buildWasm([source, ...kit.sources], join(work, `${name}.wasm`), kit)));
  const nothing = () => {};
  const { exports: wasm } = new WebAssembly.Instance(module, { dreamports: { save_read: nothing, save_write: nothing } });
  const at = wasm.dp_rom(cartridge.length);
  new Uint8Array(wasm.memory.buffer, at, cartridge.length).set(cartridge);
  const text = new TextEncoder().encode(words);
  const wordsAt = wasm.dp_start_point(text.length);
  new Uint8Array(wasm.memory.buffer, wordsAt, text.length).set(text);
  wasm.dp_start();
  let frameAt = 0, soundAt = 0, wrongFrame = -1, wrongSound = -1, loudest = 0;
  const sizes = new Set(), firsts = [];
  const max = wasm.dp_sound_render_max();
  let again = 0;
  held.forEach((buttons, n) => {
    wasm.dp_step(buttons);
    // a game paused partway through its frame is called again, as the page calls it once it has what the game waits for
    while (wasm.waits_paused?.()) {
      again++;
      wasm.dp_step(buttons);
    }
    const count = Math.floor((n + 1) * step) - Math.floor(n * step), first = wasm.dp_sound_render(count) >> 2, samples = new Float32Array(wasm.memory.buffer);
    for (let i = 0; i < count; i++) {
      for (const side of [0, 1]) {
        const sample = heard.readInt16LE(soundAt);
        loudest = Math.max(loudest, Math.abs(sample));
        if (sample !== Math.round(samples[first + side * max + i] * 512) && wrongSound < 0) wrongSound = n;
        soundAt += 2;
      }
    }
    const pixels = wasm.dp_draw(), width = wasm.dp_width(), height = wasm.dp_height();
    sizes.add(`${width} by ${height}`);
    const theirs = new Uint32Array(wasm.memory.buffer, pixels, width * height);
    if (frames.readUInt32LE(frameAt) !== width || frames.readUInt32LE(frameAt + 4) !== height) wrongFrame = wrongFrame < 0 ? n : wrongFrame;
    for (let i = 0; i < width * height && wrongFrame < 0; i++) if (frames.readUInt32LE(frameAt + 8 + i * 4) !== theirs[i]) wrongFrame = n;
    firsts.push(frames.readUInt32LE(frameAt + 8));
    frameAt += 8 + width * height * 4;
  });
  // built for the computer from C written wrong on purpose, the difference has to be found
  if (differs) {
    check(wrongFrame >= 0 && wrongSound >= 0, `${what}: is found, the picture from frame ${wrongFrame} and the sound from frame ${wrongSound}`);
    return { frames, firsts, loudest, again, wrongFrame, wrongSound };
  }
  check(wrongFrame < 0 && frameAt === frames.length, `${what}: its ${held.length} frames are the same built for this computer and as WebAssembly${wrongFrame < 0 ? '' : `, but not frame ${wrongFrame}`}`);
  check(wrongSound < 0 && soundAt === heard.length, `${what}: and so is every sound sample, ${soundAt / 4} of them${wrongSound < 0 ? '' : `, but not at frame ${wrongSound}`}`);
  check(sizes.size === 1 && sizes.has(machine.screen.join(' by ')), `${what}: at the console's screen, ${[...sizes].join(', ')}`);
  return { frames, firsts, loudest, again };
}

// a game on a console with no kit in C of its own, on the base alone: the made-up console's test game (made-up-game.c)
// and the starting point there
console.log('\nA game in C on a console with no kit of its own');
{
  const MADE_UP = cKit('made-up'), machine = CONSOLES['made-up'];
  const game = fileURLToPath(new URL('./made-up-game.c', import.meta.url)), start = join(work, 'start-made-up.c');
  writeFileSync(start, startingFiles('made-up', { console: 'made-up', name: 'Made Up (World)', title: 'MADEUP', code: 'MU', sha1: '' }, { language: 'c' })['src/main.c']);
  const cartridge = Buffer.concat([Buffer.from('MADEUP'), Buffer.from(new Uint16Array([0x001F, 0x07E0, 0xF800, 0xFFFF, 0x0000, 0, 0, 0]).buffer)]);
  const r = random(SEED + 3), words = 'proof&later=37';
  const held = Array.from({ length: 200 }, () => (r.chance(0.5) ? 0 : 1 << r.int(machine.buttons.length)));
  for (const [what, source] of [['the made-up console\'s test game', game], ['the starting point', start]]) {
    const name = what === 'the starting point' ? 'start-made-up' : 'made-up';
    const { frames } = await bothWays({ what, name, source, kit: MADE_UP, machine, cartridge, words, held });
    if (source === game) {
      // the bar starts where the start point's word says, 37 pixels across, and moves a pixel a frame
      const bar = frames.readUInt32LE(8 + 37 * 4), next = frames.readUInt32LE(8 + machine.screen[0] * machine.screen[1] * 4 + 8 + 38 * 4);
      check(bar === next && bar === (0xFF000000 >>> 0), `${what}: reads the start point's word, as its bar starts at 37`);
    } else {
      const BLUE_WORD = 0xFFFF0000, GREEN_WORD = 0xFF00FF00;
      const wrong = held.findIndex((buttons, n) => frames.readUInt32LE(n * (8 + machine.screen[0] * machine.screen[1] * 4) + 8) !== (buttons ? GREEN_WORD : BLUE_WORD));
      check(wrong < 0, `${what}: blue, and green while a button is held${wrong < 0 ? '' : `, but not frame ${wrong}`}`);
    }
  }
}

// a game that waits from inside its functions (c-kit/waits.c): as WebAssembly the Asyncify pass makes its waits work,
// and on a computer the game runs on a stack of its own (kit/c/pause.c), and both have to give the same frames
console.log('\nA game that waits from inside its functions, on a computer and as WebAssembly');
{
  const MADE_UP = cKit('made-up'), machine = CONSOLES['made-up'];
  const source = fileURLToPath(new URL('./c-kit/waits.c', import.meta.url)), text = readFileSync(source, 'utf8');
  const A = 1 << machine.buttons.indexOf('A');
  const r = random(SEED + 4);
  // buttons held a while at a time, so the game finds A held where it pauses, and not held
  let now = 0;
  const held = Array.from({ length: 600 }, (_, n) => (n % 23 === 0 ? (now = r.chance(0.5) ? A : 1 << r.int(machine.buttons.length)) : now));
  for (const [uses, pattern] of [['waits inside a loop', /while \(n--\) kit_wait_frame\(\);/], ['waits five calls deep', /descend\(5, frames\)/], ['pauses partway through a frame, twice', /kit_pause\(\);[^}]*kit_pause\(\);/],
    ['runs a second program beside itself from inside its own code', /if \(kit_run_beside\(second\)\)/], ['runs it from outside its own code too', /frames % 7 == 0\) kit_run_beside\(second\)/], ['has that program come back and start again', /turns \^= 0x10000;/]]) check(pattern.test(text), `it ${uses}`);
  const same = await bothWays({ what: 'the game that waits', name: 'waits', source, kit: MADE_UP, machine, cartridge: Buffer.from('WAITS'), words: '', held });
  check(same.again > 0 && same.again % 2 === 0, `the game that waits: paused partway through a frame ${same.again} times as WebAssembly, and went on in the same frame each time`);
  check(new Set(same.firsts).size > 20, `the game that waits: its picture changes as it plays, ${new Set(same.firsts).size} first words over ${held.length} frames`);
  // the same game with one wait a frame short, on the computer only: the test has to be able to fail
  const short = join(work, 'waits-short.c'), from = '    wait(3);\n  }\n}';
  check(text.includes(from), 'the game has the wait the test shortens');
  writeFileSync(short, text.replace(from, '    wait(2);\n  }\n}'));
  await bothWays({ what: 'a wait a frame short on the computer', name: 'waits-short', source, forComputer: short, kit: MADE_UP, machine, cartridge: Buffer.from('WAITS'), words: '', held, differs: true });
  // a game that goes deeper than its stack stops at the page below it, in its second frame
  const deep = buildNative([fileURLToPath(new URL('./c-kit/deep.c', import.meta.url)), ...MADE_UP.native], exe('deep'), MADE_UP);
  writeFileSync(join(work, 'deep-buttons'), '0\n0\n0\n');
  const stopped = spawnSync(deep, [join(work, 'waits.copy'), join(work, 'deep-buttons'), join(work, 'deep.out')], { encoding: 'utf8' });
  check(process.platform === 'win32' ? stopped.status !== 0 : stopped.signal === 'SIGSEGV', `a game that goes deeper than its stack is stopped by the system there: ${stopped.signal ?? `status ${stopped.status}`}`);
}

// the NES kit in C (kit/nes/c/): the made-up NES program's Dreamport (made-up-nes.c), which test:real-console proves on
// the real emulator, and the starting point there, each the same both ways, from power-on and from a start point
console.log('\nThe NES kit in C');
{
  const NES = cKit('nes'), machine = CONSOLES.nes;
  const { rom } = madeUpNes();
  const numbers = { SCROLL: RAM.scroll, X: RAM.x, Y: RAM.y, BACKDROP: RAM.backdrop, START_X: NES_START.x, START_Y: NES_START.y, START_BACKDROP: NES_START.backdrop, PRESSED_BACKDROP: NES_START.pressedBackdrop, SPRITE: NES_START.sprite, TIMER, PALETTE_AT, MOVED: 1 };
  const program = join(work, 'made-up-nes.c'), start = join(work, 'start-nes.c');
  writeFileSync(program, readFileSync(fileURLToPath(new URL('./made-up-nes.c', import.meta.url)), 'utf8').replace(/@([A-Z_]+)@/g, (_, key) => numbers[key]));
  writeFileSync(start, startingFiles('test-nes', { console: 'nes', name: 'Test NES (World)', title: 'TEST', code: '', sha1: '' }, { language: 'c' })['src/main.c']);
  const r = random(SEED + 4);
  const held = Array.from({ length: 240 }, () => (r.chance(0.5) ? 0 : 1 << r.int(machine.buttons.length)));
  // a colour as the proof tools see the emulator show it, five bits each, red lowest, as the kit's words
  const eight = five => five << 3 | five >> 2;
  const word = c => (0xFF000000 | eight(c >> 10 & 31) << 16 | eight(c >> 5 & 31) << 8 | eight(c & 31)) >>> 0;
  const GREY = word(0x39CE), BLUE = word(0x74E4), GREEN = word(0x02A0);
  for (const words of ['proof', 'proof&scroll=50']) {
    const { firsts, loudest } = await bothWays({ what: `the made-up NES program${words === 'proof' ? '' : ' from a start point'}`, name: 'made-up-nes', source: program, kit: NES, machine, cartridge: rom, words, held });
    if (words === 'proof') {
      check(firsts[0] === GREY && firsts[3] !== GREY, 'the made-up NES program: grey while the PPU warms up, then its picture');
      check(loudest > 20, `the made-up NES program: its pulse and triangle sound, as loud as ${loudest} of the console's steps`);
    } else check(firsts[0] !== GREY, 'the made-up NES program from a start point: playing at once, with no warm-up');
  }
  const { firsts } = await bothWays({ what: 'the NES starting point', name: 'start-nes', source: start, kit: NES, machine, cartridge: rom, words: 'proof', held });
  const wrong = held.findIndex((buttons, n) => firsts[n] !== (n === 0 ? GREY : buttons ? GREEN : BLUE));
  check(wrong < 0, `the NES starting point: grey as the PPU warms up, then blue, and green while a button is held${wrong < 0 ? '' : `, but not frame ${wrong}`}`);

  // reset reuse and the second controller ($4017)
  const pad2Source = join(work, 'nes-pad2.c');
  writeFileSync(pad2Source, [
    '#include "nes.h"',
    'void game_start(void) { kit_start_number("scroll", 0); }',
    'void game_step(uint32_t buttons) {',
    '  (void)buttons;',
    '  nes_write(0x4016, 1);',
    '  nes_write(0x4016, 0);',
    '  uint8_t p1 = 0, p2 = 0;',
    '  for (int i = 0; i < 8; i++) {',
    '    p1 |= (nes_read(0x4016) & 1) << i;',
    '    p2 |= (nes_read(0x4017) & 1) << i;',
    '  }',
    '  uint8_t ninth = nes_read(0x4017);',
    '  nes_write(0x2006, 0x3F); nes_write(0x2006, 0x00);',
    '  nes_write(0x2007, p1 == 0x5A && p2 == 0xA5 && ninth == 0x41 ? 0x1A : 0x12);',
    '}',
  ].join('\n'));
  const pad2Module = new WebAssembly.Module(readFileSync(await buildWasm([pad2Source, ...NES.sources], join(work, 'nes-pad2.wasm'), NES)));
  const nothing = () => {};
  const { exports: pad2 } = new WebAssembly.Instance(pad2Module, { dreamports: { save_read: nothing, save_write: nothing } });
  const bigChrRom = Buffer.alloc(16 + 0x4000 + 8 * 0x2000);
  bigChrRom.write('NES\x1A', 0, 'binary');
  bigChrRom[4] = 1;
  bigChrRom[5] = 8;
  const loadOnce = words => {
    const romAt = pad2.dp_rom(bigChrRom.length);
    new Uint8Array(pad2.memory.buffer, romAt, bigChrRom.length).set(bigChrRom);
    const enc = new TextEncoder().encode(words);
    const wordsAt = pad2.dp_start_point(enc.length);
    new Uint8Array(pad2.memory.buffer, wordsAt, enc.length).set(enc);
    pad2.dp_start();
  };
  loadOnce('proof&scroll=12');
  const bytesAfterFirst = pad2.memory.buffer.byteLength;
  for (let i = 0; i < 20; i++) loadOnce(`proof&scroll=${i}`);
  check(pad2.memory.buffer.byteLength === bytesAfterFirst, 'repeated dp_rom, dp_start_point and NES CHR-ROM resets reuse their WebAssembly buffers');
  pad2.dp_step(0);
  pad2.dp_step(0xA55A);
  const pad2Color = new Uint32Array(pad2.memory.buffer, pad2.dp_draw(), 1)[0];
  check(pad2Color === GREEN, 'the NES second controller ($4017) shifts bits 8-15 and then 0x41');
}

// the Game Boy kit in C (kit/gbc/c/), for the Game Boy and the Game Boy Color: the made-up program's Dreamport
// (made-up-gb.c), which test:real-gb proves on the real emulator, and the starting point there, each the same both ways
console.log('\nThe Game Boy kit in C');
for (const id of ['gb', 'gbc']) {
  const GB = cKit(id), machine = CONSOLES[id], colour = id === 'gbc';
  const { rom } = madeUpGb({ colour });
  const numbers = numbersFor({ colour, playsFrom: 8 });
  const program = join(work, `made-up-${id}.c`), start = join(work, `start-${id}.c`);
  writeFileSync(program, readFileSync(fileURLToPath(new URL('./made-up-gb.c', import.meta.url)), 'utf8').replace(/@([A-Z_]+)@/g, (_, key) => numbers[key]));
  writeFileSync(start, startingFiles(`test-${id}`, { console: id, name: 'Test (World)', title: 'TEST', code: '', sha1: '' }, { language: 'c' })['src/main.c']);
  const r = random(SEED + 5 + (colour ? 1 : 0));
  const held = Array.from({ length: 240 }, () => (r.chance(0.5) ? 0 : 1 << r.int(machine.buttons.length)));
  const eight = five => five << 3 | five >> 2;
  const word = c => (0xFF000000 | eight(c >> 10 & 31) << 16 | eight(c >> 5 & 31) << 8 | eight(c & 31)) >>> 0;
  for (const words of ['proof', 'proof&scroll=50']) {
    const { firsts, loudest } = await bothWays({ what: `the made-up ${machine.name} program${words === 'proof' ? '' : ' from a start point'}`, name: `made-up-${id}`, source: program, kit: GB, machine, cartridge: rom, words, held });
    if (words === 'proof') {
      check(new Set(firsts).size > 2, `the made-up ${machine.name} program: its picture, which scrolls`);
      check(loudest > 20, `the made-up ${machine.name} program: its four channels' sound, as loud as ${loudest} of the console's steps`);
    }
  }
  // what a new game shows: on a Game Boy Color blue, and green while a button is held, and on a Game Boy light and dark
  const [plain, pressed] = colour ? [word(0x7C00), word(0x03E0)] : [word(0x5294), word(0x294A)];
  const { firsts } = await bothWays({ what: `the ${machine.name} starting point`, name: `start-${id}`, source: start, kit: GB, machine, cartridge: rom, words: 'proof', held });
  const wrong = held.findIndex((buttons, n) => firsts[n] !== (buttons ? pressed : plain));
  check(wrong < 0, `the ${machine.name} starting point: ${colour ? 'blue, and green' : 'light, and dark'} while a button is held${wrong < 0 ? '' : `, but not frame ${wrong}`}`);
}

rmSync(work, { recursive: true, force: true });
if (failures.length) {
  console.error(`\n${failures.length} check${failures.length === 1 ? '' : 's'} failed.`);
  process.exitCode = 1;
} else console.log('\nEvery check passed.');
