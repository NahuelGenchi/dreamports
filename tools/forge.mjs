// npm run dp -- forge <status|probe|sync|issue|submit|readme|backup|restore|failover>: manages the 3-tier Git & forge setup
// across GitHub (Tier 1), Codeberg/Forgejo (Tier 2), and Radicle P2P (Tier 3) with zero paid hosting or Cloudflare lock-in.

import { execFileSync, spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { LOCAL, REPO } from './lib/paths.mjs';
import { FORGE_FILE, createForge, loadForgeConfig, probeAllTiers, reconcileMainTips, resolveLiveForge, tierOf } from './lib/forge.mjs';
import { createGitHubRestSource, mirrorToCodeberg, mirrorToRadicle } from './lib/mirror-sync.mjs';
import { radBinary } from './lib/forge/radicle.mjs';
import { resolveClaim } from '../src/lib/claims-state.mjs';
import { writeTables } from './kit.mjs';
import { writeReadme } from './readme.mjs';

const USAGE = [
  'Usage:',
  '  npm run dp -- forge status',
  '  npm run dp -- forge probe',
  '  npm run dp -- forge sync [--yes]',
  '  npm run dp -- forge mirror --to <codeberg|radicle> [--all] [--since <ISO>] [--issue <N>] [--pr <N>] [--only issues|prs|all] [--open-only] [--limit <N>] [--dry-run] [--no-announce]',
  '  npm run dp -- forge issue --title "<title>" (--body "<text>" | --body-file <file>) [--label <l> ...] [--milestone <m>] [--tier <id>]',
  '  npm run dp -- forge submit --title "<title>" (--body "<text>" | --body-file <file>) [--base <branch>] [--head <branch>] [--tier <id>]',
  '  npm run dp -- forge readme [--commit] [--push]',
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

/**
 * Portable 3-way fast-forward reconciler across all reachable configured tiers in forge.json.
 * Inspects refs/heads/main on each reachable tier, finds the strictly newest descendant commit,
 * and fast-forwards every lagging reachable tier (including a recovering GitHub/Codeberg).
 * Never force-pushes if two tiers diverged.
 */
export function syncTiers({ folder = REPO, yes = false, probes = null, gitRun = null, radSync = null, log = console.log } = {}) {
  const execGit = gitRun ?? (args => spawnSync('git', args, {
    cwd: folder,
    encoding: 'utf8',
    env: { ...process.env, GIT_TERMINAL_PROMPT: '0', GIT_SSH_COMMAND: process.env.GIT_SSH_COMMAND || 'ssh -o BatchMode=yes' },
  }));
  const probed = probes ?? probeAllTiers({ folder });
  const reachable = probed.filter(p => p.reachable && p.mainSha);
  const unreachable = probed.filter(p => !p.reachable || !p.mainSha);
  if (!reachable.length) throw new Error('No forge tier could be reached to compare refs/heads/main.');

  // Fetch any tip commit not yet present locally so merge-base ancestry checks work accurately.
  for (const tier of reachable) {
    if (execGit(['cat-file', '-e', `${tier.mainSha}^{commit}`]).status !== 0 && tier.gitTarget) {
      execGit(['fetch', '--quiet', '--no-tags', tier.gitTarget, `+refs/heads/main:refs/remotes/${tier.remote}/main`]);
    }
  }
  const available = reachable.filter(t => execGit(['cat-file', '-e', `${t.mainSha}^{commit}`]).status === 0);
  const plan = reconcileMainTips(
    available.map(t => ({ id: t.id, remote: t.remote, gitTarget: t.gitTarget, driver: t.driver, sha: t.mainSha })),
    (older, newer) => execGit(['merge-base', '--is-ancestor', older, newer]).status === 0,
  );
  if (plan.state === 'diverged') {
    throw new Error(`Diverged main between ${plan.a.id} (${plan.a.sha.slice(0, 7)}) and ${plan.b.id} (${plan.b.sha.slice(0, 7)}). Refusing to force-push; merge manually.`);
  }
  if (plan.state === 'synced') {
    log(`All reachable tiers (${available.map(t => t.id).join(', ')}) are in sync at ${plan.winner.sha.slice(0, 7)}.`);
    if (unreachable.length) log(`Unreachable (skipped): ${unreachable.map(t => t.id).join(', ')}.`);
    return { ...plan, dryRun: !yes, pushed: [], failed: [], unreachable: unreachable.map(t => t.id) };
  }
  if (!yes) {
    log(`Dry run: ${plan.winner.id} leads at ${plan.winner.sha.slice(0, 7)}; would fast-forward ${plan.behind.map(b => `${b.id} (${b.sha.slice(0, 7)})`).join(', ')}.`);
    log('Pass --yes to push.');
    return { ...plan, dryRun: true, pushed: [], failed: [], unreachable: unreachable.map(t => t.id) };
  }
  const pushed = [], failed = [];
  for (const lagging of plan.behind) {
    const pushTarget = lagging.remote;
    const res = execGit(['push', pushTarget, `${plan.winner.sha}:refs/heads/main`]);
    if (res.status === 0) {
      pushed.push(lagging.id);
      execGit(['push', pushTarget, '--tags']);
      if (lagging.driver === 'radicle') {
        const announce = radSync ?? (() => spawnSync(radBinary(), ['sync', '--announce', '--replicas', '1', '--timeout', '30s'], { cwd: folder, encoding: 'utf8' }));
        announce();
      }
    } else {
      failed.push({ id: lagging.id, error: (res.stderr || 'push failed').trim() });
    }
  }
  if (pushed.length) log(`Fast-forwarded ${pushed.join(', ')} to ${plan.winner.sha.slice(0, 7)} (from ${plan.winner.id}).`);
  if (failed.length) log(`Failed to push: ${failed.map(f => `${f.id} (${f.error})`).join('; ')}.`);
  if (unreachable.length) log(`Unreachable (skipped): ${unreachable.map(t => t.id).join(', ')}.`);
  return { ...plan, dryRun: false, pushed, failed, unreachable: unreachable.map(t => t.id) };
}

function probeCommand(folder = REPO, log = console.log) {
  const probes = probeAllTiers({ folder });
  log('Live tier probe (priority: GitHub -> Codeberg -> Radicle):\n');
  for (const p of probes) {
    const state = !p.reachable ? 'DOWN' : p.writable ? 'LIVE (read/write)' : 'LIVE (read-only)';
    const sha = p.mainSha ? p.mainSha.slice(0, 7) : '-------';
    log(`  ${p.id.padEnd(10)} ${state.padEnd(18)} main=${sha}  (${p.reason})`);
  }
  const readPick = probes.find(p => p.reachable && p.hasIssues)?.id ?? 'none';
  const writePick = probes.find(p => p.reachable && p.writable)?.id ?? 'none';
  const gitPick = probes.find(p => p.reachable && p.mainSha)?.id ?? 'none';
  log(`\nSelected for /dreamport: git=${gitPick}, read=${readPick}, write=${writePick}`);
  return 0;
}

/**
 * Opens an issue on the live writable forge tier (GitHub -> Codeberg -> Radicle), ensuring labels and milestone.
 */
export function openIssueOnForge(forge, { title, body = '', labels = [], milestone = null }) {
  for (const name of labels) forge.ensureLabel({ name });
  let milestoneRef = null;
  if (milestone) {
    const ensured = forge.ensureMilestone(milestone);
    milestoneRef = ensured?.number ?? ensured?.id ?? milestone;
  }
  const opened = forge.createIssue({ title, body, labels, milestone: milestoneRef });
  if (forge.driver === 'radicle' && typeof forge.sync === 'function') {
    try { forge.sync(); } catch { /* local COB still recorded */ }
  }
  return opened;
}

/**
 * Submits the current branch as a pull request (GitHub/Codeberg) or patch (Radicle) on the live writable forge tier.
 */
export function submitProposalOnForge(forge, {
  title,
  body = '',
  base = 'main',
  head = null,
  folder = REPO,
  push = null,
}) {
  const branch = head || gitOutput(['symbolic-ref', '--quiet', '--short', 'HEAD'], folder);
  if (!branch) throw new Error('Could not determine current branch name; pass --head <branch>.');
  if (forge.driver === 'radicle') {
    const created = forge.createProposal({ title, body, base, head: branch });
    if (typeof forge.sync === 'function') {
      try { forge.sync(); } catch { /* patch already pushed to local radicle storage */ }
    }
    return created;
  }
  const runPush = push ?? ((remote, ref) => {
    const res = spawnSync('git', ['push', '-u', remote, ref], { cwd: folder, encoding: 'utf8' });
    if (res.status !== 0) throw new Error((res.stderr || `git push ${remote} ${ref} failed`).trim());
  });
  const remote = forge.remote || (forge.driver === 'github' ? 'origin' : 'codeberg');
  runPush(remote, branch);
  let headSpec = branch;
  if (forge.driver === 'github') {
    const originUrl = gitOutput(['remote', 'get-url', remote], folder) ?? '';
    const match = /github\.com[:/]([^/]+)\/[^/]+?(\.git)?$/i.exec(originUrl);
    const repoOwner = forge.repo?.split('/')[0];
    if (match && repoOwner && match[1].toLowerCase() !== repoOwner.toLowerCase()) {
      headSpec = `${match[1]}:${branch}`;
    }
  }
  return forge.createProposal({ title, body, base, head: headSpec });
}

export async function run(args, { folder = REPO, log = console.log } = {}) {
  const [command, ...rest] = args;
  if (!command || command === 'status') return status(folder, log);
  if (command === 'probe') return probeCommand(folder, log);
  if (command === 'sync') {
    const yes = rest.includes('--yes');
    if (rest.some(a => a !== '--yes')) throw new Error(USAGE);
    const result = syncTiers({ folder, yes, log });
    return result.failed.length ? 1 : 0;
  }
  if (command === 'mirror') {
    let to = null, since = null, issueNumber = null, prNumber = null, only = 'all', limit = null, repo = null, stateFile = null;
    let all = false, openOnly = false, dryRun = false, announce = true;
    for (let i = 0; i < rest.length; i++) {
      if (rest[i] === '--to') to = rest[++i];
      else if (rest[i] === '--since') since = rest[++i];
      else if (rest[i] === '--issue') issueNumber = Number(rest[++i]);
      else if (rest[i] === '--pr') prNumber = Number(rest[++i]);
      else if (rest[i] === '--only') only = rest[++i];
      else if (rest[i] === '--limit') limit = Number(rest[++i]);
      else if (rest[i] === '--repo') repo = rest[++i];
      else if (rest[i] === '--state-file') stateFile = rest[++i];
      else if (rest[i] === '--all') all = true;
      else if (rest[i] === '--open-only') openOnly = true;
      else if (rest[i] === '--dry-run') dryRun = true;
      else if (rest[i] === '--no-announce') announce = false;
      else throw new Error(USAGE);
    }
    if (!['codeberg', 'radicle'].includes(to) || !['all', 'issues', 'prs'].includes(only)) throw new Error(USAGE);
    const config = loadForgeConfig(folder);
    const ghTier = tierOf(config, 'github');
    const source = createGitHubRestSource({ repo: repo || ghTier.repo });
    const target = createForge({ folder, tier: to });
    const stats = to === 'codeberg'
      ? await mirrorToCodeberg({
        source, target, issueNumber, prNumber, since, only, openOnly, limit, dryRun, folder,
        targetPushUrl: process.env.CODEBERG_PUSH_URL || null,
        log,
      })
      : await mirrorToRadicle({
        source, target, issueNumber, prNumber, since, all, only, openOnly, limit, dryRun, announce, folder,
        ...(stateFile ? { stateFile } : {}),
        log,
      });
    log(`Mirror to ${to}${dryRun ? ' (dry run)' : ''}: +${stats.issuesCreated} issues, ~${stats.issuesUpdated} updated, +${stats.commentsAdded} comments, +${stats.prsCreated} PRs/patches, ~${stats.prsUpdated} updated, -${stats.prsClosed ?? stats.prsArchived ?? 0} closed/archived.`);
    return 0;
  }
  if (command === 'issue') {
    let title = null, body = null, bodyFile = null, milestone = null, tier = null;
    const labels = [];
    for (let i = 0; i < rest.length; i++) {
      if (rest[i] === '--title') title = rest[++i];
      else if (rest[i] === '--body') body = rest[++i];
      else if (rest[i] === '--body-file') bodyFile = rest[++i];
      else if (rest[i] === '--label') labels.push(rest[++i]);
      else if (rest[i] === '--milestone') milestone = rest[++i];
      else if (rest[i] === '--tier' || rest[i] === '--forge') tier = rest[++i];
      else throw new Error(USAGE);
    }
    if (!title || (body === null && !bodyFile)) throw new Error(USAGE);
    const text = bodyFile ? readFileSync(bodyFile, 'utf8') : body;
    const resolved = resolveLiveForge({ folder, mode: 'write', tier });
    const opened = openIssueOnForge(resolved.forge, { title, body: text, labels, milestone });
    log(`Opened #${opened.number} on ${resolved.tier}: ${opened.html_url ?? opened.id}`);
    return 0;
  }
  if (command === 'submit') {
    let title = null, body = null, bodyFile = null, base = 'main', head = null, tier = null;
    for (let i = 0; i < rest.length; i++) {
      if (rest[i] === '--title') title = rest[++i];
      else if (rest[i] === '--body') body = rest[++i];
      else if (rest[i] === '--body-file') bodyFile = rest[++i];
      else if (rest[i] === '--base') base = rest[++i];
      else if (rest[i] === '--head') head = rest[++i];
      else if (rest[i] === '--tier' || rest[i] === '--forge') tier = rest[++i];
      else throw new Error(USAGE);
    }
    if (!title || (body === null && !bodyFile)) throw new Error(USAGE);
    const text = bodyFile ? readFileSync(bodyFile, 'utf8') : body;
    const resolved = resolveLiveForge({ folder, mode: 'write', tier });
    const created = submitProposalOnForge(resolved.forge, { title, body: text, base, head, folder });
    log(`Submitted ${resolved.tier === 'radicle' ? 'patch' : 'pull request'} #${created.number} on ${resolved.tier}: ${created.html_url ?? created.id}`);
    return 0;
  }
  if (command === 'readme') {
    const commit = rest.includes('--commit'), push = rest.includes('--push');
    if (rest.some(a => !['--commit', '--push'].includes(a))) throw new Error(USAGE);
    const { changed, files } = writeReadme();
    if (!changed) {
      log('Status table, progress maps, and READMEs are already up to date.');
      return 0;
    }
    log(`Updated: ${files.join(', ')}.`);
    if (commit) {
      execFileSync('git', ['add', '--', ...files], { cwd: folder, stdio: 'inherit' });
      execFileSync('git', ['commit', '-m', 'ops: the table of Dreamports and progress maps (#566)'], { cwd: folder, stdio: 'inherit' });
      if (push) {
        const result = syncTiers({ folder, yes: true, log });
        return result.failed.length ? 1 : 0;
      }
    }
    return 0;
  }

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
