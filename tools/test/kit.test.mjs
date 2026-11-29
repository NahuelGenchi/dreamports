// What `npm run dp -- kit` says and opens (#2125): a console's kit as tasks anyone can take, read and opened on a
// stand-in for GitHub (stand-in/github.mjs), where the claims workflow's own script answers. npm run check runs them.
// Nothing here reaches GitHub, and the consoles that aren't real are made up.

import { test, after } from 'node:test';
import { strict as assert } from 'node:assert';
import { mkdtempSync, mkdirSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { run, standOf, whichConsole } from '../kit.mjs';
import { field } from '../lib/claims.mjs';
import { claim } from '../lib/claim-answer.mjs';
import { BOT, github, newSite, runClaims } from './stand-in/github.mjs';
import { consoleOf, freeKitTasks, holdsKitTasks, kitName, kitOf, kitTaskText, kitsIn } from '../../src/lib/kits.mjs';

const work = mkdtempSync(join(tmpdir(), 'kit-'));
after(() => rmSync(work, { recursive: true, force: true }));

// the tool on a site, as `who`: what it printed, with the tool's GitHub the stand-in's
async function kit(site, args, who = 'sam', folder = work) {
  const { request } = github(site);
  const api = (path, { method = 'GET', body } = {}) => {
    const { status, body: answer } = request(method, path.slice(`repos/${site.repository}`.length), body, who);
    return status === 404 ? null : answer;
  };
  const said = [];
  const code = await run([...args, '--repo', site.repository], { api, folder, log: line => said.push(line) });
  return { code, said: said.join('\n') };
}
const titled = (site, title) => site.issues.find(issue => issue.title === title);
const labelsOf = issue => issue.labels.map(label => label.name).sort();

test('a kit\'s name, and the kit an issue is for: its form\'s folder, or a label that says it\'s a kit\'s', () => {
  assert.equal(kitName('Mega Drive'), 'The Mega Drive\'s kit');
  assert.equal(kitName('the Nintendo DS'), 'The Nintendo DS\' kit');
  const text = kitTaskText({ kit: 'md', console: 'Mega Drive', what: 'Its sprites.', done: 'A program matches.', game: 'One' });
  assert.equal(field(text, 'Kit folder'), 'md');
  assert.equal(field(text, 'Console'), 'Mega Drive');
  assert.equal(field(text, 'What it is'), 'Its sprites.\n\nOne needs it.');
  assert.equal(field(text, 'Game folder'), null, 'a kit task is never taken for a game\'s');
  assert.equal(kitOf({ body: text }), 'md');
  assert.equal(kitOf({ body: text.replace('md', 'Mega Drive') }), null, 'a folder is lowercase letters, numbers and dashes');
  assert.equal(kitOf({ body: 'An older issue.', labels: [{ name: 'kit' }, { name: 'kit-psp', description: 'The PlayStation Portable\'s kit, in kit/psp/' }] }), 'psp');
  assert.equal(consoleOf({ labels: [{ name: 'kit-psp', description: 'The PlayStation Portable\'s kit, in kit/psp/' }] }), 'PlayStation Portable');
  assert.equal(kitOf({ labels: [{ name: 'kit-one', description: 'Kit One Dreamport, in games/kit-one/' }] }), null, 'a game whose folder starts with kit- isn\'t a kit');
  assert.equal(kitOf({ labels: [{ name: 'kit' }, { name: 'bug' }] }), null);
});

test('the console a few words name, where a whole name wins over one it\'s part of', () => {
  assert.deepEqual(whichConsole(['md'], new Map()), { id: 'md', name: 'Mega Drive', known: true });
  assert.deepEqual(whichConsole(['Mega', 'Drive'], new Map()), { id: 'md', name: 'Mega Drive', known: true });
  assert.deepEqual(whichConsole(['game', 'boy'], new Map()), { id: 'gb', name: 'Game Boy', known: true });
  assert.ok(whichConsole(['playstation'], new Map()).id === 'ps1');
  assert.ok(whichConsole(['nintendo'], new Map()).several.length > 1);
  assert.equal(whichConsole(['dreamcast'], new Map()), null);
  assert.equal(whichConsole(['made-up'], new Map()), null, 'the tests\' own console has no kit to make');
  // one the tools don't know: named with its kit's new folder, or found by a kit that has tasks already
  assert.deepEqual(whichConsole(['saturn'], new Map(), 'the Sega Saturn'), { id: 'saturn', name: 'Sega Saturn', known: false });
  assert.throws(() => whichConsole(['Sega Saturn'], new Map(), 'Sega Saturn'), /can't be a kit's folder/);
  assert.throws(() => whichConsole(['megadrive'], new Map(), 'Mega Drive'), /know Mega Drive already, as md/);
  const kits = kitsIn([{ number: 3, state: 'open', title: 'Kit task: It starts', body: kitTaskText({ kit: 'saturn', console: 'Sega Saturn', what: 'It starts.', done: 'It does.' }) }]);
  assert.deepEqual(whichConsole(['sega'], kits), { id: 'saturn', name: 'Sega Saturn', known: false });
});

test('what a console has in a folder: the tools\' knowledge of it, its emulator, and its kit in C', () => {
  mkdirSync(join(work, 'kit', 'nes', 'c'), { recursive: true });
  assert.deepEqual(standOf('nes', work), { known: true, emulator: true, inC: true });
  assert.deepEqual(standOf('md', work), { known: true, emulator: true, inC: false });
  assert.deepEqual(standOf('saturn', work), { known: false, emulator: false, inC: false });
  // the Game Boy's games are made on the Game Boy Color's kit, so that's the kit it's shown and given tasks as
  mkdirSync(join(work, 'kit', 'gbc', 'c'), { recursive: true });
  assert.equal(standOf('gb', work).inC, true);
});

test('a console whose games are made on another\'s kit gets its tasks in that kit', async () => {
  const site = newSite();
  const opened = await kit(site, ['gb', '--task', 'Its link cable', '--done', 'It matches.', '--yes']);
  assert.match(opened.said, /^Game Boy games are made on the Game Boy Color's kit, in kit\/gbc\/\.\n\nOpened #1/);
  assert.deepEqual([field(site.issues[0].body, 'Kit folder'), field(site.issues[0].body, 'Console')], ['gbc', 'Game Boy Color']);
  const listed = await kit(site, []);
  assert.match(listed.said, /^gb +Game Boy +kit in C +on the Game Boy Color's kit, kit\/gbc\/$/m);
});

test('a task opened for a kit lands under the kit\'s issue, which the bot opens, with the kit\'s labels and milestone', async () => {
  const site = newSite();
  const asked = await kit(site, ['md', '--task', 'Its sprites', '--done', 'A program of the project\'s own matches on every frame.']);
  assert.match(asked.said, /would open "Kit task: Its sprites"[\s\S]*Nothing was opened: --yes opens it/);
  assert.equal(site.issues.length, 0);

  const opened = await kit(site, ['md', '--task', 'Its sprites', '--done', 'A program of the project\'s own matches on every frame.', '--for', 'One', '--yes']);
  assert.match(opened.said, /^Opened #1: Kit task: Its sprites\n.*npm run dp -- claim 1 takes it\./);
  const task = site.issues[0];
  assert.deepEqual([field(task.body, 'Kit folder'), field(task.body, 'Console'), task.user.login], ['md', 'Mega Drive', 'sam']);
  // the bot's run, as GitHub starts it for the new issue
  const summary = await runClaims(site, 1, join(work, 'claims'));
  const home = titled(site, 'Kit: Mega Drive');
  assert.ok(home, summary);
  assert.equal(task.parent, home.number);
  assert.deepEqual([labelsOf(task), labelsOf(home)], [['kit', 'kit-md'], ['kit', 'kit-md']]);
  assert.ok(task.milestone && home.milestone?.number === task.milestone.number, 'both in the kit\'s milestone');
  assert.equal(holdsKitTasks(home), true);
  assert.equal(home.user.login, BOT);

  // a second task joins the first under the same issue, and the same task isn't opened twice
  await kit(site, ['mega', 'drive', '--task', 'Its sound chip', '--done', 'Its sound matches, sample for sample.', '--yes']);
  await runClaims(site, 3, join(work, 'claims'));
  assert.equal(site.issues.find(issue => issue.number === 3).parent, home.number);
  assert.equal(site.issues.filter(issue => /^Kit: /.test(issue.title)).length, 1);
  const again = await kit(site, ['md', '--task', 'its sprites', '--done', 'Anything.', '--yes']);
  assert.match(again.said, /has that task already, #1 \(free\), so nothing was opened/);
  assert.equal(site.issues.length, 3);
  assert.deepEqual(site.refused, []);
});

test('a kit task is claimed and given back as a game\'s is, the first claim wins, and the kit\'s issue can\'t be claimed', async () => {
  const site = newSite();
  await kit(site, ['md', '--task', 'Its sprites', '--done', 'It matches.', '--yes']);
  await runClaims(site, 1, join(work, 'claims'));
  await kit(site, ['md', '--task', 'Its sound chip', '--done', 'It matches.', '--yes']);
  await runClaims(site, 3, join(work, 'claims'));
  const { request } = github(site);
  const hooks = who => ({
    api: (path, { method = 'GET', body } = {}) => {
      const { status, body: answer } = request(method, path.slice(`repos/${site.repository}`.length), body, who);
      return status === 404 ? null : answer;
    },
    now: () => 0,
    sleep: () => runClaims(site, 1, join(work, 'claims')),
  });
  const sams = await claim({ repository: site.repository, number: 1 }, hooks('sam'));
  assert.deepEqual([sams.state, sams.holders], ['theirs', ['sam']]);
  assert.match(sams.text, /^@sam, this task is yours, and nobody else can claim it while you have it\. A claim with no activity on the issues or pull requests of the Mega Drive's kit for 14 days is released/);
  const pats = await claim({ repository: site.repository, number: 1 }, hooks('pat'));
  assert.deepEqual([pats.state, pats.holders], ['taken', ['sam']]);
  assert.match(pats.text, /^@pat, @sam has had this task.*so it isn't free\.\n\nWhat's still free in the Mega Drive's kit, each yours with `\/claim` on it:\n\n- #3: Its sound chip$/s);

  request('POST', '/issues/1/comments', { body: '/release' }, 'sam');
  await runClaims(site, 1, join(work, 'claims'));
  assert.deepEqual(site.issues[0].assignees, []);
  assert.match(site.issues[0].comments.at(-1).body, /^@sam gave this task back, so it's free/);

  const home = titled(site, 'Kit: Mega Drive');
  request('POST', `/issues/${home.number}/comments`, { body: '/claim' }, 'pat');
  await runClaims(site, home.number, join(work, 'claims'));
  assert.deepEqual(home.assignees, []);
  assert.match(home.comments.at(-1).body, /holds a kit's tasks, each under it, and isn't a task itself/);
});

test('an older issue with a kit\'s label is one of its tasks: it\'s listed, and claimed with the label of every kit\'s added', async () => {
  const site = newSite([
    { number: 7, title: 'The PlayStation Portable\'s kit in C: triangles and textures', body: '### Work type\n\nImplementation\n', labels: [{ name: 'kit' }, { name: 'kit-psp', description: 'The PlayStation Portable\'s kit, in kit/psp/' }], milestone: { number: 13, title: 'M8' } },
    { number: 8, title: 'fix: something else', body: 'Not a kit\'s.', labels: [{ name: 'bug' }] },
  ]);
  site.labels = { 'kit-psp': 'The PlayStation Portable\'s kit, in kit/psp/' };
  const listed = await kit(site, []);
  assert.match(listed.said, /^psp +PlayStation Portable +.* 1 free task of 1 open$/m);
  assert.match(listed.said, /Free kit tasks, each yours with npm run dp -- claim <its number>:\n  #7  PlayStation Portable: The PlayStation Portable's kit in C: triangles and textures/);
  assert.match(listed.said, /^md +Mega Drive +no kit yet +no tasks open$/m);
  assert.doesNotMatch(listed.said, /made-up|#8/);

  const { request } = github(site);
  request('POST', '/issues/7/comments', { body: '/claim' }, 'pat');
  await runClaims(site, 7, join(work, 'claims'));
  const task = site.issues[0];
  assert.deepEqual(task.assignees, [{ login: 'pat' }]);
  assert.equal(task.milestone.number, 13, 'it keeps the milestone it has');
  assert.match(task.comments.at(-1).body, /the PlayStation Portable's kit for 14 days/);
  request('POST', '/issues/8/comments', { body: '/claim' }, 'pat');
  await runClaims(site, 8, join(work, 'claims'));
  assert.match(site.issues[1].comments.at(-1).body, /isn't one of a Dreamport's tasks or a kit's/);

  const shown = await kit(site, ['psp']);
  assert.match(shown.said, /^The PlayStation Portable's kit, in kit\/psp\/\n/);
  assert.match(shown.said, /#7 {2}The PlayStation Portable's kit in C: triangles and textures {2}\(@pat\)/);
  assert.equal(freeKitTasks(kitsIn(site.issues).get('psp').tasks).length, 0);
});

test('a console the tools don\'t know starts with its kit\'s first task, under a folder of its own', async () => {
  const site = newSite();
  const unknown = await kit(site, ['dreamcast']);
  assert.equal(unknown.code, 1);
  assert.match(unknown.said, /know no console called "dreamcast"[\s\S]*--name "<the console's name>" --task/);
  await kit(site, ['dreamcast', '--name', 'Dreamcast', '--task', 'The tools know the console', '--done', 'rom tells a copy of its games.', '--yes']);
  await runClaims(site, 1, join(work, 'claims'));
  const home = titled(site, 'Kit: Dreamcast');
  assert.deepEqual([site.issues[0].parent, labelsOf(home)], [home.number, ['kit', 'kit-dreamcast']]);
  const shown = await kit(site, ['dreamcast']);
  assert.match(shown.said, /^The Dreamcast's kit, in kit\/dreamcast\/\n[\s\S]*The tools know it: +not yet[\s\S]*#1 {2}The tools know the console {2}\(free\)[\s\S]*npm run dp -- kit dreamcast --name "Dreamcast" --task/);
});

test('a folder that can\'t be a kit\'s, or a label that\'s something else\'s, is answered and closed', async () => {
  const site = newSite([
    { number: 1, title: 'Kit task: One', body: kitTaskText({ kit: 'Mega Drive', console: 'Mega Drive', what: 'One.', done: 'Done.' }) },
    { number: 2, title: 'Kit task: Two', body: kitTaskText({ kit: 'one', console: 'One', what: 'Two.', done: 'Done.' }) },
  ]);
  site.labels = { 'kit-one': 'Kit One Dreamport, in games/kit-one/' };
  await runClaims(site, 1, join(work, 'claims'));
  await runClaims(site, 2, join(work, 'claims'));
  assert.deepEqual(site.issues.map(issue => issue.state), ['closed', 'closed']);
  assert.match(site.issues[0].comments[0].body, /`mega drive` can't be a kit's folder/);
  assert.match(site.issues[1].comments[0].body, /`kit-one` is already one of the repository's labels, for something else/);
  assert.equal(site.issues.length, 2, 'no kit\'s issue was opened for either');
});
