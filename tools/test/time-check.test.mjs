// `prove --time`'s comparison (tools/lib/time-check.mjs), on made-up frames: the original's instructions beside those a
// Dreamport's clock was told, which it has to line up, an instruction at a time, through loops and untold stretches.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { compareTimes, describeTimes, instructionsOf } from '../lib/time-check.mjs';

// a frame's instructions from a list of addresses, each starting `cost` cycles after the one before
const frame = (addresses, start = 1000, cost = 2) => addresses.map((at, i) => ({ at, when: start + i * cost }));
const thumb = (from, count) => Array.from({ length: count }, (_, i) => (from + i * 2) | 1);
const functions = [{ key: '08000100', address: 0x08000100, size: 0x40 }, { key: '08000200', address: 0x08000200, size: 0x40, twin: 'src/two.c:9' }];
const functionOf = at => functions.find(f => at >= f.address && at < f.address + f.size) ?? null;

test('reads the three words of each instruction, the time a 64-bit number', () => {
  const words = Uint32Array.from([0x08000101, 5, 1, 0x03000004, 7, 0]);
  assert.deepEqual(instructionsOf(words), [{ at: 0x08000101, when: 2 ** 32 + 5 }, { at: 0x03000004, when: 7 }]);
});

test('the same frame on both sides has nothing to say', () => {
  const original = frame(thumb(0x08000100, 20));
  const compared = compareTimes(original, original.map(each => ({ ...each })), functionOf);
  assert.equal(compared.both, 20);
  assert.deepEqual(compared.untimed, []);
  assert.equal(compared.elsewhere, null);
  assert.equal(compared.earlier, null);
  assert.ok(describeTimes(compared, 7, functionOf).some(line => line.includes('told every instruction')));
});

test('a stretch the clock was never told is the untold function, with its cycles', () => {
  // the first function calls the second, whose 10 instructions aren't timed, and goes on
  const original = frame([...thumb(0x08000100, 5), ...thumb(0x08000200, 10), ...thumb(0x0800010A, 5)]);
  const told = [...original.slice(0, 5), ...original.slice(15).map(each => ({ ...each, when: each.when - 20 }))];
  const compared = compareTimes(original, told, functionOf);
  assert.equal(compared.both, 10);
  assert.equal(compared.untimed.length, 1);
  assert.equal(compared.untimed[0].function.key, '08000200');
  assert.equal(compared.untimed[0].instructions, 10);
  assert.equal(compared.untimed[0].cycles, 20);
  assert.equal(compared.firstUntimed.at, 0x08000201);
  // the clock is 20 cycles behind from the first instruction after the untold stretch
  assert.equal(compared.earlier.at, 0x0800010B);
  assert.equal(compared.elsewhere, null);
  assert.ok(describeTimes(compared, 7, functionOf).some(line => line.includes('src/two.c:9')));
});

test('a loop the clock was told fewer times lines up on the way out, not on an earlier turn', () => {
  // a loop of three instructions that the original runs four times and the clock's C twice, then the way out
  const turn = thumb(0x08000110, 3), out = thumb(0x08000116, 4);
  const original = frame([...turn, ...turn, ...turn, ...turn, ...out]);
  const told = frame([...turn, ...turn, ...out]);
  const compared = compareTimes(original, told, functionOf);
  assert.equal(compared.untimed.reduce((sum, u) => sum + u.instructions, 0), 6);
  assert.equal(compared.both, 10);
  assert.equal(compared.elsewhere, null);
});

test('an instruction the original never ran there is where the two go different ways', () => {
  const original = frame(thumb(0x08000100, 8));
  const told = frame([...thumb(0x08000100, 4), 0x08000131, ...thumb(0x08000108, 4)]);
  const compared = compareTimes(original, told, functionOf);
  assert.deepEqual(compared.elsewhere, { after: 0x08000107, told: 0x08000131, original: 0x08000109, index: 4 });
  assert.equal(compared.both, 8);
  assert.deepEqual(compared.untimed, []);
});

test('code outside the code map is told apart by where it runs', () => {
  const original = frame([...thumb(0x08000100, 2), 0x03000300, 0x03000304, 0x08000F00 | 1, ...thumb(0x08000104, 2)]);
  const told = [...original.slice(0, 2), ...original.slice(5)];
  const compared = compareTimes(original, told, functionOf);
  assert.deepEqual(compared.untimed.map(u => [u.where, u.instructions]).sort(), [['outside the code map, in the cartridge', 1], ['outside the code map, in the work memory', 2]]);
});
