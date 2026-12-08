// npm run test:bios-bus: what the console's processor reads at the BIOS's addresses, 0 to 0x3FFF, from the game's code
// in a Dreamport (kit/gba/c/stack.c), measured against the reference emulator with a program of the project's own
// (bios-bus/bus.c), so it needs nobody's copy of any game. The console's own compiler builds the program into a
// made-up cartridge, each function at the address its comment names, and mGBA runs it: it reads a word, a halfword and
// a byte there at power-on, after a division the emulator works out by itself and after a fill its BIOS's code does,
// and gets the last instruction the processor fetched from the BIOS each time. The same C built as a game's module is,
// with its own values above those addresses and the kit's BIOS library saying each swi, has to read the same, and
// built with its own values from 1024, as a module is by default, it has to read something else.
//
// The words an interrupt leaves, as its handler is called and as it goes back, are from the emulator's source alone,
// as the program takes no interrupts.

import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { LOCAL, REPO } from '../lib/paths.mjs';
import { buildWasm, cKit } from '../lib/c.mjs';
import { compileFile } from '../gba/match.mjs';
import { buildCompilers, isCompilerBuilt } from '../gba/agbcc.mjs';
import { withBuildTools } from '../gba/build.mjs';
import { ensureOriginal, runOriginal } from '../gba/original.mjs';
import { memorySpec } from '../lib/memory.mjs';
import { madeUpGame } from './made-up-game.mjs';
import { CARTRIDGE, place } from './twin/cartridge.mjs';

const HERE = fileURLToPath(new URL('./bios-bus/', import.meta.url));
const WORK = join(LOCAL, 'tmp', 'bios-bus-test');
const PROGRAM = join(HERE, 'bus.c');
const compiler = { name: 'agbcc', flags: ['-mthumb-interwork', '-O2', '-fprologue-bugfix'] };
const FUNCTIONS = { Read: 0x08000200, Main: 0x08000240 };
// the cartridge's stubs, swi 6 and swi 11 each with bx lr after it
const STUBS = { Div: 0x08000300, CpuSet: 0x08000304 }, SWI_OF = { Div: 6, CpuSet: 11 };
const NAMED = new Map([['gRead', 0x03000100], ['gQuotient', 0x03000130], ['gFilled', 0x03000134]]);
// the start, in ARM at 0x080000C0: ldr r0, =Main + 1; mov lr, pc; bx r0; and then b . at 0x080000CC, where Main
// comes back to
const START = [0xE59F0008, 0xE1A0E00F, 0xE12FFF10, 0xEAFFFFFE, FUNCTIONS.Main + 1];
const READS = { address: 0x03000100, bytes: 9 * 4 };
const WHEN = ['at power-on', 'after a division', 'after a fill'];

let failed = 0;
const check = (ok, what) => {
  console.log(`  ${ok ? 'ok' : 'FAILED'}: ${what}`);
  if (!ok) failed++;
};
const words = (bytes, from, count) => Array.from({ length: count }, (_, i) => bytes.readUInt32LE(from + 4 * i));
const hex = n => `0x${n.toString(16).toUpperCase()}`;
const show = reads => WHEN.map((when, i) => `${when} ${reads.slice(3 * i, 3 * i + 3).map(hex).join(', ')}`).join('; ');

if (!isCompilerBuilt(compiler.name)) withBuildTools(console.log, tools => buildCompilers([compiler.name], console.log, tools));
ensureOriginal(console.log);
mkdirSync(WORK, { recursive: true });

console.log('The BIOS\'s addresses read from a Dreamport\'s code, beside the reference emulator, on a made-up program:');

