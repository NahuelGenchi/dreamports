// Tests of the launcher module ABI (launcher/module.h, launcher/loader.c), shared-library compilation (tools/lib/c.mjs),
// version handshake rejection, copy slots, toggleable extras with optional-copy dependencies, and atomic saves.
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { test } from 'node:test';
import { LAUNCHER_DIR, buildLauncher, buildModule, cKit, gameModuleMeta, moduleMetaHeader, sdl3Flags, sharedLibExt } from '../lib/c.mjs';
import { LOCAL, REPO } from '../lib/paths.mjs';

const cc = process.env.CC || (process.platform === 'win32' ? 'gcc' : 'cc');
const ext = sharedLibExt();

function runCompile(args) {
  const res = spawnSync(cc, args, { encoding: 'utf8', maxBuffer: 1 << 24 });
  assert.equal(res.status, 0, `${cc} failed:\n${res.stderr}`);
  assert.equal((res.stderr || '').trim(), '', `unexpected compiler warnings:\n${res.stderr}`);
}

function buildTestLoader(dir) {
  const out = join(dir, process.platform === 'win32' ? 'test_loader.exe' : 'test_loader');
  const libs = process.platform === 'linux' ? ['-ldl'] : [];
  runCompile([
    '-std=c11', '-O2', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-I', LAUNCHER_DIR,
    '-o', out,
    join(LAUNCHER_DIR, 'test_loader.c'),
    join(LAUNCHER_DIR, 'loader.c'),
    ...libs,
  ]);
  return out;
}

test('gameModuleMeta extracts required/optional copies and extras cleanly without forge lock-in', async () => {
  const meta = await gameModuleMeta(join(REPO, 'games', 'sonic-advance'));
  assert.equal(meta.gameId, 'sonic-advance');
  assert.equal(meta.title, 'Sonic Advance Dreamport');
  assert.equal(meta.consoleId, 'gba');
  assert.equal(meta.screenWidth, 240);
  assert.equal(meta.screenHeight, 160);
  assert.equal(meta.usesDisc, false);
  assert.equal(meta.copies[0].id, 'main');
  assert.equal(meta.copies[0].required, true);
  assert.equal(meta.copies[0].versions[0].sha1, 'd842afa7dd1e84de08addb94a51506f1bcafd551');
  assert.deepEqual(
    meta.copies.map(c => ({ id: c.id, required: c.required })),
    [
      { id: 'main', required: true },
      { id: 'sonic-rush', required: false },
      { id: 'sonic-advance-2', required: false },
    ],
  );
  const boost = meta.extras.find(e => e.id === 'boost-mode');
  assert.equal(boost?.needsCopy, 'sonic-advance-2');
  const widescreen = meta.extras.find(e => e.id === 'widescreen');
  assert.equal(widescreen?.needsCopy, null);
  assert.equal(JSON.stringify(meta).includes('github.com'), false);

  const header = moduleMetaHeader(meta);
  assert.ok(header.includes('#define DP_META_IS_GBA 1'));
  assert.ok(header.includes('#define DP_META_COPY_COUNT 3'));
  assert.ok(header.includes('#define DP_META_EXTRA_COUNT 5'));
});

