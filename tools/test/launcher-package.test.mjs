// Offline unit tests for native launcher packaging: La Plata dolphin icons (PNG + multi-size ICO),
// Freedesktop .desktop / AppStream metainfo / Flatpak manifest, macOS Info.plist, Windows .rc + NSIS script,
// and pinned AppImage runtime hashes.
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { copyFileSync, existsSync, mkdirSync, readFileSync, rmSync, statSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { APP_ID, APPIMAGE_RUNTIMES, renderInfoPlist } from '../../launcher/package.mjs';
import { generateLauncherIcons } from '../../launcher/packaging/icons.mjs';
import { SDL3_SOURCE_SHA256, SDL3_VERSION } from '../../launcher/sdl3.mjs';
import { LOCAL } from '../lib/paths.mjs';

const HERE = dirname(fileURLToPath(import.meta.url));
const REPO_ROOT = dirname(dirname(HERE));
const PACKAGING_DIR = join(REPO_ROOT, 'launcher', 'packaging');

test('launcher icon generator produces crisp RGBA PNGs and multi-size Windows ICO from mark.c', () => {
  const work = join(LOCAL, 'tmp', `test-pkg-icons-${process.pid}`);
  rmSync(work, { recursive: true, force: true });
  mkdirSync(work, { recursive: true });
  try {
    const out = generateLauncherIcons(work);
    assert.ok(out.png256 && existsSync(out.png256));
    const png = readFileSync(out.png256);
    assert.deepEqual([...png.subarray(0, 8)], [137, 80, 78, 71, 13, 10, 26, 10], 'valid PNG signature');
    assert.equal(png.subarray(12, 16).toString('ascii'), 'IHDR');
    assert.equal(png.readUInt32BE(16), 256);
    assert.equal(png.readUInt32BE(20), 256);
    assert.equal(png[24], 8);
    assert.equal(png[25], 6);

    assert.ok(out.ico && existsSync(out.ico));
    const ico = readFileSync(out.ico);
    assert.equal(ico.readUInt16LE(0), 0);
    assert.equal(ico.readUInt16LE(2), 1);
    const count = ico.readUInt16LE(4);
    assert.equal(count, 6, 'ICO bundles 16, 32, 48, 64, 128, 256 PNGs');
    for (let i = 0; i < count; i++) {
      const off = ico.readUInt32LE(6 + i * 16 + 12);
      const len = ico.readUInt32LE(6 + i * 16 + 8);
      assert.deepEqual([...ico.subarray(off, off + 8)], [137, 80, 78, 71, 13, 10, 26, 10], `ICO entry ${i} is PNG`);
      assert.ok(off + len <= ico.length);
    }

    if (process.platform === 'darwin') {
      assert.ok(out.icns && existsSync(out.icns) && statSync(out.icns).size > 1000, 'macOS .icns generated cleanly');
    }
  } finally {
    rmSync(work, { recursive: true, force: true });
  }
});

test('desktop entry, AppStream metainfo, Flatpak manifest, macOS Info.plist, and AppImage hashes are well-formed', () => {
  const desktop = readFileSync(join(PACKAGING_DIR, `${APP_ID}.desktop`), 'utf8');
  assert.match(desktop, /^\[Desktop Entry\]/m);
  assert.match(desktop, /^Type=Application$/m);
  assert.match(desktop, /^Name=Dreamports$/m);
  assert.match(desktop, /^Exec=dreamports-launcher %F$/m);
  assert.match(desktop, /^Icon=net\.dreamports\.Launcher$/m);

  const xml = readFileSync(join(PACKAGING_DIR, `${APP_ID}.metainfo.xml`), 'utf8');
  assert.match(xml, /<id>net\.dreamports\.Launcher<\/id>/);
  assert.match(xml, /<project_license>MIT<\/project_license>/);
  assert.match(xml, /<launchable type="desktop-id">net\.dreamports\.Launcher\.desktop<\/launchable>/);

  const flatpak = readFileSync(join(PACKAGING_DIR, `${APP_ID}.yml`), 'utf8');
  assert.match(flatpak, /^id: net\.dreamports\.Launcher$/m);
  assert.match(flatpak, /^command: dreamports-launcher$/m);
  assert.ok(flatpak.includes(`release-${SDL3_VERSION}/SDL3-${SDL3_VERSION}.tar.gz`));
  assert.ok(flatpak.includes(`sha256: ${SDL3_SOURCE_SHA256}`));

  const plist = renderInfoPlist();
  assert.match(plist, /<key>CFBundleIdentifier<\/key>\s*<string>net\.dreamports\.launcher<\/string>/);
  assert.match(plist, /<key>CFBundleExecutable<\/key>\s*<string>dreamports-launcher<\/string>/);
  assert.match(plist, /<key>NSHighResolutionCapable<\/key>\s*<true\/>/);

  for (const arch of ['x64', 'arm64']) {
    assert.ok(APPIMAGE_RUNTIMES[arch].url.includes('/20251108/runtime-'));
    assert.match(APPIMAGE_RUNTIMES[arch].sha256, /^[0-9a-f]{64}$/);
  }
});

test('Windows per-user NSIS script, UTF-8/DPI manifest, and .rc resources compile cleanly', () => {
  const manifest = readFileSync(join(PACKAGING_DIR, 'windows.manifest'), 'utf8');
  assert.match(manifest, /requestedExecutionLevel level="asInvoker"/);
  assert.match(manifest, /PerMonitorV2/);
  assert.match(manifest, /UTF-8/);

  const nsi = readFileSync(join(PACKAGING_DIR, 'installer.nsi'), 'utf8');
  assert.match(nsi, /^RequestExecutionLevel user$/m);
  assert.match(nsi, /\$LOCALAPPDATA\\Programs\\Dreamports/);
  assert.match(nsi, /WriteUninstaller "\$INSTDIR\\Uninstall\.exe"/);
  assert.match(nsi, /Delete "\$INSTDIR\\dreamports-launcher\.exe"/);
  assert.equal(/\$APPDATA/.test(nsi), false, 'installer/uninstaller must never touch player APPDATA profiles');

  const windres = ['x86_64-w64-mingw32-windres', 'windres']
    .find(cmd => spawnSync(cmd, ['--version'], { stdio: 'ignore' }).status === 0);
  if (windres) {
    const work = join(LOCAL, 'tmp', `test-pkg-winres-${process.pid}`);
    rmSync(work, { recursive: true, force: true });
    mkdirSync(work, { recursive: true });
    try {
      generateLauncherIcons(work, { sizes: [16, 32, 48, 64, 128, 256] });
      copyFileSync(join(PACKAGING_DIR, 'windows.manifest'), join(work, 'windows.manifest'));
      copyFileSync(join(PACKAGING_DIR, 'windows.rc'), join(work, 'windows.rc'));
      const resObj = join(work, 'windows.res');
      const rc = spawnSync(windres, ['-O', 'coff', '-i', 'windows.rc', '-o', resObj], { cwd: work, encoding: 'utf8' });
      assert.equal(rc.status, 0, `${windres} failed:\n${rc.stderr || rc.stdout}`);
      assert.ok(existsSync(resObj) && statSync(resObj).size > 1000, 'compiled .res COFF resource');
    } finally {
      rmSync(work, { recursive: true, force: true });
    }
  }
});
