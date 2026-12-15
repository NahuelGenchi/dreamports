// The branches a reading across a whole function decides (tools/lib/decided-across.mjs), through a table in the
// cartridge at an index of a few bits and through the function's own stack across a loop, and the words pointing into
// a function's middle that may be set aside (tools/lib/words-into.mjs). Made-up Thumb code and data stand in for a
// game's.

import { test } from 'node:test';
import assert from 'node:assert/strict';
import { decidedAcross } from '../lib/decided-across.mjs';
import { wordsSetAside } from '../lib/words-into.mjs';

const BASE = 0x08000000;
// a made-up cartridge: halfwords of code from 0, then words and bytes where they're put
function cartridge(code, size = 0x100) {
  const rom = new Uint8Array(size), view = new DataView(rom.buffer);
  code.forEach((op, i) => view.setUint16(2 * i, op, true));
  return { rom, view, word: (at, value) => view.setUint32(at, value >>> 0, true), bytes: (at, list) => rom.set(list, at) };
}
const decided = (made, size, targets = new Map(), options = {}) => decidedAcross(made.rom.subarray(0, size), BASE, made.rom, targets, options).map(d => [d.address - BASE, d.way]);

// ldrh r0, [r1]   mov r2, #3   and r2, r0   ldr r3, =table   add r3, r3, r2   ldrb r0, [r3]   cmp r0, #0   beq   bx lr
// bx lr, then the table's address at 0x14 and the table at 0x18
const LOOKUP = [0x8808, 0x2203, 0x4002, 0x4B03, 0x189B, 0x7818, 0x2800, 0xD000, 0x4770, 0x4770];
function lookup(table) {
  const made = cartridge(LOOKUP);
  made.word(0x14, BASE + 0x18);
  made.bytes(0x18, table);
  return made;
}

test('a byte of a table at an index of two bits decides a branch when none of the four is 0', () => {
  assert.deepEqual(decided(lookup([1, 2, 3, 4]), 0x14), [[0x0E, 'taken']]);
  assert.deepEqual(decided(lookup([1, 0, 3, 4]), 0x14), [], 'one of them 0: either way');
});

test('two bytes read at the same index stay together', () => {
  // ldrh r0, [r1]   mov r2, #3   and r2, r0   lsl r2, r2, #1   ldr r3, =pairs   add r3, r3, r2   ldrb r0, [r3]
  // ldrb r4, [r3, #1]   cmp r4, #0   beq 0x1C   cmp r0, #0   beq 0x1A   bx lr   bx lr   bx lr: a width of 0 only with a
  // height of 0, which goes the other way first
  const made = cartridge([0x8808, 0x2203, 0x4002, 0x0052, 0x4B05, 0x189B, 0x7818, 0x785C, 0x2C00, 0xD003, 0x2800, 0xD000, 0x4770, 0x4770, 0x4770]);
  made.word(0x20, BASE + 0x24);
  made.bytes(0x24, [8, 8, 16, 8, 0, 0, 8, 16]);
  assert.deepEqual(decided(made, 0x20), [[0x16, 'taken']]);
  made.bytes(0x24, [8, 8, 16, 8, 0, 4, 8, 0]);
  assert.deepEqual(decided(made, 0x20), [], 'a width of 0 with a height of 4, and a height of 0: either way, both');
});

// push {lr}   sub sp, #8   ldrh r0, [r1]   mov r2, #3   and r2, r0   ldr r3, =table   add r3, r3, r2   ldrb r0, [r3]
// str r0, [sp, #4]   mov r5, #4   ldr r6, =0x06000000, then a loop: strh r0, [r6]   add r6, #2   ldr r0, [sp, #4]
// cmp r0, #0   beq out   sub r5, #1   cmp r5, #0   bne loop; out: add sp, #8   pop {pc}; the numbers at 0x2C and 0x30, the
// table at 0x34. `pointer`, when given, replaces the load of the video memory's address with a load through r1.
function slotAcrossALoop({ pointer = false, call = false } = {}) {
  const code = [0xB500, 0xB082, 0x8808, 0x2203, 0x4002, 0x4B08, 0x189B, 0x7818, 0x9001, 0x2504, pointer ? 0x684E : 0x4E06,
    0x8030, 0x3602, 0x9801, 0x2800, 0xD003, 0x3D01, 0x2D00, 0xD1F7, 0x46C0, 0xB002, 0xBD00];
  // a call out of the function, in the place of the store and the add
  if (call) code.splice(11, 2, 0xF000, 0xF873);
  const made = cartridge(code);
  made.word(0x2C, BASE + 0x34);
  made.word(0x30, 0x06000000);
  made.bytes(0x34, [1, 2, 3, 4]);
  return made;
}

test('a value kept on the stack across a loop that writes the video memory still decides', () => {
  assert.deepEqual(decided(slotAcrossALoop(), 0x2C), [[0x1E, 'taken']]);
});