// the cartridge, as the console's compiler builds the program
const built = await compileFile({ file: PROGRAM, compiler, work: join(WORK, 'bus') });
if (built.error) throw new Error(built.error);
const { rom } = madeUpGame({ size: 0x400 });
START.forEach((word, i) => rom.writeUInt32LE(word, 0xC0 + 4 * i));
place(rom, built.assembly, FUNCTIONS, new Map([...NAMED, ...Object.entries(STUBS)]));
for (const [name, address] of Object.entries(STUBS)) {
  rom.writeUInt16LE(0xDF00 | SWI_OF[name], address - CARTRIDGE);
  rom.writeUInt16LE(0x4770, address - CARTRIDGE + 2);
}
const cartridge = join(WORK, 'cartridge.gba');
writeFileSync(cartridge, rom);
const ran = await runOriginal({ copy: cartridge, frames: 3, buttons: [0, 0, 0], memory: { spec: memorySpec([READS], 2) } });
const theirs = words(Buffer.from(ran.memory.bytes), 0, 9);
check(theirs.every(w => w) && theirs.slice(0, 3).some((w, i) => w !== theirs[3 + i]),
  `in mGBA, the reads give the BIOS's last instruction, one at power-on and another after a swi: ${show(theirs)}`);
check(theirs.slice(3, 6).every((w, i) => w === theirs[6 + i]), 'the same after the division the emulator works out by itself as after the fill its BIOS\'s code does');

// the same C for a Dreamport, with the kit's BIOS library, whose stubs say each swi to the console's stack, and the
// BIOS's work a version's own hardware does: a division, and a copy or a fill of words or halfwords
const work = join(WORK, 'bios-work.c'), run = join(WORK, 'run.c');
writeFileSync(work, `int console_div(int num, int denom) { return num / denom; }
int console_mod(int num, int denom) { return num % denom; }
unsigned short console_arctan2(int x, int y) { return (unsigned short)(x + y); }
void console_cpu_set(const void *src, void *dest, unsigned int control) {
  unsigned int count = control & 0x1FFFFF, fixed = control >> 24 & 1, i;
  if (control >> 26 & 1) for (i = 0; i < count; i++) ((unsigned int *)dest)[i] = ((const unsigned int *)src)[fixed ? 0 : i];
  else for (i = 0; i < count; i++) ((unsigned short *)dest)[i] = ((const unsigned short *)src)[fixed ? 0 : i];
}
void console_cpu_fast_set(const void *src, void *dest, unsigned int control) { console_cpu_set(src, dest, control | 0x04000000); }
void console_vblank_intr_wait(void) {}
`);
// the start as the cartridge's: the stack where mGBA's start leaves it, with the module's memory reaching the fast work
// memory, where the console keeps both
writeFileSync(run, `#include "stack.h"\nvoid Main(void);\n__attribute__((export_name("run"))) void run(void) {\n  unsigned have = __builtin_wasm_memory_size(0), need = (0x03008000u + 65535) / 65536;\n  if (have < need) __builtin_wasm_memory_grow(0, need - have);\n  gba_stack_start(0x03007F00u);\n  Main();\n}\n`);
const kit = [join(REPO, 'kit', 'c'), join(REPO, 'kit', 'gba', 'c')];
const dreamport = async (name, flags) => {
  const out = join(WORK, `${name}.wasm`);
  await buildWasm([PROGRAM, join(REPO, 'kit', 'gba', 'c', 'lib', 'bios', 'bios.c'), work, run, join(REPO, 'kit', 'gba', 'c', 'stack.c'), join(REPO, 'kit', 'c', 'libc.c')], out,
    { folders: kit, flags: ['-funsigned-char', ...flags], addressOf: n => NAMED.get(n) ?? null });
  const imports = { env: new Proxy({}, { get: (_, n) => () => { throw new Error(`called ${String(n)}`); } }) };
  const { instance } = await WebAssembly.instantiate(readFileSync(out), imports);
  instance.exports.run();
  return words(Buffer.from(instance.exports.memory.buffer), READS.address, 9);
};
const gameFlags = cKit('gba').gameFlags ?? [];
check(gameFlags.some(flag => /^-Wl,--global-base=(\d+)$/.test(flag) && Number(flag.split('=')[1]) >= 0x4000), `a game's module keeps its own values above the BIOS's addresses: ${gameFlags.join(' ')}`);
const mine = await dreamport('game', gameFlags);
check(mine.every((w, i) => w === theirs[i]), `built as a game's module, the Dreamport reads the same: ${show(mine)}`);
const low = await dreamport('low', []);
check(!low.every((w, i) => w === theirs[i]), `with its own values from 1024, it reads something else: ${show(low)}`);

if (failed) {
  console.log(`${failed} failed.`);
  process.exit(1);
}
console.log('All passed.');
