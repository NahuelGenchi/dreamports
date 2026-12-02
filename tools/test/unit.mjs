// Auto-discovers and runs unit tests (.github/*/test.mjs and tools/test/*.test.mjs) for npm run check.
import { spawnSync } from 'node:child_process';
import { existsSync, readdirSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const ROOT = fileURLToPath(new URL('../../', import.meta.url));

/** Sorted repository-relative paths of every unit test under .github/ and tools/test/. */
export function unitTests(root = ROOT) {
  const gh = readdirSync(join(root, '.github'), { withFileTypes: true })
    .filter(entry => entry.isDirectory() && existsSync(join(root, '.github', entry.name, 'test.mjs')))
    .map(entry => `.github/${entry.name}/test.mjs`)
    .sort();
  const tools = readdirSync(join(root, 'tools', 'test'), { withFileTypes: true })
    .filter(entry => entry.isFile() && entry.name.endsWith('.test.mjs'))
    .map(entry => `tools/test/${entry.name}`)
    .sort();
  return [...gh, ...tools];
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const files = unitTests(ROOT);
  const result = spawnSync(process.execPath, ['--test', '--test-reporter=dot', ...process.argv.slice(2), ...files], {
    cwd: ROOT,
    stdio: 'inherit',
  });
  process.exit(result.status ?? 1);
}
