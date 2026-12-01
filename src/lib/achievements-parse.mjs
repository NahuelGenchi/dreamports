// Static parser for games/<game>/src/achievements/list.js: extracts the exported ACHIEVEMENTS array
// purely as literal data without executing any game JavaScript at build time or on profile pages.

const ACHIEVEMENT_ID = /^[a-z0-9][a-z0-9-]{0,63}$/;
const MAX_ACHIEVEMENTS = 500;

/**
 * Parse a JavaScript string literal starting at `start` (pointing at ' or ").
 * @returns {{ value: string, end: number }}
 */
function readString(source, start, label) {
  const quote = source[start];
  let out = '';
  let i = start + 1;
  while (i < source.length) {
    const ch = source[i++];
    if (ch === quote) return { value: out, end: i };
    if (ch === '\n' || ch === '\r') throw new Error(`${label}: unterminated string literal.`);
    if (ch !== '\\') {
      out += ch;
      continue;
    }
    if (i >= source.length) throw new Error(`${label}: unterminated escape sequence.`);
    const esc = source[i++];
    if (esc === '\'' || esc === '"' || esc === '\\') out += esc;
    else if (esc === 'n') out += '\n';
    else if (esc === 'r') out += '\r';
    else if (esc === 't') out += '\t';
    else if (esc === 'x') {
      const hex = source.slice(i, i + 2);
      if (!/^[0-9a-fA-F]{2}$/.test(hex)) throw new Error(`${label}: invalid \\x escape.`);
      out += String.fromCharCode(parseInt(hex, 16));
      i += 2;
    } else if (esc === 'u') {
      if (source[i] === '{') {
        const close = source.indexOf('}', i + 1);
        const hex = close > i ? source.slice(i + 1, close) : '';
        if (!/^[0-9a-fA-F]{1,6}$/.test(hex)) throw new Error(`${label}: invalid \\u{} escape.`);
        out += String.fromCodePoint(parseInt(hex, 16));
        i = close + 1;
      } else {
        const hex = source.slice(i, i + 4);
        if (!/^[0-9a-fA-F]{4}$/.test(hex)) throw new Error(`${label}: invalid \\u escape.`);
        out += String.fromCharCode(parseInt(hex, 16));
        i += 4;
      }
    } else {
      out += esc;
    }
  }
  throw new Error(`${label}: unterminated string literal.`);
}

function skipSpaceAndComments(source, index, label) {
  let i = index;
  while (i < source.length) {
    const ch = source[i];
    if (/\s/.test(ch)) {
      i++;
      continue;
    }
    if (ch === '/' && source[i + 1] === '/') {
      const nl = source.indexOf('\n', i + 2);
      i = nl === -1 ? source.length : nl + 1;
      continue;
    }
    if (ch === '/' && source[i + 1] === '*') {
      const end = source.indexOf('*/', i + 2);
      if (end === -1) throw new Error(`${label}: unterminated block comment.`);
      i = end + 2;
      continue;
    }
    break;
  }
  return i;
}

/**
 * Extract the static `export const ACHIEVEMENTS = [ ... ]` list from a game's list.js source.
 * Rejects executable expressions, dynamic code, unknown fields, and invalid IDs.
 * @param {string} source
 * @param {string} [label]
 * @returns {{ id: string, title: string, description: string, beaten?: boolean }[]}
 */
export function parseAchievementsList(source, label = 'achievements/list.js') {
  if (typeof source !== 'string') throw new Error(`${label}: expected source text.`);
  let i = skipSpaceAndComments(source, 0, label);
  const expectWord = (word) => {
    i = skipSpaceAndComments(source, i, label);
    if (!source.startsWith(word, i) || /[A-Za-z0-9_$]/.test(source[i + word.length] ?? '')) {
      throw new Error(`${label}: expected \`${word}\` at offset ${i}.`);
    }
    i += word.length;
  };
  const expectChar = (ch) => {
    i = skipSpaceAndComments(source, i, label);
    if (source[i] !== ch) throw new Error(`${label}: expected \`${ch}\` at offset ${i}.`);
    i++;
  };

  expectWord('export');
  expectWord('const');
  expectWord('ACHIEVEMENTS');
  expectChar('=');
  expectChar('[');

  const items = [];
  const seen = new Set();

  while (true) {
    i = skipSpaceAndComments(source, i, label);
    if (source[i] === ']') {
      i++;
      break;
    }
    expectChar('{');
    const entry = Object.create(null);
    while (true) {
      i = skipSpaceAndComments(source, i, label);
      if (source[i] === '}') {
        i++;
        break;
      }
      let key;
      if (source[i] === '\'' || source[i] === '"') {
        const str = readString(source, i, label);
        key = str.value;
        i = str.end;
      } else {
        const match = /^[A-Za-z_$][A-Za-z0-9_$]*/.exec(source.slice(i));
        if (!match) throw new Error(`${label}: expected property name at offset ${i}.`);
        key = match[0];
        i += key.length;
      }
      if (!['id', 'title', 'description', 'beaten'].includes(key)) {
        throw new Error(`${label}: unexpected achievement field \`${key}\`.`);
      }
      if (Object.hasOwn(entry, key)) throw new Error(`${label}: duplicate field \`${key}\`.`);
      expectChar(':');
      i = skipSpaceAndComments(source, i, label);
      if (key === 'beaten') {
        if (source.startsWith('true', i) && !/[A-Za-z0-9_$]/.test(source[i + 4] ?? '')) {
          entry.beaten = true;
          i += 4;
        } else if (source.startsWith('false', i) && !/[A-Za-z0-9_$]/.test(source[i + 5] ?? '')) {
          entry.beaten = false;
          i += 5;
        } else {
          throw new Error(`${label}: \`beaten\` must be true or false.`);
        }
      } else {
        if (source[i] !== '\'' && source[i] !== '"') {
          throw new Error(`${label}: \`${key}\` must be a static string literal.`);
        }
        const str = readString(source, i, label);
        entry[key] = str.value;
        i = str.end;
      }
      i = skipSpaceAndComments(source, i, label);
      if (source[i] === ',') {
        i++;
        continue;
      }
      if (source[i] === '}') {
        i++;
        break;
      }
      throw new Error(`${label}: expected \`,\` or \`}\` at offset ${i}.`);
    }

    if (typeof entry.id !== 'string' || !ACHIEVEMENT_ID.test(entry.id)) {
      throw new Error(`${label}: invalid achievement id "${String(entry.id ?? '')}".`);
    }
    if (seen.has(entry.id)) throw new Error(`${label}: duplicate achievement id "${entry.id}".`);
    if (typeof entry.title !== 'string' || !entry.title.trim() || entry.title.length > 120) {
      throw new Error(`${label}: achievement "${entry.id}" needs a short title.`);
    }
    if (typeof entry.description !== 'string' || entry.description.length > 300) {
      throw new Error(`${label}: achievement "${entry.id}" needs a short description.`);
    }
    seen.add(entry.id);
    items.push(
      entry.beaten === undefined
        ? { id: entry.id, title: entry.title, description: entry.description }
        : { id: entry.id, title: entry.title, description: entry.description, beaten: entry.beaten },
    );
    if (items.length > MAX_ACHIEVEMENTS) throw new Error(`${label}: too many achievements (max ${MAX_ACHIEVEMENTS}).`);

    i = skipSpaceAndComments(source, i, label);
    if (source[i] === ',') {
      i++;
      continue;
    }
    if (source[i] === ']') {
      i++;
      break;
    }
    throw new Error(`${label}: expected \`,\` or \`]\` at offset ${i}.`);
  }

  return items;
}
