// On Windows, every program the tools start runs with no window of its own. A tool that goes on by itself, as the
// capture's window does (capture.mjs), has no console, and Windows gives each program such a tool starts a new one, on
// the screen: an empty black window for the emulator, for git and for each small command, coming and going while a
// person plays. Asking for none where each is started would be forgotten the next time one is added, so it's asked
// here once, for all of node's ways of starting a program, and a caller that wants its program seen says
// `windowsHide: false`, as the browser a person plays in does (lib/chrome.mjs).

import childProcess from 'node:child_process';
import { syncBuiltinESMExports } from 'node:module';

const plain = value => value !== null && typeof value === 'object' && !Array.isArray(value);

/** The arguments of one of node's ways of starting a program, asking for no window unless they say otherwise. */
export function withNoWindow(args) {
  const at = args.findIndex((arg, i) => i > 0 && plain(arg));
  if (at >= 0) return args.map((arg, i) => (i === at ? { windowsHide: true, ...arg } : arg));
  // with no options of its own, they go before what's called when it ends, or last
  const end = typeof args[args.length - 1] === 'function' ? args.length - 1 : args.length;
  return [...args.slice(0, end), { windowsHide: true }, ...args.slice(end)];
}

/** Has every program started from here on run with no window of its own. Nothing changes off Windows. */
export function startWithNoWindows(platform = process.platform) {
  if (platform !== 'win32') return;
  for (const name of ['spawn', 'spawnSync', 'execFile', 'execFileSync', 'exec', 'execSync', 'fork']) {
    const start = childProcess[name];
    childProcess[name] = function (...args) { return start.apply(this, withNoWindow(args)); };
  }
  // so that `import { spawn } from 'node:child_process'` gives these everywhere
  syncBuiltinESMExports();
}
