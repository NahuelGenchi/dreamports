// Where a task's branch is on this computer (lib/branches.mjs), and the one-at-a-time lock of prove, ready and
// update (lib/lock.mjs), on a made-up repository with worktrees and made-up processes (#2440).
// Run with: node --test tools/test/branches.test.mjs

import test, { after } from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { LOCAL } from '../lib/paths.mjs';
import { branchOf, elsewhereText } from '../lib/branches.mjs';
import { lock, versionIn } from '../lib/lock.mjs';
import { chainOf, handOut, sessions } from '../lib/taking.mjs';
import { whatToTake } from '../lib/take.mjs';

mkdirSync(join(LOCAL, 'tmp'), { recursive: true });
const root = mkdtempSync(join(LOCAL, 'tmp', 'branches-'));
after(() => rmSync(root, { recursive: true, force: true, maxRetries: 5 }));

const git = (cwd, ...args) => {
  const ran = spawnSync('git', ['-c', 'user.name=Someone', '-c', 'user.email=someone@example.com', '-c', 'core.autocrlf=false', '-c', 'commit.gpgsign=false', '-c', 'core.hooksPath=', ...args], { cwd, encoding: 'utf8' });
  assert.equal(ran.status, 0, `git ${args.join(' ')}: ${ran.stderr}`);
  return ran.stdout.trim();
};
const commit = (folder, name, text) => {
  writeFileSync(join(folder, name), text);
  git(folder, 'add', name);
  git(folder, 'commit', '--quiet', '-m', `change ${name}`);
};

let made = 0;
// GitHub's repository, the main folder cloned from it, and a second folder of the same clone, as a session's worktree
const computer = () => {
  const base = join(root, String(++made));
  const github = join(base, 'github'), main = join(base, 'main'), other = join(base, 'other');
  mkdirSync(github, { recursive: true });
  git(github, 'init', '--quiet', '--initial-branch=main');
  commit(github, 'README.md', 'one\n');
  git(base, 'clone', '--quiet', github, main);
  return { base, github, main, other, notes: join(base, 'notes') };
};

const REPOSITORY = 'someone/dreamports';
const task = (number, name, by = []) => ({ number, title: `Task: ${name} in C`, state: 'open', assignees: by.map(login => ({ login })) });
const processes = () => new Map([
  [1, { parent: 0, started: 1000 }], [10, { parent: 1, started: 2000 }],
  [20, { parent: 10, started: 3000 }], [21, { parent: 20, started: 4000 }], [22, { parent: 21, started: 5000 }],
  [30, { parent: 10, started: 3500 }], [31, { parent: 30, started: 4500 }], [32, { parent: 31, started: 5500 }],
]);

test('a task whose branch is checked out in another folder is never handed out, even with no note of it', () => {
  const { main, other, notes } = computer();
  // the first session made its branch in a folder of its own, has a commit nobody has pushed and a merge of main open
  git(main, 'worktree', 'add', '--quiet', '-b', 'feat/7-the-logos', other, 'origin/main');
  commit(other, 'logos.c', 'int logos;\n');
  commit(main, 'README.md', 'two\n');
  git(other, 'merge', '--no-commit', '--no-ff', 'main');
  writeFileSync(join(other, 'notes.txt'), 'not committed\n');

  const from = branchOf(7, { cwd: main, folder: main });
  assert.equal(from.here, null);
  assert.equal(from.elsewhere.length, 1);
  assert.deepEqual({ ...from.elsewhere[0], folder: null }, { folder: null, branch: 'feat/7-the-logos', merging: true, changed: 2 });
  assert.match(elsewhereText(from.elsewhere[0]), /other, on feat\/7-the-logos, with a merge open and 2 files changed and not committed$/);
  // from its own folder it's the branch checked out here
  assert.deepEqual(branchOf(7, { cwd: other, folder: other }), { here: 'feat/7-the-logos', elsewhere: [], unpushed: [], remote: [] });
  // and another task's number that starts the same isn't it
  assert.deepEqual(branchOf(70, { cwd: main, folder: main }), { here: null, elsewhere: [], unpushed: [], remote: [] });

  // find --take in the main folder, as the person the task is claimed by, with no note anywhere: the next task
  const theirs = task(7, 'The logos', ['sam']), free = task(8, 'Title screen');
  const all = processes(), busy = new Set(), elsewhere = new Map();
  const nearby = sessions({ dir: notes, folder: main, all, mine: chainOf(all, 32) });
  const ask = () => whatToTake({ pieces: [theirs, free], free: [free], waiting: [], reviewing: new Map(), login: 'sam', language: 'c', has: () => true, missing: () => 0, busy, said: new Set(elsewhere.keys()) });
  assert.deepEqual([ask().do, ask().piece], ['carry-on', theirs], 'its claim alone says it is theirs');
  const handed = handOut({ ask, nearby, repository: REPOSITORY, busy, branchOf: number => branchOf(number, { cwd: main, folder: main }), elsewhere });
  assert.deepEqual([handed.found.do, handed.found.piece], ['take', free]);
  assert.deepEqual(handed.found.notes, [], 'find says where it is itself');
  assert.deepEqual([...elsewhere.keys()], [7]);
  assert.equal(readdirSync(notes).filter(name => name.startsWith('folder-')).length, 1, 'no note was left for the task it passed over');

  // with nothing else free it stops, and from the task's own folder it's carried on with
  const stopped = handOut({ ask: () => whatToTake({ pieces: [theirs], free: [], waiting: [], reviewing: new Map(), login: 'sam', language: 'c', has: () => true, missing: () => 0, busy }), nearby, repository: REPOSITORY, busy: new Set(), branchOf: number => branchOf(number, { cwd: main, folder: main }) });
  assert.equal(stopped.found.do, 'stop');
  const own = handOut({ ask: () => whatToTake({ pieces: [theirs, free], free: [free], waiting: [], reviewing: new Map(), login: 'sam', language: 'c', has: () => true, missing: () => 0 }), nearby: sessions({ dir: notes, folder: other, all, mine: chainOf(all, 22) }), repository: REPOSITORY, busy: new Set(), branchOf: number => branchOf(number, { cwd: other, folder: other }) });
  assert.deepEqual([own.found.do, own.found.piece, own.at.here], ['carry-on', theirs, 'feat/7-the-logos']);
});

