/*
 * Provisions pinned SDL3 libraries cleanly for the Dreamports native launcher
 * across Linux (x86_64/arm64), macOS (arm64), and Windows (x64 MinGW).
 *
 * SPDX-License-Identifier: MIT
 */

import { spawnSync } from 'node:child_process';
import { cpSync, existsSync, mkdirSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { fetchChecked } from '../tools/lib/download.mjs';
import { buildJobs } from '../tools/lib/jobs.mjs';
import { LOCAL } from '../tools/lib/paths.mjs';

export const SDL3_VERSION = '3.4.22';
export const SDL3_SOURCE_URL = `https://github.com/libsdl-org/SDL/releases/download/release-${SDL3_VERSION}/SDL3-${SDL3_VERSION}.tar.gz`;
export const SDL3_SOURCE_SHA256 = '60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427';
export const SDL3_MINGW_URL = `https://github.com/libsdl-org/SDL/releases/download/release-${SDL3_VERSION}/SDL3-devel-${SDL3_VERSION}-mingw.tar.gz`;
export const SDL3_MINGW_SHA256 = 'ae41d22d9ce52214e9d691415caaa1205d9e3eedd0a903a87b0202dba73975c0';

const STAMP_FILE = '.dreamports-sdl3-version';

function run(command, args, what, cwd) {
  const res = spawnSync(command, args, { cwd, stdio: ['ignore', 'pipe', 'pipe'], encoding: 'utf8', maxBuffer: 1 << 24 });
  if (res.error?.code === 'ENOENT') throw new Error(`${what} requires ${command}, which is not installed.`);
  if (res.status !== 0) {
    const tail = `${res.stdout ?? ''}\n${res.stderr ?? ''}`.trim().split('\n').slice(-25).join('\n');
    throw new Error(`${what} failed:\n${tail}`);
  }
}

function hasInstalledPrefix(prefix) {
  if (!existsSync(join(prefix, 'include', 'SDL3', 'SDL.h'))) return false;
  try {
    if (readFileSync(join(prefix, STAMP_FILE), 'utf8').trim() !== SDL3_VERSION) return false;
  } catch {
    return false;
  }
  const hasLib = ['lib', 'lib64'].some(sub => {
    const dir = join(prefix, sub);
    return existsSync(dir) && readdirSync(dir).some(name => /^libSDL3\b/.test(name));
  });
  if (!hasLib) return false;
  if (process.platform === 'win32' && !existsSync(join(prefix, 'bin', 'SDL3.dll'))) return false;
  return true;
}

const tarBin = () => (process.platform === 'win32' ? join(process.env.SystemRoot ?? 'C:\\Windows', 'System32', 'tar.exe') : 'tar');

const hasNinja = () => {
  const res = spawnSync('ninja', ['--version'], { stdio: 'ignore' });
  return !res.error && res.status === 0;
};

/** Ensures SDL3 `SDL3_VERSION` is installed into `prefix` (`process.env.SDL3_PREFIX` or `.dreamports/sdl3`). */
export async function ensureSdl3({ prefix = process.env.SDL3_PREFIX || join(LOCAL, 'sdl3'), log = console.log } = {}) {
  const dest = resolve(prefix);
  if (hasInstalledPrefix(dest)) return dest;

  const work = join(LOCAL, 'tmp', `sdl3-install-${process.pid}`);
  rmSync(work, { recursive: true, force: true });
  mkdirSync(work, { recursive: true });
  rmSync(dest, { recursive: true, force: true });

  try {
    if (process.platform === 'win32') {
      log(`Getting SDL3 ${SDL3_VERSION} for Windows MinGW...`);
      const archiveBytes = await fetchChecked(SDL3_MINGW_URL, SDL3_MINGW_SHA256, `SDL3 ${SDL3_VERSION} MinGW archive`, { log });
      const archivePath = join(work, `SDL3-devel-${SDL3_VERSION}-mingw.tar.gz`);
      writeFileSync(archivePath, archiveBytes);
      const extractDir = join(work, 'unpack');
      mkdirSync(extractDir, { recursive: true });
      run(tarBin(), ['-xf', archivePath, '-C', extractDir, `SDL3-${SDL3_VERSION}/x86_64-w64-mingw32`], 'Unpacking SDL3 MinGW archive', work);
      mkdirSync(dest, { recursive: true });
      cpSync(join(extractDir, `SDL3-${SDL3_VERSION}`, 'x86_64-w64-mingw32'), dest, { recursive: true });
    } else {
      log(`Getting SDL3 ${SDL3_VERSION} source archive...`);
      const archiveBytes = await fetchChecked(SDL3_SOURCE_URL, SDL3_SOURCE_SHA256, `SDL3 ${SDL3_VERSION} source archive`, { log });
      const archivePath = join(work, `SDL3-${SDL3_VERSION}.tar.gz`);
      writeFileSync(archivePath, archiveBytes);
      const extractDir = join(work, 'src');
      mkdirSync(extractDir, { recursive: true });
      run(tarBin(), ['-xf', archivePath, '-C', extractDir], 'Unpacking SDL3 source archive', work);
      const srcDir = join(extractDir, `SDL3-${SDL3_VERSION}`);
      const buildDir = join(work, 'build');
      mkdirSync(dest, { recursive: true });
      log(`Building SDL3 ${SDL3_VERSION} with CMake (${buildJobs()} jobs)...`);
      const consoleOnly = process.platform === 'linux' && !existsSync('/usr/include/X11/Xlib.h') && !existsSync('/usr/include/wayland-client.h');
      run('cmake', [
        '-S', srcDir,
        '-B', buildDir,
        ...(hasNinja() ? ['-G', 'Ninja'] : []),
        '-DCMAKE_BUILD_TYPE=Release',
        `-DCMAKE_INSTALL_PREFIX=${dest}`,
        '-DCMAKE_INSTALL_LIBDIR=lib',
        ...(consoleOnly ? ['-DSDL_UNIX_CONSOLE_BUILD=ON'] : []),
        '-DSDL_TESTS=OFF',
        '-DSDL_EXAMPLES=OFF',
        '-DSDL_INSTALL_TESTS=OFF',
      ], 'Configuring SDL3 with CMake', work);
      run('cmake', ['--build', buildDir, '--parallel', String(buildJobs())], 'Building SDL3 with CMake', work);
      run('cmake', ['--install', buildDir], 'Installing SDL3 with CMake', work);
    }

    writeFileSync(join(dest, STAMP_FILE), `${SDL3_VERSION}\n`);
    if (!hasInstalledPrefix(dest)) throw new Error(`SDL3 ${SDL3_VERSION} installation in ${dest} is incomplete.`);
    return dest;
  } catch (error) {
    rmSync(dest, { recursive: true, force: true });
    throw error;
  } finally {
    rmSync(work, { recursive: true, force: true });
  }
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const args = process.argv.slice(2);
  const idx = args.indexOf('--prefix');
  const prefix = idx >= 0 && args[idx + 1] ? args[idx + 1] : undefined;
  const installed = await ensureSdl3({ prefix });
  console.log(installed);
}
