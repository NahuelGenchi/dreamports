// npm run dp -- kit [<console>] [--task "<what it is>" --done "<what shows it's finished>" [--for "<game>"] [--name "<console's name>"] [--yes]] [--repo <owner/name>]:
// where each console's kit stands, what its games share in kit/<console>/, and its tasks (docs/TEAMS.md#a-consoles-kit,
// #2125). A kit is made a task at a time, as a game is, and grows by what a game needs. With no console it lists every
// console the tools know, whether it has a kit in C, and the kit tasks free on any of them. With a console, by its id
// or a few words of its name, it says what the console has, the tools' knowledge of it, its emulator and its kit in C,
// and lists its kit's tasks with who has each. --task opens a Kit task issue for something the kit can't do yet, in
// the words the Kit task form writes, which the claims bot labels and puts under the kit's issue, and `npm run dp --
// claim <number>` takes it. It only says what it would open, unless --yes says the person has said yes. A console the
// tools don't know yet is named with --name, and <console> is then its kit's new folder. The kits come from this
// folder, and the tasks from the repository's issues, through the GitHub CLI. --repo reads and opens them in another
// copy of the repository, such as a fork that tries the claims workflow.

import { existsSync } from 'node:fs';
import { join } from 'node:path';
import { CONSOLES, consoleOf } from './consoles.mjs';
import { UPSTREAM, api as github } from './lib/github.mjs';
import { REPO } from './lib/paths.mjs';
import { KIT, freeKitTasks, kitName, kitTaskName, kitTaskText, kitTaskTitle, kitsIn } from '../src/lib/kits.mjs';

const USAGE = 'Usage: npm run dp -- kit [<console>] [--task "<what it is>" --done "<what shows it\'s finished>" [--for "<game>"] [--name "<console\'s name>"] [--yes]] [--repo <owner/name>]';
const NAME = /^[a-z0-9]+(?:-[a-z0-9]+)*$/;
// the console the tools' own tests run on, which was never made and has no kit to make
const MADE_UP = 'made-up';
const key = text => String(text ?? '').toLowerCase().replace(/[^a-z0-9]+/g, ' ').trim();

export async function run(args, { api = github, folder = REPO, log = console.log } = {}) {
  const { rest, repo = UPSTREAM, task, done, game, name, yes = false } = options(args);
  let kits = null;
  try {
    kits = readKits(repo, api);
  } catch (error) {
    if (task) throw new Error(`A kit's tasks need ${repo}'s issues, which couldn't be read: ${error.message}`);
    log(`The kits' tasks need ${repo}'s issues, which couldn't be read: ${error.message}\n`);
  }
  if (!rest.length) {
    if (task) throw new Error(`--task needs the console.\n${USAGE}`);
    return list(kits, folder, log);
  }
  const found = whichConsole(rest, kits, name);
  if (!found) {
    log(`The tools know no console called "${rest.join(' ')}", and no kit has tasks under that name. They know ${known().map(id => `${id} (${CONSOLES[id].name})`).join(', ')}.`);
    log(`A console that isn't there comes first, with its kit's first task: npm run dp -- kit <a short folder name> --name "<the console's name>" --task "<what it is>" --done "<what shows it's finished>" --yes`);
    return 1;
  }
  if (found.several) {
    log(`More than one console goes by "${rest.join(' ')}": ${found.several.join(', ')}. npm run dp -- kit <id> shows one.`);
    return 1;
  }
  // a console whose games are made on another's kit is shown and given tasks as that kit
  const shared = kitFolderOf(found.id);
  const kit = shared === found.id ? found : { id: shared, name: CONSOLES[shared].name, known: true };
  if (kit !== found) log(`${found.name} games are made on ${kitName(kit.name).replace(/^The/, 'the')}, in kit/${kit.id}/.\n`);
  if (!task) return show(kit, kits, folder, log);
  if (!done) throw new Error(`--task needs --done, what shows it's finished.\n${USAGE}`);
  return open(kit, { task, done, game, yes, repo }, kits, api, log);
}

// the consoles whose games are made on another console's kit, as the Game Boy's are on the Game Boy Color's (lib/c.mjs)
const SHARED = { gb: 'gbc' };
/** The folder in kit/ a console's games are made on: its own, or the one it shares. */
export const kitFolderOf = id => SHARED[id] ?? id;

