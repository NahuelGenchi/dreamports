// What share needs from GitHub, through the GitHub CLI (gh) signed in as the contributor: their fork of the
// repository and its GitHub Pages site. Everything it publishes goes out under the contributor's own account.

import { execFile, execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { promisify } from 'node:util';

const execFileAsync = promisify(execFile);

/** The repository Dreamports are made in. */
export const UPSTREAM = 'motherbyte/dreamports';

// The repository moved to the Motherbyte organization from NahuelGenchi/dreamports (#2511), and GitHub sends the old
// name on to the new one, so a folder cloned before the move still has the repository itself as a remote.
const UPSTREAM_NAMES = [UPSTREAM, 'NahuelGenchi/dreamports'].map(name => name.toLowerCase());

/**
 * The lead whose team builds are in the repository itself, on a branch there: it was theirs until it moved to the
 * organization, which is nobody's account, and they keep no fork of it.
 */
export const HOME_LEAD = 'NahuelGenchi';

/** Whether owner/name is the repository Dreamports are made in, under either of its names. */
export const isUpstream = name => UPSTREAM_NAMES.includes(String(name ?? '').toLowerCase());

// The tools' own tests give a stand-in for the GitHub CLI, a script for Node.js, by its path in DREAMPORTS_GH. A
// script named gh put first on the PATH isn't enough: Windows starts no script by a name with no ending, and would
// start the person's own GitHub CLI, which asks the real GitHub (#1912).
const STAND_IN = process.env.DREAMPORTS_GH || null;

// Cached in-memory only (never logged or written to disk) so read-heavy flows like `find` and `kit`
// can use Node's native HTTP keep-alive fetch / GraphQL instead of spawning dozens of `gh` subprocesses.
let tokenResolved = false;
let cachedToken = null;
let cachedLogin = null;

/** Returns the active GitHub CLI auth token in memory when no test stand-in is set, or null. */
export function githubToken() {
  if (STAND_IN) return null;
  if (tokenResolved) return cachedToken;
  tokenResolved = true;
  const fromEnv = process.env.GH_TOKEN || process.env.GITHUB_TOKEN;
  if (fromEnv && fromEnv.trim()) {
    cachedToken = fromEnv.trim();
    return cachedToken;
  }
  try {
    const out = execFileSync('gh', ['auth', 'token'], { encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'], timeout: 5000 }).trim();
    cachedToken = out || null;
  } catch {
    cachedToken = null;
  }
  return cachedToken;
}

/** Whether fast direct HTTPS/GraphQL requests to GitHub can be used instead of spawning `gh` per call. */
export const useDirectHttp = () => Boolean(!STAND_IN && githubToken());

/** Seeds the in-process GitHub login cache (e.g. from GraphQL `viewer.login`). */
export function setSignedInCache(login) {
  if (!STAND_IN && typeof login === 'string' && login.trim()) cachedLogin = login.trim();
}

function gh(args, input) {
  try {
    return execFileSync(STAND_IN ? process.execPath : 'gh', STAND_IN ? [STAND_IN, ...args] : args, { encoding: 'utf8', input, stdio: ['pipe', 'pipe', 'pipe'], maxBuffer: 64 << 20 });
  } catch (error) {
    if (error.code === 'ENOENT') throw new Error('share needs the GitHub CLI: install it from https://cli.github.com, then sign in with gh auth login.');
    const message = (error.stderr || error.message).trim();
    const failure = new Error(message);
    failure.status = Number(/\(HTTP (\d{3})\)/.exec(message)?.[1] ?? 0);
    throw failure;
  }
}

async function ghAsync(args) {
  try {
    const { stdout } = await execFileAsync(STAND_IN ? process.execPath : 'gh', STAND_IN ? [STAND_IN, ...args] : args, { encoding: 'utf8', maxBuffer: 64 << 20 });
    return stdout;
  } catch (error) {
    if (error.code === 'ENOENT') throw new Error('share needs the GitHub CLI: install it from https://cli.github.com, then sign in with gh auth login.');
    const message = (error.stderr || error.message).trim();
    const failure = new Error(message);
    failure.status = Number(/\(HTTP (\d{3})\)/.exec(message)?.[1] ?? 0);
    throw failure;
  }
}

/** Async GitHub REST API call using native keep-alive fetch when available, else async `gh api`. */
export async function apiAsync(path, { method = 'GET', body, timeout = 15000 } = {}) {
  const token = githubToken();
  if (token) {
    const url = path.startsWith('http') ? path : `https://api.github.com/${path.replace(/^\//, '')}`;
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), timeout);
    try {
      const res = await fetch(url, {
        method,
        headers: {
          Accept: 'application/vnd.github+json',
          Authorization: `Bearer ${token}`,
          'User-Agent': 'dreamports-cli',
          ...(body ? { 'Content-Type': 'application/json' } : {}),
        },
        body: body ? JSON.stringify(body) : undefined,
        signal: controller.signal,
      });
      if (res.status === 404) return null;
      const text = await res.text();
      if (!res.ok) {
        const failure = new Error(`GitHub API ${path} failed (HTTP ${res.status}): ${text.slice(0, 200)}`);
        failure.status = res.status;
        throw failure;
      }
      return text.trim() ? JSON.parse(text) : {};
    } finally {
      clearTimeout(timer);
    }
  }
  try {
    const out = await ghAsync(['api', '-X', method, '-H', 'Accept: application/vnd.github+json', path]);
    return out.trim() ? JSON.parse(out) : {};
  } catch (error) {
    if (error.status === 404) return null;
    throw error;
  }
}

/** Async GitHub GraphQL call using native fetch when a token is available; returns `data` or throws. */
export async function graphqlAsync(query, variables = {}, { timeout = 20000 } = {}) {
  const token = githubToken();
  if (!token) throw new Error('No GitHub token available for GraphQL.');
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), timeout);
  try {
    const res = await fetch('https://api.github.com/graphql', {
      method: 'POST',
      headers: {
        Authorization: `Bearer ${token}`,
        'Content-Type': 'application/json',
        'User-Agent': 'dreamports-cli',
      },
      body: JSON.stringify({ query, variables }),
      signal: controller.signal,
    });
    const text = await res.text();
    if (!res.ok) {
      const failure = new Error(`GitHub GraphQL failed (HTTP ${res.status}): ${text.slice(0, 200)}`);
      failure.status = res.status;
      throw failure;
    }
    const json = JSON.parse(text);
    if (json.errors?.length && !json.data) {
      throw new Error(json.errors.map(e => e.message).join('; '));
    }
    return json.data;
  } finally {
    clearTimeout(timer);
  }
}