test('dp_loader_open enforces DP_MODULE_ABI_VERSION handshake and dp_loader_close cleans up', () => {
  const work = join(LOCAL, 'tmp', `launcher-abi-${process.pid}`);
  rmSync(work, { recursive: true, force: true });
  mkdirSync(work, { recursive: true });
  try {
    const loader = buildTestLoader(work);
    const shared = process.platform === 'win32'
      ? ['-shared']
      : process.platform === 'darwin'
        ? ['-dynamiclib', '-fPIC', '-fvisibility=hidden']
        : ['-shared', '-fPIC', '-fvisibility=hidden'];

    const cases = [
      {
        name: 'mismatch-v999',
        code: `#include "module.h"\nDP_MODULE_API int dp_module_describe(uint32_t host, uint32_t *mod, const dp_module_api **api) { if (mod) *mod = 999u; if (api) *api = NULL; (void)host; return 0; }\n`,
        expectText: 'version 1, module reported version 999',
      },
      {
        name: 'mismatch-v0',
        code: `#include "module.h"\nDP_MODULE_API int dp_module_describe(uint32_t host, uint32_t *mod, const dp_module_api **api) { if (mod) *mod = 0u; if (api) *api = NULL; (void)host; return 1; }\n`,
        expectText: 'version 1, module reported version 0',
      },
      {
        name: 'bad-table-size',
        code: `#include "module.h"\nstatic const dp_module_api bad = { .abi_version = DP_MODULE_ABI_VERSION, .struct_size = 4u };\nDP_MODULE_API int dp_module_describe(uint32_t host, uint32_t *mod, const dp_module_api **api) { if (mod) *mod = DP_MODULE_ABI_VERSION; if (api) *api = &bad; (void)host; return 1; }\n`,
        expectText: 'invalid API table',
      },
      {
        name: 'no-symbol',
        code: 'int unrelated_symbol(void) { return 42; }\n',
        expectText: 'dp_module_describe',
      },
    ];

    for (const c of cases) {
      const src = join(work, `${c.name}.c`), lib = join(work, `${c.name}${ext}`);
      writeFileSync(src, c.code);
      runCompile(['-std=c11', '-O2', '-Wall', '-Wextra', '-DDP_MODULE_BUILDING', '-I', LAUNCHER_DIR, ...shared, '-o', lib, src]);
      const run = spawnSync(loader, ['--refuse', lib], { encoding: 'utf8' });
      assert.equal(run.status, 0, `${c.name} stderr: ${run.stderr}`);
      assert.ok(run.stdout.includes('refused:'), `${c.name} stdout: ${run.stdout}`);
      assert.ok(run.stdout.includes(c.expectText), `${c.name} expected "${c.expectText}" in: ${run.stdout}`);
    }
  } finally {
    rmSync(work, { recursive: true, force: true });
  }
});

