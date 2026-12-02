// Tests of `npm run dp -- notes` search matching, relevance capping, and --check.
// Run with: node --test tools/test/notes.test.mjs
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { test } from 'node:test';
import { searchNotes } from '../notes.mjs';

const note = (name, title, about, text) => ({
  name,
  path: `games/test/notes/${name}.md`,
  title,
  about,
  proof: ['proved in test'],
  text,
});

test('searchNotes uses token boundaries so short words and numbers avoid substring noise', () => {
  const notes = [
    note('char', 'Character select cursor', ['character-select'], 'Handles character selection.'),
    note('ngh-1', 'Neo Green Hill act 1', ['Neo Green Hill Zone act 1'], 'Act 1 starts at 0x08001234.'),
    note('hex-only', 'Sound register timing', ['sound'], 'Write to 0x08012340 at frame 120.'),
  ];
  assert.deepEqual(searchNotes(notes, ['act', '1']).matches.map(n => n.name), ['ngh-1']);
  assert.deepEqual(searchNotes(notes, ['1']).matches.map(n => n.name), ['ngh-1']);
  assert.deepEqual(searchNotes(notes, ['0x08012340']).matches.map(n => n.name), ['hex-only']);
  assert.deepEqual(searchNotes(notes, ['08012340']).matches.map(n => n.name), ['hex-only']);
});

test('searchNotes ranks multi-hit matches first and filters single-hit noise above the cap', () => {
  const notes = [
    note('best', 'Neo Green Hill act 1 rings', ['Neo Green Hill'], 'Neo Green Hill act 1 ring layout.'),
    note('good', 'Neo Green Hill enemies', ['Neo Green Hill'], 'Neo Green Hill crabs.'),
    ...Array.from({ length: 6 }, (_, i) => note(`noise-${i}`, `Act ${i} palette`, ['other'], `Other act ${i} note.`)),
  ];
  const { matches } = searchNotes(notes, ['Neo', 'Green', 'Hill', 'act', '1']);
  assert.deepEqual(matches.map(n => n.name), ['best', 'good']);
});

test('notes CLI caps full output at 6 matches, supports --all, and prints compact zero-match output', () => {
  const run = (...args) => spawnSync(process.execPath, ['tools/dp.mjs', 'notes', ...args], { encoding: 'utf8' });

  const ngh = run('sonic-advance', 'Neo', 'Green', 'Hill', 'act', '1');
  assert.equal(ngh.status, 0);
  assert.ok(Buffer.byteLength(ngh.stdout) < 12_000, `expected <12KB, got ${Buffer.byteLength(ngh.stdout)}`);

  const zero = run('sonic-advance', '0x08012340');
  assert.equal(zero.status, 0);
  assert.ok(Buffer.byteLength(zero.stdout) < 400, `expected compact zero-match, got ${Buffer.byteLength(zero.stdout)}`);
  assert.match(zero.stdout, /None of the \d+ notes .* mentions 0x08012340/);

  const allMatches = run('sonic-advance', 'act', '--all');
  assert.equal(allMatches.status, 0);
  assert.doesNotMatch(allMatches.stdout, /Narrow the words/);

  const checked = run('--check');
  assert.equal(checked.status, 0);
});
