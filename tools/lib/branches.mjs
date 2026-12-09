// Where a task's branch is on this computer, as git itself has it (#2440). A note of which session makes which task
// (lib/taking.mjs) can be lost, or stop counting while its session still works, and a claim tells people apart, not
// sessions. Git knows without either: a branch checked out in a worktree is being worked on there, and one with
// commits no remote has holds work that exists nowhere else. `find --take` asks here before it hands a task out.

import { execFileSync } from 'node:child_process';
import { existsSync, readFileSync, realpathSync } from 'node:fs';
import { resolve } from 'node:path';
import { REPO } from './paths.mjs';

const git = (cwd, ...args) => {
  try {
    return execFileSync('git', args, { cwd, encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'] }).trim();
  } catch {
    return null;
  }
};
// a folder as it's compared: the one it really is, whatever links lead to it
const real = folder => {
  try {
    return realpathSync(folder);
  } catch {
    return resolve(folder);
  }
};
// a file of a worktree's own in git's folder, such as MERGE_HEAD
const gitFile = (folder, name) => {
  const path = git(folder, 'rev-parse', '--git-path', name);
  return path ? resolve(folder, path) : null;
};

/**
 * This clone's worktrees whose folders are still there, each { folder, branch, merging }: the branch checked out in
 * it, or the one it's in the middle of rebasing, which git lists as none, and whether a merge is open in it.
 */
export function worktrees(cwd = REPO) {
  const found = [];
  for (const block of (git(cwd, 'worktree', 'list', '--porcelain') ?? '').split(/\n\s*\n/)) {
    const of = name => new RegExp(`^${name} (.*)$`, 'm').exec(block)?.[1];
    const folder = of('worktree');
    if (!folder || /^bare$/m.test(block) || !existsSync(folder)) continue;
    let branch = of('branch');
    for (const name of branch ? [] : ['rebase-merge/head-name', 'rebase-apply/head-name']) {
      const file = gitFile(folder, name);
      if (!branch && file && existsSync(file)) branch = readFileSync(file, 'utf8').trim();
    }
    const merge = gitFile(folder, 'MERGE_HEAD');
    found.push({ folder, branch: branch?.replace(/^refs\/heads\//, '') ?? null, merging: Boolean(merge && existsSync(merge)) });
  }
  return found;
}

/**
 * Where the branch of task `number` is, `feat/<number>-…`, as the session in `folder` finds it.
 *
 * Returns { here, elsewhere, unpushed, remote }: the branch checked out in this very folder, or null; each other
 * folder that has one checked out, { folder, branch, merging, changed }, with whether a merge is open there and how
 * many of its files have changes not committed; each local branch no folder has checked out that has commits no
 * remote has, { branch, count, head }; and the remote branches, such as `origin/feat/7-the-logos`.
 */
export function branchOf(number, { cwd = REPO, folder = cwd } = {}) {
  const refs = (git(cwd, 'for-each-ref', '--format=%(refname)', `refs/heads/feat/${number}-*`, `refs/remotes/*/feat/${number}-*`) ?? '').split('\n').filter(Boolean);
  const local = refs.filter(ref => ref.startsWith('refs/heads/')).map(ref => ref.slice('refs/heads/'.length));
  const found = { here: null, elsewhere: [], unpushed: [], remote: refs.filter(ref => ref.startsWith('refs/remotes/')).map(ref => ref.slice('refs/remotes/'.length)) };
  if (!local.length) return found;
  const trees = worktrees(cwd);
  for (const branch of local) {
    const tree = trees.find(each => each.branch === branch);
    if (tree && real(tree.folder) === real(folder)) found.here = branch;
    else if (tree) {
      const changed = (git(tree.folder, 'status', '--porcelain') ?? '').split('\n').filter(Boolean).length;
      found.elsewhere.push({ folder: tree.folder, branch, merging: tree.merging, changed });
    } else {
      const count = Number(git(cwd, 'rev-list', '--count', `refs/heads/${branch}`, '--not', '--remotes') ?? 0);
      if (count > 0) found.unpushed.push({ branch, count, head: git(cwd, 'rev-parse', '--short', `refs/heads/${branch}`) });
    }
  }
  return found;
}

/** Where a task made in another folder is, in words: the folder, its branch and what's open in it. */
export function elsewhereText({ folder, branch, merging, changed }) {
  const open = [merging && 'a merge open', changed > 0 && `${changed} file${changed === 1 ? '' : 's'} changed and not committed`].filter(Boolean);
  return `${folder}, on ${branch}${open.length ? `, with ${open.join(' and ')}` : ''}`;
}
