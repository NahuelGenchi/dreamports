// Tests for the 3-tier Forge Adapter (GitHub, Codeberg/Forgejo, Radicle P2P), portable sub-issue-free task discovery,
// 3-tier `newest` remote fallback, and forge backup/restore/failover.
import { after, test } from 'node:test';
import { strict as assert } from 'node:assert';
import { spawnSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { LOCAL } from '../lib/paths.mjs';
import {
  DEFAULT_FORGE_CONFIG,
  createForge,
  issuesSearchUrlFor,
  loadForgeConfig,
  probeTier,
  readWithFallback,
  reconcileMainTips,
  resolveLiveForge,
  tierGitTarget,
} from '../lib/forge.mjs';
import { createForgejoDriver } from '../lib/forge/forgejo.mjs';
import { createRadicleDriver, milestoneLabel } from '../lib/forge/radicle.mjs';
import { portablePiecesOf } from '../lib/claims.mjs';
import { applyFailover, exportForge, openIssueOnForge, restoreForge, submitProposalOnForge } from '../forge.mjs';
import { issueOfBranch } from '../lib/pull-request.mjs';
import { bringNewest } from '../newest.mjs';
import { TABLE_END, TABLE_START } from '../kit.mjs';

mkdirSync(join(LOCAL, 'tmp'), { recursive: true });
const root = mkdtempSync(join(LOCAL, 'tmp', 'forge-'));
after(() => rmSync(root, { recursive: true, force: true, maxRetries: 5 }));

test('forge.json loads with all 3 tiers and generates forge-appropriate kit search URLs', () => {
  const config = loadForgeConfig();
  assert.equal(config.active, 'github');
  assert.deepEqual(config.tiers.map(t => t.id), ['github', 'codeberg', 'radicle']);
  assert.match(issuesSearchUrlFor('kit-gba', { tier: 'github' }), /^https:\/\/github\.com\/NahuelGenchi\/dreamports\/issues\?q=is%3Aissue%20state%3Aopen%20label%3Akit-gba$/);
  assert.equal(issuesSearchUrlFor('kit-gba', { tier: 'codeberg' }), 'https://codeberg.org/dreamports/dreamports/issues?state=open&labels=kit-gba');
});

test('Forgejo (Codeberg) driver normalizes issues, comments, labels, milestones, and PRs', () => {
  const calls = [];
  const request = (url, opts) => {
    calls.push({ url, method: opts.method ?? 'GET', body: opts.body ?? null });
    if (url.includes('/api/v1/user')) return { login: 'nahuel' };
    if (url.includes('/issues?') && (opts.method ?? 'GET') === 'GET') {
      return [{ number: 42, title: 'Task: Title screen in C', body: '### Game folder\n\nsonic-battle', state: 'open', labels: [{ id: 1, name: 'sonic-battle' }], assignees: [], user: { login: 'nahuel' }, html_url: 'https://codeberg.org/dreamports/dreamports/issues/42' }];
    }
    if (url.includes('/labels') && (opts.method ?? 'GET') === 'GET') return [{ id: 1, name: 'sonic-battle' }];
    if (url.includes('/issues/42/comments') && opts.method === 'POST') return { id: 99, body: opts.body.body, user: { login: 'nahuel' }, created_at: '2026-06-01T00:00:00Z' };
    if (url.includes('/issues') && opts.method === 'POST') return { number: 43, title: opts.body.title, body: opts.body.body, state: 'open', labels: [{ id: 1, name: 'sonic-battle' }] };
    if (url.includes('/pulls')) return [{ number: 5, title: 'feat: title screen', body: 'Closes #42', state: 'open', draft: false, head: { ref: 'feat/42-title' }, base: { ref: 'main' } }];
    return [];
  };
  const cb = createForgejoDriver({ id: 'codeberg', host: 'https://codeberg.org', repo: 'dreamports/dreamports' }, { request, env: { CODEBERG_TOKEN: 'test-token' } });
  assert.equal(cb.supportsSubIssues, false);
  assert.equal(cb.signedInAs(), 'nahuel');
  const issues = cb.listIssues({ state: 'open', labels: ['sonic-battle'] });
  assert.equal(issues.length, 1);
  assert.equal(issues[0].number, 42);
  const created = cb.createIssue({ title: 'Task: Menu in C', body: '### Game folder\n\nsonic-battle', labels: ['sonic-battle'] });
  assert.equal(created.number, 43);
  const posted = cb.addComment(42, '/claim');
  assert.equal(posted.body, '/claim');
  assert.equal(cb.listProposals()[0].number, 5);
  assert.equal(cb.rawUrl('abc123', 'docs/progress/sonic-advance.svg'), 'https://codeberg.org/dreamports/dreamports/raw/commit/abc123/docs/progress/sonic-advance.svg');
  assert.equal(cb.pagesUrlFor('alice/dreamports'), 'https://alice.codeberg.page/dreamports/');
  assert.ok(calls.length >= 5);
});

test('Radicle P2P driver maps issues, comments, milestone labels, and patches with zero central servers', () => {
  const calls = [];
  const exec = args => {
    calls.push(args);
    if (args[0] === 'self' && args[1] === '--did') return 'did:key:z6MkTest';
    if (args[0] === 'self' && args[1] === '--alias') return 'nahuel';
    if (args[0] === 'issue' && args[1] === 'open') {
      return '╭────────────────────────────────────────────────────╮\n│ Title   Task: code around 08000000 in C            │\n│ Issue   a1b2c3d4e5f6a1b2c3d4e5f6a1b2c3d4e5f6a1b2   │\n╰────────────────────────────────────────────────────╯';
    }
    if (args[0] === 'issue' && args[1] === 'list') {
      return JSON.stringify([{ id: 'a1b2c3d4', title: 'Task: Arena in C', description: '### Game folder\n\nsonic-battle', state: { status: 'open' }, labels: ['sonic-battle', milestoneLabel('Sonic Battle Dreamport')], assignees: [] }]);
    }
    if (args[0] === 'issue' && args[1] === 'show') {
      return JSON.stringify({
        id: 'a1b2c3d4',
        title: 'Task: Arena in C',
        state: { status: 'open' },
        labels: ['sonic-battle'],
        discussion: [
          { id: '0', body: '### Game folder\n\nsonic-battle', author: { alias: 'nahuel' }, timestamp: 1700000000 },
          { id: '1', body: '/claim', author: { alias: 'alice' }, timestamp: 1700000100 },
        ],
      });
    }
    if (args[0] === 'patch' && args[1] === 'list') {
      return JSON.stringify([{ id: 'p9876543', title: 'feat: arena', description: 'Closes a1b2c3d4', state: { status: 'open' }, author: { alias: 'alice' } }]);
    }
    return '';
  };
  const gitCalls = [];
  const rad = createRadicleDriver(
    { id: 'radicle', rid: 'rad:z3gqcJUoA1n9HaHKufZs5FCSGazv5', seed: 'iris.radicle.xyz' },
    {
      exec,
      gitExec: args => {
        gitCalls.push(args);
        return 'To rad://z3gqcJUoA1n9HaHKufZs5FCSGazv5\n * [new reference] 1111111 -> refs/patches\nremote: ✓ Patch 99887766554433221100 opened';
      },
    },
  );
  assert.equal(rad.signedInAs(), 'nahuel');
  const opened = rad.createIssue({ title: 'Task: code around 08000000 in C', body: '### Game folder\n\nsonic-battle', labels: ['sonic-battle'], milestone: 'Sonic Battle Dreamport' });
  assert.equal(opened.id, 'a1b2c3d4e5f6a1b2c3d4e5f6a1b2c3d4e5f6a1b2', 'ignores hex address in Title line and reads Issue line');
  assert.ok(opened.labels.some(l => l.name === 'milestone:sonic-battle-dreamport'));
  const openCall = calls.find(a => a[0] === 'issue' && a[1] === 'open');
  const labelPairs = openCall.flatMap((v, i) => (v === '--labels' ? [openCall[i + 1]] : []));
  assert.deepEqual(labelPairs, ['sonic-battle', 'milestone:sonic-battle-dreamport']);
  const createdPatch = rad.createProposal({ title: 'feat: arena', body: 'Line 1\n\nCloses #42', head: 'FETCH_HEAD' });
  assert.equal(createdPatch.id, '99887766554433221100');
  assert.ok(!gitCalls[0].some(a => a.includes('\n')), 'git push options never contain newlines');
  assert.ok(calls.some(a => a[0] === 'patch' && a[1] === 'edit' && a[2] === '99887766554433221100'));
  const listed = rad.listIssues({ state: 'open', labels: ['sonic-battle'] });
  assert.equal(listed.length, 1);
  assert.equal(listed[0].milestone.title, 'sonic-battle-dreamport');
  assert.equal(rad.listComments('a1b2c3d4')[0].body, '/claim');
  assert.equal(rad.listProposals()[0].id, 'p9876543');
  assert.equal(rad.issuesSearchUrl('kit-gba'), 'https://app.radicle.xyz/nodes/iris.radicle.xyz/rad:z3gqcJUoA1n9HaHKufZs5FCSGazv5/issues?label=kit-gba');
});

test('portablePiecesOf discovers game tasks without GitHub Sub-issues and resolves /claim comments', () => {
  const now = Date.parse('2026-06-02T00:00:00Z');
  const issues = [
    { number: 1, title: 'Sonic Battle Dreamport', state: 'open', body: '### Game folder\n\nsonic-battle\n\n### Where it starts\n\nTitle screen', assignees: [{ login: 'lead' }] },
    { number: 2, title: 'Sonic Battle Dreamport in C', state: 'open', body: '### Game folder\n\nsonic-battle\n\n### Language\n\nC', assignees: [] },
    { number: 3, title: 'Task: Title screen in C', state: 'open', body: '### Game folder\n\nsonic-battle\n\n### Done when\n\nFrames match', labels: [{ name: 'sonic-battle' }], assignees: [] },
    { number: 4, title: 'Task: Options in C', state: 'open', body: '### Game folder\n\nsonic-battle\n\n### Done when\n\nFrames match', labels: [{ name: 'sonic-battle' }], assignees: [] },
    { number: 5, title: 'Task: Other game', state: 'open', body: '### Game folder\n\nother-game\n\n### Done when\n\nFrames match', labels: [{ name: 'other-game' }], assignees: [] },
  ];
  const comments = new Map([[3, [{ user: { login: 'alice' }, body: '/claim', created_at: '2026-06-01T00:00:00Z' }]]]);
  const pieces = portablePiecesOf(issues, 'sonic-battle', comments, { now });
  assert.deepEqual(pieces.map(p => p.number), [3, 4]);
  assert.deepEqual(pieces[0].assignees, [{ login: 'alice' }]);
  assert.deepEqual(pieces[1].assignees, []);
});

test('readWithFallback falls back from GitHub to Codeberg cleanly when GitHub fails', () => {
  const result = readWithFallback(forge => forge.listIssues(), {
    drivers: {
      github: { api: () => { throw new Error('GitHub down'); } },
      forgejo: { request: () => [{ number: 7, title: 'Task: Fallback', body: '', state: 'open', labels: [] }] },
    },
  });
  assert.equal(result.tier, 'codeberg');
  assert.equal(result.value[0].number, 7);
});

test('newest falls back to codeberg remote when origin fetch fails', () => {
  const dir = join(root, 'newest-fallback');
  const bare = join(dir, 'codeberg');
  const work = join(dir, 'work');
  mkdirSync(bare, { recursive: true });
  mkdirSync(work, { recursive: true });
  const git = (cwd, ...args) => {
    const r = spawnSync('git', ['-c', 'user.name=Test', '-c', 'user.email=test@example.com', '-c', 'commit.gpgsign=false', '-c', 'core.hooksPath=/dev/null', ...args], { cwd, encoding: 'utf8' });
    assert.equal(r.status, 0, r.stderr);
    return r.stdout.trim();
  };
  git(bare, 'init', '--quiet', '--initial-branch=main');
  writeFileSync(join(bare, 'README.md'), 'v1\n');
  git(bare, 'add', '-A');
  git(bare, 'commit', '--quiet', '-m', 'init');
  const tip1 = git(bare, 'rev-parse', 'main');

  git(work, 'init', '--quiet', '--initial-branch=main');
  writeFileSync(join(work, '.git', 'objects', 'info', 'alternates'), `${join(bare, '.git', 'objects').replaceAll('\\', '/')}\n`);
  git(work, 'remote', 'add', 'origin', 'https://invalid.example/repo.git');
  git(work, 'remote', 'add', 'codeberg', bare);
  git(work, 'update-ref', 'refs/remotes/codeberg/main', tip1);
  git(work, 'reset', '--quiet', '--hard', tip1);

  writeFileSync(join(bare, 'README.md'), 'v2\n');
  git(bare, 'add', '-A');
  git(bare, 'commit', '--quiet', '-m', 'update');
  const tip2 = git(bare, 'rev-parse', 'main');

  const fetch = (run, remote) => (remote === 'origin' ? 'origin unreachable' : (run(['update-ref', `refs/remotes/${remote}/main`, tip2]).status === 0 ? null : 'fail'));
  const found = bringNewest({ folder: work, fetch });
  assert.equal(found.state, 'moved');
  assert.equal(found.main, 'codeberg/main');
  assert.equal(git(work, 'rev-parse', 'HEAD'), tip2);
});

test('exportForge, restoreForge, and applyFailover round-trip cleanly without mutating live remotes', () => {
  const source = {
    id: 'github',
    driver: 'github',
    repo: 'NahuelGenchi/dreamports',
    webUrl: 'https://github.com/NahuelGenchi/dreamports',
    listIssues: () => [{ id: '1', number: 1, title: 'Task: Intro in C', body: '### Game folder\n\ngame', state: 'open', labels: [{ name: 'game' }], milestone: { title: 'M8' }, assignees: [] }],
    listComments: () => [{ id: '10', body: '/claim', user: { login: 'alice' }, created_at: new Date().toISOString() }],
    listLabels: () => [{ name: 'game', description: 'Game', color: '2f55c8' }],
    listMilestones: () => [{ title: 'M8', state: 'open', description: '' }],
    listProposals: () => [],
  };
  const snap = exportForge(source);
  assert.equal(snap.issues.length, 1);

  const createdIssues = [], createdComments = [];
  const target = {
    id: 'codeberg',
    listIssues: () => [],
    ensureLabel: () => ({}),
    ensureMilestone: title => ({ id: 1, title }),
    createIssue: payload => { createdIssues.push(payload); return { id: '101', ...payload }; },
    updateIssue: () => ({}),
    addComment: (id, body) => createdComments.push({ id, body }),
  };
  const dry = restoreForge(target, snap, { openOnly: true, yes: false });
  assert.equal(dry.dryRun, true);
  assert.equal(dry.wouldCreate, 1);
  assert.equal(createdIssues.length, 0);

  const applied = restoreForge(target, snap, { openOnly: true, yes: true });
  assert.equal(applied.created, 1);
  assert.equal(applied.claimed, 1);
  assert.equal(createdComments.length, 1);

  // Failover test in isolated folder
  const fdir = join(root, 'failover-dir');
  for (const sub of ['kit/gba/c', 'docs', 'games', 'public']) mkdirSync(join(fdir, sub), { recursive: true });
  writeFileSync(join(fdir, 'forge.json'), readFileSync(join(process.cwd(), 'forge.json'), 'utf8'));
  writeFileSync(join(fdir, 'public/_redirects'), '/code https://github.com/NahuelGenchi/dreamports 302\n');
  const tpl = `Top\n\n${TABLE_START}\n\nold\n\n${TABLE_END}\n`;
  for (const f of ['README.md', 'docs/STATUS.md', 'games/README.md']) writeFileSync(join(fdir, f), tpl);

  const plan = applyFailover('codeberg', { folder: fdir, yes: true });
  assert.equal(plan.to, 'codeberg');
  assert.equal(JSON.parse(readFileSync(join(fdir, 'forge.json'), 'utf8')).active, 'codeberg');
  assert.match(readFileSync(join(fdir, 'public/_redirects'), 'utf8'), /https:\/\/codeberg\.org\/dreamports\/dreamports/);
  assert.match(readFileSync(join(fdir, 'README.md'), 'utf8'), /https:\/\/codeberg\.org\/dreamports\/dreamports\/issues\?state=open&labels=kit-gba/);
});

test('probeTier distinguishes read-only Codeberg mirror from write-enabled failover and live Radicle P2P', () => {
  const ghTier = DEFAULT_FORGE_CONFIG.tiers[0];
  const cbTier = DEFAULT_FORGE_CONFIG.tiers[1];
  const radTier = { ...DEFAULT_FORGE_CONFIG.tiers[2], rid: 'rad:z4RM3Dzp3YbfKwRXg2Y98cVrXn13P' };

  const ghDown = probeTier(ghTier, {
    existingRemotes: ['origin'],
    httpJson: () => ({ ok: false, status: 503, data: null, error: 'HTTP 503' }),
    lsRemote: () => null,
  });
  assert.equal(ghDown.reachable, false);
  assert.equal(ghDown.writable, false);

  const cbReadOnly = probeTier(cbTier, {
    existingRemotes: ['origin'],
    httpJson: () => ({ ok: true, status: 200, data: { has_issues: false, has_pull_requests: false, archived: false }, error: null }),
    lsRemote: () => 'a'.repeat(40),
  });
  assert.equal(cbReadOnly.reachable, true);
  assert.equal(cbReadOnly.hasIssues, false);
  assert.equal(cbReadOnly.writable, false);
  assert.match(cbReadOnly.reason, /read-only mirror/);

  const cbWritable = probeTier(cbTier, {
    existingRemotes: ['codeberg'],
    httpJson: () => ({ ok: true, status: 200, data: { has_issues: true, has_pull_requests: true, archived: false }, error: null }),
    lsRemote: () => 'a'.repeat(40),
  });
  assert.equal(cbWritable.reachable, true);
  assert.equal(cbWritable.writable, true);

  const radLive = probeTier(radTier, {
    existingRemotes: ['rad'],
    radStorageMain: () => 'b'.repeat(40),
    radIdentity: () => true,
  });
  assert.equal(radLive.reachable, true);
  assert.equal(radLive.writable, true);
  assert.equal(radLive.mainSha, 'b'.repeat(40));
});

test('resolveLiveForge follows GitHub -> Codeberg -> Radicle and skips read-only Codeberg for writes', () => {
  const dir = join(root, 'live-forge-dir');
  mkdirSync(dir, { recursive: true });
  writeFileSync(join(dir, 'forge.json'), JSON.stringify({
    ...DEFAULT_FORGE_CONFIG,
    tiers: DEFAULT_FORGE_CONFIG.tiers.map(t => (t.id === 'radicle' ? { ...t, rid: 'rad:z4RM3Dzp3YbfKwRXg2Y98cVrXn13P' } : t)),
  }, null, 2));

  const probeReadOnlyCb = tier => ({
    github: { id: 'github', driver: 'github', reachable: false, hasIssues: false, writable: false, mainSha: null, reason: 'HTTP 503' },
    codeberg: { id: 'codeberg', driver: 'forgejo', reachable: true, hasIssues: false, writable: false, mainSha: 'a'.repeat(40), reason: 'read-only mirror' },
    radicle: { id: 'radicle', driver: 'radicle', reachable: true, hasIssues: true, writable: true, mainSha: 'a'.repeat(40), reason: 'live (P2P)' },
  }[tier.id]);

  const gitPick = resolveLiveForge({ folder: dir, mode: 'git', probe: probeReadOnlyCb });
  assert.equal(gitPick.tier, 'codeberg');
  assert.equal(gitPick.fellBack, true);

  const writePick = resolveLiveForge({ folder: dir, mode: 'write', probe: probeReadOnlyCb });
  assert.equal(writePick.tier, 'radicle');
  assert.equal(writePick.fellBack, true);

  const probeActiveCb = tier => ({
    github: { id: 'github', driver: 'github', reachable: false, hasIssues: false, writable: false, mainSha: null, reason: 'HTTP 503' },
    codeberg: { id: 'codeberg', driver: 'forgejo', reachable: true, hasIssues: true, writable: true, mainSha: 'b'.repeat(40), reason: 'live' },
    radicle: { id: 'radicle', driver: 'radicle', reachable: true, hasIssues: true, writable: true, mainSha: 'a'.repeat(40), reason: 'live (P2P)' },
  }[tier.id]);

  const cbPick = resolveLiveForge({ folder: dir, mode: 'write', probe: probeActiveCb });
  assert.equal(cbPick.tier, 'codeberg');
  assert.equal(cbPick.fellBack, true);
});

test('tierGitTarget uses local remote when configured and direct forge.json URL otherwise', () => {
  const cb = DEFAULT_FORGE_CONFIG.tiers[1];
  const rad = { ...DEFAULT_FORGE_CONFIG.tiers[2], rid: 'rad:z4RM3Dzp3YbfKwRXg2Y98cVrXn13P' };
  assert.deepEqual(tierGitTarget(cb, ['origin', 'codeberg']), { target: 'codeberg', refName: 'codeberg', configured: true });
  assert.deepEqual(tierGitTarget(cb, ['origin']), { target: 'https://codeberg.org/dreamports/dreamports.git', refName: 'codeberg', configured: false });
  assert.deepEqual(tierGitTarget(rad, ['origin']), { target: 'rad://z4RM3Dzp3YbfKwRXg2Y98cVrXn13P', refName: 'rad', configured: false });
});

test('reconcileMainTips fast-forwards recovering providers and refuses to force-push on divergence', () => {
  const linear = new Set(['v1->v2', 'v2->v3', 'v1->v3']);
  const isAnc = (a, b) => a === b || linear.has(`${a}->${b}`);

  const synced = reconcileMainTips([{ id: 'github', sha: 'v2' }, { id: 'codeberg', sha: 'v2' }, { id: 'radicle', sha: 'v2' }], isAnc);
  assert.equal(synced.state, 'synced');
  assert.equal(synced.winner.sha, 'v2');

  const recover = reconcileMainTips([{ id: 'github', sha: 'v1' }, { id: 'codeberg', sha: 'v3' }, { id: 'radicle', sha: 'v2' }], isAnc);
  assert.equal(recover.state, 'fast-forward');
  assert.equal(recover.winner.id, 'codeberg');
  assert.equal(recover.winner.sha, 'v3');
  assert.deepEqual(recover.behind.map(b => b.id), ['github', 'radicle']);

  const div = reconcileMainTips([{ id: 'github', sha: 'v2' }, { id: 'codeberg', sha: 'sideB' }], isAnc);
  assert.equal(div.state, 'diverged');
  assert.equal(div.a.id, 'github');
  assert.equal(div.b.id, 'codeberg');
});

test('issueOfBranch parses both numeric GitHub/Codeberg IDs and Radicle hex IDs', () => {
  assert.equal(issueOfBranch('feat/741-ice-mountain-act-2'), 741);
  assert.equal(issueOfBranch('enh/a1b2c3d4-radicle-patch'), 'a1b2c3d4');
  assert.equal(issueOfBranch('fix/deadbeefcafebabe-something'), 'deadbeefcafebabe');
  assert.equal(issueOfBranch('main'), null);
});

test('openIssueOnForge and submitProposalOnForge work across Codeberg and Radicle drivers', () => {
  const created = [], pushed = [];
  let synced = false;
  const cbForge = {
    id: 'codeberg',
    driver: 'forgejo',
    remote: 'codeberg',
    repo: 'dreamports/dreamports',
    ensureLabel: () => ({}),
    ensureMilestone: title => ({ id: 9, title }),
    createIssue: payload => { created.push(payload); return { id: '55', number: 55, html_url: 'https://codeberg.org/dreamports/dreamports/issues/55' }; },
    createProposal: payload => ({ id: '56', number: 56, html_url: 'https://codeberg.org/dreamports/dreamports/pulls/56', ...payload }),
  };
  const cbIssue = openIssueOnForge(cbForge, { title: 'Dreamport: Demo', body: 'Body', labels: ['demo'], milestone: 'M8' });
  assert.equal(cbIssue.number, 55);
  assert.equal(created[0].milestone, 9);

  const cbPr = submitProposalOnForge(cbForge, {
    title: 'feat: demo',
    body: 'Closes #55',
    head: 'feat/55-demo',
    push: (remote, ref) => pushed.push([remote, ref]),
  });
  assert.deepEqual(pushed, [['codeberg', 'feat/55-demo']]);
  assert.equal(cbPr.number, 56);

  const radForge = {
    id: 'radicle',
    driver: 'radicle',
    remote: 'rad',
    repo: 'rad:z4RM3Dzp3YbfKwRXg2Y98cVrXn13P',
    ensureLabel: () => ({}),
    ensureMilestone: title => ({ number: title, title }),
    createIssue: payload => ({ id: 'a1b2c3d', number: 'a1b2c3d', ...payload }),
    createProposal: payload => ({ id: 'deadbeef', number: 'deadbeef', html_url: 'https://app.radicle.xyz/patches/deadbeef', ...payload }),
    sync: () => { synced = true; },
  };
  const radPatch = submitProposalOnForge(radForge, { title: 'feat: p2p patch', body: 'Closes #a1b2c3d', head: 'feat/a1b2c3d-demo' });
  assert.equal(radPatch.id, 'deadbeef');
  assert.equal(synced, true);
});
