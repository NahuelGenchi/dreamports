// The Dreamports bot's judging job (docs/MODERATION.md), one step of the workflow each:
//   fetch  reads the posts to check, with the workflow's read-only token
//   judge  applies the plain rules, asks OpenCode about what they leave, and writes the verdicts, which hold no text
//          from any post, in a step with no token at all
// and, when posts are left waiting for a model, two steps of a job of their own, on a machine that never ran OpenCode:
//   fetch-waiting  reads those posts again, with the workflow's read-only token
//   ask            asks DeepSeek's API about them, with its key and no GitHub token, and writes the verdicts again
// An event checks its own post. The hourly run checks the posts waiting for a model, and the reviews and comments on
// pull requests' code since its last run, since those events come without write access from forks. A pull request is
// checked with the notes it adds or changes (docs/NOTES.md), since other people's coding agents will read them.
import { appendFileSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { rulesFor } from './notes.mjs';
import { accounts, checkVerdicts, isClaimsCommand, isTrusted, planFor } from './verdicts.mjs';
import { api, fetchItems, graphql, list, notesOf, repository, waitingEntries } from './github.mjs';
import { deepSeekAsker } from './deepseek.mjs';
import { LIMIT, openCodeAsker } from './model.mjs';

const MINUTE = 60000, HOUR = 60 * MINUTE;
const folder = process.env.RUNNER_TEMP ? join(process.env.RUNNER_TEMP, 'moderation') : '';
const posts = folder ? join(folder, 'posts.json') : '';
const sweep = ['schedule', 'workflow_dispatch'].includes(process.env.GITHUB_EVENT_NAME);
const read = file => JSON.parse(readFileSync(file, 'utf8'));

// when the last hourly run that went well started, less ten minutes, and never more than a day ago
async function lastSweep() {
  const now = Date.now();
  let since = now - 2 * HOUR;
  const workflow = /\.github\/workflows\/([^@/]+)@/.exec(process.env.GITHUB_WORKFLOW_REF ?? '')?.[1];
  if (workflow) {
    const runs = (await api(`/actions/workflows/${workflow}/runs?status=success&per_page=30`))?.workflow_runs ?? [];
    const last = runs.find(run => ['schedule', 'workflow_dispatch'].includes(run.event) && String(run.id) !== process.env.GITHUB_RUN_ID);
    if (last) since = Date.parse(last.run_started_at) - 10 * MINUTE;
  }
  return new Date(Math.max(since, now - 24 * HOUR)).toISOString();
}

// the comments on pull requests' code, and the reviews with something written in them, added or edited since then
async function reviewsSince(since) {
  const ids = (await list(`/pulls/comments?sort=updated&direction=desc&since=${since}`, 500)).map(comment => comment.node_id);
  const { search } = await graphql(`query($q: String!) { search(query: $q, type: ISSUE, first: 50) { nodes {
    ... on PullRequest { reviews(last: 50) { nodes { id body updatedAt } } } } } }`,
  { q: `repo:${repository} is:pr updated:>=${since.slice(0, 19)}+00:00` });
  for (const pull of search.nodes) {
    for (const review of pull.reviews?.nodes ?? []) if (review.body?.trim() && Date.parse(review.updatedAt) >= Date.parse(since)) ids.push(review.id);
  }
  return ids;
}

async function readPosts() {
  const ids = [];
  let since = null, pushed = false;
  if (sweep) {
    for (const entry of await waitingEntries()) if (!entry.settled) ids.push(entry.node);
    since = await lastSweep();
    ids.push(...await reviewsSince(since));
  } else {
    const event = read(process.env.GITHUB_EVENT_PATH);
    const subject = event.comment ?? event.review ?? event.pull_request ?? event.issue ?? event.discussion;
    if (subject?.node_id) ids.push(subject.node_id);
    pushed = ['synchronize', 'reopened'].includes(event.action);
  }
  await savePosts([...new Set(ids)].slice(0, 300), { since, pushed });
}

// the posts that the judging job's step left waiting, read again in case they've changed since
async function readWaiting() {
  const results = checkVerdicts(process.env.VERDICTS)?.results ?? [];
  await savePosts([...new Set(results.filter(result => result.key === 'wait').map(result => result.node))]);
}

// these posts, as the next step reads them, with the notes of the pull requests among them
async function savePosts(wanted, { since = null, pushed = false } = {}) {
  const treatAsPublic = accounts(process.env.MODERATION_TREAT_AS_PUBLIC);
  const items = (await fetchItems(wanted)).filter(item => item.repository === repository)
    .map(item => ({ ...item, trusted: isTrusted(item, treatAsPublic), claims: isClaimsCommand(item) }));
  for (const item of items.filter(found => found.kind === 'pull-request')) {
    try {
      item.notes = await notesOf(item.parent.number);
    } catch (error) {
      // it waits, as a post no model answers for does, and the other posts are still checked
      console.log(`The notes of ${item.url} couldn't be read: ${error.message}`);
      item.unread = true;
    }
  }
  const gone = wanted.filter(id => !items.some(item => item.node === id));
  // a push, or a pull request opened again, changes only what it holds, so it's checked again only for its notes
  const checked = pushed ? items.filter(item => item.notes?.length || item.unread) : items;
  mkdirSync(folder, { recursive: true });
  writeFileSync(posts, JSON.stringify({ since, items: checked, gone }));
  console.log(`Read ${checked.length} of ${wanted.length} posts${since ? `, with the comments on code and reviews since ${since}` : ''}.`);
}

// a post's text (split into overlapping <= LIMIT pieces so long posts have no middle blind spot) and its notes,
// each after its file's path, as many at a time as a model reads whole
const OVERLAP = 500, MAX_TEXT_PIECES = 6;
export function piecesOf(item) {
  const raw = String(item.text ?? '');
  const pieces = [];
  if (raw.length <= LIMIT) {
    pieces.push(raw);
  } else {
    const step = LIMIT - OVERLAP;
    for (let at = 0; at < raw.length && pieces.length < MAX_TEXT_PIECES; at += step) {
      pieces.push(raw.slice(at, at + LIMIT));
      if (at + LIMIT >= raw.length) break;
    }
    if (pieces.length === MAX_TEXT_PIECES && raw.length > (MAX_TEXT_PIECES - 1) * step + LIMIT) {
      pieces.push(raw.slice(-LIMIT));
    }
  }
  for (const note of item.notes ?? []) {
    const text = `${note.path}\n${note.text}`;
    if (pieces.at(-1).length + text.length > LIMIT) pieces.push(text);
    else pieces[pieces.length - 1] += `\n\n${text}`;
  }
  return pieces;
}

// What a model says of the whole post, piece by piece: the first answer the post has a plan for, or else the last,
// and nothing when any piece gets no answer. An answer with no plan, such as a clip of the original in a pull request,
// doesn't stop the rest from being read.
async function askAbout(asker, item, hints) {
  let answer = null;
  for (const text of piecesOf(item)) {
    answer = await asker.ask({ ...item, text, hints });
    if (!answer || planFor(answer.key, item, 'model').length) return answer;
  }
  return answer;
}

// The plain rules first, on the post and on its notes, and then the rules for notes. The repository's own people and
// claims commands get the rules alone, without the spam rule, since the bot only flags them. Whatever has nothing the
// rules notice and no notes is allowed, and the rest goes to the model that asker asks. A post no model answers for
// waits, and so does a pull request whose notes couldn't be read. With earlier verdicts, these take the place of its
// waits and it adds to the rest.
async function judgePosts(asker, earlier = null) {
  const data = read(posts);
  for (const item of data.items) {
    const notes = item.notes ?? [];
    if (item.unread) {
      item.verdicts = [{ key: 'wait', by: 'none' }];
      continue;
    }
    if (item.bot && !notes.length) {
      item.verdicts = [{ key: 'skip', by: 'none' }];
      continue;
    }
    const own = item.trusted || item.claims;
    const { verdicts, hints } = rulesFor(item, { spam: !own });
    if (verdicts.length) item.verdicts = verdicts;
    else if (own || (!hints.length && !notes.length)) item.verdicts = [{ key: 'allow', by: 'rules' }];
    else {
      const answer = await askAbout(asker, item, notes.length ? [...hints, 'notes'] : hints);
      item.verdicts = [answer ? { key: answer.key, by: 'model', model: answer.model } : { key: 'wait', by: 'none' }];
    }
  }
  const results = [
    ...(earlier?.results ?? []).filter(result => result.key !== 'wait'),
    ...data.items.flatMap(item => item.verdicts.map(verdict => ({ kind: item.kind, node: item.node, ...verdict })))
  ];
  const failed = results.some(result => result.key === 'wait');
  const verdicts = {
    version: 1, mode: sweep ? 'sweep' : 'event', results, gone: [...new Set([...(earlier?.gone ?? []), ...data.gone])],
    model: {
      answered: results.some(result => result.by === 'model'), failed,
      tried: [...new Set([...(earlier?.model.tried ?? []), ...asker.tried])]
    }
  };
  appendFileSync(process.env.GITHUB_OUTPUT, `verdicts=${JSON.stringify(verdicts)}\nwaiting=${failed}\n`);

  // the job's summary: each post checked, with its verdict and what decided it, and never its text
  const decided = verdict => verdict.key === 'skip' ? 'nothing: a bot wrote it' : verdict.by === 'rules' ? 'the plain rules'
    : verdict.model ? `\`${verdict.model}\`` : 'nothing yet: no model answered';
  const lines = [`## Posts checked${data.since ? ` (the hourly run, since ${data.since})` : ''}`, ''];
  if (!data.items.length) lines.push('None.');
  else {
    lines.push('| Post | By | Verdict | Decided by |', '| :--- | :--- | :--- | :--- |');
    for (const item of data.items) for (const verdict of item.verdicts) lines.push(`| [${KIND_WORDS[item.kind]}](${item.url}) | \`${item.author}\` | ${verdict.key} | ${decided(verdict)} |`);
  }
  if (verdicts.model.tried.length) lines.push('', `Models asked: ${verdicts.model.tried.map(model => `\`${model}\``).join(', ')}.`);
  appendFileSync(process.env.GITHUB_STEP_SUMMARY, `${lines.join('\n')}\n`);
}

const KIND_WORDS = {
  issue: 'Issue', 'pull-request': 'Pull request', discussion: 'Thread', 'issue-comment': 'Comment', 'review-comment': 'Comment on code',
  review: 'Review', 'discussion-comment': 'Comment in Discussions'
};

// DeepSeek's turn, only with its key: without one, this step writes nothing and the acting job goes by the verdicts
// the judging job's step wrote, so the posts keep waiting
async function askDeepSeek() {
  const earlier = checkVerdicts(process.env.VERDICTS);
  if (!process.env.DEEPSEEK_API_KEY || !earlier) {
    console.log('DeepSeek wasn\'t asked, since this job has no key or no verdicts to add to.');
    return;
  }
  await judgePosts(deepSeekAsker(process.env.DEEPSEEK_API_KEY), earlier);
}

const steps = { fetch: readPosts, 'fetch-waiting': readWaiting, judge: () => judgePosts(openCodeAsker(process.env.MODERATION_MODELS)), ask: askDeepSeek };
if (process.argv[1] && import.meta.url.endsWith(process.argv[1].replaceAll('\\', '/'))) {
  if (!steps[process.argv[2]]) throw new Error(`judge.mjs runs one step: ${Object.keys(steps).join(', ')}.`);
  await steps[process.argv[2]]();
}
