// Deterministic, bot-optional /claim resolution shared across GitHub, Codeberg (Forgejo), and Radicle P2P.
// When a forge's bot is unavailable (or on a host/P2P network with no bots at all), every client computes the
// exact same task holder from the issue's comments and timestamps with zero servers or paid hosting.

const DAY_MS = 24 * 60 * 60 * 1000;

/** Days a normal task claim stays active without an open PR/patch (docs/TEAMS.md). */
export const CLAIM_DAYS = 14;
/** Days a foundation task claim stays active without an open PR/patch (#289). */
export const FOUNDATION_CLAIM_DAYS = 7;

/**
 * Extracts a standalone claim command from a comment body: 'claim', 'release', or null.
 * Recognizes `/claim`, `/unclaim`, and `/release` on their own line (case-insensitive).
 */
export function parseClaimCommand(body) {
  for (const raw of String(body ?? '').split(/\r?\n/)) {
    const line = raw.trim().toLowerCase();
    if (line === '/claim') return 'claim';
    if (line === '/unclaim' || line === '/release') return 'release';
  }
  return null;
}

const loginOf = person => {
  if (!person) return null;
  if (typeof person === 'string') return person.trim() || null;
  return String(person.login ?? person.username ?? person.id ?? '').trim() || null;
};

const timeOf = value => {
  if (typeof value === 'number' && Number.isFinite(value)) return value;
  const parsed = Date.parse(String(value ?? ''));
  return Number.isFinite(parsed) ? parsed : 0;
};

/**
 * Computes who currently holds an open task issue from its native assignees and comment stream.
 *
 * Options:
 *   now            current epoch ms (default Date.now())
 *   isFoundation   true for foundation tasks (7-day expiry instead of 14-day)
 *   maintainers    array/Set of logins allowed to release anyone's claim
 *   hasOpenWork    true when the current holder already has an open PR/patch for this issue (pauses expiry)
 *
 * Returns { holder, source, since, expiresAt, expired }:
 *   holder:    login string or null when free
 *   source:    'comment' | 'assignee' | null
 *   since:     epoch ms when claimed (or null)
 *   expiresAt: epoch ms when claim expires (or null)
 *   expired:   true if a previous claim expired
 */
export function resolveClaim(issue, comments = [], { now = Date.now(), isFoundation = false, maintainers = [], hasOpenWork = false } = {}) {
  if (!issue || issue.state === 'closed') return { holder: null, source: null, since: null, expiresAt: null, expired: false };
  const ttl = (isFoundation ? FOUNDATION_CLAIM_DAYS : CLAIM_DAYS) * DAY_MS;
  const admins = new Set([...maintainers].map(name => String(name).toLowerCase()));

  const ordered = [...(comments ?? [])]
    .map(c => ({
      author: loginOf(c.user ?? c.author),
      command: parseClaimCommand(c.body),
      at: timeOf(c.created_at ?? c.createdAt ?? c.timestamp),
    }))
    .filter(c => c.author && c.command)
    .sort((a, b) => a.at - b.at);

  let holder = null, since = null, expired = false;
  for (const event of ordered) {
    // Expire a stale holder before evaluating a later command
    if (holder && since !== null && event.at >= since + ttl) {
      holder = null;
      since = null;
      expired = true;
    }
    if (event.command === 'claim') {
      if (!holder) {
        holder = event.author;
        since = event.at;
        expired = false;
      } else if (holder.toLowerCase() === event.author.toLowerCase()) {
        // Re-claiming refreshes the holder's timestamp
        since = event.at;
      }
    } else if (event.command === 'release' && holder) {
      const same = holder.toLowerCase() === event.author.toLowerCase();
      if (same || admins.has(event.author.toLowerCase())) {
        holder = null;
        since = null;
        expired = false;
      }
    }
  }

  if (holder) {
    const expiresAt = since !== null ? since + ttl : null;
    if (!hasOpenWork && expiresAt !== null && now >= expiresAt) {
      return { holder: null, source: null, since: null, expiresAt: null, expired: true };
    }
    return { holder, source: 'comment', since, expiresAt, expired: false };
  }

  // Fall back to native assignees (set by GitHub's claims bot or a maintainer) when no comment overrode them
  const native = (issue.assignees ?? []).map(loginOf).filter(Boolean);
  if (native.length && !expired) {
    const at = timeOf(issue.updated_at ?? issue.created_at ?? 0) || null;
    return { holder: native[0], source: 'assignee', since: at, expiresAt: at ? at + ttl : null, expired: false };
  }
  return { holder: null, source: null, since: null, expiresAt: null, expired };
}

/**
 * Returns an issue's effective assignees list (`[{ login }]`) combining native assignees and deterministic /claim comments.
 */
export function effectiveAssignees(issue, comments = [], opts = {}) {
  const state = resolveClaim(issue, comments, opts);
  return state.holder ? [{ login: state.holder }] : [];
}
