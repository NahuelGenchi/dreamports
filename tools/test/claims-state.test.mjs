// Tests for bot-optional deterministic /claim resolution (src/lib/claims-state.mjs).
import { test } from 'node:test';
import { strict as assert } from 'node:assert';
import { CLAIM_DAYS, FOUNDATION_CLAIM_DAYS, effectiveAssignees, parseClaimCommand, resolveClaim } from '../../src/lib/claims-state.mjs';
import { claimOnForge } from '../claim.mjs';

const DAY = 24 * 60 * 60 * 1000;
const t0 = Date.parse('2026-06-01T12:00:00Z');
const openIssue = (assignees = []) => ({ number: 10, state: 'open', assignees, created_at: new Date(t0).toISOString() });
const comment = (login, body, daysAfter = 0) => ({ user: { login }, body, created_at: new Date(t0 + daysAfter * DAY).toISOString() });

test('parseClaimCommand recognizes standalone /claim, /unclaim, and /release lines', () => {
  assert.equal(parseClaimCommand('/claim'), 'claim');
  assert.equal(parseClaimCommand('Taking this!\n/CLAIM\nThanks'), 'claim');
  assert.equal(parseClaimCommand('/unclaim'), 'release');
  assert.equal(parseClaimCommand('/release'), 'release');
  assert.equal(parseClaimCommand('I will /claim later'), null);
});

test('first /claim wins deterministically with zero bots, and second claimant cannot steal it', () => {
  const comments = [comment('alice', '/claim', 0), comment('bob', '/claim', 1)];
  const state = resolveClaim(openIssue(), comments, { now: t0 + 2 * DAY });
  assert.equal(state.holder, 'alice');
  assert.equal(state.source, 'comment');
  assert.deepEqual(effectiveAssignees(openIssue(), comments, { now: t0 + 2 * DAY }), [{ login: 'alice' }]);
});

test('/unclaim or /release by the holder or a maintainer frees the task for the next claimant', () => {
  const selfReleased = [comment('alice', '/claim', 0), comment('alice', '/release', 1), comment('bob', '/claim', 2)];
  assert.equal(resolveClaim(openIssue(), selfReleased, { now: t0 + 3 * DAY }).holder, 'bob');

  const outsiderTry = [comment('alice', '/claim', 0), comment('charlie', '/release', 1)];
  assert.equal(resolveClaim(openIssue(), outsiderTry, { now: t0 + 2 * DAY }).holder, 'alice');

  const maintainerRelease = [comment('alice', '/claim', 0), comment('owner', '/release', 1)];
  assert.equal(resolveClaim(openIssue(), maintainerRelease, { now: t0 + 2 * DAY, maintainers: ['owner'] }).holder, null);
});

test('claims expire after 14 days (or 7 days for foundations) unless an open PR/patch is active', () => {
  const comments = [comment('alice', '/claim', 0)];
  assert.equal(resolveClaim(openIssue(), comments, { now: t0 + (CLAIM_DAYS - 1) * DAY }).holder, 'alice');
  const expired = resolveClaim(openIssue(), comments, { now: t0 + CLAIM_DAYS * DAY });
  assert.equal(expired.holder, null);
  assert.equal(expired.expired, true);

  // Open PR/patch pauses expiry
  assert.equal(resolveClaim(openIssue(), comments, { now: t0 + 30 * DAY, hasOpenWork: true }).holder, 'alice');

  // Foundations expire after 7 days
  assert.equal(resolveClaim(openIssue(), comments, { now: t0 + FOUNDATION_CLAIM_DAYS * DAY, isFoundation: true }).holder, null);

  // After expiry, a new claimant can take it
  const takenOver = [comment('alice', '/claim', 0), comment('bob', '/claim', CLAIM_DAYS + 1)];
  assert.equal(resolveClaim(openIssue(), takenOver, { now: t0 + (CLAIM_DAYS + 2) * DAY }).holder, 'bob');
});

