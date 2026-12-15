// Tests of how share, team and capture find the contributor's fork (findFork), on a made-up GitHub.
// npm run check runs them.
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { findFork, isUpstream, UPSTREAM } from '../lib/github.mjs';

const upstream = { full_name: UPSTREAM, name: 'dreamports', fork: false, owner: { login: 'motherbyte' } };
const forkBy = (owner, push = true) => ({
  full_name: `${owner}/dreamports`, name: 'dreamports', fork: true, parent: { full_name: UPSTREAM },
  owner: { login: owner }, permissions: { push }, clone_url: `https://github.com/${owner}/dreamports.git`,
});
const remote = (name, repository) => ({ name, url: `https://github.com/${repository}.git` });

/** A made-up GitHub with these repositories, the upstream's forks and who is signed in, keeping the remotes added. */
function github({ repositories = [], forks = [], login = 'someone', canPush = false } = {}) {
  const all = new Map([[UPSTREAM.toLowerCase(), { ...upstream, permissions: { push: canPush } }], ...repositories.map(r => [r.full_name.toLowerCase(), r])]);
  const added = [];
  return {
    added,
    repository: name => all.get(name.toLowerCase()) ?? null,
    forks: () => forks,
    login: () => login,
    addRemote: (name, url) => added.push({ name, url }),
  };
}

test('a remote that is the fork is found as before, and nothing is added', () => {
  const mine = forkBy('someone');
  const gh = github({ repositories: [mine], forks: [mine] });
  const found = findFork([remote('origin', UPSTREAM), remote('fork', mine.full_name)], undefined, gh);
  assert.deepEqual(found, { remote: 'fork', repository: 'someone/dreamports', owner: 'someone', name: 'dreamports' });
  assert.deepEqual(gh.added, []);
});

test('a folder whose only remote is the repository itself finds an organization fork on GitHub and adds it', () => {
  const org = forkBy('dreamports');
  const gh = github({ forks: [org], login: 'NahuelGenchi', canPush: true });
  const found = findFork([remote('origin', UPSTREAM)], undefined, gh);
  assert.equal(found.repository, 'dreamports/dreamports');
  assert.equal(found.remote, 'fork');
  assert.deepEqual(gh.added, [{ name: 'fork', url: 'https://github.com/dreamports/dreamports.git' }]);
});

test('a folder cloned before the repository moved to Motherbyte has it as a remote by its old name, which is still the repository itself', () => {
  const mine = forkBy('someone');
  const gh = github({ repositories: [mine], forks: [mine] });
  for (const origin of [UPSTREAM, 'NahuelGenchi/dreamports', 'nahuelgenchi/Dreamports']) {
    const found = findFork([remote('origin', origin), remote('fork', mine.full_name)], undefined, gh);
    assert.deepEqual(found, { remote: 'fork', repository: 'someone/dreamports', owner: 'someone', name: 'dreamports' }, origin);
  }
  assert.deepEqual(gh.added, []);
  assert.equal(UPSTREAM, 'motherbyte/dreamports');
  assert.ok(isUpstream(UPSTREAM) && isUpstream('NahuelGenchi/dreamports') && !isUpstream('someone/dreamports') && !isUpstream(null));
  const other = { ...forkBy('someone'), parent: { full_name: 'stranger/dreamports' } };
  assert.throws(() => findFork([remote('fork', other.full_name)], undefined, github({ repositories: [other] })), /isn't a fork of/);
});

test('their own fork comes before an organization one, and forks they can only read are left out', () => {
  const gh = github({ forks: [forkBy('stranger'), forkBy('a-team', false), forkBy('an-org'), forkBy('someone')] });
  assert.equal(findFork([remote('origin', UPSTREAM)], undefined, gh).repository, 'someone/dreamports');
});

test('the remote it adds takes a name no remote has', () => {
  const gh = github({ forks: [forkBy('someone')] });
  const found = findFork([remote('origin', UPSTREAM), remote('fork', 'someone-else/other'), remote('fork-2', 'x/y')], undefined, gh);
  assert.equal(found.remote, 'fork-3');
  assert.equal(gh.added[0].name, 'fork-3');
});

test('a fork named with --fork is found on GitHub too', () => {
  const gh = github({ forks: [forkBy('someone'), forkBy('an-org')] });
  assert.equal(findFork([remote('origin', UPSTREAM)], 'an-org/dreamports', gh).repository, 'an-org/dreamports');
  assert.throws(() => findFork([remote('origin', UPSTREAM)], 'nobody/dreamports', github()), /nobody\/dreamports isn't a fork/);
});

test('with no fork anywhere, someone who can\'t push to the repository is told what to run', () => {
  assert.throws(() => findFork([remote('origin', UPSTREAM)], undefined, github()), /gh repo fork --remote,/);
  assert.throws(() => findFork([remote('origin', UPSTREAM)], undefined, github()), /origin is motherbyte\/dreamports itself, which you can't push to/);
});

test('with no fork anywhere, someone who can push to the repository shares from it, by the remote that is it', () => {
  const home = { remote: 'origin', repository: 'motherbyte/dreamports', owner: 'motherbyte', name: 'dreamports' };
  const gh = github({ canPush: true });
  assert.deepEqual(findFork([remote('origin', UPSTREAM)], undefined, gh), home);
  assert.deepEqual(findFork([remote('fork', 'gone/dreamports'), remote('origin', 'NahuelGenchi/dreamports')], undefined, gh), home, 'by its old name too, past a fork that is gone');
  assert.deepEqual(gh.added, []);
  // a folder with no remote that is it gets one, by a name none has
  const found = findFork([remote('upstream', 'x/y')], undefined, gh);
  assert.deepEqual(found, { ...home, remote: 'upstream-2' });
  assert.deepEqual(gh.added, [{ name: 'upstream-2', url: 'https://github.com/motherbyte/dreamports.git' }]);
});

test('a fork still comes before the repository itself, and --fork can name the repository for who can push to it', () => {
  const mine = forkBy('someone');
  const gh = github({ repositories: [mine], forks: [mine], canPush: true });
  assert.equal(findFork([remote('origin', UPSTREAM), remote('fork', mine.full_name)], undefined, gh).repository, 'someone/dreamports');
  assert.equal(findFork([remote('origin', UPSTREAM)], undefined, gh).repository, 'someone/dreamports');
  assert.deepEqual(findFork([remote('origin', UPSTREAM), remote('fork', mine.full_name)], 'motherbyte/dreamports', gh),
    { remote: 'origin', repository: 'motherbyte/dreamports', owner: 'motherbyte', name: 'dreamports' });
  assert.throws(() => findFork([remote('origin', UPSTREAM)], 'motherbyte/dreamports', github({ forks: [mine] })), /motherbyte\/dreamports isn't a fork of motherbyte\/dreamports you can push to \(origin is/);
});