test('buildModule direct C shared library handles copy slots, optional-copy extras gating, frames, sound, and saves', async () => {
  const work = join(LOCAL, 'tmp', `launcher-direct-${process.pid}`);
  rmSync(work, { recursive: true, force: true });
  mkdirSync(work, { recursive: true });
  try {
    const loader = buildTestLoader(work);
    const kit = cKit('made-up');
    const gameSrc = join(work, 'synthetic.c');
    writeFileSync(gameSrc, `
#include "console.h"
#include <stdint.h>

static uint8_t *sav;
static int palette_on;
static int boost_on;
static uint32_t frame_no;

void dp_extra_set(uint32_t index, int32_t enabled) {
  if (index == 0) palette_on = enabled ? 1 : 0;
  if (index == 1) boost_on = enabled ? 1 : 0;
}

void game_start(void) {
  sav = kit_save(16);
  sav[0] = kit_copy_size > 0 ? kit_copy[0] : 0;
  sav[1] = (uint8_t)kit_start_number("mode", 7);
  sav[2] = (uint8_t)(palette_on | (boost_on << 1));
  kit_save_write();
  frame_no = 0;
}

void game_step(uint32_t buttons) {
  frame_no++;
  if (buttons & BUTTON_A) {
    sav[3] = (uint8_t)(frame_no & 0xFFu);
    kit_save_write();
  }
}

void game_draw(void) {
  uint32_t *px = kit_screen(SCREEN_W, SCREEN_H);
  uint32_t color = boost_on ? 0xFF00FF00u : palette_on ? 0xFFFF0000u : 0xFF0000FFu;
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) px[i] = color;
}

void game_sound(float *left, float *right, int count) {
  for (int i = 0; i < count; i++) {
    left[i] = boost_on ? 0.25f : 0.125f;
    right[i] = -left[i];
  }
}
`);
    const meta = {
      gameId: 'synthetic-test',
      title: 'Synthetic Launcher Test',
      consoleId: 'made-up',
      consoleName: 'Made-up console',
      screenWidth: 64,
      screenHeight: 48,
      frameTicks: 1,
      frameClock: 50,
      soundRate: 44100,
      hasTouch: false,
      usesDisc: false,
      buttons: ['A', 'B', 'START', 'UP', 'DOWN', 'LEFT', 'RIGHT'],
      copies: [
        { id: 'main', label: 'Main ROM', kind: 'cartridge', required: true, extensions: '.mu', maxBytes: 1024 * 1024, versions: [{ name: 'Synthetic', sha1: '0123456789abcdef0123456789abcdef01234567', title: 'SYNTH', code: 'SY', sizeBytes: 8 }] },
        { id: 'bonus', label: 'Bonus Expansion', kind: 'cartridge', required: false, extensions: '.mu', maxBytes: 1024 * 1024, versions: [] },
      ],
      extras: [
        { id: 'palette', name: 'Alt Palette', description: 'Needs no optional copy.', needsCopy: null, defaultOn: false },
        { id: 'boost', name: 'Boost Mode', description: 'Needs Bonus Expansion.', needsCopy: 'bonus', defaultOn: false },
      ],
      hasExtraSet: true,
    };

    const lib = join(work, `synthetic${ext}`);
    await buildModule([...kit.launcherHost.direct, gameSrc], lib, { folders: kit.folders, meta });

    const copyPath = join(work, 'main.mu');
    const bonusPath = join(work, 'bonus.mu');
    writeFileSync(copyPath, Buffer.from([0x5A, 0x01, 0x02, 0x03]));
    writeFileSync(bonusPath, Buffer.from([0x77, 0x88]));

    const inspect = spawnSync(loader, [
      '--inspect', lib,
      '--toggle', 'boost=1',
      '--toggle', 'palette=1',
      '--attach', `bonus=${bonusPath}`,
      '--toggle', 'boost=1',
    ], { encoding: 'utf8' });
    assert.equal(inspect.status, 0, inspect.stderr);
    const lines = inspect.stdout.trim().split('\n');
    assert.ok(lines.includes('abi=1'));
    assert.ok(lines.includes('build_way=direct'));
    assert.ok(lines.includes('copy=main:1:0:1:0123456789abcdef0123456789abcdef01234567'));
    assert.ok(lines.includes('copy=bonus:0:0:0:'));
    assert.ok(lines.includes('extra=palette::0:1:0'));
    assert.ok(lines.includes('extra=boost:bonus:0:0:0'));
    assert.ok(lines.some(l => l.startsWith('toggle=boost:0:0:0:Optional copy required for extra')));
    assert.ok(lines.includes('toggle=palette:1:1:1:'));
    assert.ok(lines.includes('attach=bonus:1:1:'));
    assert.ok(lines.includes('toggle=boost:1:1:1:'));

    const buttonsPath = join(work, 'buttons.txt');
    const framesOut = join(work, 'frames.bin');
    const soundOut = join(work, 'sound.bin');
    const savePath = join(work, 'game.sav');
    writeFileSync(buttonsPath, '0\n1\n0\n');

    const run = spawnSync(loader, [
      '--run', lib, copyPath, buttonsPath, framesOut, 'mode=9', soundOut,
      '--save', savePath,
      '--optional', `bonus=${bonusPath}`,
      '--extra', 'palette=1',
      '--extra', 'boost=1',
    ], { encoding: 'utf8' });
    assert.equal(run.status, 0, run.stderr);
    assert.ok(run.stdout.includes('saves=2 failed=0'), run.stdout);

    const sav = readFileSync(savePath);
    assert.equal(sav.length, 16);
    assert.equal(sav[0], 0x5A);
    assert.equal(sav[1], 9);
    assert.equal(sav[2], 3);
    assert.equal(sav[3], 2);
    assert.equal(existsSync(`${savePath}.tmp`), false);

    const frames = readFileSync(framesOut);
    assert.equal(frames.length, 3 * (8 + 64 * 48 * 4));
    assert.equal(frames.readUInt32LE(0), 64);
    assert.equal(frames.readUInt32LE(4), 48);
    assert.equal(frames.readUInt32LE(8), 0xFF00FF00);

    const sound = readFileSync(soundOut);
    assert.ok(sound.length > 0);
    assert.equal(sound.readInt16LE(0), 128);
    assert.equal(sound.readInt16LE(2), -128);
  } finally {
    rmSync(work, { recursive: true, force: true });
  }
});