test('a write through a pointer the code can\'t follow, or a call, in the loop leaves the slot unknown', () => {
  assert.deepEqual(decided(slotAcrossALoop({ pointer: true }), 0x2C), []);
  assert.deepEqual(decided(slotAcrossALoop({ call: true }), 0x2C).filter(([at]) => at === 0x1E), []);
});

test('something arriving in the loop from elsewhere leaves it undecided, unless it\'s a word set aside', () => {
  const made = slotAcrossALoop();
  const into = new Map([[BASE + 0x16, new Set(['word'])]]);
  assert.deepEqual(decided(made, 0x2C, into), []);
  assert.deepEqual(decided(made, 0x2C, into, { aside: new Map([[BASE + 0x16, [{ at: BASE + 0xC0, value: BASE + 0x17 }]]]) }), [[0x1E, 'taken']]);
  const from = new Map([[BASE + 0x16, new Set([BASE + 0x80])]]);
  assert.deepEqual(decided(made, 0x2C, from, { aside: new Map([[BASE + 0x16, [{ at: BASE + 0xC0, value: BASE + 0x17 }]]]) }), [], 'a branch from another function isn\'t a word');
});

test('a DMA the function starts onto its slot leaves it unknown, and one onto the video memory doesn\'t', () => {
  // the loop of slotAcrossALoop with its strh replaced by a DMA of channel 3 to r6: ldr r7, =0x040000D4   str r6, [r7, #4]
  // ldr r4, =0x80000001   str r4, [r7, #8], and r6 the video memory's or the slot's place
  const build = ontoSlot => {
    const code = [0xB500, 0xB082, 0x8808, 0x2203, 0x4002, 0x4B0B, 0x189B, 0x7818, 0x9001, 0x2504, ontoSlot ? 0xAE01 : 0x4E09,
      0x4F0A, 0x607E, 0x4C0A, 0x60BC, 0x9801, 0x2800, 0xD003, 0x3D01, 0x2D00, 0xD1F5, 0x46C0, 0xB002, 0xBD00];
    const made = cartridge(code);
    made.word(0x38, BASE + 0x48);
    made.word(0x3C, 0x06000000);
    made.word(0x40, 0x040000D4);
    made.word(0x44, 0x80000001);
    made.bytes(0x48, [1, 2, 3, 4]);
    return made;
  };
  assert.deepEqual(decided(build(false), 0x30), [[0x22, 'taken']]);
  assert.deepEqual(decided(build(true), 0x30), []);
});

test('an inner loop read a turn at a time inside an outer one of many turns keeps the slot across both', () => {
  // push {lr}   sub sp, #8   ldrh r0, [r1]   mov r2, #3   and r2, r0   ldr r3, =table   add r3, r3, r2   ldrb r0, [r3]
  // str r0, [sp, #4]   mov r5, #0; outer: ldr r6, =0x06000000   mov r4, #4; inner: strh r0, [r6]   add r6, #2
  // ldr r0, [sp, #4]   cmp r0, #0   beq out   sub r4, #1   cmp r4, #0   bne inner   add r5, #1   cmp r5, #200   bcc outer;
  // out: add sp, #8   pop {pc}. The outer loop's 200 turns pass the ways a place keeps apart, the inner loop's 4 don't:
  // the inner loop's place in the video memory stays where its 4 turns take it, and nothing reaches the stack
  const made = cartridge([0xB500, 0xB082, 0x8808, 0x2203, 0x4002, 0x4B0A, 0x189B, 0x7818, 0x9001, 0x2500, 0x4E08, 0x2404,
    0x8030, 0x3602, 0x9801, 0x2800, 0xD006, 0x3C01, 0x2C00, 0xD1F7, 0x3501, 0x2DC8, 0xD3F2, 0x46C0, 0xB002, 0xBD00]);
  made.word(0x34, BASE + 0x3C);
  made.word(0x38, 0x06000000);
  made.bytes(0x3C, [1, 2, 3, 4]);
  assert.deepEqual(decided(made, 0x34), [[0x20, 'taken']]);
  made.bytes(0x3C, [1, 0, 3, 4]);
  assert.deepEqual(decided(made, 0x34), [], 'one of them 0: either way');
});

test('a loop whose counter has no bound ends, though its turns come round with two keys in turn', () => {
  // mov r4, #0; counted: cmp r4, #4   beq out   add r4, #1   cmp r4, #3   bcc counted   mov r5, #0   mov r3, #0
  // mov r2, #1; unbounded: eor r3, r2   add r5, #1   ldr r0, [r1]   cmp r5, r0   blt unbounded; out: bx lr. The second
  // loop counts up to a number nothing says, and r3 is 0 and 1 in turn, so no turn comes round as the one before it
  // left: the reading still has to end, for the first loop's count, 0 to 2, never to be 4
  const made = cartridge([0x2400, 0x2C04, 0xD00A, 0x3401, 0x2C03, 0xD3FA, 0x2500, 0x2300, 0x2201, 0x4053, 0x3501, 0x6808, 0x4285, 0xDBFA, 0x4770]);
  assert.deepEqual(decided(made, 0x1E, new Map(), { budget: 200000 }), [[0x04, 'taken']]);
});

