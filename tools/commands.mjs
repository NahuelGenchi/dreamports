// npm run dp -- commands [--check]: writes the /dreamport command, written once in tools/commands/<name>.md, in
// the form each coding agent reads: .claude/skills/ for Claude Code, .agents/skills/ for Codex (which Cursor, Antigravity
// CLI and DeepSeek Harness read too), .gemini/commands/ for Gemini CLI and .opencode/commands/ for OpenCode. Every copy runs only when the person types it, or
// pastes one of the sentences its source lists, and starts by saying so, for the agents that might load it by
// themselves. With --check it changes nothing and fails when a copy differs from its source, which `npm run check` uses.

import { existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join, relative } from 'node:path';
import { parse, stringify } from 'yaml';
import { REPO } from './lib/paths.mjs';

const SOURCES = join(REPO, 'tools', 'commands');
const NAME = /^dreamport(?:-[a-z]+)*$/;

export async function run(args) {
  const check = args.includes('--check');
  const commands = readCommands();
  const wanted = new Map(commands.flatMap(copiesOf).map(({ path, text }) => [path, text]));
  const stale = existing().filter(path => !wanted.has(path));
  const changed = [...wanted].filter(([path, text]) => !existsSync(join(REPO, path)) || readFileSync(join(REPO, path), 'utf8') !== text).map(([path]) => path);

  if (check) {
    if (changed.length || stale.length) {
      throw new Error(`The copies of the /dreamport command don't match tools/commands/: npm run dp -- commands writes them again.\n${[...changed, ...stale].map(p => `  ${p}`).join('\n')}`);
    }
    console.log(`The copies of ${named(commands)} match tools/commands/.`);
    return 0;
  }
  for (const path of changed) {
    mkdirSync(dirname(join(REPO, path)), { recursive: true });
    writeFileSync(join(REPO, path), wanted.get(path));
  }
  // a command's copies go when its source does
  for (const path of stale) rmSync(join(REPO, path));
  for (const folder of [join(REPO, '.claude', 'skills'), join(REPO, '.agents', 'skills')]) {
    for (const name of listed(folder)) removeIfEmpty(join(folder, name));
  }
  console.log(changed.length || stale.length
    ? `Written: ${changed.length} ${changed.length === 1 ? 'copy' : 'copies'} of ${named(commands)}${stale.length ? `, and ${stale.length} old ${stale.length === 1 ? 'one' : 'ones'} removed` : ''}.`
    : `The copies of ${named(commands)} were already up to date.`);
  return 0;
}

const named = commands => commands.map(c => `/${c.name}`).join(', ');