test('falls back to native assignees when no comment events exist and returns null for closed issues', () => {
  assert.equal(resolveClaim(openIssue([{ login: 'pat' }]), [], { now: t0 + DAY }).holder, 'pat');
  assert.equal(resolveClaim({ number: 10, state: 'closed', assignees: [{ login: 'pat' }] }, [comment('alice', '/claim', 0)]).holder, null);
});

test('/unclaim by the native assignee or a maintainer frees a natively-assigned issue', () => {
  const native = openIssue([{ login: 'alice' }]);
  assert.equal(resolveClaim(native, [comment('alice', '/claim', 0), comment('alice', '/unclaim', 1)], { now: t0 + 2 * DAY }).holder, null);
  assert.equal(resolveClaim(native, [comment('alice', '/unclaim', 1)], { now: t0 + 2 * DAY }).holder, null);
  assert.equal(resolveClaim(native, [comment('owner', '/release', 1)], { now: t0 + 2 * DAY, maintainers: ['owner'] }).holder, null);
  assert.equal(resolveClaim(native, [comment('charlie', '/unclaim', 1)], { now: t0 + 2 * DAY }).holder, 'alice');
  assert.equal(resolveClaim(native, [comment('alice', '/unclaim', 1), comment('bob', '/claim', 2)], { now: t0 + 3 * DAY }).holder, 'bob');
});

test('authorClaims treats the issue author as lead on New Dreamport issues unless released', () => {
  const leadIssue = { number: 1, state: 'open', user: { login: 'alice' }, assignees: [], created_at: new Date(t0).toISOString() };
  assert.deepEqual(resolveClaim(leadIssue, [], { authorClaims: true, now: t0 + 90 * DAY }).holder, 'alice');
  assert.equal(resolveClaim(leadIssue, [comment('alice', '/release', 1)], { authorClaims: true }).holder, null);
  assert.equal(resolveClaim(leadIssue, [comment('alice', '/release', 1), comment('bob', '/claim', 2)], { authorClaims: true }).holder, 'bob');
});

test('claimOnForge resolves task and New Dreamport claims deterministically with zero bot', () => {
  const issues = [
    { id: '1', number: 1, state: 'open', title: 'Dreamport: One', body: '### Game folder\n\none\n\n### Where it starts\n\nTitle.', user: { login: 'alice' }, assignees: [], labels: [{ name: 'one' }], created_at: new Date(t0).toISOString() },
    { id: '2', number: 2, state: 'open', title: 'Dreamport: One (duplicate)', body: '### Game folder\n\none\n\n### Where it starts\n\nTitle.', user: { login: 'bob' }, assignees: [], labels: [{ name: 'one' }], created_at: new Date(t0 + DAY).toISOString() },
    { id: '3', number: 3, state: 'open', title: 'Task: Title screen in C', body: '### Game folder\n\none\n\n### Done when\n\nMatches.', user: { login: 'alice' }, assignees: [], labels: [{ name: 'one' }], created_at: new Date(t0).toISOString() },
  ];
  const comments = new Map([['1', []], ['2', []], ['3', []]]);
  const makeForge = who => ({
    id: 'github',
    repo: 'stand-in/dreamports',
    signedInAs: () => who,
    getIssue: id => issues.find(i => i.id === String(id)) ?? null,
    listIssues: () => issues,
    listComments: id => comments.get(String(id)) ?? [],
    addComment: (id, body) => {
      const list = comments.get(String(id)) ?? [];
      list.push({ id: String(list.length + 1), body, user: { login: who }, created_at: new Date().toISOString() });
      comments.set(String(id), list);
    },
  });

  assert.equal(claimOnForge(makeForge('alice'), '1', { about: 'issue' }).state, 'theirs');
  assert.equal(claimOnForge(makeForge('bob'), '2', { about: 'issue' }).state, 'taken');
  assert.equal(claimOnForge(makeForge('alice'), '3').state, 'theirs');
  assert.equal(claimOnForge(makeForge('bob'), '3').state, 'taken');
});
