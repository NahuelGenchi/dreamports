// A stand-in for GitHub's REST issues API, for tests of a game's and kit's tasks (docs/TEAMS.md): it keeps issues,
// plain labels, and comments in a plain object and answers the REST calls the tools and site make. A call it has no
// answer for throws, so a test never passes on a guess. `GH` is a program named gh for the tools, which keeps the
// same issues in a file. Nothing here reaches GitHub, and no bot or sub-issues workflow is required.

import { existsSync, readFileSync, readdirSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const REPO = fileURLToPath(new URL('../../../', import.meta.url));
export const BOT = 'github-actions[bot]';
/** Retained constants for tests referencing GitHub's legacy sub-issue limits. */
export const MOST_UNDER = 100, MOST_LEVELS = 8;

/** A place to keep issues: `issues` each { number, title, body, … }. */
export const newSite = (issues = [], repository = 'stand-in/dreamports') => ({
  repository, next: Math.max(0, ...issues.map(issue => issue.number)) + 1, log: [], refused: [], comments: 0,
  issues: issues.map(issue => ({ state: 'open', assignees: [], labels: [], comments: [], user: { login: 'someone' }, milestone: null, parent: null, ...issue })),
});

/** The files of the default branch as they are in this folder: a path's text, the names in a folder, or null. */
export function filesHere(path) {
  const at = join(REPO, path);
  if (!existsSync(at)) return null;
  return statSync(at).isDirectory() ? readdirSync(at, { withFileTypes: true }).map(each => ({ name: each.name, type: each.isDirectory() ? 'dir' : 'file' })) : readFileSync(at, 'utf8');
}

/** The same from a list of made-up files, { path: text }. */
export const filesOf = files => path => {
  if (Object.hasOwn(files, path)) return files[path];
  const inside = [...new Set(Object.keys(files).filter(file => file.startsWith(`${path}/`)).map(file => file.slice(path.length + 1).split('/')[0]))];
  return inside.length ? inside.map(name => ({ name, type: Object.keys(files).some(file => file.startsWith(`${path}/${name}/`)) ? 'dir' : 'file' })) : null;
};

/**
 * What answers for a `site` as `repository`'s API: request(method, path, body, who) gives { status, body }, with
 * `path` as it comes after repos/<repository>, its query included, and `who` the account that asks.
 */
export function github(site, { repository = site.repository, files = filesHere } = {}) {
  const root = `https://api.github.com/repos/${repository}`;
  const numbered = number => site.issues.find(issue => issue.number === Number(number));
  const shown = issue => ({
    id: 5000 + issue.number, number: issue.number, url: `${root}/issues/${issue.number}`, repository_url: root,
    html_url: `https://github.test/${repository}/issues/${issue.number}`, title: issue.title, body: issue.body, state: issue.state,
    assignees: issue.assignees, labels: issue.labels, milestone: issue.milestone, user: issue.user,
    comments: (issue.comments ?? []).length,
    created_at: issue.created_at ?? '2026-01-01T00:00:00Z', updated_at: issue.updated_at ?? '2026-01-01T00:00:00Z',
  });
  function request(method, asked, sent, who = 'someone') {
    const { pathname: path, searchParams: query } = new URL(asked, 'https://stand-in.test');
    site.log.push(`${method} ${path}`);
    const page = list => {
      const size = Number(query.get('per_page') ?? 30), at = Number(query.get('page') ?? 1);
      return { status: 200, body: list.slice((at - 1) * size, at * size) };
    };
    const found = /^\/issues\/(\d+)(?:\/(\w+))?$/.exec(path), issue = found && numbered(found[1]), part = found?.[2];
    if (found && !issue) return { status: 404, body: { message: 'Not Found' } };
    if (method === 'GET') {
      if (path === '/issues') {
        const label = query.get('labels'), state = query.get('state') ?? 'open';
        const wantedLabels = label ? label.split(',').map(s => s.trim()).filter(Boolean) : [];
        return page(site.issues.filter(each => (state === 'all' || each.state === state) && wantedLabels.every(name => each.labels.some(l => (l.name ?? l) === name)))
          .sort((a, b) => (query.get('direction') === 'desc' || !query.get('direction') ? b.number - a.number : a.number - b.number)).map(shown));
      }
      if (issue && !part) return { status: 200, body: shown(issue) };
      if (part === 'comments') return page(issue.comments);
      if (part === 'timeline') return page([]);
      if (path === '/pulls' || path === '/forks' || path === '/milestones') return page([]);
      if (path.startsWith('/labels/')) {
        const name = decodeURIComponent(path.slice(8)), kit = /^kit-(.+)$/.exec(name)?.[1];
        return { status: 200, body: { name, description: site.labels?.[name] ?? (kit ? `in kit/${kit}/` : `in games/${name}/`) } };
      }
      if (path.startsWith('/branches/')) return { status: 404, body: { message: 'Not Found' } };
      if (path.startsWith('/contents/')) {
        const file = files(decodeURIComponent(path.slice('/contents/'.length)));
        if (file === null) return { status: 404, body: { message: 'Not Found' } };
        return { status: 200, body: Array.isArray(file) ? file : { content: Buffer.from(file).toString('base64') } };
      }
    }
    if (method === 'POST' && path === '/issues') {
      const made = { ...newSite([{ number: site.next++, title: sent.title, body: sent.body ?? '', user: { login: who, type: who === BOT ? 'Bot' : 'User' } }]).issues[0],
        labels: (sent.labels ?? []).map(name => ({ name })), milestone: sent.milestone ? { number: sent.milestone, title: 'A milestone' } : null };
      site.issues.push(made);
      return { status: 201, body: shown(made) };
    }
    if (method === 'POST' && path === '/milestones') return { status: 201, body: { number: 1, title: sent.title } };
    if (method === 'POST' && path === '/labels') return { status: 201, body: sent };
    if (method === 'PATCH' && issue && !part) {
      if (sent.milestone !== undefined) issue.milestone = { number: sent.milestone, title: 'A milestone' };
      for (const key of ['title', 'body', 'state']) if (sent[key] !== undefined) issue[key] = sent[key];
      return { status: 200, body: shown(issue) };
    }
    if (method === 'POST' && part === 'labels') {
      issue.labels.push(...sent.labels.filter(name => !issue.labels.some(l => l.name === name)).map(name => ({ name })));
      return { status: 200, body: issue.labels };
    }
    if (part === 'assignees' && (method === 'POST' || method === 'DELETE')) {
      const named = sent.assignees.map(login => login.toLowerCase());
      issue.assignees = method === 'POST' ? [...issue.assignees, ...sent.assignees.filter(login => !issue.assignees.some(a => a.login.toLowerCase() === login.toLowerCase())).map(login => ({ login }))]
        : issue.assignees.filter(a => !named.includes(a.login.toLowerCase()));
      return { status: method === 'POST' ? 201 : 200, body: shown(issue) };
    }
    if (method === 'POST' && part === 'comments') {
      const comment = { id: 9000 + ++site.comments, body: sent.body, user: { login: who, type: who === BOT ? 'Bot' : 'User' }, created_at: new Date().toISOString() };
      issue.comments.push(comment);
      return { status: 201, body: comment };
    }
    throw new Error(`The stand-in for GitHub has no answer for ${method} ${path}.`);
  }
  return {
    repository, root, request,
    /** The same as fetch gives it, for the site, who ask as `who`. */
    fetchAs: who => async (url, { method = 'GET', body } = {}) => {
      if (!String(url).startsWith(root)) throw new Error(`The stand-in for GitHub was asked for ${url}, which isn't ${repository}.`);
      const { status, body: answer } = request(method, String(url).slice(root.length), body ? JSON.parse(body) : undefined, who);
      return new Response(JSON.stringify(answer), { status });
    },
  };
}

/**
 * A program named gh, for the tools: `gh api …` as tools/lib/github.mjs calls it, answered from the site kept in the
 * file STAND_IN_GITHUB names, as the account STAND_IN_LOGIN. No bot workflow runs; tasks and claims resolve directly
 * from plain issues, plain labels, and /claim comments.
 */
export const GH = `#!/usr/bin/env node
import { readFileSync, writeFileSync } from 'node:fs';
import { github } from ${JSON.stringify(pathToFileURL(fileURLToPath(import.meta.url)).href)};
const file = process.env.STAND_IN_GITHUB, who = process.env.STAND_IN_LOGIN ?? 'sam', site = JSON.parse(readFileSync(file, 'utf8'));
const args = process.argv.slice(2);
const asked = args.find(arg => /^(repos\\/|user$)/.test(arg)), method = args.includes('-X') ? args[args.indexOf('-X') + 1] : 'GET';
const save = () => writeFileSync(file, JSON.stringify(site));
if (asked === 'user') { process.stdout.write(who + '\\n'); process.exit(0); }
const [, owner, name, ...rest] = asked.split('/');
const repository = owner + '/' + name, path = '/' + rest.join('/');
if (repository !== site.repository) {
  site.log.push(method + ' elsewhere: ' + asked);
  save();
  if (/\\/forks(\\?|$)/.test(asked)) { process.stdout.write('[]'); process.exit(0); }
  process.stderr.write('gh: Not Found (HTTP 404)\\n');
  process.exit(1);
}
const sent = args.includes('--input') ? JSON.parse(readFileSync(0, 'utf8')) : undefined;
const { status, body } = github(site, { repository }).request(method, path, sent, who);
if (status >= 400) { save(); process.stderr.write('gh: ' + body.message + ' (HTTP ' + status + ')\\n'); process.exit(1); }
save();
process.stdout.write(JSON.stringify(body));
`;