/** A call to GitHub's REST API: the answer, or null when there's nothing there (404). */
export function api(path, { method = 'GET', body } = {}) {
  try {
    const out = gh(['api', '-X', method, '-H', 'Accept: application/vnd.github+json', path, ...(body ? ['--input', '-'] : [])], body && JSON.stringify(body));
    return out.trim() ? JSON.parse(out) : {};
  } catch (error) {
    if (error.status === 404) return null;
    throw error;
  }
}

/** The contributor's GitHub name, or an error saying how to sign in. */
export function signedInAs() {
  if (!STAND_IN && cachedLogin) return cachedLogin;
  try {
    const login = gh(['api', 'user', '--jq', '.login']).trim();
    if (!STAND_IN && login) cachedLogin = login;
    return login;
  } catch (error) {
    if (error.message.startsWith('share needs')) throw error;
    throw new Error('Sign in to GitHub first, with the GitHub CLI: gh auth login.');
  }
}

/** owner/name of a GitHub remote's address, such as https://github.com/me/dreamports.git; or null. */
export function repositoryOf(url) {
  const found = /github\.com[:/]([^/\s]+)\/([^/\s]+?)(?:\.git)?\/?$/.exec(url);
  return found ? `${found[1]}/${found[2]}` : null;
}

/**
 * The contributor's fork: the first of the folder's remotes ([{ name, url }]) that is one, or the one named `wanted`; or,
 * when none of them is, a fork of the repository on GitHub that they can push to, theirs before an organization's, which
 * it adds to the folder as a remote, so a folder cloned from the repository itself finds a fork made elsewhere. With no
 * fork of theirs, someone who can push to the repository itself gets it, and `wanted` can name it. Returns
 * { remote, repository, owner, name }, or throws with what to run when they have none. `github` is what it asks GitHub
 * and the folder, for tests: { repository(name), forks(), login(), addRemote(name, url) }.
 */
