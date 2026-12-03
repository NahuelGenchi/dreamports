// The kit in C built for the computer it's on, next to the same C as WebAssembly: a game on a console with no kit of
// its own, a game that waits from inside its functions, sums of products to their last bits, a game that overruns its
// stack, and the NES's and the Game Boy's kits, every frame's picture and every sound sample the same. test:c-kit runs
// these among its other checks, and test:c-kit-computer runs them by themselves, with no browser, on the chips Check
// doesn't have (../c-kit-computer.mjs). Everything played is made up: nothing from any game is in it.

import { execFileSync, spawnSync } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { buildNative, buildWasm, cKit } from '../../lib/c.mjs';
import { startingFiles } from '../../lib/new-game.mjs';
import { CONSOLES } from '../../../kit/consoles.js';
import { PALETTE_AT, RAM, START as NES_START, TIMER, madeUpNes } from '../made-up-nes.mjs';
import { madeUpGb, numbersFor } from '../made-up-gb.mjs';

export const SEED = Number(process.env.SEED || 0x5EED);

// the same made-up scenes every run, from a seed
export function random(seed) {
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

/** Runs every check here. `work` is a folder to build in, `check(ok, what)` takes each result, and `exe(name)` gives
 *  where a program of that name is built. */
export async function bothWaysChecks({ work, check, exe }) {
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
    const game = fileURLToPath(new URL('../made-up-game.c', import.meta.url)), start = join(work, 'start-made-up.c');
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
    const source = fileURLToPath(new URL('./waits.c', import.meta.url)), text = readFileSync(source, 'utf8');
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
    // sums of products come out the same to the last bit: the build for a computer never joins a multiply and an add
    // into one step, as a processor that can would round once where WebAssembly rounds twice (buildNative)
    await bothWays({ what: 'a game of sums of products, shown and played to their last bits', name: 'floats', source: fileURLToPath(new URL('./floats.c', import.meta.url)), kit: MADE_UP, machine, cartridge: Buffer.from('FLOATS'), words: '', held });
    // a game that goes deeper than its stack stops at the page below it, in its second frame
    const deep = buildNative([fileURLToPath(new URL('./deep.c', import.meta.url)), ...MADE_UP.native], exe('deep'), MADE_UP);
    writeFileSync(join(work, 'deep-buttons'), '0\n0\n0\n');
    const stopped = spawnSync(deep, [join(work, 'waits.copy'), join(work, 'deep-buttons'), join(work, 'deep.out')], { encoding: 'utf8' });
    // the system's word for it: SIGSEGV on Linux, SIGBUS on a Mac
    check(process.platform === 'win32' ? stopped.status !== 0 : ['SIGSEGV', 'SIGBUS'].includes(stopped.signal), `a game that goes deeper than its stack is stopped by the system there: ${stopped.signal ?? `status ${stopped.status}`}`);
  }

  // the NES kit in C (kit/nes/c/): the made-up NES program's Dreamport (made-up-nes.c), which test:real-console proves on
  // the real emulator, and the starting point there, each the same both ways, from power-on and from a start point
  console.log('\nThe NES kit in C');
  {
    const NES = cKit('nes'), machine = CONSOLES.nes;
    const { rom } = madeUpNes();
    const numbers = { SCROLL: RAM.scroll, X: RAM.x, Y: RAM.y, BACKDROP: RAM.backdrop, START_X: NES_START.x, START_Y: NES_START.y, START_BACKDROP: NES_START.backdrop, PRESSED_BACKDROP: NES_START.pressedBackdrop, SPRITE: NES_START.sprite, TIMER, PALETTE_AT, MOVED: 1 };
    const program = join(work, 'made-up-nes.c'), start = join(work, 'start-nes.c');
    writeFileSync(program, readFileSync(fileURLToPath(new URL('../made-up-nes.c', import.meta.url)), 'utf8').replace(/@([A-Z_]+)@/g, (_, key) => numbers[key]));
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
    writeFileSync(program, readFileSync(fileURLToPath(new URL('../made-up-gb.c', import.meta.url)), 'utf8').replace(/@([A-Z_]+)@/g, (_, key) => numbers[key]));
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
}
