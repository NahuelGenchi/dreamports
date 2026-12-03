// Tests for the 3-tier Forge Adapter (GitHub, Codeberg/Forgejo, Radicle P2P), portable sub-issue-free task discovery,
// 3-tier `newest` remote fallback, and forge backup/restore/failover.
import { after, test } from 'node:test';
import { strict as assert } from 'node:assert';
import { spawnSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { LOCAL } from '../lib/paths.mjs';
import { createForge, issuesSearchUrlFor, loadForgeConfig, readWithFallback } from '../lib/forge.mjs';
import { createForgejoDriver } from '../lib/forge/forgejo.mjs';
import { createRadicleDriver, milestoneLabel } from '../lib/forge/radicle.mjs';
import { portablePiecesOf } from '../lib/claims.mjs';
import { applyFailover, exportForge, restoreForge } from '../forge.mjs';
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
  assert.equal(cb.rawUrl('abc123', '.github/readme/progress/sonic-advance.svg'), 'https://codeberg.org/dreamports/dreamports/raw/commit/abc123/.github/readme/progress/sonic-advance.svg');
  assert.equal(cb.pagesUrlFor('alice/dreamports'), 'https://alice.codeberg.page/dreamports/');
  assert.ok(calls.length >= 5);
});

test('Radicle P2P driver maps issues, comments, milestone labels, and patches with zero central servers', () => {
  const calls = [];
  const exec = args => {
    calls.push(args);
    if (args[0] === 'self' && args[1] === '--did') return 'did:key:z6MkTest';
    if (args[0] === 'self' && args[1] === '--alias') return 'nahuel';
    if (args[0] === 'issue' && args[1] === 'open') return '✓ Issue a1b2c3d4 opened';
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
  const rad = createRadicleDriver({ id: 'radicle', rid: 'rad:z3gqcJUoA1n9HaHKufZs5FCSGazv5', seed: 'iris.radicle.xyz' }, { exec });
  assert.equal(rad.signedInAs(), 'nahuel');
  const opened = rad.createIssue({ title: 'Task: Arena in C', body: '### Game folder\n\nsonic-battle', labels: ['sonic-battle'], milestone: 'Sonic Battle Dreamport' });
  assert.equal(opened.id, 'a1b2c3d4');
  assert.ok(opened.labels.some(l => l.name === 'milestone:sonic-battle-dreamport'));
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