/** Each source in tools/commands/: { name, description, argument, pasted, body }. */
function readCommands() {
  return listed(SOURCES).filter(f => f.endsWith('.md')).sort().map(file => {
    const where = `tools/commands/${file}`;
    const text = readFileSync(join(SOURCES, file), 'utf8');
    const found = /^---\n([\s\S]*?)\n---\n+([\s\S]*)$/.exec(text);
    if (!found) throw new Error(`${where} needs its name and description between two --- lines at its top.`);
    const { name, description, argument, pasted = [], ...other } = parse(found[1]) ?? {};
    const body = found[2].trimEnd();
    if (Object.keys(other).length) throw new Error(`${where} has fields commands doesn't know: ${Object.keys(other).join(', ')}.`);
    if (name !== file.slice(0, -3) || !NAME.test(name)) throw new Error(`${where}'s name has to be its file's name, starting with dreamport, such as dreamport or dreamport-more.`);
    if (typeof description !== 'string' || !description.trim() || description.length > 200) throw new Error(`${where} needs a description of one short sentence.`);
    // the sentences that start it when they're pasted, as the README gives them
    if (!Array.isArray(pasted) || !pasted.every(s => typeof s === 'string' && /^\S[^`]*\.$/.test(s))) {
      throw new Error(`${where}'s pasted has to be a list of sentences, each ending with a full stop.`);
    }
    // Gemini CLI reads {{…}}, !{…} and @{…} in a prompt as its own, and its prompt is a ''' string; OpenCode runs !`…` shell
    // blocks itself, outside its permission flow, and fills $1, $2 and $ARGUMENTS, so neither may stand in a body it copies
    if (/\{\{|[!@]\{|'''|!`|\$\d/.test([body, ...pasted].join('\n'))) throw new Error(`${where} can't hold {{, !{, @{, ''', a ! backtick block or a $ before a number, which Gemini CLI or OpenCode would read as its own.`);
    if (/\u2014/.test(text)) throw new Error(`${where} has an em dash: the repository's writing doesn't use them.`);
    // every command starts from what people already found (docs/NOTES.md)
    if (!body.includes('npm run dp -- notes')) throw new Error(`${where} has to look at the notes, with npm run dp -- notes, before it starts on anything: docs/NOTES.md says why.`);
    return { name, description: description.trim(), argument, pasted, body };
  });
}

/** What every copy says first: that it runs only when typed or pasted, and what was typed after it. */
function opening(name, typed, after, pasted, codex = false) {
  const sentences = pasted.length
    ? `, or pasted ${pasted.length === 1 ? 'this sentence' : 'one of these sentences'}, with a game's name for any \`<game>\`:\n\n${pasted.map(s => `- \`${s}\``).join('\n')}\n\n`
    : '. ';
  return [
    `<!-- Written by npm run dp -- commands from tools/commands/${name}.md: change that file, not this one. -->`,
    '',
    `Only do this if the person typed ${typed} in their message${sentences}If you're reading it because of something ${pasted.length ? 'else ' : ''}they said in their own words, such as "send it" or "put it online", stop here and do none of it: tell them in one sentence what \`/${name}\` does, and wait for them to type it.`,
    '',
    after,
    '',
    'Work in the Dreamports repository\'s folder, as its `docs/MAKING.md` says. The person may never have written code. Everything you say to them is ultra concise, in natural, easy words, divided into a few short sections, with no lists, em dashes or emojis.'
      + (codex ? ' In Codex the command starts with `$` instead of `/`, as in `$dreamport`.' : ''),
    '',
    '',
  ].join('\n');
}

function frontmatter(fields) {
  return `---\n${stringify(fields, { lineWidth: 0 })}---\n\n`;
}

/** The files one command becomes: [{ path, text }], with paths from the repository's folder. */
function copiesOf({ name, description, argument, pasted, body }) {
  const after = placeholder => `What they typed after the command, if anything: ${placeholder}`;
  return [
    {
      path: `.claude/skills/${name}/SKILL.md`,
      text: frontmatter({ name, description, ...(argument ? { 'argument-hint': argument } : {}), 'disable-model-invocation': true })
        + opening(name, `\`/${name}\``, after('$ARGUMENTS'), pasted) + body + '\n',
    },
    {
      // Codex reads only name and description; Cursor, which reads this folder too, honours disable-model-invocation
      path: `.agents/skills/${name}/SKILL.md`,
      text: frontmatter({ name, description, 'disable-model-invocation': true })
        + opening(name, `\`/${name}\`, or \`$${name}\` in Codex,`, 'What they typed after the command, if anything, is in their message.', pasted, true) + body + '\n',
    },
    {
      path: `.agents/skills/${name}/agents/openai.yaml`,
      text: `# Written by npm run dp -- commands from tools/commands/${name}.md. Codex runs the command only when it's typed.\npolicy:\n  allow_implicit_invocation: false\n`,
    },
    {
      path: `.gemini/commands/${name}.toml`,
      text: `# Written by npm run dp -- commands from tools/commands/${name}.md: change that file, not this one.\n`
        + `description = ${JSON.stringify(description)}\n`
        + `prompt = '''\n${opening(name, `\`/${name}\``, after('{{args}}'), pasted).replace(/^<!--.*-->\n\n/, '')}${body}\n'''\n`,
    },
    {
      // OpenCode reads a Markdown command's body as its prompt and fills $ARGUMENTS with what was typed after it
      path: `.opencode/commands/${name}.md`,
      text: frontmatter({ description })
        + opening(name, `\`/${name}\``, after('$ARGUMENTS'), pasted) + body + '\n',
    },
  ];
}

/** The copies already there, of any /dreamport command: paths from the repository's folder. */
function existing() {
  const found = [];
  for (const top of ['.claude/skills', '.agents/skills']) {
    for (const name of listed(join(REPO, top)).filter(n => NAME.test(n))) found.push(...filesIn(join(REPO, top, name)));
  }
  found.push(...listed(join(REPO, '.gemini', 'commands')).filter(f => NAME.test(f.replace(/\.toml$/, ''))).map(f => join(REPO, '.gemini', 'commands', f)));
  found.push(...listed(join(REPO, '.opencode', 'commands')).filter(f => NAME.test(f.replace(/\.md$/, ''))).map(f => join(REPO, '.opencode', 'commands', f)));
  return found.map(path => relative(REPO, path).split('\\').join('/'));
}

function filesIn(folder) {
  return readdirSync(folder, { withFileTypes: true }).flatMap(e => e.isDirectory() ? filesIn(join(folder, e.name)) : [join(folder, e.name)]);
}

function listed(folder) {
  return existsSync(folder) ? readdirSync(folder) : [];
}

function removeIfEmpty(folder) {
  if (!existsSync(folder) || !readdirSync(folder, { withFileTypes: true }).every(e => e.isDirectory())) return;
  for (const name of readdirSync(folder)) removeIfEmpty(join(folder, name));
  if (!readdirSync(folder).length) rmSync(folder, { recursive: true });
}
