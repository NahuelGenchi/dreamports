// The stack map (gba/stack-map.mjs), on small functions written here by hand as agbcc writes them. npm run test:stack
// tries it on a program the console's compiler builds. Nothing here is from any game.

import assert from 'node:assert/strict';
import { test } from 'node:test';
import { routineMap, stackMap } from '../gba/stack-map.mjs';


// A function in the assembly agbcc writes, with nothing else around it.
const one = (name, body) => `\t.code\t16\n.text\n\t.align\t2, 0\n\t.globl\t${name}\n\t.type\t ${name},function\n\t.thumb_func\n${name}:\n${body}\n.Lfe_${name}:\n\t.size\t ${name},.Lfe_${name}-${name}\n`;

test('two paths that bring different values to a register give unknown, and agreeing ones keep it', () => {
  const branches = (first, second) => one('f', `\tpush\t{r4, lr}\n\tcmp\tr0, #0\n\tbeq\t.L2\n\tmov\tr4, #${first}\n\tb\t.L3\n.L2:\n\tmov\tr4, #${second}\n.L3:\n\tbl\tg\n\tpop\t{r4}\n\tpop\t{r0}\n\tbx\tr0`);
  const differ = stackMap(branches('0x1', '0x2')).functions.f.calls[0];
  assert.equal(differ.callee, 'g');
  assert.ok(differ.regs.r4.unknown, 'r4 is unknown');
  const agree = stackMap(branches('0x5', '0x5')).functions.f.calls[0];
  assert.deepEqual(agree.regs.r4, { const: 5 });
});

test('a loop that changes a register makes it unknown after, and one it leaves keeps its value', () => {
  const fn = stackMap(one('f', `\tpush\t{r4, r5, lr}\n\tldr\tr5, .L9\n\tmov\tr4, #0x3\n.L2:\n\tsub\tr4, r4, #0x1\n\tcmp\tr4, #0\n\tbgt\t.L2\n\tbl\tg\n\tpop\t{r4, r5}\n\tpop\t{r0}\n\tbx\tr0\n\t.align\t2, 0\n.L9:\n\t.word\tgThing+0x8`)).functions.f;
  assert.ok(fn.calls[0].regs.r4.unknown);
  assert.deepEqual(fn.calls[0].regs.r5, { symbol: 'gThing', add: 8 });
});

test('after a cmp with a number, the way a beq or a bne knows the two equal has the number in the register, and no other way', () => {
  const fn = stackMap(one('f', [
    '\tpush\t{r4, lr}', '\tldr\tr4, [r0]',
    '\tcmp\tr4, #0x1', '\tbeq\t.L2', '\tcmp\tr4, #0x3', '\tbne\t.L3',
    '\tbl\tg', '\tb\t.L4',
    '.L2:', '\tbl\th', '\tb\t.L4',
    // an instruction between the cmp and the branch may set the flags itself
    '.L3:', '\tcmp\tr4, #0x5', '\tadd\tr1, r1, #0x1', '\tbeq\t.L6', '\tb\t.L4',
    '.L6:', '\tbl\tk',
    '.L4:', '\tbl\tm',
    // a branch to the next instruction goes there either way
    '\tcmp\tr4, #0x7', '\tbeq\t.L7', '.L7:', '\tbl\tn',
    '\tpop\t{r4}', '\tpop\t{r0}', '\tbx\tr0',
  ].join('\n'))).functions.f;
  const at = callee => fn.calls.find(c => c.callee === callee).regs.r4;
  assert.deepEqual(at('g'), { const: 3 }, 'a bne falls through');
  assert.deepEqual(at('h'), { const: 1 }, 'a beq goes to its label');
  assert.ok(at('k').unknown, 'with an add between');
  assert.ok(at('m').unknown, 'where the ways meet');
  assert.ok(at('n').unknown, 'with both ways to the same place');
});

test('a swi leaves r2, a function says which of r1 to r3 it leaves, and a call of another file\'s that leaves r2 keeps it', () => {
  const stub = stackMap(one('s', '\tswi\t6\n\tbx\tlr')).functions.s;
  assert.deepEqual(stub.leaves, [2]);
  assert.deepEqual(stackMap(one('w', '\tmov\tr2, #0\n\tswi\t5\n\tbx\tlr')).functions.w.leaves, []);
  const caller = keeps => stackMap(one('f', '\tpush\t{r4, lr}\n\tldr\tr2, .L9\n\tbl\ts\n\tbl\tg\n\tpop\t{r4}\n\tpop\t{r0}\n\tbx\tr0\n\t.align\t2, 0\n.L9:\n\t.word\tgThing'), { keeps }).functions.f.calls;
  assert.deepEqual(caller(new Map([['s', [2]]]))[1].args.r2, { symbol: 'gThing', add: 0 }, 'kept through s');
  assert.ok(caller(new Map())[1].args.r2.unknown, 'changed by any other call');
});

