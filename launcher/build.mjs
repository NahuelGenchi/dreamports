// Builds the native Dreamports SDL3 launcher binary or installed game shared libraries.
import { readdirSync, existsSync } from 'node:fs';
import { join } from 'node:path';
import { buildGameModule, buildLauncher } from '../tools/lib/c.mjs';
import { LOCAL, REPO } from '../tools/lib/paths.mjs';

const GAMES_DIR = join(REPO, 'games');

function moduleExt() {
  if (process.platform === 'win32') return '.dll';
  if (process.platform === 'darwin') return '.dylib';
  return '.so';
}

function hasCEntry(game) {
  const folder = join(GAMES_DIR, game);
  return existsSync(join(folder, 'parts.json')) || existsSync(join(folder, 'c', 'parts.json'));
}

const args = process.argv.slice(2);
if (args[0] === '--module') {
  const game = args[1];
  if (!game) {
    console.error('Usage: node launcher/build.mjs --module <game> [--out <path>]');
    process.exit(2);
  }
  const outIdx = args.indexOf('--out');
  const outDir = join(LOCAL, 'launcher', 'modules');
  const out = outIdx >= 0 && args[outIdx + 1] ? args[outIdx + 1] : join(outDir, `${game}${moduleExt()}`);
  const folder = existsSync(join(GAMES_DIR, game, 'parts.json')) ? join(GAMES_DIR, game) : join(GAMES_DIR, game, 'c');
  console.log(await buildGameModule(folder, out));
} else if (args[0] === '--all-modules') {
  const outDir = args[1] || join(LOCAL, 'launcher', 'modules');
  const entries = readdirSync(GAMES_DIR, { withFileTypes: true }).filter(e => e.isDirectory() && hasCEntry(e.name));
  for (const e of entries.sort((a, b) => a.name.localeCompare(b.name))) {
    const folder = existsSync(join(GAMES_DIR, e.name, 'parts.json'))
      ? join(GAMES_DIR, e.name)
      : join(GAMES_DIR, e.name, 'c');
    const out = join(outDir, `${e.name}${moduleExt()}`);
    console.log(await buildGameModule(folder, out));
  }
} else {
  const defaultOut = join(LOCAL, 'launcher', process.platform === 'win32' ? 'dreamports-launcher.exe' : 'dreamports-launcher');
  const out = args[0] || defaultOut;
  console.log(buildLauncher(out));
}
