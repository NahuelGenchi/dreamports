// What find and team read of the claims (docs/TEAMS.md), through the GitHub CLI: the repository's open issues, where
// a New Dreamport issue claims a game for its lead; each game's issue, which lists the game's pieces as its sub-issues,
// each one claimed by whoever it's assigned to; the tasks open pull requests have in review; and the lead's team
// build, a branch of their fork that gathers the team's finished pieces.

import { UPSTREAM, api } from './github.mjs';
import { inReview, languageOfIssue, piecesUnderNow } from '../../src/lib/pieces.mjs';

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
 * The repository's open issues as claims: for each game claimed with a New Dreamport issue, the first one, and each
 * game's issue and its pieces. Throws when the GitHub CLI can't read them.
 */
export function readClaims(repository = UPSTREAM) {
  let loaded = null;
  const loadIssues = () => {
    if (loaded) return loaded;
    const issues = [];
    for (let page = 1; ; page++) {
      const batch = api(`repos/${repository}/issues?state=open&per_page=100&page=${page}`);
      if (!batch) throw new Error(`${repository} isn't on GitHub, or its issues are switched off.`);
      issues.push(...batch.filter(i => !i.pull_request));
      if (batch.length < 100) break;
    }
    issues.sort((a, b) => a.number - b.number);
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
      const named = Number.isInteger(number) ? loaded?.issues.find(i => i.number === number) ?? api(`repos/${repository}/issues/${number}`) : null;
      homes.set(game, named && !named.pull_request && isNewDreamport(named) && folderIn(named) === game ? named : loadIssues().leads.get(game) ?? null);
    }
    return homes.get(game);
  };
  return {
    repository,
    /** The New Dreamport issue of each game claimed with one: Map(game → issue). */
    get leads() { return loadIssues().leads; },
    gameIssueOf,
    /**
     * A game's pieces, open and closed: the repository's issues under its game's issue, in its order, then those under
     * each issue there that holds tasks, a version's and under it a stretch of its code's (src/lib/pieces.mjs), or []
     * without one.
     */
    piecesOf: (game, entry) => {
      const home = gameIssueOf(game, entry);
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
      const home = gameIssueOf(game, entry);
      if (!home) return null;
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
        const pulls = [];
        for (let page = 1; ; page++) {
          const batch = api(`repos/${repository}/pulls?state=open&per_page=100&page=${page}`) ?? [];
          pulls.push(...batch);
          if (batch.length < 100) break;
        }
        reviewing = inReview(pulls, repository);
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
