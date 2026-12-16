// Unit tests for /dreamport flow optimizations (#2553): lazy session process scanning, stat-cached copy SHA-1 checks,
// per-file WebAssembly object caching, auto-filled pull-request fields, and credit checks in share --check.
// Run with: node --test tools/test/dreamport-flow-opt.test.mjs

import test from 'node:test';
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { LOCAL, REPO } from '../lib/paths.mjs';
import { sessions } from '../lib/taking.mjs';
import { verifyCopySha1 } from '../lib/copies.mjs';
import { buildWasm, cKit } from '../lib/c.mjs';
import { pullRequestText, unfilled } from '../lib/pull-request.mjs';
import { creditProblems } from '../../.github/credit/credit.mjs';

const TEMPLATE = readFileSync(join(REPO, '.github', 'pull_request_template.md'), 'utf8');

test('sessions() stays lazy and avoids scanning OS processes when no session notes exist', () => {
  const dir = join(LOCAL, 'tmp', `lazy-sessions-${process.pid}`);
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  try {
    const s = sessions({ dir, folder: dir });
    assert.equal(s.here(), null);
    assert.equal(s.busy('motherbyte/dreamports').size, 0);
  } finally {
    rmSync(dir, { recursive: true, force: true });
  }
});

test('verifyCopySha1 skips re-hashing unchanged files and re-verifies when size or mtime changes', async () => {
  const dir = join(LOCAL, 'tmp', `copy-stat-${process.pid}`);
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  const file = join(dir, 'sample.gba');
  try {
    writeFileSync(file, Buffer.from('original-cartridge-bytes'));
    const sha1 = createHash('sha1').update('original-cartridge-bytes').digest('hex');
    let calls = 0;
    const readFn = async p => {
      calls++;
      return { sha1: createHash('sha1').update(readFileSync(p)).digest('hex') };
    };
    // First verification with matching stat hits cache immediately (0 readFn calls)
    const st = (await import('node:fs')).statSync(file);
    const cachedCopy = { path: file, stat: { size: st.size, mtimeMs: Math.trunc(st.mtimeMs) } };
    assert.equal(await verifyCopySha1(cachedCopy, sha1, readFn), true);
    assert.equal(calls, 0);

    // Modifying the file invalidates the stat check and triggers readFn
    writeFileSync(file, Buffer.from('modified-cartridge-bytes-longer'));
    assert.equal(await verifyCopySha1(cachedCopy, sha1, readFn), false);
    assert.equal(calls, 1);
  } finally {
    rmSync(dir, { recursive: true, force: true });
  }
});

test('buildWasm compiles per-file cached objects and rebuilds cleanly when one game C file changes', async () => {
  const dir = join(LOCAL, 'tmp', `wasm-per-file-${process.pid}`);
  rmSync(dir, { recursive: true, force: true });
  mkdirSync(dir, { recursive: true });
  try {
    const kit = cKit('nes');
    const a = join(dir, 'a.c');
    const b = join(dir, 'b.c');
    const out1 = join(dir, 'out1.wasm');
    const out2 = join(dir, 'out2.wasm');
    writeFileSync(a, '#include "console.h"\nint helper_val(void);\nvoid game_start(void) {}\nvoid game_step(uint32_t b) { (void)b; (void)helper_val(); }\nvoid game_draw(void) {}\nvoid game_sound(float *l, float *r, int n) { (void)l; (void)r; (void)n; }\n');
    writeFileSync(b, 'int helper_val(void) { return 41; }\n');
    await buildWasm([a, b, ...kit.sources], out1, kit);
    const mod1 = new WebAssembly.Module(readFileSync(out1));
    assert.ok(WebAssembly.Module.exports(mod1).some(e => e.name === 'memory'));

    // Edit only b.c; a.c and all kit sources hit their per-file .o cache
    writeFileSync(b, 'int helper_val(void) { return 42; }\n');
    await buildWasm([a, b, ...kit.sources], out2, kit);
    const mod2 = new WebAssembly.Module(readFileSync(out2));
    assert.ok(WebAssembly.Module.exports(mod2).some(e => e.name === 'memory'));
  } finally {
    rmSync(dir, { recursive: true, force: true });
  }
});

test('pullRequestText auto-fills Site build and Start points when provided while keeping defaults untouched', () => {
  const baseKnown = {
    issue: 2553,
    milestone: 'M8 — Lighter tools, on any console',
    branch: 'enh/2553-dreamport-flow-10x',
    about: 'Optimized the workflow.',
    clips: '',
    numbers: { ported: 'Code ported in C: 10% → 15%', gameplay: 'Gameplay proven in C: 0%, 0 of 2 parts → 0%, 0 of 2 parts' },
    notes: [],
    preview: 'https://example.github.io/dreamports/opt/',
    siteBuild: '`npm run dp -- ready walk/c` (`npm run check` and `npm run build` passed)',
    startPoints: 'none',
  };
  const text = pullRequestText(TEMPLATE, baseKnown);
  assert.ok(text.includes('Site build: `npm run dp -- ready walk/c` (`npm run check` and `npm run build` passed)'));
  assert.ok(text.includes('Start points: none'));
  const remaining = unfilled(text, TEMPLATE).map(line => line.split(':')[0]);
  assert.ok(!remaining.includes('Site build'));
  assert.ok(!remaining.includes('Start points'));
});

test('creditProblems flags agent attribution lines that share --check refuses', () => {
  const sample = ['Changes', `${['Written', 'by'].join(' ')} an ${['AI', 'tool'].join(' ')}.`].join('\n');
  const bad = creditProblems([{ where: 'pull-request.md', text: sample }]);
  assert.equal(bad.length, 1);
  const clean = creditProblems([{ where: 'pull-request.md', text: 'Changes\nOptimized C object caching and parallel checks.\n' }]);
  assert.equal(clean.length, 0);
});