test('a word into a function\'s middle is set aside only when nothing in the cartridge refers to it', () => {
  const made = cartridge([0x2000, 0x2800, 0xD000, 0x4770, 0x4770], 0x200);
  const functions = [{ address: BASE, size: 0x0A }];
  made.word(0x100, BASE + 0x05);
  assert.deepEqual([...wordsSetAside(made.rom, functions)], [[BASE + 0x04, [{ at: BASE + 0x100, value: BASE + 0x05 }]]]);
  // even, it isn't a Thumb address
  made.word(0x100, BASE + 0x04);
  assert.equal(wordsSetAside(made.rom, functions).size, 0);
  // beside another address, it's in a table of them
  made.word(0x100, BASE + 0x05);
  made.word(0x104, BASE + 0x1F0);
  assert.equal(wordsSetAside(made.rom, functions).size, 0);
  // a word holding its address refers to it
  made.word(0x104, 0);
  made.word(0x180, BASE + 0x100);
  assert.equal(wordsSetAside(made.rom, functions).size, 0);
});

test('a branch entered only when a byte is 3 or 5 decides a later test against 1', () => {
  // ldrb r2, [r0]   cmp r2, #3   beq join   cmp r2, #5   beq join   bx lr
  // join: cmp r2, #1   bls out   mov r0, #1   bx lr; out: mov r0, #0   bx lr
  const made = cartridge([0x7802, 0x2A03, 0xD002, 0x2A05, 0xD000, 0x4770, 0x2A01, 0xD901, 0x2001, 0x4770, 0x2000, 0x4770]);
  assert.deepEqual(decided(made, 0x18), [[0x0E, 'taken']]);
  // when 0 is one of the two values, the test against 1 can go either way
  const withZero = cartridge([0x7802, 0x2A00, 0xD002, 0x2A05, 0xD000, 0x4770, 0x2A01, 0xD901, 0x2001, 0x4770, 0x2000, 0x4770]);
  assert.deepEqual(decided(withZero, 0x18), []);
  // and the same when the value was unknown before the two comparisons
  const unknown = cartridge([0x1C02, 0x2A03, 0xD002, 0x2A05, 0xD000, 0x4770, 0x2A01, 0xD901, 0x2001, 0x4770, 0x2000, 0x4770]);
  assert.deepEqual(decided(unknown, 0x18), [[0x0E, 'taken']]);
});

test('a range compared with a number decides higher, lower-or-same, greater and less-or-equal', () => {
  // mov r2, #0   ldrsh or ldrh r0   ldr r3, =limit   cmp r0, r3   the branch   bx lr   bx lr, then the limit at 0x10
  const compared = (load, condition, limit) => {
    const made = cartridge([0x2200, load, 0x4B02, 0x4298, 0xD000 | condition << 8, 0x4770, 0x4770]);
    made.word(0x10, limit);
    return decided(made, 0x0E);
  };
  const HI = 8, LS = 9, GT = 12, LE = 13, SIGNED = 0x5E88, UNSIGNED = 0x8808;
  // a signed halfword is -0x8000 to 0x7FFF
  assert.deepEqual(compared(SIGNED, LE, 0x7FFF), [[0x08, 'not taken']]);
  assert.deepEqual(compared(SIGNED, GT, 0x7FFF), [[0x08, 'taken']]);
  assert.deepEqual(compared(SIGNED, LE, -0x8001), [[0x08, 'taken']]);
  assert.deepEqual(compared(SIGNED, GT, -0x8001), [[0x08, 'not taken']]);
  for (const limit of [0x7FFE, -0x8000]) for (const way of [LE, GT]) assert.deepEqual(compared(SIGNED, way, limit), [], 'either way');
  // an unsigned one is 0 to 0xFFFF
  assert.deepEqual(compared(UNSIGNED, LS, 0xFFFF), [[0x08, 'not taken']]);
  assert.deepEqual(compared(UNSIGNED, HI, 0xFFFF), [[0x08, 'taken']]);
  for (const limit of [0xFFFE, 0]) for (const way of [LS, HI]) assert.deepEqual(compared(UNSIGNED, way, limit), [], 'either way');
  // a signed one as an unsigned number is either small or very big, so it's never ruled out by its signed range
  for (const way of [LS, HI]) assert.deepEqual(compared(SIGNED, way, 0x7FFF), [], 'either way');
});
