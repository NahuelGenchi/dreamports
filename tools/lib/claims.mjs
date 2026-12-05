// What find and team read of the claims (docs/TEAMS.md), through the GitHub CLI: the repository's open issues, where
// a New Dreamport issue claims a game for its lead; each game's issue, which lists the game's pieces as its sub-issues,
// each one claimed by whoever it's assigned to; the tasks open pull requests have in review; and the lead's team
// build, a branch of their fork that gathers the team's finished pieces.

import { UPSTREAM, api } from './github.mjs';
import { createForge, loadForgeConfig, resolveLiveForge } from './forge.mjs';
import { effectiveAssignees } from '../../src/lib/claims-state.mjs';
import { holdsTasks, inReview, languageOfIssue, piecesUnderNow } from '../../src/lib/pieces.mjs';

const NAME = /^[a-z0-9]+(?:-[a-z0-9]+)*$/;

/** The branch of the lead's fork that holds a game's team build. */
export const teamBranch = game => `team/${game}`;

/** A field of an issue form: the text under its "### <label>" heading, or null when it's empty. */
export function field(body, label) {
  const found = new RegExp(`^###\\s*${label}[ \\t]*\\r?\\n([\\s\\S]*?)(?=^###\\s|(?![\\s\\S]))`, 'm').exec(body ?? '');
  const text = found?.[1].trim();
  return text && text !== '_No response_' ? text : null;
}