test('a high register saved through a low one is pushed as itself, and the frame is what comes after', () => {
  const fn = stackMap(one('f', `\tpush\t{r7, lr}\n\tmov\tr7, r8\n\tpush\t{r7}\n\tsub\tsp, sp, #0x8\n\tmov\tr8, r0\n\tadd\tr1, sp, #0x4\n\tstr\tr1, [sp]\n\tbl\tg\n\tadd\tsp, sp, #0x8\n\tpop\t{r3}\n\tmov\tr8, r3\n\tpop\t{r7}\n\tpop\t{r0}\n\tbx\tr0`)).functions.f;
  assert.deepEqual(fn.pushes, [{ reg: 'r7', slot: -8 }, { reg: 'lr', slot: -4 }, { reg: 'r8', slot: -12 }]);
  assert.equal(fn.frame, 8);
  assert.deepEqual(fn.stores.map(s => [s.fbreg, s.value]), [[0, { sp: 4 }]]);
  // r7 holds the caller's r8, which no C gives; r8 holds an unnamed r0
  assert.equal(fn.calls[0].regs.r7.caller, 'r8');
  assert.ok(fn.calls[0].regs.r8.unknown);
});

test('a register one load wrote last says that load and what it read through, and one two loads may have written says none', () => {
  const fn = stackMap(one('f', [
    '\tpush\t{r4, lr}', '\tldr\tr0, .L9', '\tldr\tr0, [r0]', '\tldrh\tr4, [r0, #0x6]', '\tbl\tg',
    '\tcmp\tr0, #0', '\tbeq\t.L2', '\tmov\tr1, #0x8', '\tldr\tr4, [r0, r1]',
    '.L2:', '\tbl\th', '\tpop\t{r4}', '\tpop\t{r0}', '\tbx\tr0', '\t.align\t2, 0', '.L9:', '\t.word\tgThing',
  ].join('\n'))).functions.f;
  const { r4 } = fn.calls[0].loads;
  assert.deepEqual([r4.bytes, r4.signed, r4.offset, r4.base.reg, r4.base.value], [2, false, 6, 'r0', { unknown: 'a load from memory' }]);
  assert.deepEqual(r4.base.loaded, { symbol: 'gThing', add: 0 }, 'a pointer read from its name\'s own address');
  assert.deepEqual(fn.calls[1].loads, {}, 'either load may have written it');
});

test('a register a load wrote says that load and the number added to it since, and no load after any other change', () => {
  const body = change => one('f', [
    '\tpush\t{r4, lr}', '\tldr\tr4, [r0, #0x4]', ...change, '\tbl\tg',
    '\tpop\t{r4}', '\tpop\t{r0}', '\tbx\tr0', '\t.align\t2, 0', '.L9:', '\t.word\t0x3000031',
  ].join('\n'));
  assert.equal(stackMap(body([])).functions.f.calls[0].loads.r4.offset, 4, 'the load itself');
  assert.equal(stackMap(body(['\tadd\tr4, r4, #0'])).functions.f.calls[0].loads.r4.offset, 4, 'adding 0 keeps it');
  for (const [plus, ...change] of [[0x3000031, '\tldr\tr1, .L9', '\tadd\tr4, r4, r1'], [0x3000031, '\tldr\tr1, .L9', '\tadd\tr4, r1, r4'], [8, '\tadd\tr4, r4, #0x8'], [-1, '\tsub\tr4, r4, #0x1'], [7, '\tadd\tr4, r4, #0x8', '\tsub\tr4, r4, #0x1']]) {
    const call = stackMap(body(change)).functions.f.calls[0];
    assert.deepEqual([call.loads.r4.offset, call.loads.r4.plus], [4, plus], change.join(' '));
    assert.ok(call.regs.r4.unknown, change.join(' '));
  }
  for (const change of [['\tadd\tr4, r4, r0'], ['\tldr\tr1, .L9', '\tsub\tr4, r1, r4'], ['\tneg\tr4, r4'], ['\tmvn\tr4, r4'], ['\tadd\tr4, r4, #0x8', '\tneg\tr4, r4']]) {
    const call = stackMap(body(change)).functions.f.calls[0];
    assert.deepEqual(call.loads, {}, change.join(' '));
    assert.ok(call.regs.r4.unknown, change.join(' '));
  }
});

