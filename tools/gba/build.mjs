// Builds the reference emulator on the contributor's computer: mGBA's library, from mGBA's own repository at a fixed
// version, and original.c and read.c against it. Everything lands in .dreamports/gba/, which never goes in a commit, and none
// of it is ever part of a Dreamport or of dreamports.net. It needs git, CMake and a C compiler. On Windows it gets the
// last two for itself and builds in a folder of its own, keeping only the two programs (windows.mjs).

import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { copyFileSync, existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { basename, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { LOCAL } from '../lib/paths.mjs';
import { buildJobs } from '../lib/jobs.mjs';
import { windowsTools, WINDOWS_BUILD } from './windows.mjs';

/** mGBA's version, the same on every computer so the original plays the same everywhere. */
export const MGBA_VERSION = '0.10.5';
/** The commit that version's tag names in mGBA's repository. A tag can be moved to other code and a commit can't,
 *  so the setup asks for this commit and builds nothing else. */
export const MGBA_COMMIT = '26b7884bc25a5933960f3cdcd98bac1ae14d42e2';
const MGBA_REPOSITORY = 'https://github.com/mgba-emu/mgba.git';

const FOLDER = join(LOCAL, 'gba');
// where it's built, which on Windows isn't where the programs end up
const WORK = process.platform === 'win32' ? WINDOWS_BUILD : FOLDER;
// mGBA's source: a copy of its repository already on this computer ($MGBA_SOURCE), or one the setup gets
const SOURCE = process.env.MGBA_SOURCE || join(WORK, 'mgba');
const BUILD = join(WORK, 'mgba-build');
const HARNESS = fileURLToPath(new URL('./original.c', import.meta.url));
const READER_SOURCE = fileURLToPath(new URL('./read.c', import.meta.url));
const LINKED_SOURCE = fileURLToPath(new URL('./linked.c', import.meta.url));
const ON_WINDOWS = fileURLToPath(new URL('./on-windows.h', import.meta.url));
// what ran of the original, which both programs that run it write (ran.h)
const RAN = fileURLToPath(new URL('./ran.h', import.meta.url));
// and the cartridge's data it used (used.h)
const USED = fileURLToPath(new URL('./used.h', import.meta.url));
// the route finder's search, which the program that runs the original includes (lib/explore.h)
const EXPLORE = fileURLToPath(new URL('../lib/explore.h', import.meta.url));
/** The program that runs the original (original.c). */
export const ORIGINAL = join(FOLDER, process.platform === 'win32' ? 'original.exe' : 'original');
/** The program that runs two to four linked copies of the original (linked.c). */
export const LINKED = join(FOLDER, process.platform === 'win32' ? 'linked.exe' : 'linked');
/** The program that prints the original's instructions (read.c). */
export const READER = join(FOLDER, process.platform === 'win32' ? 'read.exe' : 'read');
const STAMP = join(FOLDER, 'built.json');
// The program that calls one function of the original at a time, for the function check (call.c), with a stamp of its
// own: the check builds it when it's missing, and nothing else waits for it.
const CALLER_SOURCE = fileURLToPath(new URL('./call.c', import.meta.url));
export const CALLER = join(FOLDER, process.platform === 'win32' ? 'call.exe' : 'call');
const CALLER_STAMP = join(FOLDER, 'built-call.json');
const caller = () => sha1(CALLER_SOURCE, ON_WINDOWS);
/** Whether the program that calls the original's functions is built, from this version of mGBA and of call.c. */
export function isCallerBuilt() {
  try {
    const stamp = JSON.parse(readFileSync(CALLER_STAMP, 'utf8'));
    return existsSync(CALLER) && stamp.mgba === MGBA_VERSION && stamp.caller === caller();
  } catch {
    return false;
  }
}

// The program that runs a cartridge in the reference emulator and the GBA kit's clock beside it, an instruction at a
// time, to measure every cycle the clock counts against the emulator's (clock-check.c, kit/gba/c/clock.c): built when
// its test asks, with a stamp of its own.
const CLOCK_SOURCE = fileURLToPath(new URL('./clock-check.c', import.meta.url));
const KIT_CLOCK = fileURLToPath(new URL('../../kit/gba/c/clock.c', import.meta.url));
const KIT_CLOCK_HEADER = fileURLToPath(new URL('../../kit/gba/c/clock.h', import.meta.url));
const KIT_C = fileURLToPath(new URL('../../kit/c/', import.meta.url));
export const CLOCK = join(FOLDER, process.platform === 'win32' ? 'clock-check.exe' : 'clock-check');
const CLOCK_STAMP = join(FOLDER, 'built-clock.json');
const clock = () => sha1(CLOCK_SOURCE, KIT_CLOCK, KIT_CLOCK_HEADER, ON_WINDOWS);
/** Whether the program that checks the kit's clock is built, from this version of mGBA and of the clock. */
export function isClockBuilt() {
  try {
    const stamp = JSON.parse(readFileSync(CLOCK_STAMP, 'utf8'));
    return existsSync(CLOCK) && stamp.mgba === MGBA_VERSION && stamp.clock === clock();
  } catch {
    return false;
  }
}

const sha1 = (...files) => files.reduce((hash, file) => hash.update(readFileSync(file)), createHash('sha1')).digest('hex');
const harness = () => sha1(HARNESS, ON_WINDOWS, EXPLORE, RAN, USED);
const reader = () => sha1(READER_SOURCE, ON_WINDOWS);
const linked = () => sha1(LINKED_SOURCE, ON_WINDOWS, RAN, USED);
const built = () => {
  try { return JSON.parse(readFileSync(STAMP, 'utf8')); } catch { return {}; }
};

/** Whether the reference emulator is built, from this version of mGBA, of original.c and of read.c. */
export function isBuilt() {
  const stamp = built();
  return existsSync(ORIGINAL) && existsSync(READER) && existsSync(LINKED) && stamp.mgba === MGBA_VERSION && stamp.program === harness() && stamp.reader === reader() && stamp.linked === linked();
}

function run(command, args, what, env) {
  const result = spawnSync(command, args, { stdio: ['ignore', 'ignore', 'pipe'], encoding: 'utf8', env });
  if (result.error?.code === 'ENOENT') throw new Error(`${what} needs ${command}, which isn't installed.`);
  if (result.status !== 0) throw new Error(`${what} failed:\n${(result.stderr ?? '').trim().split('\n').slice(-20).join('\n')}`);
}

/** Builds what is missing, saying each step. */
export function build(log = console.log) {
  withBuildTools(log, tools => buildHere(log, tools));
}

/** Does `work` with what builds here: on Windows a compiler and CMake got for this once and cleared away after
 *  (windows.mjs), which `work` is given, and anywhere else the computer's own, when it's given null. */
export function withBuildTools(log, work) {
  mkdirSync(FOLDER, { recursive: true });
  if (process.platform !== 'win32') return work(null);
  rmSync(WINDOWS_BUILD, { recursive: true, force: true });
  try {
    return work(windowsTools(log));
  } finally {
    // it's about a gigabyte, and a later build gets it all again. One that won't go is emptied by the next build
    try { rmSync(WINDOWS_BUILD, { recursive: true, force: true }); } catch {}
  }
}

/** Builds the reference emulator with those tools. */
export const buildWith = (log, tools) => buildHere(log, tools);

function buildHere(log, windows) {
  let { mgba, source } = built();
  if (mgba !== MGBA_VERSION || !source || !existsSync(join(BUILD, 'libmgba.a')) || !existsSync(join(source, 'include'))) {
    if (!existsSync(join(SOURCE, 'CMakeLists.txt'))) {
      if (process.env.MGBA_SOURCE) throw new Error(`MGBA_SOURCE names ${SOURCE}, which has no copy of mGBA's source.`);
      log(`Getting mGBA ${MGBA_VERSION} from its repository…`);
      // the commit by its own name, not the tag's: git gives that commit or nothing
      mkdirSync(SOURCE, { recursive: true });
      try {
        run('git', ['-C', SOURCE, 'init', '--quiet'], 'Getting mGBA');
        run('git', ['-C', SOURCE, 'fetch', '--quiet', '--depth', '1', MGBA_REPOSITORY, MGBA_COMMIT], 'Getting mGBA');
        run('git', ['-C', SOURCE, '-c', 'advice.detachedHead=false', 'checkout', '--quiet', 'FETCH_HEAD'], 'Getting mGBA');
      } catch (error) {
        // half a copy would pass for a whole one the next time
        rmSync(SOURCE, { recursive: true, force: true });
        throw error;
      }
    }
    // A copy git made, this one or $MGBA_SOURCE, has to be at that commit. One with no git folder, such as an
    // unpacked archive, is the person's own to answer for, and only its version is checked.
    if (existsSync(join(SOURCE, '.git'))) {
      const head = spawnSync('git', ['-C', SOURCE, 'rev-parse', 'HEAD'], { encoding: 'utf8' }).stdout?.trim();
      if (head !== MGBA_COMMIT) {
        throw new Error(`The proof tools build mGBA ${MGBA_VERSION} at commit ${MGBA_COMMIT}, and ${SOURCE} is at ${head || 'no commit git can name'}.`);
      }
    }
    const version = readFileSync(join(SOURCE, 'version.cmake'), 'utf8').match(/LIB_VERSION_MAJOR (\d+)\)[^]*LIB_VERSION_MINOR (\d+)\)[^]*LIB_VERSION_PATCH (\d+)\)/);
    if (version?.slice(1).join('.') !== MGBA_VERSION) {
      throw new Error(`The proof tools use mGBA ${MGBA_VERSION}, and ${SOURCE} holds ${version ? version.slice(1).join('.') : 'another version'}.`);
    }
    log('Building mGBA\'s library (a minute or two)…');
    // the library only, with the Game Boy Advance and nothing else: no BIOS, frontends, sound or video files
    const cmake = windows?.cmake ?? 'cmake';
    run(cmake, ['-S', SOURCE, '-B', BUILD, '-DLIBMGBA_ONLY=ON', '-DM_CORE_GB=OFF', '-DBUILD_LTO=OFF', '-DCMAKE_BUILD_TYPE=Release',
      ...(windows ? ['-G', 'MinGW Makefiles', `-DCMAKE_MAKE_PROGRAM=${windows.make}`, `-DCMAKE_C_COMPILER=${windows.gcc}`] : []),
      // mGBA 0.10.5 asks for an old CMake, which CMake 4 no longer accepts without this
      '-DCMAKE_POLICY_VERSION_MINIMUM=3.5'], 'Setting up mGBA\'s build', windows?.env);
    // the library alone: on Windows the rest is text files for mGBA's installer, made with a program the compiler's differs from
    run(cmake, ['--build', BUILD, '--parallel', String(buildJobs()), '--target', 'mgba'], 'Building mGBA', windows?.env);
    [mgba, source] = [MGBA_VERSION, SOURCE];
    writeFileSync(STAMP, JSON.stringify({ mgba, source }) + '\n');
  }
  log('Building the program that runs the original…');
  const compiler = windows?.gcc ?? (process.env.CC || 'cc');
  const headers = ['-I', join(source, 'include'), '-I', join(BUILD, 'include')];
  // the programs and their sources are where the compiler can read them, and the programs come back here at the end
  const beside = file => {
    if (!windows) return file;
    copyFileSync(file, join(WORK, basename(file)));
    return join(WORK, basename(file));
  };
  beside(ON_WINDOWS);
  beside(EXPLORE);
  beside(RAN);
  beside(USED);
  const made = program => join(WORK, basename(program));
  // on macOS, mGBA's library asks Apple's CoreFoundation where the program is, and on Windows it needs Windows' own
  // libraries, and -static so the programs run once the compiler has gone
  const library = [join(BUILD, 'libmgba.a'), '-lm', ...(process.platform === 'linux' ? ['-lpthread'] : []), ...(process.platform === 'darwin' ? ['-framework', 'CoreFoundation'] : []),
    ...(windows ? ['-static', '-lws2_32', '-lshlwapi', '-lshell32', '-lole32', '-luuid', '-lwinmm', '-liphlpapi'] : [])];
  run(compiler, ['-O2', '-o', made(ORIGINAL), beside(HARNESS), ...(windows ? [] : ['-I', dirname(EXPLORE)]), ...headers, ...library], 'Building the program that runs the original', windows?.env);
  // the decoder's text is in mGBA's debugger part, which the library leaves out: decoder.c is built again with it,
  // on its own, as the rest has to be built as the library was. Its headers declare strlcpy unless told the computer
  // has one, and macOS's is a macro, so there they have to be told
  log('Building the program that prints the original\'s instructions…');
  const decoder = join(WORK, 'decoder.o');
  run(compiler, ['-O2', '-c', '-DUSE_DEBUGGERS', ...(process.platform === 'darwin' ? ['-DHAVE_STRLCPY'] : []), '-o', decoder, join(source, 'src', 'arm', 'decoder.c'), ...headers], 'Building mGBA\'s decoder', windows?.env);
  run(compiler, ['-O2', '-o', made(READER), beside(READER_SOURCE), decoder, ...headers, ...library], 'Building the program that prints the original\'s instructions', windows?.env);
  log('Building the program that runs linked copies of the original…');
  run(compiler, ['-O2', '-o', made(LINKED), beside(LINKED_SOURCE), ...headers, ...library], 'Building the program that runs linked copies of the original', windows?.env);
  log('Building the program that calls the original\'s functions…');
  run(compiler, ['-O2', '-o', made(CALLER), beside(CALLER_SOURCE), ...headers, ...library], 'Building the program that calls the original\'s functions', windows?.env);
  if (windows) copyFileSync(made(CALLER), CALLER);
  writeFileSync(CALLER_STAMP, JSON.stringify({ mgba, caller: caller() }) + '\n');
  log('Building the program that checks the kit\'s clock…');
  run(compiler, ['-O2', '-o', made(CLOCK), beside(CLOCK_SOURCE), beside(KIT_CLOCK), '-DGBA_CLOCK_CODE=check_code', '-DGBA_CLOCK_DATA=check_data', '-I', dirname(KIT_CLOCK), '-I', KIT_C, ...headers, ...library], 'Building the program that checks the kit\'s clock', windows?.env);
  if (windows) copyFileSync(made(CLOCK), CLOCK);
  writeFileSync(CLOCK_STAMP, JSON.stringify({ mgba, clock: clock() }) + '\n');
  if (windows) {
    copyFileSync(made(ORIGINAL), ORIGINAL);
    copyFileSync(made(READER), READER);
    copyFileSync(made(LINKED), LINKED);
  }
  writeFileSync(STAMP, JSON.stringify({ mgba, source, program: harness(), reader: reader(), linked: linked() }) + '\n');
}