function options(args) {
  const found = { rest: [] };
  const valued = { '--task': 'task', '--done': 'done', '--for': 'game', '--name': 'name', '--repo': 'repo' };
  for (let i = 0; i < args.length; i++) {
    const arg = args[i];
    if (valued[arg]) {
      const value = args[++i];
      if (!value || value.startsWith('--')) throw new Error(`${arg} needs a value.\n${USAGE}`);
      if (arg === '--repo' && !/^[\w.-]+\/[\w.-]+$/.test(value)) throw new Error(`--repo needs a repository, as owner/name.\n${USAGE}`);
      found[valued[arg]] = value.trim();
    } else if (arg === '--yes') found.yes = true;
    else if (arg.startsWith('--')) throw new Error(`kit has no ${arg}.\n${USAGE}`);
    else found.rest.push(arg);
  }
  return found;
}

const known = () => Object.keys(CONSOLES).filter(id => id !== MADE_UP);

/** The repository's open kit issues, by kit (src/lib/kits.mjs). Throws when the GitHub CLI can't read them. */
export function readKits(repository, api = github) {
  const issues = [];
  for (let page = 1; ; page++) {
    const batch = api(`repos/${repository}/issues?state=open&labels=${KIT}&per_page=100&page=${page}`);
    if (!batch) throw new Error(`${repository} isn't on GitHub, or its issues are switched off.`);
    issues.push(...batch);
    if (batch.length < 100) break;
  }
  return kitsIn(issues);
}

/**
 * The console a few words name: { id, name, known }, by its id, by its name, or by a kit that has tasks and isn't in
 * kit/consoles.js yet; { several } when more than one does; and null for none. With `named`, the name of a console the
 * tools don't know, the words are its kit's new folder.
 */
export function whichConsole(words, kits, named = null) {
  const typed = words.join('-').toLowerCase(), asked = key(words.join(' '));
  if (CONSOLES[typed] && typed !== MADE_UP) return { id: typed, name: CONSOLES[typed].name, known: true };
  const others = [...(kits?.values() ?? [])].filter(kit => !CONSOLES[kit.kit]);
  const other = others.find(kit => kit.kit === typed);
  if (other) return { id: other.kit, name: other.console ?? named ?? other.kit, known: false };
  if (named) {
    if (!NAME.test(typed)) throw new Error(`"${words.join(' ')}" can't be a kit's folder: it's lowercase letters, numbers and single dashes, such as md.`);
    const same = known().find(id => key(CONSOLES[id].name) === key(named));
    if (same) throw new Error(`The tools know ${CONSOLES[same].name} already, as ${same}: its kit's folder is kit/${same}/.`);
    return { id: typed, name: named.replace(/^the\s+/i, ''), known: false };
  }
  const matches = [
    ...known().filter(id => key(CONSOLES[id].name).includes(asked)).map(id => ({ id, name: CONSOLES[id].name, known: true })),
    ...others.filter(kit => key(kit.console).includes(asked)).map(kit => ({ id: kit.kit, name: kit.console, known: false })),
  ];
  // a whole name wins over a name it's part of, as Game Boy is of Game Boy Advance
  const whole = matches.filter(match => key(match.name) === asked);
  const picked = whole.length ? whole : matches;
  if (picked.length > 1) return { several: picked.map(match => `${match.id} (${match.name})`) };
  return picked[0] ?? null;
}

/**
 * What a console has in this folder: { known, emulator, inC }, whether it's in kit/consoles.js, whether the tools have
 * an emulator to run its games in, and whether its kit in C is started, in kit/<id>/c/.
 */
export function standOf(id, folder = REPO) {
  const isKnown = Boolean(CONSOLES[id]) && id !== MADE_UP;
  return { known: isKnown, emulator: isKnown && (id === 'gba' || Boolean(consoleOf(id).core)), inC: existsSync(join(folder, 'kit', kitFolderOf(id), 'c')) };
}

const holderOf = task => (task.assignees?.length ? `@${task.assignees.map(person => person.login).join(', @')}` : 'free');
const count = (number, word) => `${number} ${word}${number === 1 ? '' : 's'}`;

