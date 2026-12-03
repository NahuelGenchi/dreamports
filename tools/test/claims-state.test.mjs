// Tests for bot-optional deterministic /claim resolution (src/lib/claims-state.mjs).
import { test } from 'node:test';
import { strict as assert } from 'node:assert';
import { CLAIM_DAYS, FOUNDATION_CLAIM_DAYS, effectiveAssignees, parseClaimCommand, resolveClaim } from '../../src/lib/claims-state.mjs';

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