test('pull-based audio ring, dynamic rate resampler, and SPSC concurrency pass cleanly', () => {
  const work = join(LOCAL, 'tmp', `launcher-audio-${process.pid}`);
  rmSync(work, { recursive: true, force: true });
  mkdirSync(work, { recursive: true });
  try {
    const out = join(work, process.platform === 'win32' ? 'test_audio.exe' : 'test_audio');
    const libs = process.platform === 'win32' ? ['-lm'] : ['-lm', '-pthread'];
    runCompile([
      '-std=c11', '-O2', '-ffp-contract=off', '-Wall', '-Wextra', '-Wno-unused-parameter',
      '-I', LAUNCHER_DIR,
      '-o', out,
      join(LAUNCHER_DIR, 'test_audio.c'),
      join(LAUNCHER_DIR, 'audio.c'),
      ...libs,
    ]);
    const res = spawnSync(out, [], { encoding: 'utf8' });
    assert.equal(res.status, 0, res.stderr || res.stdout);
    assert.ok(res.stdout.includes('audio tests passed'), res.stdout);
  } finally {
    rmSync(work, { recursive: true, force: true });
  }
});

test('SDL3 launcher binary runs direct C shared library cleanly with dummy video and audio drivers', async t => {
  const sdl = sdl3Flags();
  if (!sdl) {
    t.skip('libsdl3-dev is not installed on this runner');
    return;
  }
  const work = join(LOCAL, 'tmp', `launcher-sdl3-${process.pid}`);
  rmSync(work, { recursive: true, force: true });
  mkdirSync(work, { recursive: true });
  try {
    const exeName = process.platform === 'win32' ? 'dreamports-launcher.exe' : 'dreamports-launcher';
    const launcher = buildLauncher(join(work, exeName));

    const badSrc = join(work, 'bad-abi.c'), badLib = join(work, `bad-abi${ext}`);
    const shared = process.platform === 'win32'
      ? ['-shared']
      : process.platform === 'darwin'
        ? ['-dynamiclib', '-fPIC', '-fvisibility=hidden']
        : ['-shared', '-fPIC', '-fvisibility=hidden'];
    writeFileSync(badSrc, '#include "module.h"\nDP_MODULE_API int dp_module_describe(uint32_t host, uint32_t *mod, const dp_module_api **api) { if (mod) *mod = 999u; if (api) *api = NULL; (void)host; return 0; }\n');
    runCompile(['-std=c11', '-O2', '-Wall', '-Wextra', '-DDP_MODULE_BUILDING', '-I', LAUNCHER_DIR, ...shared, '-o', badLib, badSrc]);
    const refused = spawnSync(launcher, [badLib, join(work, 'missing.mu'), '--headless'], {
      encoding: 'utf8',
      env: { ...process.env, SDL_VIDEODRIVER: 'dummy', SDL_AUDIODRIVER: 'dummy' },
    });
    assert.notEqual(refused.status, 0);
    assert.ok(refused.stderr.includes('version 1, module reported version 999'), refused.stderr);

    const kit = cKit('made-up');
    const gameSrc = join(work, 'synthetic.c');
    writeFileSync(gameSrc, `
#include "console.h"
#include <stdint.h>

static uint8_t *sav;
static int palette_on;
static int boost_on;

void dp_extra_set(uint32_t index, int32_t enabled) {
  if (index == 0) palette_on = enabled ? 1 : 0;
  if (index == 1) boost_on = enabled ? 1 : 0;
}

void game_start(void) {
  sav = kit_save(16);
  sav[0] = kit_copy_size > 0 ? kit_copy[0] : 0;
  sav[1] = (uint8_t)kit_start_number("mode", 7);
  sav[2] = (uint8_t)(palette_on | (boost_on << 1));
  kit_save_write();
}

void game_step(uint32_t buttons) {
  if (buttons & BUTTON_A) {
    sav[3] = 0x42u;
    kit_save_write();
  }
}

void game_draw(void) {
  uint32_t *px = kit_screen(SCREEN_W, SCREEN_H);
  uint32_t color = boost_on ? 0xFF00FF00u : 0xFF0000FFu;
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) px[i] = color;
}

void game_sound(float *left, float *right, int count) {
  for (int i = 0; i < count; i++) {
    left[i] = boost_on ? 0.25f : 0.125f;
    right[i] = -left[i];
  }
}
`);
    const meta = {
      gameId: 'sdl3-synthetic',
      title: 'SDL3 Synthetic Test',
      consoleId: 'made-up',
      consoleName: 'Made-up console',
      screenWidth: 64,
      screenHeight: 48,
      frameTicks: 1,
      frameClock: 50,
      soundRate: 44100,
      hasTouch: false,
      usesDisc: false,
      buttons: ['A', 'B', 'START', 'UP', 'DOWN', 'LEFT', 'RIGHT'],
      copies: [
        { id: 'main', label: 'Main ROM', kind: 'cartridge', required: true, extensions: '.mu', maxBytes: 1024 * 1024, versions: [] },
        { id: 'bonus', label: 'Bonus', kind: 'cartridge', required: false, extensions: '.mu', maxBytes: 1024 * 1024, versions: [] },
      ],
      extras: [
        { id: 'palette', name: 'Palette', description: 'Palette.', needsCopy: null, defaultOn: false },
        { id: 'boost', name: 'Boost', description: 'Needs Bonus.', needsCopy: 'bonus', defaultOn: false },
      ],
      hasExtraSet: true,
    };

    const lib = join(work, `synthetic${ext}`);
    await buildModule([...kit.launcherHost.direct, gameSrc], lib, { folders: kit.folders, meta });

    const copyPath = join(work, 'main.mu');
    const bonusPath = join(work, 'bonus.mu');
    const buttonsPath = join(work, 'buttons.txt');
    const framesOut = join(work, 'frames.bin');
    const soundOut = join(work, 'sound.bin');
    const savePath = join(work, 'game.sav');
    writeFileSync(copyPath, Buffer.from([0x5A, 0x01, 0x02, 0x03]));
    writeFileSync(bonusPath, Buffer.from([0x77, 0x88]));
    writeFileSync(buttonsPath, '0\n1\n0\n');

    const run = spawnSync(launcher, [
      lib, copyPath,
      '--headless',
      '--integer-scale',
      '--volume', '0.5',
      '--frames', '3',
      '--start-point', 'mode=11',
      '--save', savePath,
      '--optional', `bonus=${bonusPath}`,
      '--extra', 'palette=1',
      '--extra', 'boost=1',
      '--buttons', buttonsPath,
      '--dump', framesOut,
      '--dump-sound', soundOut,
    ], {
      encoding: 'utf8',
      env: { ...process.env, SDL_VIDEODRIVER: 'dummy', SDL_AUDIODRIVER: 'dummy' },
    });
    assert.equal(run.status, 0, run.stderr);
    assert.ok(run.stdout.includes('frames=3 saves=2 failed=0'), run.stdout);

    const mutedRun = spawnSync(launcher, [
      lib, copyPath,
      '--headless',
      '--mute',
      '--frames', '2',
    ], {
      encoding: 'utf8',
      env: { ...process.env, SDL_VIDEODRIVER: 'dummy', SDL_AUDIODRIVER: 'dummy' },
    });
    assert.equal(mutedRun.status, 0, mutedRun.stderr);

    const badVol = spawnSync(launcher, [
      lib, copyPath,
      '--headless',
      '--volume', '3.0',
    ], {
      encoding: 'utf8',
      env: { ...process.env, SDL_VIDEODRIVER: 'dummy', SDL_AUDIODRIVER: 'dummy' },
    });
    assert.equal(badVol.status, 2);

    const sav = readFileSync(savePath);
    assert.equal(sav[0], 0x5A);
    assert.equal(sav[1], 11);
    assert.equal(sav[2], 3);
    assert.equal(sav[3], 0x42);
    assert.equal(existsSync(`${savePath}.tmp`), false);

    const frames = readFileSync(framesOut);
    assert.equal(frames.length, 3 * (8 + 64 * 48 * 4));
    assert.equal(frames.readUInt32LE(0), 64);
    assert.equal(frames.readUInt32LE(4), 48);
    assert.equal(frames.readUInt32LE(8), 0xFF00FF00);

    const sound = readFileSync(soundOut);
    assert.ok(sound.length > 0);
    assert.equal(sound.readInt16LE(0), 128);
    assert.equal(sound.readInt16LE(2), -128);
  } finally {
    rmSync(work, { recursive: true, force: true });
  }
});
