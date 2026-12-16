// The contributor's copies of the original games: where each is on this computer, remembered by `rom` in
// .dreamports/copies.json. The tools read a copy where it is and never copy it, change it or send it anywhere.

import { readFileSync, writeFileSync, mkdirSync, existsSync, statSync, renameSync } from 'node:fs';
import { join } from 'node:path';
import { LOCAL } from './paths.mjs';

const FILE = join(LOCAL, 'copies.json');

function fileStat(path) {
  try {
    const st = statSync(path);
    return { size: st.size, mtimeMs: Math.trunc(st.mtimeMs) };
  } catch {
    return null;
  }
}

/** Every copy remembered, by the SHA-1 of the whole of it: { path, game, name, proof }, and a split disc's `tracks`. */
export function rememberedCopies() {
  try {
    return JSON.parse(readFileSync(FILE, 'utf8'));
  } catch {
    return {};
  }
}

/** Remembers where a copy is, along with its file size and mtime for fast unchanged verification. */
export function remember(sha1, copy) {
  const copies = rememberedCopies();
  const st = copy?.path ? fileStat(copy.path) : null;
  copies[sha1] = st ? { ...copy, stat: st } : copy;
  mkdirSync(LOCAL, { recursive: true });
  const part = `${FILE}.${process.pid}.part`;
  writeFileSync(part, JSON.stringify(copies, null, 2) + '\n');
  renameSync(part, FILE);
}

/** The remembered copy with this SHA-1 that is still where it was, or null. */
export function copyWith(sha1) {
  const copy = rememberedCopies()[sha1];
  return copy && existsSync(copy.path) ? copy : null;
}

/**
 * Verifies that `copy.path` still matches `expectedSha1`, avoiding re-hashing unchanged multi-megabyte/gigabyte files
 * when `size` and `mtimeMs` match the cached stat in `copies.json` (and `.cue` files are always re-checked by tracks).
 * On a cache miss or stat change, invokes `readFn(copy.path)` and updates the stat cache if it matches.
 */
export async function verifyCopySha1(copy, expectedSha1, readFn) {
  if (!copy?.path || !existsSync(copy.path)) return false;
  const isCue = copy.path.toLowerCase().endsWith('.cue');
  const st = !isCue ? fileStat(copy.path) : null;
  if (st && copy.stat && copy.stat.size === st.size && copy.stat.mtimeMs === st.mtimeMs) return true;
  const actual = await readFn(copy.path);
  if (actual?.sha1 !== expectedSha1) return false;
  if (st) {
    try {
      remember(expectedSha1, copy);
    } catch {}
  }
  return true;
}

/** A remembered copy of a game, any version, the one its proof uses first; or null. */
export function copyOf(game, sha1) {
  const exact = copyWith(sha1);
  if (exact) return { sha1, ...exact };
  const other = Object.entries(rememberedCopies()).find(([, c]) => c.game === game && existsSync(c.path));
  return other ? { sha1: other[0], ...other[1] } : null;
}
