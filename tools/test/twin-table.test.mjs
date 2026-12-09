// What a game made the stricter way calls through a pointer (lib/c.mjs, twinsHeader's TWIN_TABLE, and
// lib/wasm-addresses.mjs): an address of the original, which kit_twin turns into the twin's number in the module's
// table, whatever the addresses of its twins are (#1952). Twins sitting evenly apart once came out of clang's
// optimizer as a table in the module's data, which the build gave the original's addresses, and the game stopped with
// "table index is out of bounds" as it started.

import { after, test } from 'node:test';
import { strict as assert } from 'node:assert';
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { buildWasm, twinsHeader } from '../lib/c.mjs';
import { wasm2c } from '../lib/wasm2c.mjs';
import { LOCAL } from '../lib/paths.mjs';

const work = join(LOCAL, 'tmp', 'twin-table-test');
const hex8 = address => address.toString(16).toUpperCase().padStart(8, '0');

// twelve made-up twins (or `count`), each giving back its own number, at `address(i)`, and a function that calls through an
// address kept as a value, as a game calls a task's function; `sizeOf` gives how long each one's code is in the code
// map, for a copy of it the game runs elsewhere, and `named` the addresses the game's names give some of them
async function built(name, address, sizeOf = () => null, named = new Map(), count = 12) {
  const folder = join(work, name);
  rmSync(folder, { recursive: true, force: true });
  mkdirSync(folder, { recursive: true });
  const twins = Array.from({ length: count }, (_, i) => ({ name: `Twin${i}`, address: address(i), own: false }));
  writeFileSync(join(folder, 'twins.h'), twinsHeader(twins, named, sizeOf));
  writeFileSync(join(folder, 'game.c'), [
    '#include "twins.h"',
    ...twins.map((twin, i) => `/** ${twin.name}, 0x${hex8(twin.address)} */\nint ${twin.name}(void) { return ${i + 100}; }`),
    '__attribute__((export_name("call"))) int call(uint32_t address) { int (*f)(void) = (int (*)(void))(uintptr_t)address; return f(); }',
    'TWIN_TABLE',
    '',
  ].join('\n'));
  const codes = new Map(twins.map(twin => [twin.name, twin.address | 1]));
  const out = join(folder, 'game.wasm');
  // as a game's build of twins asks for it (lib/c.mjs): kit_twin exported, for the calls through a pointer to go by
  await buildWasm([join(folder, 'game.c')], out, { folders: [folder], flags: ['-O2', '-Wl,--export-if-defined=kit_twin'], addressOf: () => null, codeOf: each => codes.get(each) ?? null });
  // and an address with no twin stops it naming the address, as the page does (kit/c/game.js, #2244)
  const page = { env: { kit_no_twin: at => { throw new Error(`The game called 0x${hex8(at >>> 0)}, which has no code in it yet.`); } } };
  const { instance } = await WebAssembly.instantiate(readFileSync(out), page);
  return { call: instance.exports.call, memory: instance.exports.memory, twins, folder, out };
}

test('a call through an address of the original reaches its twin, with the twins evenly apart', async () => {
  const { call, twins } = await built('even', i => 0x08000100 + i * 0x40);
  assert.deepEqual(twins.map(twin => call(twin.address | 1)), twins.map((_, i) => i + 100));
});

test('a function of the cartridge with no twin stops the game, though its first bytes are a twin\'s, and a copy in the work memory runs the twin', async () => {
  // Twin0's code is 8 bytes long in the code map, the push and the high registers' saves that start many functions
  const other = 0x08000800, copy = 0x03000100;
  const { call, memory, twins } = await built('copies', i => 0x08000100 + i * 0x40, at => (at === 0x08000100 ? 8 : null));
  const start = [0xF0, 0xB5, 0x57, 0x46, 0x4E, 0x46, 0x45, 0x46];
  memory.grow(Math.ceil((other + 0x100) / 65536) - memory.buffer.byteLength / 65536);
  const bytes = new Uint8Array(memory.buffer);
  for (const at of [twins[0].address, other, copy]) bytes.set(start, at);
  assert.throws(() => call(other | 1), /^Error: The game called 0x08000801, which has no code in it yet\.$/);
  assert.equal(call(copy | 1), 100);
});

test('a twin the game\'s names give without its Thumb bit is reached by its address as memory keeps it', async () => {
  // as Sonic Advance's names give StageBgUpdate_Zone1Acts12, which the game calls through a pointer, at 0803E758
  const { call } = await built('thumb', i => 0x08000100 + i * 0x40, () => null, new Map([['Twin3', 0x080001C0]]));
  assert.equal(call(0x080001C1), 103);
  assert.equal(call(0x080001C0), 103);
});

test('a call through an address with no twin stops the game naming the address', async () => {
  const { call } = await built('none', i => 0x08000100 + i * 0x40);
  assert.throws(() => call(0x08000F01), /^Error: The game called 0x08000F01, which has no code in it yet\.$/);
});

after(() => rmSync(work, { recursive: true, force: true }));

test('and with the twins wherever they are', async () => {
  const { call, twins } = await built('uneven', i => 0x08000100 + i * i * 0x34 + (i % 3) * 0x10);
  assert.deepEqual(twins.map(twin => call(twin.address | 1)), twins.map((_, i) => i + 100));
});

test('a large twin table translates through wasm2c without overflowing the stack', async () => {
  const { call, twins, folder, out } = await built('large', i => 0x08000100 + i * 0x40, () => null, new Map(), 1000);
  assert.equal(call(twins[0].address | 1), 100);
  assert.equal(call(twins[500].address | 1), 600);
  assert.equal(call(twins[999].address | 1), 1099);
  const cOut = join(folder, 'game.c');
  await wasm2c(out, cOut);
  assert.ok(existsSync(cOut));
});