export function findFork(remotes, wanted, github = FROM_GITHUB) {
  const tried = [];
  // the remote that is the repository itself, and whether --fork names it
  let home = null;
  const wantsHome = isUpstream(wanted);
  for (const { name: remote, url } of remotes) {
    const repository = repositoryOf(url);
    if (!repository || (wanted && !wantsHome && repository.toLowerCase() !== wanted.toLowerCase())) continue;
    if (wantsHome && !isUpstream(repository)) continue;
    if (isUpstream(repository)) {
      // kept for the end: the repository itself is where whoever can push to it shares from, with no fork of their own
      home ??= remote;
      continue;
    }
    const found = github.repository(repository);
    if (!found) continue;
    const forkOf = found.parent?.full_name ?? found.source?.full_name;
    if (!found.fork || !isUpstream(forkOf)) {
      tried.push(`${remote} is ${found.full_name}, which isn't a fork of ${UPSTREAM}`);
    } else if (!found.permissions?.push) {
      tried.push(`${remote} is ${found.full_name}, which you can't push to`);
    } else {
      return { remote, repository: found.full_name, owner: found.owner.login, name: found.name };
    }
  }

  // none of the remotes is: a fork on GitHub they can push to, which becomes one
  const login = github.login();
  const mine = (wantsHome ? [] : github.forks())
    .filter(f => f.permissions?.push && (!wanted || f.full_name.toLowerCase() === wanted.toLowerCase()))
    .sort((a, b) => (b.owner.login === login) - (a.owner.login === login));
  if (mine.length) {
    const found = mine[0];
    const taken = new Set(remotes.map(r => r.name));
    let remote = 'fork';
    for (let n = 2; taken.has(remote); n++) remote = `fork-${n}`;
    github.addRemote(remote, found.clone_url);
    console.log(`Your fork ${found.full_name} isn't one of this folder's remotes, so it is now, as ${remote}.`);
    return { remote, repository: found.full_name, owner: found.owner.login, name: found.name };
  }

  // no fork of theirs: whoever can push to the repository itself shares from it, on a branch of its own, as the owner
  // decided once the organization their fork was in became the one that holds the repository (#2515)
  const upstream = !wanted || wantsHome ? github.repository(UPSTREAM) : null;
  if (upstream?.permissions?.push) {
    let remote = home;
    if (!remote) {
      const taken = new Set(remotes.map(r => r.name));
      remote = 'upstream';
      for (let n = 2; taken.has(remote); n++) remote = `upstream-${n}`;
      github.addRemote(remote, upstream.clone_url ?? `https://github.com/${upstream.full_name}.git`);
      console.log(`${upstream.full_name} isn't one of this folder's remotes, so it is now, as ${remote}.`);
    }
    return { remote, repository: upstream.full_name, owner: upstream.owner.login, name: upstream.name };
  }

  if (home) tried.push(`${home} is ${UPSTREAM} itself, which you can't push to`);
  const why = tried.length ? ` (${tried.join('; ')})` : '';
  if (wanted) throw new Error(`${wanted} isn't a fork of ${UPSTREAM} you can push to${why}.`);
  throw new Error(`This needs your own fork of ${UPSTREAM}, and you have none yet${why}. `
    + 'Run gh repo fork --remote, which makes it and adds it to this folder, and run this again.');
}

// GitHub as the GitHub CLI sees it, and this folder's git
const FROM_GITHUB = {
  repository: name => api(`repos/${name}`),
  forks() {
    const all = [];
    for (let page = 1; page <= 10; page++) {
      const some = api(`repos/${UPSTREAM}/forks?per_page=100&page=${page}`) ?? [];
      all.push(...some);
      if (some.length < 100) break;
    }
    return all;
  },
  login: () => signedInAs(),
  addRemote(name, url) {
    execFileSync('git', ['remote', 'add', '--', name, url], { cwd: fileURLToPath(new URL('../../', import.meta.url)), stdio: ['ignore', 'pipe', 'pipe'] });
  },
};

/** Whether GitHub has a commit in a repository, so a link to it there works: a commit that was never pushed has none. */
export function hasCommit(repository, commit) {
  try {
    return !!api(`repos/${repository}/commits/${commit}`);
  } catch (error) {
    // GitHub answers 422 for a commit it doesn't have
    if (error.status === 422) return false;
    throw error;
  }
}

/** The fork's GitHub Pages site: { url, branch, status }, or null while Pages is off. */
export function pagesOf(repository) {
  const pages = api(`repos/${repository}/pages`);
  return pages && { url: pages.html_url.replace(/\/?$/, '/'), branch: pages.source?.branch ?? null, path: pages.source?.path ?? '/', type: pages.build_type, status: pages.status };
}

/** Switches Pages on for the fork, serving the branch as it is. */
export function turnOnPages(repository, branch) {
  api(`repos/${repository}/pages`, { method: 'POST', body: { build_type: 'legacy', source: { branch, path: '/' } } });
  return pagesOf(repository);
}

/** The fork's last Pages build: { status, commit, error }, or null before the first. */
export function lastBuild(repository) {
  const build = api(`repos/${repository}/pages/builds/latest`);
  return build && { status: build.status, commit: build.commit, error: build.error?.message ?? null };
}

/** Asks GitHub to build the Pages site again. */
export function buildPages(repository) {
  api(`repos/${repository}/pages/builds`, { method: 'POST' });
}
