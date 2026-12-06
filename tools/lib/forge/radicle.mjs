// Tier 3 (Radicle P2P) driver for the unified Forge Adapter (../forge.mjs).
// Uses local `rad` CLI collaborative objects (COBs) — issues and patches stored inside Git and replicated P2P,
// with zero central servers, zero Cloudflare, and zero hosting cost.

import { execFileSync, spawnSync } from 'node:child_process';
import { existsSync } from 'node:fs';
import { homedir } from 'node:os';
import { join } from 'node:path';
import { REPO } from '../paths.mjs';

/** Finds the installed `rad` binary on PATH or in ~/.radicle/bin/rad. */
export function radBinary(env = process.env) {
  if (env.RAD_BIN) return env.RAD_BIN;
  const homeBin = join(homedir(), '.radicle', 'bin', 'rad');
  if (existsSync(homeBin)) return homeBin;
  return 'rad';
}

function defaultExec(args, { cwd = REPO, env = process.env } = {}) {
  try {
    return execFileSync(radBinary(env), args, { cwd, encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe'], maxBuffer: 64 << 20 }).trim();
  } catch (error) {
    if (error.code === 'ENOENT') throw new Error('Radicle (rad) is not installed: install it from https://radicle.xyz/install and run `rad auth`.');
    throw new Error((error.stderr || error.message).trim());
  }
}

/** Slugifies a milestone title into a Radicle label (`milestone:<slug>`) for 1:1 parity without native milestones. */
export const milestoneLabel = title => `milestone:${String(title).toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '')}`;

const extractMilestone = (labels, body) => {
  const fromBody = /^Milestone:\s*(.+)$/im.exec(body ?? '')?.[1].trim();
  if (fromBody) return { number: fromBody, title: fromBody };
  const fromLabel = labels.map(l => l.name).find(n => n.startsWith('milestone:'));
  return fromLabel ? { number: fromLabel, title: fromLabel.slice('milestone:'.length) } : null;
};

/** Parses `rad issue list` tabular or JSON output into normalized issues. */
export function parseRadIssueList(raw, webBase = null) {
  const text = String(raw ?? '').trim();
  if (!text) return [];
  if (text.startsWith('[')) {
    return JSON.parse(text).map(item => normalizeRadIssue(item, webBase));
  }
  const issues = [];
  for (const line of text.split(/\r?\n/)) {
    const clean = line.replace(/\x1b\[[0-9;]*m/g, '').trim();
    // Matches Radicle table lines like: │ ● a1b2c3d  Title here  author  labels  timestamp │
    const match = /[●○✕]\s+([0-9a-f]{7,40})\s+(.+?)(?:\s{2,}|$)/.exec(clean);
    if (!match) continue;
    const closed = clean.includes('✕') || clean.includes('○');
    issues.push({
      id: match[1],
      number: match[1],
      title: match[2].trim(),
      body: '',
      state: closed ? 'closed' : 'open',
      labels: [],
      assignees: [],
      user: null,
      author_association: null,
      milestone: null,
      created_at: null,
      updated_at: null,
      html_url: webBase ? `${webBase}/issues/${match[1]}` : null,
    });
  }
  return issues;
}

export function normalizeRadIssue(item, webBase = null) {
  const id = String(item.id ?? item.oid ?? '');
  const labels = (item.labels ?? []).map(l => ({ name: typeof l === 'string' ? l : l.name, description: null }));
  const assignees = (item.assignees ?? []).map(a => ({ login: typeof a === 'string' ? a : (a.alias ?? a.did ?? a.id) }));
  const body = item.body ?? item.description ?? (item.discussion?.[0]?.body ?? '');
  const state = typeof item.state === 'string' ? item.state : (item.state?.status ?? 'open');
  return {
    id,
    number: id,
    title: item.title ?? '',
    body,
    state: state === 'closed' ? 'closed' : 'open',
    labels,
    assignees,
    user: item.author ? { login: item.author.alias ?? item.author.did ?? String(item.author), type: 'User' } : null,
    author_association: null,
    milestone: extractMilestone(labels, body),
    created_at: item.timestamp ? new Date(item.timestamp * 1000).toISOString() : (item.created_at ?? null),
    updated_at: item.updated_at ?? null,
    html_url: webBase ? `${webBase}/issues/${id}` : null,
  };
}

export function normalizeRadPatch(item, webBase = null) {
  const id = String(item.id ?? item.oid ?? '');
  const stateObj = item.state ?? {};
  const status = typeof stateObj === 'string' ? stateObj : (stateObj.status ?? 'open');
  return {
    id,
    number: id,
    title: item.title ?? '',
    body: item.description ?? item.body ?? '',
    state: status === 'merged' || status === 'archived' ? 'closed' : 'open',
    draft: status === 'draft',
    head: item.head ?? null,
    base: 'main',
    user: item.author ? { login: item.author.alias ?? item.author.did ?? String(item.author), type: 'User' } : null,
    merged_at: status === 'merged' ? (item.merged_at ?? new Date().toISOString()) : null,
    html_url: webBase ? `${webBase}/patches/${id}` : null,
  };
}

/** Sanitizes a label for Radicle CLI (no spaces or commas). */
export const sanitizeRadLabel = name => String(name ?? '').trim().replace(/[\s,]+/g, '-').slice(0, 64);

/** Parses `rad patch list` tabular or JSON output into normalized patches. */
export function parseRadPatchList(raw, webBase = null) {
  const text = String(raw ?? '').trim();
  if (!text) return [];
  if (text.startsWith('[')) return JSON.parse(text).map(p => normalizeRadPatch(p, webBase));
  const patches = [];
  for (const line of text.split(/\r?\n/)) {
    const clean = line.replace(/\x1b\[[0-9;]*m/g, '').trim();
    const match = /[●○✔✕]\s+([0-9a-f]{7,40})\s+(.+?)(?:\s{2,}|$)/.exec(clean);
    if (!match) continue;
    const merged = clean.includes('✔');
    const archived = clean.includes('✕') || clean.includes('○');
    patches.push({
      id: match[1],
      number: match[1],
      title: match[2].trim(),
      body: '',
      state: merged || archived ? 'closed' : 'open',
      draft: false,
      head: null,
      base: 'main',
      user: null,
      merged_at: merged ? new Date().toISOString() : null,
      html_url: webBase ? `${webBase}/patches/${match[1]}` : null,
    });
  }
  return patches;
}

function defaultGitExec(args, { cwd = REPO } = {}) {
  const res = spawnSync('git', args, { cwd, encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe'], maxBuffer: 64 << 20 });
  const combined = `${res.stdout ?? ''}\n${res.stderr ?? ''}`.trim();
  if (res.status !== 0) throw new Error(combined || `git ${args[0]} failed with status ${res.status}`);
  return combined;
}

export function createRadicleDriver(tier, { exec = defaultExec, gitExec = defaultGitExec, cwd = REPO } = {}) {
  const rid = tier.rid ?? null;
  const seed = tier.seed || 'iris.radicle.xyz';
  const web = tier.web ? tier.web.replace(/\/$/, '') : (rid ? `https://app.radicle.xyz/nodes/${seed}/${rid}` : null);

  const runRad = args => exec(rid && !args.includes('--repo') && !args.includes('-r') && ['issue', 'patch'].includes(args[0]) ? [...args, '--repo', rid] : args, { cwd });

  return {
    id: tier.id || 'radicle',
    driver: 'radicle',
    rid,
    seed,
    repo: rid || 'radicle',
    webUrl: web,
    gitUrl: rid ? `rad://${rid.replace(/^rad:/, '')}` : null,
    remote: tier.remote || 'rad',
    supportsSubIssues: false,
    hasBot: false,

    signedInAs() {
      const did = runRad(['self', '--did']);
      const alias = (() => { try { return runRad(['self', '--alias']); } catch { return null; } })();
      return alias || did;
    },

    listIssues({ state = 'open', labels = [] } = {}) {
      const args = ['issue', 'list'];
      if (state === 'all') args.push('--all');
      else if (state === 'closed') args.push('--closed');
      else args.push('--open');
      const raw = runRad(args);
      let issues = parseRadIssueList(raw, web);
      if (labels.length) {
        const wanted = labels.map(l => l.toLowerCase());
        issues = issues.filter(i => wanted.every(w => i.labels.some(l => l.name.toLowerCase() === w)));
      }
      return issues;
    },

    getIssue(id) {
      try {
        const raw = runRad(['issue', 'show', String(id)]);
        if (raw.startsWith('{')) return normalizeRadIssue(JSON.parse(raw), web);
        const lines = raw.split(/\r?\n/);
        const title = lines.find(l => /^Title/i.test(l))?.replace(/^Title\s*:?\s*/i, '').trim() ?? '';
        return {
          id: String(id),
          number: String(id),
          title,
          body: raw,
          state: /Status\s*:?\s*closed/i.test(raw) ? 'closed' : 'open',
          labels: [],
          assignees: [],
          user: null,
          milestone: extractMilestone([], raw),
          html_url: web ? `${web}/issues/${id}` : null,
        };
      } catch {
        return null;
      }
    },

    listSubIssues() {
      return [];
    },

    createIssue({ title, body = '', labels = [], milestone = null }) {
      const allLabels = [...labels].map(sanitizeRadLabel).filter(Boolean);
      let fullBody = body;
      if (milestone) {
        const mLabel = milestoneLabel(milestone);
        if (!allLabels.includes(mLabel)) allLabels.push(mLabel);
        if (!/^Milestone:/im.test(fullBody)) fullBody = `Milestone: ${milestone}\n\n${fullBody}`.trim();
      }
      const uniqueLabels = [...new Set(allLabels)];
      const args = ['issue', 'open', '--title', title, '--description', fullBody, '--no-announce'];
      for (const label of uniqueLabels) args.push('--labels', label);
      const out = runRad(args);
      const id = /\bIssue\s+([0-9a-f]{7,40})/i.exec(out)?.[1] ?? /([0-9a-f]{7,40})/i.exec(out)?.[1] ?? out;
      return {
        id,
        number: id,
        title,
        body: fullBody,
        state: 'open',
        labels: uniqueLabels.map(name => ({ name, description: null })),
        assignees: [],
        milestone: milestone ? { number: milestone, title: milestone } : null,
        html_url: web ? `${web}/issues/${id}` : null,
      };
    },

    updateIssue(id, { title, body, state, labels } = {}) {
      if (title !== undefined || body !== undefined) {
        const args = ['issue', 'edit', String(id), '--no-announce'];
        if (title !== undefined) args.push('--title', title);
        if (body !== undefined) args.push('--description', body);
        runRad(args);
      }
      if (state === 'closed') runRad(['issue', 'state', String(id), '--closed', '--no-announce']);
      else if (state === 'open') runRad(['issue', 'state', String(id), '--open', '--no-announce']);
      if (Array.isArray(labels) && labels.length) {
        const clean = [...new Set(labels.map(sanitizeRadLabel).filter(Boolean))];
        if (clean.length) {
          const args = ['issue', 'label', String(id), '--no-announce'];
          for (const label of clean) args.push('--add', label);
          runRad(args);
        }
      }
      return this.getIssue(id);
    },

    listComments(id) {
      const raw = runRad(['issue', 'show', String(id)]);
      if (raw.startsWith('{')) {
        const parsed = JSON.parse(raw);
        return (parsed.discussion ?? []).slice(1).map((c, idx) => ({
          id: String(c.id ?? idx + 1),
          body: c.body ?? '',
          user: { login: c.author?.alias ?? c.author?.did ?? String(c.author ?? '') },
          created_at: c.timestamp ? new Date(c.timestamp * 1000).toISOString() : null,
        }));
      }
      return [];
    },

    addComment(id, body) {
      const out = runRad(['issue', 'comment', String(id), '--message', body, '--no-announce']);
      return { id: String(Date.now()), body, user: { login: this.signedInAs() }, created_at: new Date().toISOString(), raw: out };
    },

    listLabels() {
      return [];
    },

    ensureLabel({ name }) {
      // Radicle labels are created automatically when attached to an issue.
      return { name };
    },

    listMilestones() {
      return [];
    },

    ensureMilestone(title) {
      // Radicle tracks milestones via `milestone:<slug>` labels.
      return { number: title, title, label: milestoneLabel(title) };
    },

    listProposals({ state = 'open' } = {}) {
      const args = ['patch', 'list'];
      if (state === 'all') args.push('--all');
      else if (state === 'closed') args.push('--merged');
      else args.push('--open');
      const raw = runRad(args);
      return parseRadPatchList(raw, web);
    },

    createProposal({ title, body = '', head = 'HEAD' }) {
      const singleLineTitle = String(title ?? '').replace(/[\r\n]+/g, ' ').trim();
      const pushArgs = [
        'push', tier.remote || 'rad', `${head}:refs/patches`,
        '-o', 'no-sync',
        '-o', `patch.message=${singleLineTitle}`,
      ];
      let out;
      try {
        out = gitExec(pushArgs, { cwd });
      } catch (error) {
        // git-remote-rad 1.10.x can exit non-zero during process teardown after creating the patch;
        // if it explicitly reported the opened patch ID, continue cleanly and let target.sync() announce.
        const msg = String(error?.message ?? '');
        if (!/patch\s+[0-9a-f]{7,40}\s+opened/i.test(msg)) throw error;
        out = msg;
      }
      const id = /patch\s+([0-9a-f]{7,40})/i.exec(out)?.[1] ?? /([0-9a-f]{7,40})/i.exec(out)?.[1] ?? 'patch';
      const trimmedBody = String(body ?? '').trim();
      if (trimmedBody && id !== 'patch') {
        try {
          runRad(['patch', 'edit', id, '--message', singleLineTitle, '--message', trimmedBody, '--no-announce']);
        } catch { /* body update best-effort after patch creation */ }
      }
      return { id, number: id, title: singleLineTitle, body: trimmedBody, state: 'open', draft: false, html_url: web ? `${web}/patches/${id}` : null };
    },

    archiveProposal(id) {
      return runRad(['patch', 'archive', String(id), '--no-announce']);
    },

    commentProposal(id, body) {
      return runRad(['patch', 'comment', String(id), '--message', body, '--no-announce']);
    },

    sync() {
      return runRad(['sync', '--announce', '--replicas', '1', '--timeout', '30s']);
    },

    // Radicle needs no external raw image server; maps live inside the repo at docs/STATUS.md.
    rawUrl: () => null,
    issuesSearchUrl: label => (web ? `${web}/issues?label=${encodeURIComponent(label)}` : `docs/STATUS.md`),
    issueUrl: id => (web ? `${web}/issues/${id}` : `rad issue show ${id}`),
  };
}
