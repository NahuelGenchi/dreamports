// npm run dp -- start <game> [c|javascript] [--piece <words or #number>] [--repo <owner/name>] [--team <owner/name>] [--no-newest] [--here]:
// One-shot /dreamport preflight covering steps 2 through 6 in a single command: isolates into a per-session worktree
// when needed, fixes a dreamports.net/code origin remote, brings the folder to newest main, checks required local
// tools and forge auth, finds the game's next task (--take), checks the console's kit and notes, checks remembered
// copies, checks entry sources/compiler, and reports remote/fork status so an agent needs 1 turn instead of 8 to start work.

import { execFile, spawnSync } from 'node:child_process';
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { promisify } from 'node:util';
import { LOCAL, REPO } from './lib/paths.mjs';
import { loadForgeConfig } from './lib/forge.mjs';
import { bringNewest, newestLine } from './newest.mjs';
import { sessions } from './lib/taking.mjs';
import { prepareWorktree } from './lib/workspace.mjs';
import { copyWith, rememberedCopies } from './lib/copies.mjs';
import { readOriginal } from './lib/proof-files.mjs';
import { dreamports } from './readme.mjs';
import { run as runFind } from './find.mjs';
import { run as runKit } from './kit.mjs';
import { run as runNotes } from './notes.mjs';
import { githubToken, isUpstream, repositoryOf } from './lib/github.mjs';
import { remotes } from './lib/preview.mjs';
import { versionOf } from '../src/lib/languages.mjs';

const execFileAsync = promisify(execFile);

const USAGE = 'Usage: npm run dp -- start <game> [c|javascript] [--piece <words or #number>] [--repo <owner/name>] [--team <owner/name>] [--no-newest] [--here]';

async function hasBinary(cmd, args = ['--version']) {
  try {
    await execFileAsync(cmd, args, { timeout: 4000, encoding: 'utf8' });
    return true;
  } catch {
    return false;
  }
}

function findBrowser() {
  if (process.env.CHROME && existsSync(process.env.CHROME)) return process.env.CHROME;
  const candidates = process.platform === 'win32'
    ? ['msedge', 'chrome']
    : process.platform === 'darwin'
      ? ['/Applications/Google Chrome.app/Contents/MacOS/Google Chrome', '/Applications/Chromium.app/Contents/MacOS/Chromium', '/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge']
      : ['google-chrome', 'chromium', 'chromium-browser', 'microsoft-edge'];
  for (const bin of candidates) {
    if (bin.includes('/') || bin.includes('\\')) {
      if (existsSync(bin)) return bin;
    } else {
      const res = spawnSync(process.platform === 'win32' ? 'where' : 'which', [bin], { encoding: 'utf8', timeout: 2000 });
      if (res.status === 0 && res.stdout.trim()) return res.stdout.trim().split('\n')[0];
    }
  }
  return null;
}

function nodeOk() {
  const [maj, min, pat] = process.versions.node.split('.').map(Number);
  return maj > 22 || (maj === 22 && (min > 23 || (min === 23 && pat >= 4)));
}

async function checkEnvironment() {
  const win = process.platform === 'win32';
  const ccBin = process.env.CC || (win ? 'gcc' : 'cc');
  const [gitOk, cmakeOk, ccOk, ghBinOk] = await Promise.all([
    hasBinary('git'),
    win ? Promise.resolve(true) : hasBinary('cmake'),
    win ? Promise.resolve(true) : hasBinary(ccBin),
    hasBinary('gh'),
  ]);
  const browser = findBrowser();
  const ghAuthed = ghBinOk && Boolean(githubToken());
  const missing = [];
  if (!nodeOk()) missing.push(`Node.js 22.23.4+ (found ${process.versions.node})`);
  if (!gitOk) missing.push('git');
  if (!win && !cmakeOk) missing.push('CMake');
  if (!win && !ccOk) missing.push(`C compiler (${ccBin})`);
  if (!browser && !win) missing.push('Chrome/Chromium/Edge');
  if (!ghBinOk) missing.push('GitHub CLI (gh)');
  return { missing, ghBinOk, ghAuthed, browser };
}