test('a branch no folder has checked out is said with the commits no remote has, and one being rebased counts as checked out', () => {
  const { main, other } = computer();
  git(main, 'switch', '--quiet', '-c', 'feat/7-the-logos');
  commit(main, 'logos.c', 'int logos;\n');
  commit(main, 'logos.c', 'int logos = 1;\n');
  const head = git(main, 'rev-parse', '--short', 'HEAD');
  git(main, 'switch', '--quiet', 'main');
  assert.deepEqual(branchOf(7, { cwd: main }), { here: null, elsewhere: [], unpushed: [{ branch: 'feat/7-the-logos', count: 2, head }], remote: [] });
  // pushed, it has none, and its remote branch is named
  git(main, 'push', '--quiet', 'origin', 'feat/7-the-logos');
  assert.deepEqual(branchOf(7, { cwd: main }), { here: null, elsewhere: [], unpushed: [], remote: ['origin/feat/7-the-logos'] });
  git(main, 'branch', '--quiet', '-D', 'feat/7-the-logos');
  assert.deepEqual(branchOf(7, { cwd: main }), { here: null, elsewhere: [], unpushed: [], remote: ['origin/feat/7-the-logos'] });

  // a rebase stopped at a conflict: git lists the folder with no branch, and the branch is still that folder's
  git(main, 'worktree', 'add', '--quiet', '-b', 'feat/9-the-options', other, 'origin/main');
  commit(other, 'README.md', 'theirs\n');
  commit(main, 'README.md', 'ours\n');
  assert.notEqual(spawnSync('git', ['-c', 'user.name=Someone', '-c', 'user.email=someone@example.com', '-c', 'core.hooksPath=', 'rebase', 'main'], { cwd: other, encoding: 'utf8' }).status, 0);
  assert.deepEqual(branchOf(9, { cwd: main }).elsewhere.map(each => each.branch), ['feat/9-the-options']);
});

test('prove, ready and update take a version one session at a time, a tool one of them starts is let through, and an ended one gives way', () => {
  const dir = join(root, 'locks');
  let listed = 0;
  const all = processes(), by = (pid, now = 6000) => ({ dir, pid, now, booted: 0, alive: other => all.has(other), list: () => (listed++, all) });
  // the first session's ready, with nobody's processes listed for it
  const ready = lock('ready', 'sonic-battle/c', by(21));
  assert.deepEqual([ready.held, listed], [null, 0]);
  // another session's prove on the same version is refused, and on another version isn't
  assert.deepEqual(lock('prove', 'sonic-battle/c', by(32)).held, { pid: 21, at: 6000, tool: 'ready', version: 'sonic-battle/c' });
  assert.equal(lock('prove', 'sonic-battle', by(32)).held, null);
  // the prove that ready starts is let through, and giving it back leaves ready's in place
  const nested = lock('prove', 'sonic-battle/c', by(22));
  assert.equal(nested.held, null);
  nested.release();
  assert.equal(lock('update', 'sonic-battle/c', by(31)).held.pid, 21);
  // given back, it's free
  ready.release();
  const next = lock('update', 'sonic-battle/c', by(31));
  assert.equal(next.held, null);
  // its process ended without giving it back: it's taken over, with nothing listed
  all.delete(31);
  listed = 0;
  assert.deepEqual([lock('prove', 'sonic-battle/c', by(22)).held, listed], [null, 0]);
  // its number went to a younger process, or it took the version before the computer last started
  all.set(22, { parent: 21, started: 99999 });
  assert.equal(lock('ready', 'sonic-battle/c', by(32)).held, null);
  assert.equal(lock('prove', 'sonic-battle/c', { ...by(31, 7000), booted: 6500 }).held, null);
  // where the processes can't be listed, nothing is locked
  all.set(31, { parent: 30, started: 4500 });
  assert.equal(lock('prove', 'sonic-battle/c', { ...by(22), list: () => new Map() }).held, null);
});

test('the version a command names is its first word that is no option, nor an option\'s own', () => {
  assert.equal(versionIn(['sonic-battle/c', '--task', 'The logos']), 'sonic-battle/c');
  assert.equal(versionIn(['--base', 'feat/7-x', 'sonic-battle']), 'sonic-battle');
  assert.equal(versionIn(['--stills', '10,20', '--quick', 'sonic-battle', 'title']), 'sonic-battle');
  assert.equal(versionIn(['--all']), null);
});