// every console the tools know and every kit with tasks, one line each, then the tasks free on any of them
function list(kits, folder, log) {
  const ids = [...known(), ...[...(kits?.keys() ?? [])].filter(id => !CONSOLES[id])];
  const rows = ids.map(id => {
    const stand = standOf(id, folder), shared = kitFolderOf(id), kit = shared === id ? kits?.get(id) : null;
    const free = kit ? freeKitTasks(kit.tasks).length : 0;
    return [
      id, CONSOLES[id]?.name ?? kit?.console ?? id,
      stand.inC ? 'kit in C' : stand.known ? 'no kit yet' : 'not known to the tools yet',
      shared !== id ? `on the ${CONSOLES[shared].name}'s kit, kit/${shared}/` : !kits ? '' : kit?.tasks.length ? `${count(free, 'free task')} of ${kit.tasks.length} open${kit.home ? `, under #${kit.home.number}` : ''}` : 'no tasks open',
    ];
  });
  const width = column => Math.max(...rows.map(row => row[column].length));
  for (const row of rows) log(`${row[0].padEnd(width(0))}  ${row[1].padEnd(width(1))}  ${row[2].padEnd(width(2))}  ${row[3]}`.trimEnd());
  const free = [...(kits?.values() ?? [])].flatMap(kit => freeKitTasks(kit.tasks).map(task => [kit, task]));
  if (free.length) {
    log('\nFree kit tasks, each yours with npm run dp -- claim <its number>:');
    for (const [kit, task] of free) log(`  #${task.number}  ${CONSOLES[kit.kit]?.name ?? kit.console ?? kit.kit}: ${kitTaskName(task)}`);
  }
  log('\nnpm run dp -- kit <console> shows one in full, and how to open a task for what its kit can\'t do yet.');
  return 0;
}

// one console: what it has here, its kit's issue and its tasks
function show(found, kits, folder, log) {
  const stand = standOf(found.id, folder), kit = kits?.get(found.id);
  log(`${kitName(found.name)}, in kit/${found.id}/\n`);
  const rows = [
    ['The tools know it', stand.known ? 'yes, in kit/consoles.js' : 'not yet: it isn\'t in kit/consoles.js, so no tool can read a copy of its games or run one (docs/CONSOLES.md, Adding a console)'],
    ['Its emulator', stand.emulator ? 'the tools build it and run the original in it' : 'none yet in tools/consoles.mjs'],
    ['Its kit in C', stand.inC ? `started, in kit/${found.id}/c/, and its README says how far it goes` : `not started: kit/${found.id}/c/ isn't there`],
  ];
  if (kits) rows.push(['Its issue', kit?.home ? `#${kit.home.number}, which lists its tasks` : 'none yet: the claims bot opens it with the kit\'s first task']);
  const width = Math.max(...rows.map(row => row[0].length)) + 2;
  for (const [label, value] of rows) log(`  ${`${label}:`.padEnd(width)}${value}`);
  if (kit?.tasks.length) {
    log('\n  Its open tasks:');
    for (const task of kit.tasks) log(`    #${task.number}  ${kitTaskName(task)}  (${holderOf(task)})`);
    log('\n  npm run dp -- claim <its number> takes a free one, and /release on its issue gives it back.');
  } else if (kits) log('\n  It has no open tasks.');
  const naming = found.known ? '' : ` --name "${found.name}"`;
  log(`\n  A task for something its kit can't do yet: npm run dp -- kit ${found.id}${naming} --task "<what it is>" --done "<what shows it's finished>" --yes`);
  return 0;
}

// opens a Kit task issue, unless the kit has an open one of the same name
function open(found, { task, done, game, yes, repo }, kits, api, log) {
  const title = kitTaskTitle(task);
  const same = kits.get(found.id)?.tasks.find(each => key(kitTaskName(each)) === key(kitTaskName({ title })));
  if (same) {
    log(`${kitName(found.name)} has that task already, #${same.number} (${holderOf(same)}), so nothing was opened.`);
    return 0;
  }
  const body = kitTaskText({ kit: found.id, console: found.name, what: task, done, game });
  if (!yes) {
    log(`This would open "${title}" in ${repo}, for ${kitName(found.name).replace(/^The/, 'the')}:\n\n${body}\n\nNothing was opened: --yes opens it, once you have said yes.`);
    return 0;
  }
  const issue = api(`repos/${repo}/issues`, { method: 'POST', body: { title, body } });
  log(`Opened #${issue.number}: ${title}`);
  log(`  The claims bot gives it its kit's labels and puts it under the kit's issue, in a minute or so. npm run dp -- claim ${issue.number} takes it.`);
  return 0;
}
