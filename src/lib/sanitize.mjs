// Strict allowlist HTML sanitizer for rendered Markdown prose in game entries (games/*/entry.md).
// Strips raw HTML / dangerous containers, event handlers, and non-HTTPS/relative URLs.

const DROP_WITH_CONTENT = /<(script|style|iframe|object|embed|svg|math|template|noscript|textarea|title)\b[^>]*>[\s\S]*?<\/\1\s*>/gi;
const COMMENTS = /<!--[\s\S]*?-->/g;
const ALLOWED_TAGS = new Set([
  'p', 'br', 'hr',
  'h2', 'h3', 'h4', 'h5', 'h6',
  'ul', 'ol', 'li',
  'blockquote', 'pre', 'code',
  'em', 'strong', 'del', 's',
  'a',
  'dl', 'dt', 'dd',
  'table', 'thead', 'tbody', 'tr', 'th', 'td',
]);
const VOID_TAGS = new Set(['br', 'hr']);
const HEADING_TAGS = new Set(['h2', 'h3', 'h4', 'h5', 'h6']);
const CELL_TAGS = new Set(['th', 'td']);
const SAFE_ID = /^[A-Za-z0-9_-]{1,80}$/;

function decodeEntities(value) {
  return String(value)
    .replace(/&#x([0-9a-f]+);?/gi, (_, hex) => {
      const code = parseInt(hex, 16);
      return Number.isFinite(code) && code > 0 && code <= 0x10ffff ? String.fromCodePoint(code) : '';
    })
    .replace(/&#([0-9]+);?/g, (_, dec) => {
      const code = parseInt(dec, 10);
      return Number.isFinite(code) && code > 0 && code <= 0x10ffff ? String.fromCodePoint(code) : '';
    })
    .replace(/&(amp|lt|gt|quot|apos|colon|tab|newline);/gi, (m, name) => ({
      amp: '&', lt: '<', gt: '>', quot: '"', apos: '\'', colon: ':', tab: '\t', newline: '\n',
    })[name.toLowerCase()] ?? m);
}

function escapeAttr(value) {
  return String(value)
    .replace(/&/g, '&amp;')
    .replace(/"/g, '&quot;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;');
}

function safeHref(raw) {
  const decoded = decodeEntities(raw).replace(/[\u0000-\u0020\u007f]+/g, '').trim();
  if (!decoded) return null;
  if (decoded.startsWith('#')) return decoded;
  if (decoded.startsWith('/') && !decoded.startsWith('//')) return decoded;
  try {
    const parsed = new URL(decoded);
    if (parsed.protocol === 'https:') return parsed.href;
  } catch {}
  return null;
}

function sanitizeAttrs(tag, rawAttrs) {
  if (!rawAttrs || !rawAttrs.trim()) return '';
  const kept = [];
  const attrPattern = /([a-z][a-z0-9:-]*)(?:\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'=<>`]+)))?/gi;
  let match;
  while ((match = attrPattern.exec(rawAttrs)) !== null) {
    const name = match[1].toLowerCase();
    const value = match[2] ?? match[3] ?? match[4] ?? '';
    if (name === 'id' && HEADING_TAGS.has(tag)) {
      const id = decodeEntities(value).trim();
      if (SAFE_ID.test(id)) kept.push(`id="${escapeAttr(id)}"`);
    } else if (name === 'href' && tag === 'a') {
      const href = safeHref(value);
      if (href) kept.push(`href="${escapeAttr(href)}"`);
    } else if (name === 'title' && tag === 'a') {
      kept.push(`title="${escapeAttr(decodeEntities(value))}"`);
    } else if ((name === 'colspan' || name === 'rowspan') && CELL_TAGS.has(tag)) {
      const span = Number.parseInt(value, 10);
      if (span >= 1 && span <= 20) kept.push(`${name}="${span}"`);
    }
  }
  return kept.length ? ` ${kept.join(' ')}` : '';
}

/**
 * Sanitize rendered HTML from Markdown into a strict safe subset.
 * @param {string} html
 * @returns {string}
 */
export function sanitizeProseHtml(html) {
  if (typeof html !== 'string' || !html) return '';
  let clean = html.replace(COMMENTS, '');
  let prev;
  do {
    prev = clean;
    clean = clean.replace(DROP_WITH_CONTENT, '');
  } while (clean !== prev);

  return clean.replace(/<\/?([a-z][a-z0-9:-]*)(\s[^<>]*?)?\/?>/gi, (full, rawTag, rawAttrs = '') => {
    const tag = rawTag.toLowerCase();
    if (!ALLOWED_TAGS.has(tag)) return '';
    if (full.startsWith('</')) return VOID_TAGS.has(tag) ? '' : `</${tag}>`;
    const attrs = sanitizeAttrs(tag, rawAttrs);
    return VOID_TAGS.has(tag) ? `<${tag}>` : `<${tag}${attrs}>`;
  });
}

/**
 * Detect raw HTML tags or unsafe link schemes in a Markdown body (outside fenced/inline code).
 * Returns a list of plain-English problems, or [] when clean.
 * @param {string} markdown
 * @returns {string[]}
 */
export function unsafeMarkdownIn(markdown) {
  if (typeof markdown !== 'string' || !markdown.trim()) return [];
  const body = markdown.replace(/^---[\s\S]*?---\s*/, '');
  const prose = body
    .replace(/```[\s\S]*?```/g, '')
    .replace(/~~~[\s\S]*?~~~/g, '')
    .replace(/`[^`\n]+`/g, '');
  const problems = [];
  if (/<[a-z/!][^>]*>/i.test(prose)) {
    problems.push('entry.md body contains raw HTML tags; use plain Markdown only.');
  }
  if (/\]\(\s*(?:javascript|data|vbscript)\s*:/i.test(prose)) {
    problems.push('entry.md body contains a disallowed link scheme.');
  }
  return problems;
}