const folderIn = issue => field(issue.body, 'Game folder')?.replace(/`/g, '').trim() ?? null;
/** Whether an issue is a New Dreamport issue, which claims its game for its lead. */
export const isNewDreamport = issue => folderIn(issue) !== null && field(issue.body, 'Where it starts') !== null;

/**
 * Portable, sub-issue-free task discovery: selects a game's task issues from a flat list of forge issues
 * (by `### Game folder` or game label, excluding the lead New Dreamport issue and any legacy holder issues),
 * and enriches assignees deterministically from comments when no bot assigned them.
 */
export function portablePiecesOf(issues, game, commentsByIssue = null, opts = {}) {
  const key = String(game).toLowerCase();
  return [...issues]
    .filter(issue => {
      if (issue.pull_request || isNewDreamport(issue) || holdsTasks(issue)) return false;
      const folder = folderIn(issue)?.toLowerCase();
      if (folder) return folder === key;
      const hasLabel = (issue.labels ?? []).some(l => String(l.name ?? l).toLowerCase() === key);
      return hasLabel && /^Task:\s*/i.test(issue.title ?? '');
    })
    .sort((a, b) => (typeof a.number === 'number' && typeof b.number === 'number' ? a.number - b.number : String(a.id ?? a.number).localeCompare(String(b.id ?? b.number))))
    .map(issue => {
      if ((issue.assignees ?? []).length || !commentsByIssue) return issue;
      const comments = typeof commentsByIssue === 'function' ? commentsByIssue(issue) : (commentsByIssue.get(issue.id ?? issue.number) ?? []);
      return { ...issue, assignees: effectiveAssignees(issue, comments, opts) };
    });
}

/**
 * The repository's open issues as claims: for each game claimed with a New Dreamport issue, the first one, and each
 * game's issue and its pieces. Works on GitHub (with or without sub-issues), Codeberg (Forgejo), and Radicle P2P.
 */
export function readClaims(repository = UPSTREAM, { forge = null, live = true, resolveForge = resolveLiveForge } = {}) {
  let activeForge = forge ?? (process.env.DREAMPORTS_FORGE || loadForgeConfig().active !== 'github' ? createForge() : null);
  const usePortable = () => Boolean(activeForge && !activeForge.supportsSubIssues);
  let loaded = null;
  const fallbackOnGithubError = error => {
    if (!live || activeForge || repository !== UPSTREAM || process.env.DREAMPORTS_GH) throw error;
    try {
      const liveResolved = resolveForge({ mode: 'read' });
      if (!liveResolved || liveResolved.tier === 'github') throw error;
      activeForge = liveResolved.forge;
      return activeForge;
    } catch {
      throw error;
    }
  };
  const loadIssues = () => {
    if (loaded) return loaded;
    let issues;
    if (activeForge) {
      issues = activeForge.listIssues({ state: 'open' });
    } else {
      try {
        issues = [];
        for (let page = 1; ; page++) {
          const batch = api(`repos/${repository}/issues?state=open&per_page=100&page=${page}`);
          if (!batch) throw new Error(`${repository} isn't on GitHub, or its issues are switched off.`);
          issues.push(...batch.filter(i => !i.pull_request));
          if (batch.length < 100) break;
        }
      } catch (error) {
        fallbackOnGithubError(error);
        issues = activeForge.listIssues({ state: 'open' });
      }
    }
    issues.sort((a, b) => (typeof a.number === 'number' && typeof b.number === 'number' ? a.number - b.number : String(a.id ?? a.number).localeCompare(String(b.id ?? b.number))));
    const leads = new Map();
    for (const issue of issues.filter(isNewDreamport)) {
      const game = folderIn(issue);
      if (NAME.test(game) && !leads.has(game)) leads.set(game, issue);
    }
    loaded = { issues, leads };
    return loaded;
  };
  const homes = new Map(), pieces = new Map();
  let reviewing = null;
  /**
   * A game's issue, which lists its pieces: the New Dreamport issue its entry names, or else the first open one that
   * claims it, which is also what a copy of the repository finds, where the entry's number is another issue. null
   * while it has none.
   */
  const gameIssueOf = (game, entry) => {
    if (!homes.has(game)) {
      const number = entry?.issue;
      let named = null;
      if (!usePortable() && Number.isInteger(number)) {
        try {
          named = loaded?.issues.find(i => i.number === number) ?? (activeForge ? activeForge.getIssue(number) : api(`repos/${repository}/issues/${number}`));
        } catch (error) {
          fallbackOnGithubError(error);
          named = null;
        }
      }
      homes.set(game, named && !named.pull_request && isNewDreamport(named) && folderIn(named) === game ? named : loadIssues().leads.get(game) ?? null);
    }
    return homes.get(game);
  };
  return {
    get repository() { return activeForge ? activeForge.repo : repository; },
    get forge() { return activeForge; },
    /** The New Dreamport issue of each game claimed with one: Map(game → issue). */
    get leads() { return loadIssues().leads; },
    gameIssueOf,
    /**
     * A game's pieces, open and closed: on GitHub uses sub-issues (with portable label+folder fallback when empty);
     * on Codeberg and Radicle discovers tasks directly by game label + `### Game folder` without needing sub-issues.
     */
    piecesOf: (game, entry) => {
      if (usePortable()) {
        if (!pieces.has(game)) {
          const all = activeForge.listIssues({ state: 'all', labels: [game] });
          const commentsFor = issue => (issue.state === 'open' && !(issue.assignees ?? []).length ? activeForge.listComments(issue.id ?? issue.number) : []);
          pieces.set(game, portablePiecesOf(all, game, commentsFor));
        }
        return pieces.get(game);
      }
      const home = gameIssueOf(game, entry);
      if (usePortable()) return pieces.has(game) ? pieces.get(game) : (() => {
        const all = activeForge.listIssues({ state: 'all', labels: [game] });
        const commentsFor = issue => (issue.state === 'open' && !(issue.assignees ?? []).length ? activeForge.listComments(issue.id ?? issue.number) : []);
        pieces.set(game, portablePiecesOf(all, game, commentsFor));
        return pieces.get(game);
      })();
      if (!home) return [];
      if (!pieces.has(home.number)) {
        const under = issue => {
          const found = [];
          for (let page = 1; ; page++) {
            const batch = api(`repos/${repository}/issues/${issue.number}/sub_issues?per_page=100&page=${page}`) ?? [];
            found.push(...batch.filter(i => i.repository_url?.toLowerCase() === home.repository_url?.toLowerCase()));
            if (batch.length < 100) return found;
          }
        };
        pieces.set(home.number, piecesUnderNow(home, under));
      }
      return pieces.get(home.number);
    },
    /** The issue under a game's issue that holds its tasks in `language`, such as 'c', or null while it has none. */
    languageIssueOf: (game, entry, language) => {
      if (usePortable()) return null;
      const home = gameIssueOf(game, entry);
      if (usePortable() || !home) return null;
      for (let page = 1; ; page++) {
        const batch = api(`repos/${repository}/issues/${home.number}/sub_issues?per_page=100&page=${page}`) ?? [];
        const found = batch.find(i => languageOfIssue(i) === language);
        if (found) return found;
        if (batch.length < 100) return null;
      }
    },
    /**
     * The tasks in review, Map(task → pull request), from the repository's open pull requests that aren't drafts
     * (src/lib/pieces.mjs): a piece that needs one can start on top of its pull request. Read once.
     */
    reviewing: () => {
      if (!reviewing) {
        let pulls;
        if (activeForge) {
          pulls = activeForge.listProposals({ state: 'open' });
        } else {
          pulls = [];
          for (let page = 1; ; page++) {
            const batch = api(`repos/${repository}/pulls?state=open&per_page=100&page=${page}`) ?? [];
            pulls.push(...batch);
            if (batch.length < 100) break;
          }
        }
        reviewing = inReview(pulls, activeForge ? activeForge.repo : repository);
      }
      return reviewing;
    },
    /** The game's name in its New Dreamport issue, such as Sonic Battle, or null. */
    nameOf: game => field(loadIssues().leads.get(game)?.body, 'Game')?.replace(/\s+Dreamport$/i, '') ?? null,
  };
}

/** A game's lead: whoever its game's issue is assigned to, or its entry's lead. null while nobody leads it. */
export function leadOf(game, claims, entry) {
  const issue = claims?.gameIssueOf(game, entry);
  if (issue) return issue.assignees[0]?.login ?? null;
  return entry?.lead ?? null;
}

/**
 * Where the lead's team build of a game is: { repository, branch, url }, or null while there's none. It's looked
 * for in the lead's forks of the repository, or in the one named.
 */
export function teamBuildOf(lead, game, named) {
  const branch = teamBranch(game);
  const owner = UPSTREAM.split('/')[0].toLowerCase();
  if (!named && lead.toLowerCase() === owner) {
    if (api(`repos/${UPSTREAM}/branches/${encodeURIComponent(branch)}`)) return { repository: UPSTREAM, branch, url: `https://github.com/${UPSTREAM}/tree/${branch}` };
  }
  for (const repository of named ? [named] : forksOf(lead, !named && lead.toLowerCase() === owner)) {
    if (api(`repos/${repository}/branches/${encodeURIComponent(branch)}`)) return { repository, branch, url: `https://github.com/${repository}/tree/${branch}` };
  }
  return null;
}

/**
 * The numbers of the tasks a team build has gathered: those its merged pull requests name, as `team send` writes them
 * (tools/team.mjs). Pieces waiting on one of them can start from the team build.
 */
export function gatheredIn(build) {
  const found = new Set();
  for (let page = 1; ; page++) {
    const batch = api(`repos/${build.repository}/pulls?state=closed&base=${encodeURIComponent(build.branch)}&per_page=100&page=${page}`) ?? [];
    for (const pull of batch) {
      const task = pull.merged_at && /^\*\*Task:\*\* \S+#(\d+)\s*$/m.exec(pull.body ?? '');
      if (task) found.add(Number(task[1]));
    }
    if (batch.length < 100) return found;
  }
}

// the repositories of the network an account can hold a team build in: its forks, and the repository itself if it's theirs
function forksOf(owner, skipUpstream = false) {
  const found = !skipUpstream && UPSTREAM.split('/')[0].toLowerCase() === owner.toLowerCase() ? [UPSTREAM] : [];
  for (let page = 1; ; page++) {
    const batch = api(`repos/${UPSTREAM}/forks?per_page=100&page=${page}`) ?? [];
    found.push(...batch.filter(f => f.owner.login.toLowerCase() === owner.toLowerCase()).map(f => f.full_name));
    if (batch.length < 100) return found;
  }
}
