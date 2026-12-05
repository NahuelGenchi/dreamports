// Incremental and historical mirroring of GitHub issues, comments, labels, and pull requests to Codeberg (Tier 2)
// and Radicle (Tier 3). Designed to run both in 24/7 GitHub Actions (Codeberg) and locally with TPM2-unlocked
// Radicle signing (Radicle), with marker-based idempotency so re-runs never duplicate issues, comments, or patches.

import { createHash } from 'node:crypto';
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { UPSTREAM, api as ghCliApi } from './github.mjs';
import { LOCAL, REPO } from './paths.mjs';

export const issueMarker = n => `<!-- dreamports-mirror: github-issue=${n} -->`;
export const prMarker = n => `<!-- dreamports-mirror: github-pr=${n} -->`;
export const commentMarker = id => `<!-- dreamports-mirror: github-comment=${id} -->`;

const MARKER_RE = /<!--\s*dreamports-mirror:\s*(github-issue|github-pr|github-comment)=([^\s]+)\s*-->/;

export function extractMirrorId(text, kind) {
  const match = MARKER_RE.exec(String(text ?? ''));
  return match && match[1] === kind ? match[2] : null;
}

export function normalizeText(text) {
  return String(text ?? '')
    .replace(/<!--\s*dreamports-mirror:[^>]+-->/g, '')
    .replace(/^_Mirrored from GitHub #[^\n]+_\s*/m, '')
    .replace(/^_Comment by `[^`]+` on [^\n]+_\s*/m, '')
    .replace(/\r\n/g, '\n')
    .trim();
}

export function bodyHash(title, body, labels = []) {
  return createHash('sha256')
    .update(JSON.stringify({ title: String(title ?? ''), body: String(body ?? ''), labels: [...labels].sort() }))
    .digest('hex')
    .slice(0, 16);
}

const isoDate = ts => {
  const d = ts ? new Date(ts) : null;
  return d && !Number.isNaN(d.getTime()) ? d.toISOString().slice(0, 10) : 'unknown date';
};

/** Portable milestone label slug matching project-tracking.yml and Radicle conventions. */
export function milestoneSlugLabel(title) {
  const text = String(title ?? '').trim();
  if (!text || text.startsWith('<')) return null;
  const mKey = /^M(\d+)(?![\w.])/i.exec(text)?.[1];
  if (mKey) return `milestone:m${mKey}`;
  const slug = text.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-+|-+$/g, '').slice(0, 40);
  return slug ? `milestone:${slug}` : null;
}

/** Formats a GitHub issue or PR body with safe backticked author attribution (no @mentions) and dedup marker. */
export function formatMirroredBody(item, kind = 'issue') {
  const author = item.user?.login ?? 'unknown';
  const date = isoDate(item.created_at);
  const label = kind === 'pr' ? 'PR' : 'issue';
  const marker = kind === 'pr' ? prMarker(item.number) : issueMarker(item.number);
  const rawBody = String(item.body ?? '').trim();
  const header = `_Mirrored from GitHub ${label} #${item.number} (opened by \`${author}\` on ${date})_`;
  return [header, rawBody, marker].filter(Boolean).join('\n\n');
}

/** Formats a GitHub comment with safe backticked author attribution and dedup marker. */
export function formatMirroredComment(comment) {
  const author = comment.user?.login ?? 'unknown';
  const date = isoDate(comment.created_at);
  const rawBody = String(comment.body ?? '').trim();
  const header = `_Comment by \`${author}\` on ${date}_`;
  return [header, rawBody, commentMarker(comment.id)].filter(Boolean).join('\n\n');
}

function labelsOf(item, { includeGhTag = false } = {}) {
  const out = new Set();
  for (const l of item.labels ?? []) {
    const name = typeof l === 'string' ? l : l?.name;
    if (name) out.add(name);
  }
  if (item.milestone?.title) {
    const mLabel = milestoneSlugLabel(item.milestone.title);
    if (mLabel) out.add(mLabel);
  }
  if (includeGhTag && item.number != null) out.add(`gh:${item.number}`);
  return [...out];
}

/**
 * GitHub source reader: uses native fetch() with GITHUB_TOKEN / GH_TOKEN when available (ideal for GitHub Actions),
 * and falls back to the local GitHub CLI (`gh api`) when no token env var is set.
 */
export function createGitHubRestSource({ repo = UPSTREAM, token = process.env.GITHUB_TOKEN || process.env.GH_TOKEN || null, fetchImpl = globalThis.fetch, api = ghCliApi } = {}) {
  const base = `https://api.github.com/repos/${repo}`;
  const headers = () => ({
    Accept: 'application/vnd.github+json',
    'X-GitHub-Api-Version': '2022-11-28',
    'User-Agent': 'dreamports-mirror-sync',
    ...(token ? { Authorization: `Bearer ${token}` } : {}),
  });

  async function fetchJson(url) {
    const res = await fetchImpl(url, { headers: headers(), signal: AbortSignal.timeout(30000) });
    if (res.status === 404) return { data: null, next: null };
    if (!res.ok) throw new Error(`GitHub API HTTP ${res.status} for ${url}: ${(await res.text()).slice(0, 200)}`);
    const next = /<([^>]+)>;\s*rel="next"/.exec(res.headers.get('link') ?? '')?.[1] ?? null;
    return { data: await res.json(), next };
  }

  async function paginate(path) {
    if (token) {
      const out = [];
      let url = `${base}${path}${path.includes('?') ? '&' : '?'}per_page=100`;
      while (url) {
        const { data, next } = await fetchJson(url);
        if (!Array.isArray(data)) break;
        out.push(...data);
        url = next;
      }
      return out;
    }
    const out = [];
    const sep = path.includes('?') ? '&' : '?';
    for (let page = 1; ; page++) {
      const batch = api(`repos/${repo}${path}${sep}per_page=100&page=${page}`);
      if (!Array.isArray(batch)) break;
      out.push(...batch);
      if (batch.length < 100) break;
    }
    return out;
  }

  async function getOne(path) {
    if (token) return (await fetchJson(`${base}${path}`)).data;
    return api(`repos/${repo}${path}`);
  }

  return {
    repo,
    async listIssues({ state = 'all', since = null } = {}) {
      const q = new URLSearchParams({ state, sort: 'updated', direction: 'asc' });
      if (since) q.set('since', since);
      const raw = await paginate(`/issues?${q.toString()}`);
      return raw.filter(item => !item.pull_request);
    },
    async getIssue(number) {
      const item = await getOne(`/issues/${number}`);
      return item && !item.pull_request ? item : null;
    },
    async listPulls({ state = 'open' } = {}) {
      const q = new URLSearchParams({ state, sort: 'updated', direction: 'desc' });
      return paginate(`/pulls?${q.toString()}`);
    },
    async getPull(number) {
      return getOne(`/pulls/${number}`);
    },
    async listComments(number) {
      return paginate(`/issues/${number}/comments`);
    },
    async listLabels() {
      return paginate('/labels');
    },
  };
}

function defaultGitRun(args, cwd = REPO) {
  return spawnSync('git', args, {
    cwd,
    encoding: 'utf8',
    env: { ...process.env, GIT_TERMINAL_PROMPT: '0', GIT_SSH_COMMAND: process.env.GIT_SSH_COMMAND || 'ssh -o BatchMode=yes' },
  });
}

function loadState(file) {
  if (file && existsSync(file)) {
    try {
      const parsed = JSON.parse(readFileSync(file, 'utf8'));
      return {
        version: 1,
        lastSyncAt: parsed.lastSyncAt ?? null,
        issues: parsed.issues ?? {},
        prs: parsed.prs ?? {},
      };
    } catch { /* fall through to empty state */ }
  }
  return { version: 1, lastSyncAt: null, issues: {}, prs: {} };
}

function saveState(file, state) {
  if (!file) return;
  mkdirSync(dirname(file), { recursive: true });
  writeFileSync(file, `${JSON.stringify(state, null, 2)}\n`);
}

function commentAlreadyMirrored(existingComments, ghComment) {
  const id = String(ghComment.id);
  const norm = normalizeText(ghComment.body);
  return existingComments.some(c => extractMirrorId(c.body, 'github-comment') === id || (norm && normalizeText(c.body) === norm));
}

/**
 * Mirrors GitHub issues, comments, labels, and pull requests into Codeberg (Forgejo).
 * Works both on freshly migrated 1:1 Codeberg repos (matching migrated issues by #N) and on
 * newly created issues/PRs (matching by HTML mirror marker). Gracefully skips if Codeberg
 * Issues/PRs are still disabled.
 */
export async function mirrorToCodeberg({
  source,
  target,
  issueNumber = null,
  prNumber = null,
  since = null,
  only = 'all',
  openOnly = false,
  limit = null,
  dryRun = false,
  folder = REPO,
  gitRun = defaultGitRun,
  sourceGitUrl = null,
  targetPushUrl = null,
  log = console.log,
}) {
  const isRateLimit = err => /\bHTTP 429\b|rate limit/i.test(String(err?.message ?? err ?? ''));
  let commentRateLimited = false;
  let writeRateLimited = false;

  const stats = {
    target: 'codeberg',
    dryRun,
    skippedReason: null,
    rateLimited: false,
    issuesCreated: 0,
    issuesUpdated: 0,
    commentsAdded: 0,
    prsCreated: 0,
    prsUpdated: 0,
    prsClosed: 0,
  };

  const info = typeof target.repoInfo === 'function' ? target.repoInfo() : { has_issues: true, has_pull_requests: true };
  if (!info) throw new Error(`Could not read repository metadata for ${target.repo} on Codeberg.`);

  const syncIssues = (only === 'all' || only === 'issues') && !prNumber;
  const syncPrs = (only === 'all' || only === 'prs') && !issueNumber;

  if (syncIssues && info.has_issues === false) {
    stats.skippedReason = 'Codeberg Issues are disabled in repository settings.';
    log(stats.skippedReason);
  } else if (syncIssues) {
    let ghIssues = [];
    if (issueNumber != null) {
      const one = await source.getIssue(issueNumber);
      if (one) ghIssues = [one];
    } else {
      ghIssues = await source.listIssues({ state: openOnly ? 'open' : 'all', since });
    }
    if (limit) ghIssues = ghIssues.slice(0, limit);

    let targetIssuesCache = null;
    const findCodebergIssue = gh => {
      // Fast path: 1:1 migrated issue with identical number
      const byNum = target.getIssue(gh.number);
      if (byNum) {
        const mark = extractMirrorId(byNum.body, 'github-issue');
        if (mark === String(gh.number) || byNum.title.trim() === gh.title.trim()) return byNum;
      }
      if (!targetIssuesCache) targetIssuesCache = target.listIssues({ state: 'all' });
      return targetIssuesCache.find(i => extractMirrorId(i.body, 'github-issue') === String(gh.number)) ?? null;
    };

    for (const gh of ghIssues) {
      if (writeRateLimited) break;
      const wantedLabels = labelsOf(gh);
      const existing = findCodebergIssue(gh);
      const mirroredBody = formatMirroredBody(gh, 'issue');
      const ghComments = (gh.comments ?? 0) > 0 ? await source.listComments(gh.number) : [];

      if (dryRun) {
        if (!existing) stats.issuesCreated++;
        else stats.issuesUpdated++;
        continue;
      }

      let cbIssue = existing;
      try {
        for (const name of wantedLabels) target.ensureLabel({ name });
        if (!cbIssue) {
          cbIssue = target.createIssue({ title: gh.title, body: mirroredBody, labels: wantedLabels });
          stats.issuesCreated++;
          if (gh.state === 'closed') cbIssue = target.updateIssue(cbIssue.number, { state: 'closed' });
          if (targetIssuesCache) targetIssuesCache.push(cbIssue);
        } else {
          const existingLabels = (cbIssue.labels ?? []).map(l => l.name).sort();
          const nextLabels = [...wantedLabels].sort();
          const isMigratedOriginal = !extractMirrorId(cbIssue.body, 'github-issue') && cbIssue.number === gh.number;
          const desiredBody = isMigratedOriginal ? (cbIssue.body ?? '') : mirroredBody;
          const needsPatch = cbIssue.title !== gh.title
            || cbIssue.state !== gh.state
            || (!isMigratedOriginal && cbIssue.body !== desiredBody)
            || JSON.stringify(existingLabels) !== JSON.stringify(nextLabels);
          if (needsPatch) {
            const patch = { title: gh.title, state: gh.state, labels: wantedLabels };
            if (!isMigratedOriginal) patch.body = desiredBody;
            cbIssue = target.updateIssue(cbIssue.number, patch);
            stats.issuesUpdated++;
          }
        }
      } catch (error) {
        if (isRateLimit(error)) {
          writeRateLimited = true;
          stats.rateLimited = true;
          log('Codeberg issue write rate limit reached; remaining issue updates will continue on the next scheduled sync.');
          break;
        }
        throw error;
      }

      if (ghComments.length && !commentRateLimited) {
        const existingComments = target.listComments(cbIssue.number);
        for (const comment of ghComments) {
          if (commentAlreadyMirrored(existingComments, comment)) continue;
          try {
            target.addComment(cbIssue.number, formatMirroredComment(comment));
            stats.commentsAdded++;
          } catch (error) {
            if (isRateLimit(error)) {
              commentRateLimited = true;
              stats.rateLimited = true;
              log('Codeberg comment rate limit reached; remaining comments will continue on the next scheduled sync.');
              break;
            }
            throw error;
          }
        }
      }
    }
  }

  if (syncPrs && info.has_pull_requests === false) {
    const reason = 'Codeberg Pull Requests are disabled in repository settings.';
    stats.skippedReason = stats.skippedReason ? `${stats.skippedReason} ${reason}` : reason;
    log(reason);
  } else if (syncPrs) {
    let ghPulls = [];
    if (prNumber != null) {
      const one = await source.getPull(prNumber);
      if (one) ghPulls = [one];
    } else {
      ghPulls = await source.listPulls({ state: 'open' });
    }
    if (limit) ghPulls = ghPulls.slice(0, limit);

    const openCbPulls = target.listProposals({ state: 'open' });
    const gitSrc = sourceGitUrl || `https://github.com/${source.repo}.git`;
    const gitDst = targetPushUrl || target.remote || 'codeberg';

    const findCbPull = n => openCbPulls.find(p => p.head === `mirror/pr-${n}` || extractMirrorId(p.body, 'github-pr') === String(n) || p.number === n) ?? null;

    for (const pr of ghPulls) {
      const branch = `mirror/pr-${pr.number}`;
      const existing = findCbPull(pr.number);
      const mirroredBody = formatMirroredBody(pr, 'pr');

      if (pr.state !== 'open') {
        if (existing && existing.state === 'open') {
          if (!dryRun) {
            target.updateProposal(existing.number, { state: 'closed', title: pr.title, body: mirroredBody });
            if (existing.head === branch && typeof target.deleteBranch === 'function') {
              try { target.deleteBranch(branch); } catch { /* branch may already be deleted */ }
            }
          }
          stats.prsClosed++;
        }
        continue;
      }

      if (dryRun) {
        if (!existing) stats.prsCreated++;
        else stats.prsUpdated++;
        continue;
      }

      const fetched = gitRun(['fetch', '--quiet', gitSrc, `refs/pull/${pr.number}/head`], folder);
      if (fetched.status !== 0) {
        log(`Skipping PR #${pr.number}: could not fetch refs/pull/${pr.number}/head.`);
        continue;
      }
      const pushed = gitRun(['push', '--force', gitDst, `FETCH_HEAD:refs/heads/${branch}`], folder);
      if (pushed.status !== 0) {
        log(`Skipping PR #${pr.number}: could not push ${branch} to Codeberg.`);
        continue;
      }

      let cbPr = existing;
      try {
        if (!cbPr) {
          cbPr = target.createProposal({ title: pr.title, body: mirroredBody, base: pr.base?.ref || 'main', head: branch });
          stats.prsCreated++;
        } else if (cbPr.title !== pr.title || cbPr.body !== mirroredBody) {
          cbPr = target.updateProposal(cbPr.number, { title: pr.title, body: mirroredBody });
          stats.prsUpdated++;
        }
      } catch (error) {
        if (isRateLimit(error)) {
          stats.rateLimited = true;
          log('Codeberg PR write rate limit reached; remaining PR updates will continue on the next scheduled sync.');
          break;
        }
        throw error;
      }

      const ghComments = (pr.comments ?? 0) > 0 ? await source.listComments(pr.number) : [];
      if (ghComments.length && !commentRateLimited) {
        const existingComments = target.listComments(cbPr.number);
        for (const comment of ghComments) {
          if (commentAlreadyMirrored(existingComments, comment)) continue;
          try {
            target.addComment(cbPr.number, formatMirroredComment(comment));
            stats.commentsAdded++;
          } catch (error) {
            if (isRateLimit(error)) {
              commentRateLimited = true;
              stats.rateLimited = true;
              log('Codeberg comment rate limit reached; remaining comments will continue on the next scheduled sync.');
              break;
            }
            throw error;
          }
        }
      }
    }

    // Close any stale open mirror/pr-* PRs on Codeberg that are no longer open on GitHub
    if (prNumber == null) {
      const openGhNumbers = new Set(ghPulls.filter(p => p.state === 'open').map(p => p.number));
      for (const cbPr of openCbPulls) {
        const ghNum = Number(/^mirror\/pr-(\d+)$/.exec(cbPr.head ?? '')?.[1] ?? extractMirrorId(cbPr.body, 'github-pr') ?? 0);
        if (!ghNum || openGhNumbers.has(ghNum)) continue;
        if (!dryRun) {
          target.updateProposal(cbPr.number, { state: 'closed' });
          if (cbPr.head === `mirror/pr-${ghNum}` && typeof target.deleteBranch === 'function') {
            try { target.deleteBranch(cbPr.head); } catch { /* ignore */ }
          }
        }
        stats.prsClosed++;
      }
    }
  }

  return stats;
}

/**
 * Mirrors GitHub historical and active issues (plus live open PRs as Radicle patches) into local Radicle storage,
 * using `--no-announce` batching and a single `rad sync --announce` at the end.
 */
export async function mirrorToRadicle({
  source,
  target,
  stateFile = join(LOCAL, 'mirror-state-radicle.json'),
  issueNumber = null,
  prNumber = null,
  since = null,
  all = false,
  only = 'all',
  openOnly = false,
  limit = null,
  dryRun = false,
  announce = true,
  folder = REPO,
  gitRun = defaultGitRun,
  sourceGitUrl = null,
  log = console.log,
}) {
  const state = loadState(stateFile);
  const effectiveSince = all || issueNumber != null ? null : (since ?? state.lastSyncAt);
  const runStartedAt = new Date().toISOString();
  const stats = {
    target: 'radicle',
    dryRun,
    issuesCreated: 0,
    issuesUpdated: 0,
    commentsAdded: 0,
    prsCreated: 0,
    prsUpdated: 0,
    prsArchived: 0,
    announced: false,
  };

  let dirty = false;
  const syncIssues = (only === 'all' || only === 'issues') && !prNumber;
  const syncPrs = (only === 'all' || only === 'prs') && !issueNumber;

  try {
    if (syncIssues) {
      let ghIssues = [];
      if (issueNumber != null) {
        const one = await source.getIssue(issueNumber);
        if (one) ghIssues = [one];
      } else {
        ghIssues = await source.listIssues({ state: openOnly ? 'open' : 'all', since: effectiveSince });
      }
      // Process oldest issues first during historical backfill so Radicle order matches chronology
      ghIssues.sort((a, b) => a.number - b.number);
      if (limit) ghIssues = ghIssues.slice(0, limit);

      let processed = 0;
      for (const gh of ghIssues) {
        const key = String(gh.number);
        const labels = labelsOf(gh, { includeGhTag: true });
        const mirroredBody = formatMirroredBody(gh, 'issue');
        const digest = bodyHash(gh.title, mirroredBody, labels);
        const tracked = state.issues[key] ?? null;

        const ghComments = (gh.comments ?? 0) > 0 ? await source.listComments(gh.number) : [];
        const seenCommentIds = new Set((tracked?.commentIds ?? []).map(String));
        const newComments = ghComments.filter(c => !seenCommentIds.has(String(c.id)));

        if (dryRun) {
          if (!tracked) stats.issuesCreated++;
          else if (tracked.hash !== digest || tracked.state !== gh.state || newComments.length) stats.issuesUpdated++;
          continue;
        }

        let radId = tracked?.radId ?? null;
        if (!radId) {
          const opened = target.createIssue({ title: gh.title, body: mirroredBody, labels });
          radId = opened.id;
          stats.issuesCreated++;
          dirty = true;
          // Record immediately so an interruption during close/comment never duplicates this issue on retry.
          state.issues[key] = { radId, state: 'open', hash: digest, labels, commentIds: [...seenCommentIds] };
          if (gh.state === 'closed') {
            target.updateIssue(radId, { state: 'closed' });
            state.issues[key].state = 'closed';
          }
        } else {
          const patch = {};
          if (tracked.hash !== digest) {
            patch.title = gh.title;
            patch.body = mirroredBody;
            const prevLabels = new Set(tracked.labels ?? []);
            const addedLabels = labels.filter(l => !prevLabels.has(l));
            if (addedLabels.length) patch.labels = addedLabels;
          }
          if (tracked.state !== gh.state) patch.state = gh.state;
          if (Object.keys(patch).length) {
            target.updateIssue(radId, patch);
            stats.issuesUpdated++;
            dirty = true;
          }
        }

        for (const comment of newComments) {
          target.addComment(radId, formatMirroredComment(comment));
          seenCommentIds.add(String(comment.id));
          stats.commentsAdded++;
          dirty = true;
          state.issues[key] = { radId, state: gh.state, hash: digest, labels, commentIds: [...seenCommentIds] };
        }

        state.issues[key] = {
          radId,
          state: gh.state,
          hash: digest,
          labels,
          commentIds: [...seenCommentIds],
        };

        processed++;
        if (processed % 25 === 0) {
          saveState(stateFile, state);
          log(`Radicle mirror progress: ${processed}/${ghIssues.length} issues processed...`);
        }
      }
    }

    if (syncPrs) {
      let ghPulls = [];
      if (prNumber != null) {
        const one = await source.getPull(prNumber);
        if (one) ghPulls = [one];
      } else {
        ghPulls = await source.listPulls({ state: 'open' });
      }
      if (limit) ghPulls = ghPulls.slice(0, limit);

      const gitSrc = sourceGitUrl || `https://github.com/${source.repo}.git`;
      const radRemote = target.remote || 'rad';

      for (const pr of ghPulls) {
        const key = String(pr.number);
        const tracked = state.prs[key] ?? null;

        if (pr.state !== 'open') {
          if (tracked && tracked.state === 'open') {
            if (!dryRun && typeof target.archiveProposal === 'function') {
              target.archiveProposal(tracked.radId);
              tracked.state = 'closed';
              dirty = true;
            }
            stats.prsArchived++;
          }
          continue;
        }

        const headSha = pr.head?.sha ?? null;
        const mirroredBody = formatMirroredBody(pr, 'pr');
        const ghComments = (pr.comments ?? 0) > 0 ? await source.listComments(pr.number) : [];
        const seenCommentIds = new Set((tracked?.commentIds ?? []).map(String));
        const newComments = ghComments.filter(c => !seenCommentIds.has(String(c.id)));

        if (dryRun) {
          if (!tracked) stats.prsCreated++;
          else if (tracked.headSha !== headSha || newComments.length) stats.prsUpdated++;
          continue;
        }

        let radId = tracked?.radId ?? null;
        if (!radId || tracked.headSha !== headSha) {
          const fetched = gitRun(['fetch', '--quiet', gitSrc, `refs/pull/${pr.number}/head`], folder);
          if (fetched.status !== 0) {
            log(`Skipping PR #${pr.number}: could not fetch refs/pull/${pr.number}/head.`);
            continue;
          }
          if (!radId) {
            const created = target.createProposal({ title: pr.title, body: mirroredBody, head: 'FETCH_HEAD' });
            radId = created.id;
            stats.prsCreated++;
            dirty = true;
            state.prs[key] = { radId, headSha, state: 'open', commentIds: [...seenCommentIds] };
          } else {
            const updated = gitRun(['push', radRemote, `FETCH_HEAD:refs/heads/patches/${radId}`], folder);
            if (updated.status === 0) {
              stats.prsUpdated++;
              dirty = true;
            }
          }
        }

        if (radId && newComments.length && typeof target.commentProposal === 'function') {
          for (const comment of newComments) {
            try {
              target.commentProposal(radId, formatMirroredComment(comment));
              seenCommentIds.add(String(comment.id));
              stats.commentsAdded++;
              dirty = true;
            } catch { /* revision comment best-effort */ }
          }
        }

        if (radId) {
          state.prs[key] = {
            radId,
            headSha,
            state: 'open',
            commentIds: [...seenCommentIds],
          };
        }
      }

      // Archive any previously mirrored open PRs that are no longer open on GitHub
      if (prNumber == null) {
        const openGhKeys = new Set(ghPulls.filter(p => p.state === 'open').map(p => String(p.number)));
        for (const [key, tracked] of Object.entries(state.prs)) {
          if (tracked.state !== 'open' || openGhKeys.has(key)) continue;
          if (!dryRun && typeof target.archiveProposal === 'function') {
            try { target.archiveProposal(tracked.radId); } catch { /* already archived */ }
            tracked.state = 'closed';
            dirty = true;
          }
          stats.prsArchived++;
        }
      }
    }

    if (!dryRun) {
      if (!limit && issueNumber == null && prNumber == null && only === 'all') {
        state.lastSyncAt = runStartedAt;
      }
      saveState(stateFile, state);
      if (dirty && announce && typeof target.sync === 'function') {
        target.sync();
        stats.announced = true;
      }
    }
  } finally {
    if (!dryRun && dirty) saveState(stateFile, state);
  }

  return stats;
}
