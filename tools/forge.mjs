// npm run dp -- forge <status|backup|restore|failover>: manages the 3-tier Git & forge setup across
// GitHub (Tier 1), Codeberg/Forgejo (Tier 2), and Radicle P2P (Tier 3) with zero paid hosting or Cloudflare lock-in.

import { execFileSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { LOCAL, REPO } from './lib/paths.mjs';
import { FORGE_FILE, createForge, loadForgeConfig, tierOf } from './lib/forge.mjs';
import { radBinary } from './lib/forge/radicle.mjs';
import { resolveClaim } from '../src/lib/claims-state.mjs';
import { writeTables } from './kit.mjs';

const USAGE = [
  'Usage:',
  '  npm run dp -- forge status',
  '  npm run dp -- forge backup [--tier <id>] [--out <file>]',
  '  npm run dp -- forge restore --to <codeberg|radicle> [--from <file>] [--open-only] [--yes]',
  '  npm run dp -- forge failover <github|codeberg|radicle> [--yes]',
].join('\n');

const DEFAULT_BACKUP = join(LOCAL, 'forge-backup.json');

function gitOutput(args, cwd = REPO) {
  try {
    return execFileSync('git', args, { cwd, encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe'] }).trim();
  } catch {
    return null;
  }
}

function radVersion() {
  try {
    return execFileSync(radBinary(), ['--version'], { encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe'] }).trim();
  } catch {
    return null;
  }
}

/** Exports issues (with comments for open issues by default, or all with includeComments: 'all'), labels, milestones, and proposals from a forge tier into a portable JSON snapshot. */
export function exportForge(forge, { includeComments = 'open' } = {}) {
  const issues = forge.listIssues({ state: 'all' });
  const labels = forge.listLabels();
  const milestones = forge.listMilestones({ state: 'all' });
  const proposals = forge.listProposals({ state: 'all' });
  const enriched = issues.map(issue => {
    const fetchComments = includeComments === true || includeComments === 'all' || (includeComments === 'open' && issue.state === 'open');
    return {
      ...issue,
      comments: fetchComments ? forge.listComments(issue.id ?? issue.number) : [],
    };
  });
  return {
    version: 1,
    exportedAt: new Date().toISOString(),
    source: { id: forge.id, driver: forge.driver, repo: forge.repo, webUrl: forge.webUrl },
    labels: labels.map(l => ({ name: l.name, description: l.description ?? '', color: l.color ?? '2f55c8' })),
    milestones: milestones.map(m => ({ title: m.title, state: m.state ?? 'open', description: m.description ?? '' })),
    issues: enriched,
    proposals,
  };
}

/**
 * Replays a forge backup snapshot onto a target forge (Codeberg or Radicle), preserving labels, milestones,
 * tasks, and active /claim holders without duplicating existing issues of the same title.
 */
export function restoreForge(target, snapshot, { openOnly = true, yes = false } = {}) {
  const wantedIssues = (snapshot.issues ?? []).filter(i => !openOnly || i.state === 'open');
  const existingTitles = new Set(target.listIssues({ state: 'all' }).map(i => i.title.trim().toLowerCase()));
  const toCreate = wantedIssues.filter(i => !existingTitles.has(String(i.title).trim().toLowerCase()));

  if (!yes) {
    return {
      dryRun: true,
      target: target.id,
      labels: (snapshot.labels ?? []).length,
      milestones: (snapshot.milestones ?? []).length,
      existing: wantedIssues.length - toCreate.length,
      wouldCreate: toCreate.length,
      sample: toCreate.slice(0, 5).map(i => i.title),
    };
  }

  for (const label of snapshot.labels ?? []) target.ensureLabel(label);
  const milestoneMap = new Map();
  for (const m of snapshot.milestones ?? []) {
    if (openOnly && m.state === 'closed') continue;
    const ensured = target.ensureMilestone(m.title);
    if (ensured) milestoneMap.set(m.title.toLowerCase(), ensured.id ?? ensured.number ?? m.title);
  }

  let created = 0, claimed = 0;
  for (const issue of toCreate) {
    const labels = (issue.labels ?? []).map(l => (typeof l === 'string' ? l : l.name));
    const milestoneKey = issue.milestone?.title?.toLowerCase();
    const milestone = milestoneKey ? (milestoneMap.get(milestoneKey) ?? issue.milestone.title) : null;
    const opened = target.createIssue({ title: issue.title, body: issue.body ?? '', labels, milestone });
    created++;
    if (issue.state === 'closed') target.updateIssue(opened.id, { state: 'closed' });
    const claim = resolveClaim(issue, issue.comments ?? []);
    if (issue.state === 'open' && claim.holder) {
      target.addComment(opened.id, `/claim\n\nMigrated active claim for @${claim.holder} from ${snapshot.source?.id ?? 'backup'}.`);
      claimed++;
    }
  }
  return { dryRun: false, target: target.id, created, skipped: wantedIssues.length - toCreate.length, claimed };
}

/**
 * Switches the active forge tier in forge.json, updates public/_redirects (`/code`), and regenerates the kit tables.
 */
export function applyFailover(nextTier, { folder = REPO, yes = false } = {}) {
  const config = loadForgeConfig(folder);
  const tier = tierOf(config, nextTier);
  const targetUrl = tier.web || (tier.rid ? `https://app.radicle.xyz/nodes/${tier.seed || 'iris.radicle.xyz'}/${tier.rid}` : null);
  if (!targetUrl) throw new Error(`Tier "${tier.id}" has no web URL or Radicle RID configured yet in ${FORGE_FILE}.`);

  const plan = {
    dryRun: !yes,
    from: config.active,
    to: tier.id,
    codeRedirect: targetUrl,
    files: [FORGE_FILE, 'public/_redirects', 'README.md', 'docs/STATUS.md', 'games/README.md'],
  };
  if (!yes) return plan;

  const updated = { ...config, active: tier.id };
  writeFileSync(join(folder, FORGE_FILE), `${JSON.stringify(updated, null, 2)}\n`);

  const redirectsPath = join(folder, 'public/_redirects');
  if (existsSync(redirectsPath)) {
    const redirects = [
      `# dreamports.net/code points to the active forge (${tier.id}), so the README's first step needs no host name:`,
      '# git clone https://dreamports.net/code follows it, keeping the rest of the address and its query.',
      `/code ${targetUrl} 302`,
      `/code/* ${targetUrl}/:splat 302`,
      '',
    ].join('\n');
    writeFileSync(redirectsPath, redirects);
  }

  writeTables({ folder });
  return plan;
}

function status(folder = REPO, log = console.log) {
  const config = loadForgeConfig(folder);
  const remotes = (gitOutput(['remote', '-v'], folder) ?? '').split('\n').filter(l => l.includes('(push)'));
  const remoteMap = new Map(remotes.map(line => {
    const [name, url] = line.split(/\s+/);
    return [name, url];
  }));
  log(`Active forge: ${config.active} (from ${FORGE_FILE})\n`);
  for (const tier of config.tiers) {
    const mark = tier.id === config.active ? '*' : ' ';
    const configuredRemote = remoteMap.get(tier.remote) ?? 'not configured locally';
    const target = tier.web || tier.rid || 'not initialized yet';
    log(`  ${mark} ${tier.id.padEnd(10)} (${tier.driver})  ${target}`);
    log(`               remote ${tier.remote}: ${configuredRemote}`);
  }
  const rad = radVersion();
  log(`\nRadicle CLI: ${rad ?? 'not installed'}`);
  return 0;
}

export async function run(args, { folder = REPO, log = console.log } = {}) {
  const [command, ...rest] = args;
  if (!command || command === 'status') return status(folder, log);

  if (command === 'backup') {
    let tier = null, out = DEFAULT_BACKUP;
    for (let i = 0; i < rest.length; i++) {
      if (rest[i] === '--tier') tier = rest[++i];
      else if (rest[i] === '--out') out = rest[++i];
      else throw new Error(USAGE);
    }
    const forge = createForge({ folder, tier });
    const snapshot = exportForge(forge);
    mkdirSync(dirname(out), { recursive: true });
    writeFileSync(out, `${JSON.stringify(snapshot, null, 2)}\n`);
    log(`Backed up ${snapshot.issues.length} issues, ${snapshot.proposals.length} proposals, ${snapshot.milestones.length} milestones, and ${snapshot.labels.length} labels from ${forge.id} to ${out}.`);
    return 0;
  }

  if (command === 'restore') {
    let to = null, from = DEFAULT_BACKUP, openOnly = false, yes = false;
    for (let i = 0; i < rest.length; i++) {
      if (rest[i] === '--to') to = rest[++i];
      else if (rest[i] === '--from') from = rest[++i];
      else if (rest[i] === '--open-only') openOnly = true;
      else if (rest[i] === '--yes') yes = true;
      else throw new Error(USAGE);
    }
    if (!to) throw new Error(USAGE);
    if (!existsSync(from)) throw new Error(`Backup file not found: ${from}. Run \`npm run dp -- forge backup\` first.`);
    const snapshot = JSON.parse(readFileSync(from, 'utf8'));
    const target = createForge({ folder, tier: to });
    const result = restoreForge(target, snapshot, { openOnly, yes });
    if (result.dryRun) {
      log(`Dry run for restoring to ${result.target}: would create ${result.wouldCreate} issues (${result.existing} already exist), ensure ${result.labels} labels and ${result.milestones} milestones.`);
      log('Pass --yes to apply.');
    } else {
      log(`Restored to ${result.target}: created ${result.created} issues (${result.skipped} skipped), migrated ${result.claimed} active claims.`);
    }
    return 0;
  }

  if (command === 'failover') {
    let next = null, yes = false;
    for (const arg of rest) {
      if (arg === '--yes') yes = true;
      else if (!arg.startsWith('--') && !next) next = arg;
      else throw new Error(USAGE);
    }
    if (!next) throw new Error(USAGE);
    const result = applyFailover(next, { folder, yes });
    if (result.dryRun) {
      log(`Dry run: would switch active forge from ${result.from} to ${result.to} (${result.codeRedirect}) and update ${result.files.join(', ')}.`);
      log('Pass --yes to apply.');
    } else {
      log(`Switched active forge from ${result.from} to ${result.to}. Review the diff, commit, and push to all reachable tiers.`);
    }
    return 0;
  }

  throw new Error(USAGE);
}
