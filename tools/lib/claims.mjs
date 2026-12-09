// What find and team read of the claims (docs/TEAMS.md): the repository's issues, where a New Dreamport issue claims
// a game for its lead; each game's tasks, discovered portably by game label and "### Game folder" with deterministic
// /claim comment resolution (no GitHub Sub-issues or bot required); the tasks open pull requests have in review; and
// the lead's team build, a branch of their fork that gathers the team's finished pieces.

import { UPSTREAM, api } from './github.mjs';
import { createForge, loadForgeConfig, resolveLiveForge } from './forge.mjs';
import { effectiveAssignees, resolveClaim } from '../../src/lib/claims-state.mjs';
import { holdsTasks, inReview } from '../../src/lib/pieces.mjs';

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
 * and enriches assignees deterministically from comments when no native assignee is set.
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

function mergeIssues(lists) {
  const seen = new Map();
  for (const list of lists) {
    for (const issue of list) {
      if (!issue || issue.pull_request) continue;
      const key = String(issue.id ?? issue.number);
      if (!seen.has(key)) seen.set(key, issue);
    }
  }
  return [...seen.values()];
}

/**
 * The repository's open issues as claims: for each game claimed with a New Dreamport issue, the first one, and each
 * game's issue and its pieces. Works identically across GitHub, Codeberg (Forgejo), and Radicle P2P without
 * GitHub Sub-issues or bots.
 */
export function readClaims(repository = UPSTREAM, { forge = null, live = true, resolveForge = resolveLiveForge } = {}) {
  let activeForge = forge ?? (process.env.DREAMPORTS_FORGE || loadForgeConfig().active !== 'github' ? createForge() : null);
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
  const paginateGithub = path => {
    const out = [];
    const sep = path.includes('?') ? '&' : '?';
    for (let page = 1; ; page++) {
      const batch = api(`${path}${sep}per_page=100&page=${page}`);
      if (!batch) return null;
      out.push(...batch);
      if (batch.length < 100) return out;
    }
  };
  const loadIssues = () => {
    if (loaded) return loaded;
    let issues;
    if (activeForge) {
      issues = activeForge.listIssues({ state: 'open' });
    } else {
      try {
        const raw = paginateGithub(`repos/${repository}/issues?state=open`);
        if (!raw) throw new Error(`${repository} isn't on GitHub, or its issues are switched off.`);
        issues = raw.filter(i => !i.pull_request);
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
  const homes = new Map(), pieces = new Map(), commentsCache = new Map();
  let reviewing = null, drafts = null, pulls = null;
  // the repository's open pull requests, drafts too, read once
  const openPulls = () => {
    pulls ??= activeForge ? activeForge.listProposals({ state: 'open' }) : (paginateGithub(`repos/${repository}/pulls?state=open`) ?? []);
    return pulls;
  };
  const commentsOf = issue => {
    if (!issue || issue.comments === 0) return [];
    const key = String(issue.id ?? issue.number);
    if (!commentsCache.has(key)) {
      const list = activeForge
        ? activeForge.listComments(issue.id ?? issue.number)
        : (paginateGithub(`repos/${repository}/issues/${issue.number}/comments`) ?? []);
      commentsCache.set(key, list);
    }
    return commentsCache.get(key);
  };
  /**
   * A game's issue: the New Dreamport issue its entry names, or else the first open one that claims it,
   * which is also what a copy of the repository finds, where the entry's number is another issue. null while it has none.
   */
  const gameIssueOf = (game, entry) => {
    if (!homes.has(game)) {
      const number = entry?.issue;
      let named = null;
      if (Number.isInteger(number) && (!activeForge || activeForge.driver !== 'radicle')) {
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
    commentsOf,
    /**
     * A game's pieces, open and closed: discovered portably on GitHub, Codeberg, and Radicle by game label +
     * `### Game folder`, with deterministic `/claim` comment resolution and zero GitHub Sub-issues calls.
     */
    piecesOf: (game) => {
      if (!pieces.has(game)) {
        let tagged = [];
        let open = [];
        if (activeForge) {
          tagged = activeForge.listIssues({ state: 'all', labels: [game] });
          open = loadIssues().issues;
        } else {
          try {
            tagged = (paginateGithub(`repos/${repository}/issues?state=all&labels=${encodeURIComponent(game)}`) ?? []).filter(i => !i.pull_request);
            open = loadIssues().issues;
          } catch (error) {
            fallbackOnGithubError(error);
            tagged = activeForge.listIssues({ state: 'all', labels: [game] });
            open = loadIssues().issues;
          }
        }
        const combined = mergeIssues([tagged, open]);
        const commentsFor = issue => (issue.state === 'open' && !(issue.assignees ?? []).length ? commentsOf(issue) : []);
        pieces.set(game, portablePiecesOf(combined, game, commentsFor));
      }
      return pieces.get(game);
    },
    /** Legacy helper retained for API compatibility; sub-issue language holders are retired. */
    languageIssueOf: () => null,
    /**
     * The tasks in review, Map(task → pull request), from the repository's open pull requests that aren't drafts
     * (src/lib/pieces.mjs): a piece that needs one can start on top of its pull request. Read once.
     */
    reviewing: () => {
      reviewing ??= inReview(openPulls(), activeForge ? activeForge.repo : repository);
      return reviewing;
    },
    /**
     * The tasks with a draft pull request, Map(task → pull request): not in review, as a draft is still being made,
     * but it says where a task's work is (#2440). From the same open pull requests, read once.
     */
    drafts: () => {
      drafts ??= inReview(openPulls().filter(pull => pull.draft).map(pull => ({ ...pull, draft: false })), activeForge ? activeForge.repo : repository);
      return drafts;
    },
    /** The game's name in its New Dreamport issue, such as Sonic Battle, or null. */
    nameOf: game => field(loadIssues().leads.get(game)?.body, 'Game')?.replace(/\s+Dreamport$/i, '') ?? null,
  };
}

/** A game's lead: resolved deterministically from its New Dreamport issue (assignee, author, or /claim comments), or its entry's lead. null while nobody leads it. */
export function leadOf(game, claims, entry) {
  const issue = claims?.gameIssueOf(game, entry);
  if (issue) {
    const comments = claims?.commentsOf ? claims.commentsOf(issue) : [];
    return resolveClaim(issue, comments, { authorClaims: true }).holder;
  }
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
