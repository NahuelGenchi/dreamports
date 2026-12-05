// Unified 3-tier Forge Adapter: GitHub (Tier 1), Codeberg / Forgejo (Tier 2), and Radicle P2P (Tier 3).
// Reads forge.json from the repository root so every tool, generated link, and failover switch shares one source of truth.

import { existsSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { REPO } from './paths.mjs';
import { createGitHubDriver } from './forge/github.mjs';
import { createForgejoDriver } from './forge/forgejo.mjs';
import { createRadicleDriver } from './forge/radicle.mjs';

export const FORGE_FILE = 'forge.json';

export const DEFAULT_FORGE_CONFIG = {
  active: 'github',
  tiers: [
    {
      id: 'github',
      driver: 'github',
      repo: 'NahuelGenchi/dreamports',
      web: 'https://github.com/NahuelGenchi/dreamports',
      git: 'https://github.com/NahuelGenchi/dreamports.git',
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
 * Never use for writes (writes must target only the single active tier to avoid split-brain claims).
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
