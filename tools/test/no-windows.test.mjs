// Tests of how the tools start every program with no window of its own on Windows (tools/lib/no-windows.mjs).
// npm run check runs them.
import assert from 'node:assert/strict';
import { test } from 'node:test';
import childProcess, { spawnSync } from 'node:child_process';
import { startWithNoWindows, withNoWindow } from '../lib/no-windows.mjs';

test('a program started with no options is asked for no window', () => {
  assert.deepEqual(withNoWindow(['git']), ['git', { windowsHide: true }]);
  assert.deepEqual(withNoWindow(['git', ['status']]), ['git', ['status'], { windowsHide: true }]);
});

test('its own options are kept, whichever place they have', () => {
  assert.deepEqual(withNoWindow(['git', ['status'], { cwd: 'here' }]), ['git', ['status'], { windowsHide: true, cwd: 'here' }]);
  assert.deepEqual(withNoWindow(['git status', { cwd: 'here' }]), ['git status', { windowsHide: true, cwd: 'here' }]);
});

test('what is called when it ends stays last', () => {
  const done = () => {};
  assert.deepEqual(withNoWindow(['git', ['status'], done]), ['git', ['status'], { windowsHide: true }, done]);
  assert.deepEqual(withNoWindow(['git status', done]), ['git status', { windowsHide: true }, done]);
  assert.deepEqual(withNoWindow(['git', ['status'], { cwd: 'here' }, done]), ['git', ['status'], { windowsHide: true, cwd: 'here' }, done]);
});

test('a program that says it wants its window keeps it, as the browser a person plays in does', () => {
  assert.deepEqual(withNoWindow(['chrome', [], { windowsHide: false }]), ['chrome', [], { windowsHide: false }]);
});

test('nothing changes off Windows, and on it programs still start and answer', () => {
  const before = childProcess.spawn;
  startWithNoWindows('linux');
  assert.equal(childProcess.spawn, before);
  // this file's tests run in a process of their own, so no other test's programs start any other way for it
  startWithNoWindows('win32');
  assert.notEqual(childProcess.spawn, before);
  const said = childProcess.spawnSync(process.execPath, ['-e', 'console.log(6 * 7)'], { encoding: 'utf8' });
  assert.equal(said.stdout.trim(), '42');
  assert.equal(childProcess.execFileSync(process.execPath, ['-e', 'console.log(1)'], { encoding: 'utf8' }).trim(), '1');
  // and what was imported by name before is the same function now
  assert.equal(spawnSync, childProcess.spawnSync);
});