function fixOriginIfRedirect() {
  const res = spawnSync('git', ['remote', 'get-url', 'origin'], { cwd: REPO, encoding: 'utf8', timeout: 3000 });
  if (res.status !== 0) return null;
  const url = (res.stdout ?? '').trim().replace(/\/+$/, '');
  if (url !== 'https://dreamports.net/code') return null;
  const config = loadForgeConfig(REPO);
  const active = (config.tiers ?? []).find(t => t.id === config.active) ?? config.tiers?.[0];
  const target = active?.git;
  if (!target) return null;
  spawnSync('git', ['remote', 'set-url', 'origin', target], { cwd: REPO, encoding: 'utf8', timeout: 3000 });
  return target;
}

function resolveLocalGame(words) {
  const here = new Map(dreamports().map(d => [d.game, d]));
  const key = text => (text ?? '').toLowerCase().replace(/\bdreamport\b/g, '').replace(/[^a-z0-9]+/g, ' ').trim();
  const clean = words.map(w => (w.includes('/') ? (() => { try { return versionOf(w).game; } catch { return w; } })() : w));
  const slug = clean.join('-').toLowerCase();
  if (here.has(slug)) return here.get(slug);
  const joined = key(clean.join(' '));
  if (!joined) return null;
  const matches = [...here.values()].filter(d => key(d.entry.title).includes(joined) || key(d.game).includes(joined));
  return matches.length === 1 ? matches[0] : null;
}

function options(args) {
  const found = { rest: [], language: null, piece: null, repo: null, team: null, noNewest: false, here: false };
  for (let i = 0; i < args.length; i++) {
    const arg = args[i];
    if (arg === '--piece' || arg === '--repo' || arg === '--team') {
      if (!args[i + 1] || args[i + 1].startsWith('--')) throw new Error(`${arg} needs a value.\n${USAGE}`);
      found[arg.slice(2)] = args[++i];
    } else if (arg === '--language') {
      const lang = { c: 'c', javascript: 'javascript', js: 'javascript' }[(args[i + 1] ?? '').toLowerCase()];
      if (!lang) throw new Error(`--language takes c or javascript.\n${USAGE}`);
      found.language = lang;
      i++;
    } else if (arg === '--no-newest') {
      found.noNewest = true;
    } else if (arg === '--here') {
      found.here = true;
    } else if (arg.startsWith('--')) {
      throw new Error(`start has no ${arg}.\n${USAGE}`);
    } else {
      found.rest.push(arg);
    }
  }
  // Trailing standalone language word (e.g. `dp start sonic-advance c`)
  if (!found.language && found.rest.length > 1) {
    const tail = { c: 'c', javascript: 'javascript', js: 'javascript' }[found.rest.at(-1).toLowerCase()];
    if (tail) {
      found.language = tail;
      found.rest.pop();
    }
  }
  return found;
}

async function captureRun(fn) {
  const lines = [];
  const orig = console.log;
  console.log = (...parts) => lines.push(parts.map(String).join(' '));
  try {
    const code = await fn();
    return { code: code ?? 0, output: lines.join('\n') };
  } catch (error) {
    return { code: 1, output: lines.join('\n'), error: error.message };
  } finally {
    console.log = orig;
  }
}

