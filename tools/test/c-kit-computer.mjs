// npm run test:c-kit-computer: the kit in C built for the computer it's on, next to the same C as WebAssembly, and
// nothing else of test:c-kit, so it needs no browser and no game's files, and runs on every kind of computer the
// consoles' workflows have. Check has only Linux on an Intel chip, where test:c-kit runs these checks among its own;
// this runs them on Linux on an ARM chip and on a Mac with Apple's chip, whose pages of memory are 16 KB (#2199), as a
// launcher in C has to give the same frames on each (docs/NATIVE-LAUNCHER.md). It fails on any frame or sample that
// differs, and on a game that overruns its stack and isn't stopped.

import { mkdirSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { LOCAL } from '../lib/paths.mjs';
import { bothWaysChecks } from './c-kit/both-ways.mjs';

const work = join(LOCAL, 'tmp', 'c-kit-computer');
rmSync(work, { recursive: true, force: true });
mkdirSync(work, { recursive: true });
const exe = name => join(work, process.platform === 'win32' ? `${name}.exe` : name);

const failures = [];
const check = (ok, what) => {
  console.log(`  ${ok ? 'ok' : 'FAILED'}: ${what}`);
  if (!ok) failures.push(what);
};

console.log(`The kit in C on this computer (${process.platform}, ${process.arch}) and as WebAssembly`);
await bothWaysChecks({ work, check, exe });

rmSync(work, { recursive: true, force: true });
if (failures.length) {
  console.error(`\n${failures.length} check${failures.length === 1 ? '' : 's'} failed.`);
  process.exitCode = 1;
} else console.log('\nEvery check passed.');
