// Guards behavioral parity between the native C launcher (--ui-script / --trace-ui) and the website launcher
// (dist/ in headless Chrome at 1280x760) using one shared list of key, controller, mouse, and text presses.
import assert from 'node:assert/strict';
import { existsSync, mkdirSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { after, test } from 'node:test';
import { STEPS, buildRepoStubModules, checkParity, runNativeTrace } from '../../launcher/parity.mjs';
import { buildLauncher, sdl3Flags } from '../lib/c.mjs';
import { findChrome } from '../lib/chrome.mjs';
import { LOCAL, REPO } from '../lib/paths.mjs';

const work = join(LOCAL, 'tmp', `launcher-parity-test-${process.pid}`);

after(() => rmSync(work, { recursive: true, force: true }));

test('shared parity press sequence covers key, controller, mouse, and text inputs', () => {
  const kinds = new Set(STEPS.map(s => s.kind));
  for (const kind of ['key', 'pad', 'mouse', 'text']) {
    assert.ok(kinds.has(kind), `STEPS must include ${kind} inputs`);
  }
  assert.ok(STEPS.length >= 60, `expected comprehensive press sequence, got ${STEPS.length}`);
});

test('native launcher and website launcher behave identically across every press step', async () => {
  if (!sdl3Flags()) return;

  mkdirSync(work, { recursive: true });
  const distIndex = join(REPO, 'dist', 'index.html');
  let hasChrome = false;
  try {
    findChrome();
    hasChrome = true;
  } catch {
    hasChrome = false;
  }

  let states;
  if (existsSync(distIndex) && hasChrome) {
    const res = await checkParity({ work });
    assert.equal(res.diffs.length, 0, res.diffs.slice(0, 10).map(d =>
      `step ${d.step} (${d.label}) .${d.field}: native=${JSON.stringify(d.native)} web=${JSON.stringify(d.web)}`
    ).join('\n'));
    states = res.nativeStates;
  } else {
    const bin = join(work, process.platform === 'win32' ? 'dreamports-launcher.exe' : 'dreamports-launcher');
    const program = buildLauncher(bin);
    const modulesDir = buildRepoStubModules(work);
    states = runNativeTrace(program, modulesDir, work, STEPS);
  }

  assert.equal(states.length, STEPS.length + 1);
  const screens = new Set(states.map(s => s.screen));
  for (const scr of ['catalog', 'settings', 'inspect', 'achievements', 'make', 'about', 'profile']) {
    assert.ok(screens.has(scr), `trace must visit screen ${scr}`);
  }
  assert.ok(states.some(s => s.screen === 'inspect' && s.extraIndex === 1), 'trace switches Extras on Inspect');
  assert.ok(states.some(s => s.screen === 'make' && s.othersOpen === true), 'trace toggles Other languages on Make');
});