export async function run(args) {
  const opts = options(args);
  if (!opts.rest.length) throw new Error(USAGE);

  const redirected = fixOriginIfRedirect();
  if (redirected) console.log(`Origin updated from https://dreamports.net/code to ${redirected}.`);

  const wt = prepareWorktree({ repo: REPO, here: opts.here, noFetch: opts.noNewest });
  if (wt.isolated) {
    console.log(`## Workspace\nIsolated worktree ready: ${wt.folder}\nRun all edits, git commands, and npm run dp commands in this folder so other sessions in the parent workspace are never disturbed.`);
    if (wt.commandChanged) {
      console.log(`The /dreamport command changed on main: read ${wt.folder}/tools/commands/dreamport.md again from the top now and follow it.`);
    }
    const res = spawnSync(
      process.execPath,
      [join(wt.folder, 'tools', 'dp.mjs'), 'start', ...args, '--here', '--no-newest'],
      { cwd: wt.folder, stdio: 'inherit' },
    );
    return res.status ?? 1;
  }

  // Step 2 & 3: newest + environment checks concurrently
  const envPromise = checkEnvironment();
  const newest = opts.noNewest ? null : bringNewest({ here: () => sessions().here() });
  if (newest) {
    console.log(`## Folder\n${newestLine(newest)}`);
    if (!existsSync(join(REPO, 'node_modules'))) console.log('Packages: node_modules/ is missing, run npm ci.');
  } else if (!existsSync(join(REPO, 'node_modules'))) {
    console.log('Packages: node_modules/ is missing, run npm ci.');
  }

  const env = await envPromise;
  console.log(`\n## Tools`);
  if (env.missing.length) console.log(`Missing: ${env.missing.join(', ')}.`);
  else console.log(`Ready (Node ${process.versions.node}, git, compiler, browser, gh).`);
  console.log(`GitHub auth: ${env.ghAuthed ? 'signed in' : 'not signed in (run gh auth login --web --git-protocol https)'}.`);

  // Step 4: find --take + console kit/notes + copy + sources + remotes
  const findArgs = [
    ...opts.rest,
    '--take',
    ...(opts.language ? [opts.language] : []),
    ...(opts.piece ? ['--piece', opts.piece] : []),
    ...(opts.repo ? ['--repo', opts.repo] : []),
    ...(opts.team ? ['--team', opts.team] : []),
  ];

  const local = resolveLocalGame(opts.rest);
  let original = null;
  if (local) {
    try { original = readOriginal(local.game); } catch {}
  }
  const consoleId = original?.console ?? null;

  const kitLines = [];
  const [findRes, kitErr] = await Promise.all([
    captureRun(() => runFind(findArgs)),
    consoleId
      ? runKit([consoleId, ...(opts.repo ? ['--repo', opts.repo] : [])], { log: line => kitLines.push(line) }).then(() => null, error => error.message)
      : Promise.resolve(null),
  ]);
  const kitRes = consoleId ? { output: kitLines.join('\n'), error: kitErr } : null;
  const consoleNotesRes = consoleId ? await captureRun(() => runNotes([consoleId])) : null;

  console.log(`\n## Task`);
  if (findRes.output) console.log(findRes.output);
  if (findRes.error) console.log(`Error: ${findRes.error}`);

  if (consoleId) {
    console.log(`\n## Console (${consoleId})`);
    if (kitRes?.output) console.log(kitRes.output);
    if (consoleNotesRes?.output) console.log(`\n${consoleNotesRes.output}`);
  }

  // Step 4 sources & compiler check
  if (local) {
    const entrySources = local.entry?.sources;
    const hasSources = Array.isArray(entrySources) && entrySources.length > 0;
    const hasCompiler = Boolean(original?.compiler);
    const localSourcesDir = join(LOCAL, 'sources');
    const localSources = existsSync(localSourcesDir) ? readdirSync(localSourcesDir) : [];
    console.log(`\n## Sources and compiler`);
    console.log(`entry.md sources: ${hasSources ? `${entrySources.length} listed` : 'none yet (check tools/commands/parts/sources.md)'}.`);
    console.log(`original.json compiler: ${hasCompiler ? `${original.compiler.name} (${(original.compiler.flags ?? []).join(' ')})` : 'none listed'}.`);
    if (localSources.length) console.log(`Local .dreamports/sources/: ${localSources.join(', ')}.`);
  }

  // Step 5 copy check
  console.log(`\n## Copy`);
  if (original?.sha1) {
    const remembered = copyWith(original.sha1);
    if (remembered) {
      console.log(`Ready: ${original.name} is already remembered (${remembered.path}). Omit the copy question in step 5.`);
    } else {
      console.log(`Needed: no remembered copy for ${original.name} (${original.sha1}). Ask for the path in step 5.`);
    }
  } else {
    const count = Object.keys(rememberedCopies()).length;
    console.log(`No local original.json yet (${count} remembered ${count === 1 ? 'copy' : 'copies'} on this computer).`);
  }

  // Step 6 remotes summary
  const allRemotes = remotes();
  const forkRemote = allRemotes.find(r => {
    const repo = repositoryOf(r.url);
    return repo && !isUpstream(repo);
  });
  const upstreamRemote = allRemotes.find(r => isUpstream(repositoryOf(r.url)));
  console.log(`\n## Remotes`);
  console.log(`Upstream: ${upstreamRemote ? `${upstreamRemote.name} (${repositoryOf(upstreamRemote.url)})` : 'none'}. Fork: ${forkRemote ? `${forkRemote.name} (${repositoryOf(forkRemote.url)})` : 'none (share or gh repo fork handles it)'}.`);

  return findRes.code === 0 ? 0 : findRes.code;
}
