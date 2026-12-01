// A console's kit as GitHub issues (docs/TEAMS.md#a-consoles-kit, #2125): what a console's games share, in
// kit/<console>/, is made a task at a time like a game, so anyone can take a piece of it. A kit task is an issue from
// the Kit task form, which names the kit's folder, or any issue with the kit's label, kit-<folder>, whose description
// says so. The claims workflow puts each under the kit's issue, which holds the kit's tasks and isn't one, and which
// it opens when the kit has none. The tools and the claims workflow both go by this file, so neither drifts from the
// other, and the workflow reads it from the default branch.

/** The label every kit's issues carry, and what it says. */
export const KIT = 'kit';
export const KIT_TEXT = 'What a console\'s games share, in kit/, which one person claims a task of at a time';

const NAME = /^[a-z0-9]+(?:-[a-z0-9]+)*$/;
const LABEL = /^kit-([a-z0-9]+(?:-[a-z0-9]+)*)$/;
const TRUSTED_HOLDER_ROLES = new Set(['OWNER', 'MEMBER', 'COLLABORATOR']);

// Keep untrusted form strings to a single safe plain-text line (no markdown links, mentions, tags, or URLs).
function cleanName(text) {
  const line = String(text ?? '').split(/\r?\n/)[0]
    .replace(/https?:\/\/\S*/gi, '')
    .replace(/:\/\//g, '')
    .replace(/[`<>@[\]#*_\\\x00-\x1f\x7f]/g, '')
    .replace(/\s+/g, ' ')
    .trim()
    .slice(0, 60);
  return line || null;
}

const isTrustedHolder = issue => issue?.user?.login === 'github-actions[bot]' || TRUSTED_HOLDER_ROLES.has(issue?.author_association);

// a field of an issue form: the text under its "### <label>" heading, or null when it's empty
function fieldOf(body, label) {
  const found = new RegExp(`^###\\s*${label}[ \\t]*\\r?\\n([\\s\\S]*?)(?=^###\\s|(?![\\s\\S]))`, 'm').exec(body ?? '');
  const text = found?.[1].trim();
  return text && text !== '_No response_' ? text : null;
}

/** A kit's own label, named after its folder in kit/, and what the label says, which is how a kit's label is told. */
export const kitLabel = kit => `kit-${kit}`;
export const kitLabelText = (kit, console) => `${kitName(console)}, in kit/${kit}/`;

/** A kit's name, from its console's: The Mega Drive's kit. */
export const kitName = console => {
  const name = String(console).replace(/^the\s+/i, '').trim();
  return `The ${name}${/s$/i.test(name) ? '\'' : '\'s'} kit`;
};

/** The folder an issue's form names, as it's written there, or null: not checked, as the workflow says when it can't be one. */
export const kitFolderIn = issue => fieldOf(issue?.body, 'Kit folder')?.replace(/`/g, '').trim().toLowerCase() ?? null;

/**
 * The kit an issue is for, its folder in kit/, or null: the one its form names, or the one a label of its own names,
 * unless that label's description says it's something else's, such as a game whose folder starts with kit-.
 */
export function kitOf(issue) {
  const named = kitFolderIn(issue);
  if (named !== null) return NAME.test(named) ? named : null;
  for (const label of issue?.labels ?? []) {
    const kit = LABEL.exec(label.name ?? label)?.[1];
    if (kit && (label.description == null || label.description.endsWith(`in kit/${kit}/`))) return kit;
  }
  return null;
}

/** The console an issue's form names, such as Mega Drive, or the one its kit's label says, or null. */
export function consoleOf(issue) {
  const named = cleanName(fieldOf(issue?.body, 'Console'));
  if (named) return named;
  for (const label of issue?.labels ?? []) {
    const found = /^The (.+?)(?:'s|') kit, in kit\//.exec(label.description ?? '');
    if (found && LABEL.test(label.name ?? '')) return cleanName(found[1]);
  }
  return null;
}

/** The title and text of a kit's issue, which holds its tasks: it names the kit's folder, and has no Done when. */
export const kitIssueTitle = console => `Kit: ${String(console).replace(/^the\s+/i, '').trim()}`;
export const kitIssueText = (kit, console, repository) => [
  '### Console', '', String(console).replace(/^the\s+/i, '').trim(), '',
  '### Kit folder', '', kit, '',
  '### What it holds', '',
  `The tasks of ${kitName(console).replace(/^The/, 'the')}, what its games share, in \`kit/${kit}/\`, each under this issue. A kit grows by what a game needs: a task is opened when a game meets something the kit can't do yet, with [the Kit task form](https://github.com/${repository}/issues/new?template=kit-task.yml) or by \`/dreamport\`, and \`/claim\` on a free one takes it. This issue isn't a task itself.`,
].join('\n');

/** Whether an issue is a kit's own, which holds its tasks and can't be claimed. */
export const holdsKitTasks = issue => isTrustedHolder(issue) && kitOf(issue) !== null && /^Kit:\s/i.test(issue?.title ?? '') && fieldOf(issue?.body, 'Done when') === null;

/** A kit task's title and its text, as the Kit task form writes it, which the claims workflow reads by its headings. */
export const kitTaskTitle = what => `Kit task: ${String(what).replace(/^Kit task:\s*/i, '').trim()}`;
export const kitTaskText = ({ kit, console, what, done, game = null }) => [
  '### Console', '', String(console).replace(/^the\s+/i, '').trim(), '',
  '### Kit folder', '', kit, '',
  '### What it is', '', `${String(what).trim()}${game ? `\n\n${game} needs it.` : ''}`, '',
  '### Done when', '', String(done).trim(),
].join('\n');

/** A kit task's name, without what its title starts with. */
export const kitTaskName = issue => String(issue.title).replace(/^Kit task:\s*/i, '').trim();

/**
 * A repository's kit issues, sorted: Map(kit → { kit, console, home, tasks }), with `home` the kit's own issue, the
 * first open one, or null, and `tasks` every other issue of the kit, in the order they were opened. Pull requests
 * aren't issues of a kit.
 */
export function kitsIn(issues) {
  const kits = new Map();
  for (const issue of [...issues].sort((a, b) => a.number - b.number)) {
    const kit = issue.pull_request ? null : kitOf(issue);
    if (!kit) continue;
    if (!kits.has(kit)) kits.set(kit, { kit, console: null, home: null, tasks: [] });
    const found = kits.get(kit);
    found.console ??= consoleOf(issue);
    if (holdsKitTasks(issue)) {
      if (!found.home && issue.state === 'open') found.home = issue;
    } else found.tasks.push(issue);
  }
  return kits;
}

/** The tasks of a kit anyone can take now: the open ones nobody has. */
export const freeKitTasks = tasks => tasks.filter(task => task.state === 'open' && !(task.assignees ?? []).length);
