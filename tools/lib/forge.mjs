// Unified 3-tier Forge Adapter: GitHub (Tier 1), Codeberg / Forgejo (Tier 2), and Radicle P2P (Tier 3).
// Reads forge.json from the repository root so every tool, generated link, live probe, and failover switch shares one source of truth.

import { execFileSync, spawnSync } from 'node:child_process';
import { existsSync, readFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { join } from 'node:path';
import { REPO } from './paths.mjs';
import { createGitHubDriver } from './forge/github.mjs';
import { createForgejoDriver } from './forge/forgejo.mjs';
import { createRadicleDriver, radBinary } from './forge/radicle.mjs';

export const FORGE_FILE = 'forge.json';

export const DEFAULT_FORGE_CONFIG = {
  active: 'github',
  tiers: [
    {
      id: 'github',
      driver: 'github',
      repo: 'motherbyte/dreamports',
      web: 'https://github.com/motherbyte/dreamports',
      git: 'https://github.com/motherbyte/dreamports.git',
      remote: 'origin',
    },
    {
      id: 'codeberg',
      driver: 'forgejo',
      host: 'https://codeberg.org',
      repo: 'dreamports/dreamports',
      web: 'https://codeberg.org/dreamports/dreamports',
      git: 'https://codeberg.org/dreamports/dreamports.git',
      remote: 'codeberg',
    },
    {
      id: 'radicle',
      driver: 'radicle',
      rid: null,
      seed: 'iris.radicle.xyz',
      web: null,
      delegate: null,
      remote: 'rad',
    },
  ],
};

/** Loads forge.json from `folder`, falling back to DEFAULT_FORGE_CONFIG when absent (e.g. isolated temp test dirs). */
export function loadForgeConfig(folder = REPO) {
  const path = join(folder, FORGE_FILE);
  if (!existsSync(path)) return structuredClone(DEFAULT_FORGE_CONFIG);
  return JSON.parse(readFileSync(path, 'utf8'));
}

/** Returns a tier entry from `config` by id, or the active tier when `id` is omitted. */
export function tierOf(config, id = null) {
  const wanted = id || config.active || 'github';
  const found = (config.tiers ?? []).find(t => t.id === wanted);
  if (!found) throw new Error(`Unknown forge tier "${wanted}" in ${FORGE_FILE}. Expected one of: ${(config.tiers ?? []).map(t => t.id).join(', ')}.`);
  return found;
}

/** Creates a ForgeDriver for the selected tier id (defaulting to DREAMPORTS_FORGE or forge.json's active tier). */
export function createForge({ folder = REPO, tier = null, env = process.env, drivers = {} } = {}) {
  const config = loadForgeConfig(folder);
  const chosen = tierOf(config, tier || env.DREAMPORTS_FORGE || config.active);
  if (chosen.driver === 'github') return createGitHubDriver(chosen, drivers.github);
  if (chosen.driver === 'forgejo') return createForgejoDriver(chosen, drivers.forgejo);
  if (chosen.driver === 'radicle') return createRadicleDriver(chosen, drivers.radicle);
  throw new Error(`Unsupported forge driver "${chosen.driver}" for tier "${chosen.id}".`);
}

/**
 * Generates the open-issues search URL for a label on the active forge (used by `tools/kit.mjs` for README/STATUS tables).
 * When `repoOverride` is passed on GitHub, keeps exact backwards-compatibility with custom test repositories.
 */
export function issuesSearchUrlFor(label, { folder = REPO, tier = null, repoOverride = null } = {}) {
  const config = loadForgeConfig(folder);
  const chosen = tierOf(config, tier || config.active);
  if (chosen.driver === 'github') {
    const repo = repoOverride || chosen.repo;
    return `https://github.com/${repo}/issues?q=${encodeURIComponent(`is:issue state:open label:${label}`)}`;
  }
  if (chosen.driver === 'forgejo') {
    const web = (chosen.web || `${chosen.host}/${chosen.repo}`).replace(/\/$/, '');
    return `${web}/issues?state=open&labels=${encodeURIComponent(label)}`;
  }
  if (chosen.driver === 'radicle') {
    const web = chosen.web ? chosen.web.replace(/\/$/, '') : (chosen.rid ? `https://app.radicle.xyz/nodes/${chosen.seed || 'iris.radicle.xyz'}/${chosen.rid}` : null);
    return web ? `${web}/issues?label=${encodeURIComponent(label)}` : 'docs/STATUS.md';
  }
  return 'docs/STATUS.md';
}

/**
 * Generates a contributor profile Markdown link (or plain handle on Radicle) for the active forge.
 */
export function profileLinkFor(handle, { folder = REPO, tier = null } = {}) {
  const config = loadForgeConfig(folder);
  const chosen = tierOf(config, tier || config.active);
  if (chosen.driver === 'github') return `[${handle}](https://github.com/${handle})`;
  if (chosen.driver === 'forgejo') {
    const host = (chosen.host || 'https://codeberg.org').replace(/\/$/, '');
    return `[${handle}](${host}/${handle})`;
  }
  return String(handle);
}

/**
 * Generates an issue URL on the active forge, or null when no web issue URL applies.
 */
export function issueUrlFor(number, { folder = REPO, tier = null, repoOverride = null } = {}) {
  if (!number) return null;
  const config = loadForgeConfig(folder);
  const chosen = tierOf(config, tier || config.active);
  if (chosen.driver === 'github') {
    const repo = repoOverride || chosen.repo;
    return `https://github.com/${repo}/issues/${number}`;
  }
  if (chosen.driver === 'forgejo') {
    const web = (chosen.web || `${chosen.host}/${chosen.repo}`).replace(/\/$/, '');
    return `${web}/issues/${number}`;
  }
  if (chosen.driver === 'radicle') {
    const web = chosen.web ? chosen.web.replace(/\/$/, '') : (chosen.rid ? `https://app.radicle.xyz/nodes/${chosen.seed || 'iris.radicle.xyz'}/${chosen.rid}` : null);
    return web ? `${web}/issues/${number}` : null;
  }
  return null;
}

/**
 * Runs a read-only operation across configured tiers in priority order (GitHub → Codeberg → Radicle) until one succeeds.
 * Never use for writes (writes must target only a single write-enabled tier to avoid split-brain claims).
 */
export function readWithFallback(fn, { folder = REPO, env = process.env, drivers = {} } = {}) {
  const config = loadForgeConfig(folder);
  const errors = [];
  for (const tier of config.tiers ?? []) {
    if (tier.driver === 'radicle' && !tier.rid) continue;
    try {
      const forge = createForge({ folder, tier: tier.id, env, drivers });
      return { tier: tier.id, forge, value: fn(forge) };
    } catch (error) {
      errors.push(`${tier.id}: ${error.message}`);
    }
  }
  throw new Error(`All forge tiers failed:\n  ${errors.join('\n  ')}`);
}

/**
 * Returns the Git fetch/ls-remote target for a tier: its configured local remote name if present,
 * otherwise its direct Git URL from forge.json (so failover works even on fresh clones with only `origin`).
 */
export function tierGitTarget(tier, existingRemotes = []) {
  if (tier.remote && existingRemotes.includes(tier.remote)) {
    return { target: tier.remote, refName: tier.remote, configured: true };
  }
  if (tier.driver === 'radicle') {
    if (!tier.rid) return null;
    const raw = tier.rid.replace(/^rad:/, '');
    return { target: `rad://${raw}`, refName: tier.remote || 'rad', configured: false };
  }
  if (tier.git) {
    return { target: tier.git, refName: tier.remote || tier.id, configured: false };
  }
  return null;
}

const SHA_RE = /^([0-9a-f]{40})\s/m;

function defaultGitLsRemote(target, { folder = REPO, env = process.env, timeout = 8000 } = {}) {
  const res = spawnSync('git', ['ls-remote', target, 'refs/heads/main'], {
    cwd: folder,
    env: { ...env, GIT_TERMINAL_PROMPT: '0', GIT_SSH_COMMAND: env.GIT_SSH_COMMAND || 'ssh -o BatchMode=yes -o ConnectTimeout=5' },
    encoding: 'utf8',
    timeout,
  });
  if (res.status !== 0) return null;
  return SHA_RE.exec(res.stdout ?? '')?.[1] ?? null;
}

function defaultHttpJson(url, { timeout = 6, token = null } = {}) {
  const args = ['-sS', '--max-time', String(timeout), '-H', 'Accept: application/json', '-H', 'User-Agent: dreamports-cli', '-w', '\n%{http_code}'];
  if (token) args.push('-H', `Authorization: token ${token}`);
  args.push(url);
  const res = spawnSync('curl', args, { encoding: 'utf8', timeout: (timeout + 2) * 1000 });
  if (res.status !== 0) return { ok: false, status: 0, data: null, error: (res.stderr || 'network error').trim() };
  const out = res.stdout ?? '';
  const split = out.lastIndexOf('\n');
  const status = Number(out.slice(split + 1).trim());
  const body = out.slice(0, split).trim();
  if (status < 200 || status >= 300) return { ok: false, status, data: null, error: `HTTP ${status}` };
  try {
    return { ok: true, status, data: body ? JSON.parse(body) : {}, error: null };
  } catch {
    return { ok: false, status, data: null, error: 'invalid JSON' };
  }
}

function defaultRadStorageMain(tier, env = process.env) {
  if (!tier.rid) return null;
  const radHome = env.RAD_HOME || join(homedir(), '.radicle');
  const storage = join(radHome, 'storage', tier.rid.replace(/^rad:/, ''));
  if (!existsSync(storage)) return null;
  const res = spawnSync('git', ['--git-dir', storage, 'rev-parse', '--verify', '-q', 'refs/heads/main'], { encoding: 'utf8', timeout: 4000 });
  if (res.status !== 0) return null;
  const sha = (res.stdout ?? '').trim();
  return /^[0-9a-f]{40}$/.test(sha) ? sha : null;
}

function defaultRadIdentity(env = process.env) {
  const res = spawnSync(radBinary(env), ['self', '--did'], { env, encoding: 'utf8', timeout: 4000 });
  return res.status === 0 && (res.stdout ?? '').trim().startsWith('did:');
}

/**
 * Probes a single tier from forge.json for live reachability, tracker write capability, and current `main` commit SHA.
 * Designed to avoid split-brain: a read-only mirror (e.g. Codeberg with issues/PRs disabled) reports reachable=true, writable=false.
 */
export function probeTier(tier, {
  folder = REPO,
  env = process.env,
  existingRemotes = null,
  lsRemote = defaultGitLsRemote,
  httpJson = defaultHttpJson,
  radStorageMain = defaultRadStorageMain,
  radIdentity = defaultRadIdentity,
} = {}) {
  const remotes = existingRemotes ?? (() => {
    const res = spawnSync('git', ['remote'], { cwd: folder, encoding: 'utf8', timeout: 4000 });
    return res.status === 0 ? (res.stdout ?? '').split('\n').filter(Boolean) : [];
  })();
  const gitTarget = tierGitTarget(tier, remotes);
  const base = {
    id: tier.id,
    driver: tier.driver,
    remote: tier.remote || tier.id,
    gitTarget: gitTarget?.target ?? null,
    reachable: false,
    hasIssues: false,
    writable: false,
    mainSha: null,
    reason: '',
  };

  if (tier.driver === 'github') {
    const meta = httpJson(`https://api.github.com/repos/${tier.repo}`, { timeout: 6 });
    const sha = gitTarget ? lsRemote(gitTarget.target, { folder, env }) : null;
    const reachable = meta.ok || Boolean(sha);
    const hasIssues = meta.ok ? meta.data?.has_issues !== false && !meta.data?.archived : false;
    return {
      ...base,
      reachable,
      hasIssues,
      writable: Boolean(meta.ok && hasIssues),
      mainSha: sha,
      reason: !reachable ? (meta.error || 'unreachable') : !meta.ok ? `git reachable, API failed (${meta.error})` : hasIssues ? 'live' : 'issues disabled or archived',
    };
  }

  if (tier.driver === 'forgejo') {
    const host = (tier.host || 'https://codeberg.org').replace(/\/$/, '');
    const token = env.CODEBERG_TOKEN || env.FORGEJO_TOKEN || null;
    const meta = httpJson(`${host}/api/v1/repos/${tier.repo}`, { timeout: 6, token });
    const sha = gitTarget ? lsRemote(gitTarget.target, { folder, env }) : null;
    const reachable = meta.ok || Boolean(sha);
    const hasIssues = Boolean(meta.ok && meta.data?.has_issues === true && !meta.data?.archived);
    const hasPrs = Boolean(meta.ok && meta.data?.has_pull_requests === true && !meta.data?.archived);
    const writable = hasIssues && hasPrs;
    let reason = 'live';
    if (!reachable) reason = meta.error || 'unreachable';
    else if (!meta.ok) reason = `git reachable, API failed (${meta.error})`;
    else if (!writable) reason = 'read-only mirror (issues/PRs disabled)';
    return { ...base, reachable, hasIssues, writable, mainSha: sha, reason };
  }

  if (tier.driver === 'radicle') {
    if (!tier.rid) return { ...base, reason: 'not initialized (no rid in forge.json)' };
    const sha = radStorageMain(tier, env) || (gitTarget && gitTarget.configured ? lsRemote(gitTarget.target, { folder, env }) : null);
    const hasId = radIdentity(env);
    const reachable = Boolean(sha);
    const writable = Boolean(reachable && hasId);
    let reason = 'live (P2P)';
    if (!reachable) reason = 'not cloned or radicle storage unavailable';
    else if (!hasId) reason = 'read-only (run `rad auth` to enable P2P writes)';
    return { ...base, reachable, hasIssues: reachable, writable, mainSha: sha, reason };
  }

  return { ...base, reason: `unsupported driver ${tier.driver}` };
}

/** Probes all tiers in forge.json priority order (GitHub -> Codeberg -> Radicle). */
export function probeAllTiers({ folder = REPO, env = process.env, probe = probeTier, existingRemotes = null, ...opts } = {}) {
  const config = loadForgeConfig(folder);
  const remotes = existingRemotes ?? (() => {
    const res = spawnSync('git', ['remote'], { cwd: folder, encoding: 'utf8', timeout: 4000 });
    return res.status === 0 ? (res.stdout ?? '').split('\n').filter(Boolean) : [];
  })();
  return (config.tiers ?? []).map(tier => probe(tier, { folder, env, existingRemotes: remotes, ...opts }));
}

/**
 * Resolves the highest-priority live forge tier (GitHub -> Codeberg -> Radicle) for `mode`:
 * - 'read': first reachable tier whose issue tracker is enabled (falls through read-only mirrors with issues disabled).
 * - 'write': first reachable tier that accepts writes (issues + PRs/patches), preventing split-brain claims.
 * - 'git': first reachable tier with a readable Git `main` ref.
 * Explicit `tier` or `DREAMPORTS_FORGE` bypasses probing so manual overrides always win.
 */
export function resolveLiveForge({
  folder = REPO,
  mode = 'read',
  tier = null,
  env = process.env,
  drivers = {},
  probe = probeTier,
  probeOpts = {},
} = {}) {
  const config = loadForgeConfig(folder);
  const explicit = tier || env.DREAMPORTS_FORGE;
  if (explicit) {
    const forge = createForge({ folder, tier: explicit, env, drivers });
    return { tier: forge.id, forge, probes: [], fellBack: false, reason: 'explicit override' };
  }
  const existingRemotes = probeOpts.existingRemotes ?? (() => {
    const res = spawnSync('git', ['remote'], { cwd: folder, encoding: 'utf8', timeout: 4000 });
    return res.status === 0 ? (res.stdout ?? '').split('\n').filter(Boolean) : [];
  })();
  const probes = (config.tiers ?? []).map(t => probe(t, { folder, env, existingRemotes, ...probeOpts }));
  const matches = p => {
    if (mode === 'git') return p.reachable && Boolean(p.mainSha);
    if (mode === 'write') return p.reachable && p.writable;
    return p.reachable && p.hasIssues;
  };
  const chosen = probes.find(matches);
  if (!chosen) {
    const summary = probes.map(p => `${p.id}: ${p.reason}`).join('; ');
    throw new Error(`No live forge tier available for ${mode} (${summary}).`);
  }
  const forge = createForge({ folder, tier: chosen.id, env, drivers });
  const primary = config.tiers?.[0]?.id ?? config.active;
  return {
    tier: chosen.id,
    forge,
    probes,
    fellBack: chosen.id !== primary,
    reason: chosen.id !== primary ? `${primary} unavailable; fell back to ${chosen.id}` : 'primary live',
  };
}

/**
 * Pure 3-way fast-forward reconciliation planner across reachable tier tips.
 * Given `tips` as [{ id, sha }] and `isAncestor(older, newer)`:
 * - Returns `{ state: 'synced', winner }` when all tiers agree.
 * - Returns `{ state: 'fast-forward', winner, behind: [...] }` when one tip is a strict descendant of all others.
 * - Returns `{ state: 'diverged', a, b }` when two tiers diverged (callers must never force-push).
 */
export function reconcileMainTips(tips, isAncestor) {
  const valid = (tips ?? []).filter(t => t && t.sha);
  if (!valid.length) return { state: 'empty', winner: null, behind: [] };
  let winner = valid[0];
  for (const entry of valid.slice(1)) {
    if (entry.sha === winner.sha) continue;
    if (isAncestor(winner.sha, entry.sha)) {
      winner = entry;
    } else if (!isAncestor(entry.sha, winner.sha)) {
      return { state: 'diverged', a: winner, b: entry };
    }
  }
  const behind = valid.filter(t => t.sha !== winner.sha);
  if (!behind.length) return { state: 'synced', winner, behind: [] };
  return { state: 'fast-forward', winner, behind };
}