test('a routine in assembly from a table: its pushes and stores from where it started, its calls and what pairs them', () => {
  const table = [
    '\t.syntax unified',
    '@ dp:fixed 0x3000000 + 0x7FF0',
    '\t.text',
    '\t.thumb_func',
    '\t.type r, function',
    '@ dp:args r0=thing',
    'r:',
    '\tpush {r0, lr}',
    '\tldr r1, kept',
    '\tldr r1, [r1]',
    '\tpush {r1}',
    '\tbl g @ dp:call thing->go @ dp:value r4=count',
    '\tpop {r1}',
    '\tpop {r0}',
    '\tpush {r4-r7}',
    '\tstr r2, [sp] @ dp:value total',
    '\tbl local @ dp:call other',
    '\tadd sp, 16',
    '\tpop {r3}',
    'local:',
    '\tbx r3 @ dp:return',
    '\t.align 2, 0',
    'kept: .word 0x3000000 + 0x7FF0',
    '\t.size r, .-r',
  ].join('\n');
  const r = routineMap(table).routines.r;
  assert.deepEqual(r.args, { r0: 'thing' });
  const writes = r.instrs.flatMap(ins => ins.writes);
  // the parameter and the way back, a word nothing writes, the caller's r4 to r7 after the pops, and the C's total
  assert.deepEqual(writes.map(w => [w.slot, w.value.param ?? w.value.caller ?? w.value.load ?? w.value.c]), [[-8, 'thing'], [-4, 'lr'], [-12, 0x03007FF0], [-20, 'r4'], [-16, 'r5'], [-12, 'r6'], [-8, 'r7'], [-20, 'total']]);
  const calls = r.instrs.filter(ins => ins.anchor?.kind === 'call');
  // a bl to a label of its own the table pairs with a call is one, made where its stack pointer is then
  assert.deepEqual(calls.map(ins => [ins.anchor.text, ins.sp]), [['thing->go', -12], ['other', -20]]);
  assert.deepEqual(calls[0].regs.r4, { c: 'count', pointer: false });
  // what the pop gives back is what was pushed, as nothing else reaches the routine's frame
  assert.deepEqual(calls[1].regs.r0, { param: 'thing' });
  assert.equal(r.instrs.at(-1).anchor.kind, 'return');
});

test('entry-block stores before any branch or call are marked entry, while later stores are not', () => {
  const fn = stackMap(one('f', [
    '\tpush\t{r4, lr}', '\tsub\tsp, sp, #0x8',
    '\tstr\tr0, [sp, #0x4]',
    '\tcmp\tr0, #0', '\tbeq\t.L2',
    '\tstr\tr1, [sp]',
    '.L2:', '\tbl\tg',
    '\tstr\tr0, [sp, #0x4]',
    '\tadd\tsp, sp, #0x8', '\tpop\t{r4}', '\tpop\t{r0}', '\tbx\tr0',
  ].join('\n'))).functions.f;
  assert.deepEqual(fn.stores.map(s => [s.fbreg, !!s.entry]), [[4, true], [0, false], [4, false]]);
});

test('a byte load from a symbol tracks a read and register shift while keeping loads for mutable structs', () => {
  const fn = stackMap(one('f', [
    '\tpush\t{r4, lr}',
    '\tldr\tr1, .L9', '\tldrb\tr2, [r1, #0x1c]',
    '\tmov\tr4, #0x3', '\tlsl\tr4, r2',
    '\tldrh\tr5, [r1, #0x6]',
    '\tbl\tg',
    '\tpop\t{r4}', '\tpop\t{r0}', '\tbx\tr0',
    '\t.align\t2, 0', '.L9:', '\t.word\tgInfo',
  ].join('\n'))).functions.f;
  assert.deepEqual(fn.calls[0].regs.r4, {
    shift: 'lsl',
    value: { const: 3 },
    by: { read: { symbol: 'gInfo', add: 28 }, bytes: 1, signed: false },
  });
  assert.deepEqual(fn.calls[0].regs.r5, { read: { symbol: 'gInfo', add: 6 }, bytes: 2, signed: false });
  assert.deepEqual(fn.calls[0].loads.r5.base.value, { symbol: 'gInfo', add: 0 });
});
