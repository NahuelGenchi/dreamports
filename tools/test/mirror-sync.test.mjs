// Unit tests for incremental & historical GitHub -> Codeberg/Radicle issue and PR mirroring (tools/lib/mirror-sync.mjs).
import { after, test } from 'node:test';
import { strict as assert } from 'node:assert';
import { mkdirSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { LOCAL } from '../lib/paths.mjs';
import {
  extractMirrorId,
  formatMirroredBody,
  formatMirroredComment,
  milestoneSlugLabel,
  mirrorToCodeberg,
  mirrorToRadicle,
} from '../lib/mirror-sync.mjs';
import { parseRadPatchList, sanitizeRadLabel } from '../lib/forge/radicle.mjs';

mkdirSync(join(LOCAL, 'tmp'), { recursive: true });
const root = mkdtempSync(join(LOCAL, 'tmp', 'mirror-sync-'));
after(() => rmSync(root, { recursive: true, force: true, maxRetries: 5 }));

test('mirror markers, attribution, milestone slugs, and Radicle label sanitization work cleanly', () => {
  const body = formatMirroredBody({ number: 42, body: 'Hello world', user: { login: 'alice' }, created_at: '2026-12-01T10:00:00Z' }, 'issue');
  assert.equal(extractMirrorId(body, 'github-issue'), '42');
  assert.ok(body.includes('`alice`'), 'uses backticks instead of @mentions');
  assert.ok(!body.includes('@alice'));

  const cmt = formatMirroredComment({ id: 9001, body: '/claim', user: { login: 'bob' }, created_at: '2026-12-01T11:00:00Z' });
  assert.equal(extractMirrorId(cmt, 'github-comment'), '9001');
  assert.equal(milestoneSlugLabel('M8 — Lighter tools, on any console'), 'milestone:m8');
  assert.equal(milestoneSlugLabel('Sonic Battle Dreamport'), 'milestone:sonic-battle-dreamport');
  assert.equal(sanitizeRadLabel('good first issue'), 'good-first-issue');
});

test('mirrorToCodeberg skips cleanly when Codeberg Issues and PRs are disabled', async () => {
  const target = {
    repo: 'dreamports/dreamports',
    repoInfo: () => ({ has_issues: false, has_pull_requests: false }),
  };
  const stats = await mirrorToCodeberg({
    source: { repo: 'NahuelGenchi/dreamports' },
    target,
    log: () => {},
  });
  assert.match(stats.skippedReason, /Codeberg Issues are disabled/);
  assert.equal(stats.issuesCreated, 0);
  assert.equal(stats.prsCreated, 0);
});

test('mirrorToCodeberg creates, updates, matches migrated issues by number, deduplicates comments, and mirrors/closes PRs', async () => {
  const cbIssues = [
    // Simulated 1:1 migrated issue #10 (no marker yet) with an already-migrated comment
    { number: 10, title: 'Migrated issue', body: 'Original body', state: 'open', labels: [{ name: 'bug' }], comments: [{ id: 1, body: 'Already migrated comment' }] },
  ];
  const cbPulls = [];
  const ensuredLabels = new Set();
  const deletedBranches = [];
  const gitCalls = [];

  const target = {
    repo: 'dreamports/dreamports',
    remote: 'codeberg',
    repoInfo: () => ({ has_issues: true, has_pull_requests: true }),
    ensureLabel: ({ name }) => ensuredLabels.add(name),
    getIssue: n => cbIssues.find(i => i.number === Number(n)) ?? null,
    listIssues: () => cbIssues,
    createIssue: ({ title, body, labels }) => {
      const created = { number: 100 + cbIssues.length, title, body, state: 'open', labels: labels.map(name => ({ name })), comments: [] };
      cbIssues.push(created);
      return created;
    },
    updateIssue: (n, patch) => {
      const issue = cbIssues.find(i => i.number === Number(n));
      if (patch.title !== undefined) issue.title = patch.title;
      if (patch.body !== undefined) issue.body = patch.body;
      if (patch.state !== undefined) issue.state = patch.state;
      if (patch.labels !== undefined) issue.labels = patch.labels.map(name => ({ name }));
      return issue;
    },
    listComments: n => (cbIssues.find(i => i.number === Number(n)) ?? cbPulls.find(p => p.number === Number(n)))?.comments ?? [],
    addComment: (n, body) => {
      const rec = cbIssues.find(i => i.number === Number(n)) ?? cbPulls.find(p => p.number === Number(n));
      rec.comments.push({ id: rec.comments.length + 1, body });
    },
    listProposals: ({ state = 'open' } = {}) => cbPulls.filter(p => state === 'all' || p.state === state),
    createProposal: ({ title, body, base, head }) => {
      const pr = { number: 200 + cbPulls.length, title, body, base, head, state: 'open', comments: [] };
      cbPulls.push(pr);
      return pr;
    },
    updateProposal: (n, patch) => {
      const pr = cbPulls.find(p => p.number === Number(n));
      Object.assign(pr, patch);
      return pr;
    },
    deleteBranch: name => deletedBranches.push(name),
  };

  let prOpen = true;
  const source = {
    repo: 'NahuelGenchi/dreamports',
    listIssues: async () => [
      { number: 10, title: 'Migrated issue', body: 'Original body', state: 'closed', labels: [{ name: 'bug' }], comments: 2, user: { login: 'alice' }, created_at: '2026-11-01T00:00:00Z' },
      { number: 20, title: 'Brand new issue', body: 'Details', state: 'open', labels: [{ name: 'sonic-advance' }], milestone: { title: 'M8 — Lighter tools' }, comments: 1, user: { login: 'bob' }, created_at: '2026-12-01T00:00:00Z' },
    ],
    listPulls: async () => (prOpen ? [{ number: 30, title: 'feat: mirror PR', body: 'Closes #20', state: 'open', base: { ref: 'main' }, comments: 1, user: { login: 'bob' }, created_at: '2026-12-02T00:00:00Z' }] : []),
    listComments: async n => {
      if (n === 10) return [{ id: 101, body: 'Already migrated comment', user: { login: 'alice' }, created_at: '2026-11-02T00:00:00Z' }, { id: 102, body: 'New follow-up', user: { login: 'bob' }, created_at: '2026-12-01T00:00:00Z' }];
      if (n === 20) return [{ id: 201, body: '/claim', user: { login: 'bob' }, created_at: '2026-12-01T01:00:00Z' }];
      if (n === 30) return [{ id: 301, body: 'Looks good', user: { login: 'alice' }, created_at: '2026-12-02T01:00:00Z' }];
      return [];
    },
  };
  const gitRun = args => { gitCalls.push(args); return { status: 0, stdout: '', stderr: '' }; };

  const first = await mirrorToCodeberg({ source, target, gitRun, log: () => {} });
  assert.equal(first.issuesCreated, 1, 'creates #20 only; matches migrated #10');
  assert.equal(first.issuesUpdated, 1, 'closes migrated #10');
  assert.equal(first.commentsAdded, 3, 'adds only new comments (skips already migrated comment on #10)');
  assert.equal(first.prsCreated, 1);
  assert.equal(cbIssues[0].state, 'closed');
  assert.equal(cbIssues[0].comments.length, 2, 'migrated comment not duplicated');
  assert.ok(ensuredLabels.has('milestone:m8'));

  // Re-run is completely idempotent (zero duplicates)
  const second = await mirrorToCodeberg({ source, target, gitRun, log: () => {} });
  assert.deepEqual([second.issuesCreated, second.issuesUpdated, second.commentsAdded, second.prsCreated, second.prsUpdated], [0, 0, 0, 0, 0]);

  // Closing the PR on GitHub closes the mirrored PR on Codeberg and deletes mirror/pr-30
  prOpen = false;
  const third = await mirrorToCodeberg({ source, target, gitRun, log: () => {} });
  assert.equal(third.prsClosed, 1);
  assert.equal(cbPulls[0].state, 'closed');
  assert.deepEqual(deletedBranches, ['mirror/pr-30']);
});

test('mirrorToCodeberg stops comment writes gracefully on HTTP 429 and still mirrors open PRs', async () => {
  let prCreated = 0;
  let commentAttempts = 0;
  const target = {
    remote: 'codeberg',
    repoInfo: () => ({ has_issues: true, has_pull_requests: true }),
    getIssue: n => ({ number: n, title: 'Busy issue', body: 'Migrated', state: 'open', labels: [] }),
    listIssues: () => [],
    ensureLabel: () => {},
    updateIssue: (n, patch) => ({ number: n, ...patch }),
    listComments: () => [],
    addComment: () => {
      commentAttempts++;
      if (commentAttempts >= 2) throw new Error('Forgejo answered HTTP 429 for POST .../comments: rate limited');
      return { id: commentAttempts };
    },
    listProposals: () => [],
    createProposal: payload => {
      prCreated++;
      return { number: 90, ...payload, state: 'open' };
    },
  };
  const source = {
    repo: 'NahuelGenchi/dreamports',
    listIssues: async () => [
      { number: 10, title: 'Busy issue', body: 'Migrated', state: 'open', labels: [], comments: 3, user: { login: 'alice' }, created_at: '2026-12-01T00:00:00Z' },
    ],
    listPulls: async () => [
      { number: 40, title: 'feat: open PR', body: 'Details', state: 'open', base: { ref: 'main' }, comments: 0, user: { login: 'bob' }, created_at: '2026-12-02T00:00:00Z' },
    ],
    listComments: async () => [
      { id: 1, body: 'c1', user: { login: 'alice' }, created_at: '2026-12-01T00:00:00Z' },
      { id: 2, body: 'c2', user: { login: 'alice' }, created_at: '2026-12-01T00:01:00Z' },
      { id: 3, body: 'c3', user: { login: 'alice' }, created_at: '2026-12-01T00:02:00Z' },
    ],
  };
  const res = await mirrorToCodeberg({ source, target, gitRun: () => ({ status: 0, stdout: '', stderr: '' }), log: () => {} });
  assert.equal(res.rateLimited, true);
  assert.equal(res.commentsAdded, 1);
  assert.equal(res.prsCreated, 1, 'still mirrors open PR after comment rate limit');
  assert.equal(prCreated, 1);
});

test('mirrorToRadicle backfills issues + open patches, skips duplicates via state file, archives closed PRs, and announces once', async () => {
  const stateFile = join(root, 'rad-state.json');
  const createdIssues = [], updatedIssues = [], issueComments = [], createdPatches = [], archivedPatches = [], patchComments = [];
  let syncCalls = 0;

  const target = {
    remote: 'rad',
    createIssue: payload => {
      const id = `a1b2c3${createdIssues.length}`;
      createdIssues.push({ id, ...payload });
      return { id, number: id, ...payload };
    },
    updateIssue: (id, patch) => updatedIssues.push({ id, ...patch }),
    addComment: (id, body) => issueComments.push({ id, body }),
    createProposal: payload => {
      const id = `f00ba7${createdPatches.length}`;
      createdPatches.push({ id, ...payload });
      return { id, number: id, ...payload };
    },
    archiveProposal: id => archivedPatches.push(id),
    commentProposal: (id, body) => patchComments.push({ id, body }),
    sync: () => { syncCalls++; },
  };

  let prOpen = true;
  const source = {
    repo: 'NahuelGenchi/dreamports',
    listIssues: async () => [
      { number: 1, title: 'Closed historical issue', body: 'Old body', state: 'closed', labels: [{ name: 'bug' }], comments: 1, user: { login: 'alice' }, created_at: '2026-01-01T00:00:00Z' },
      { number: 2, title: 'Active task', body: '### Game folder\n\nsonic-advance', state: 'open', labels: [{ name: 'sonic-advance' }], comments: 0, user: { login: 'bob' }, created_at: '2026-12-01T00:00:00Z' },
    ],
    listPulls: async () => (prOpen ? [{ number: 50, title: 'feat: live patch', body: 'Closes #2', state: 'open', head: { sha: 'deadbeef' }, comments: 1, user: { login: 'bob' }, created_at: '2026-12-02T00:00:00Z' }] : []),
    listComments: async n => {
      if (n === 1) return [{ id: 11, body: 'Fixed!', user: { login: 'alice' }, created_at: '2026-01-02T00:00:00Z' }];
      if (n === 50) return [{ id: 51, body: 'Review note', user: { login: 'alice' }, created_at: '2026-12-02T01:00:00Z' }];
      return [];
    },
  };
  const gitRun = () => ({ status: 0, stdout: '', stderr: '' });

  const first = await mirrorToRadicle({ source, target, stateFile, all: true, gitRun, log: () => {} });
  assert.equal(first.issuesCreated, 2);
  assert.equal(first.commentsAdded, 2);
  assert.equal(first.prsCreated, 1);
  assert.equal(first.announced, true);
  assert.equal(syncCalls, 1, 'announces exactly once after batching');
  assert.ok(createdIssues[0].labels.includes('gh:1'));
  assert.deepEqual(updatedIssues, [{ id: 'a1b2c30', state: 'closed' }]);
  assert.equal(JSON.parse(readFileSync(stateFile, 'utf8')).issues['1'].radId, 'a1b2c30');

  // Re-run with no changes does zero writes and zero announces
  const second = await mirrorToRadicle({ source, target, stateFile, all: true, gitRun, log: () => {} });
  assert.deepEqual([second.issuesCreated, second.issuesUpdated, second.commentsAdded, second.prsCreated, second.announced], [0, 0, 0, 0, false]);
  assert.equal(syncCalls, 1);

  // Closing the PR on GitHub archives the mirrored Radicle patch
  prOpen = false;
  const third = await mirrorToRadicle({ source, target, stateFile, all: true, gitRun, log: () => {} });
  assert.equal(third.prsArchived, 1);
  assert.deepEqual(archivedPatches, ['f00ba70']);
  assert.equal(syncCalls, 2);
});

test('mirrorToRadicle flushes created issue IDs to state file when a mid-batch error occurs', async () => {
  const stateFile = join(root, 'rad-crash-state.json');
  let failClose = true;
  const created = [];
  const target = {
    remote: 'rad',
    createIssue: payload => {
      const id = `beef000${created.length}`;
      created.push({ id, ...payload });
      return { id, number: id, ...payload };
    },
    updateIssue: () => {
      if (failClose) throw new Error('transient rad failure');
    },
    addComment: () => {},
    sync: () => {},
  };
  const source = {
    repo: 'NahuelGenchi/dreamports',
    listIssues: async () => [
      { number: 99, title: 'Closed issue around 08000000', body: 'Body', state: 'closed', labels: [], comments: 0, user: { login: 'alice' }, created_at: '2026-01-01T00:00:00Z' },
    ],
    listPulls: async () => [],
    listComments: async () => [],
  };

  await assert.rejects(() => mirrorToRadicle({ source, target, stateFile, all: true, only: 'issues', log: () => {} }), /transient rad failure/);
  const saved = JSON.parse(readFileSync(stateFile, 'utf8'));
  assert.equal(saved.issues['99'].radId, 'beef0000', 'flushes newly created radId even when close throws');
  assert.equal(saved.issues['99'].state, 'open', 'keeps state open until close succeeds');

  failClose = false;
  const retry = await mirrorToRadicle({ source, target, stateFile, all: true, only: 'issues', log: () => {} });
  assert.equal(retry.issuesCreated, 0, 'retry does not duplicate the already-created issue');
  assert.equal(retry.issuesUpdated, 1, 'retry finishes closing the issue');
  assert.equal(created.length, 1);
});

test('parseRadPatchList parses Radicle 1.10 tabular patch output cleanly', () => {
  const table = [
    '╭─────────────────────────────────────────╮',
    '│ ● a1b2c3d  feat: live patch   rayzza    │',
    '│ ✔ deadbee  fix: merged one    rayzza    │',
    '╰─────────────────────────────────────────╯',
  ].join('\n');
  const parsed = parseRadPatchList(table, 'https://app.radicle.xyz/nodes/iris.radicle.xyz/rad:test');
  assert.equal(parsed.length, 2);
  assert.deepEqual([parsed[0].id, parsed[0].state], ['a1b2c3d', 'open']);
  assert.deepEqual([parsed[1].id, parsed[1].state], ['deadbee', 'closed']);
});
