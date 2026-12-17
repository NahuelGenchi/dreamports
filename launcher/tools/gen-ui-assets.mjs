/*
 * Generates baked UI asset C headers for the native launcher:
 *   - launcher/monocraft_font.h (Monocraft 12px/14px Regular + 14px/20px Bold glyph atlas)
 *   - launcher/systems_icons.h (96x96 RLE alpha masks for all 12 public/systems SVGs)
 *   - launcher/pixel_icons.h (the site's 24x24 pixel icons from src/lib/icons.ts, as bit rows)
 *
 * SPDX-License-Identifier: MIT
 */

import { mkdirSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import sharp from 'sharp';
import { openChrome } from '../../tools/lib/chrome.mjs';

const HERE = dirname(fileURLToPath(import.meta.url));
const LAUNCHER_DIR = resolve(HERE, '..');
const REPO = resolve(LAUNCHER_DIR, '..');

const FONT_REGULAR_PATH = join(REPO, 'src', 'assets', 'fonts', 'monocraft-400.woff2');
const FONT_BOLD_PATH = join(REPO, 'src', 'assets', 'fonts', 'monocraft-700.woff2');
const FONT_OFL_PATH = join(REPO, 'src', 'assets', 'fonts', 'OFL.txt');
const SYSTEMS_DIR = join(REPO, 'public', 'systems');

const OUT_FONT_H = join(LAUNCHER_DIR, 'monocraft_font.h');
const OUT_ICONS_H = join(LAUNCHER_DIR, 'systems_icons.h');
const OUT_PIXEL_ICONS_H = join(LAUNCHER_DIR, 'pixel_icons.h');
const PIXEL_ICONS_TS = join(REPO, 'src', 'lib', 'icons.ts');

const CODEPOINTS = (() => {
  const list = [];
  for (let cp = 0x20; cp <= 0x7e; cp++) list.push(cp);
  // the middle dot, the times sign, the ellipsis, the arrows, the closing quote of a game's words, and Play's triangle
  list.push(0x00b7, 0x00d7, 0x2019, 0x2026, 0x2190, 0x2192, 0x25b6);
  list.sort((a, b) => a - b);
  return list;
})();

// The first four are the sizes every screen began with, each letter a whole number of pixels wide. Those after them
// are the sizes the site's rules give the screens brought over from it (launcher/catalog_ui.c, settings_ui.c), each letter's width kept to a 64th of a pixel,
// so a line is as long as its rule makes it. New sizes go at the end: the order is the order of dp_font_style.
const STYLES = [
  { enumName: 'DP_FONT_SM', prefix: 'sm', family: 'MonocraftReg', weight: 400, size: 12, whole: true },
  { enumName: 'DP_FONT_MD', prefix: 'md', family: 'MonocraftReg', weight: 400, size: 14, whole: true },
  { enumName: 'DP_FONT_MD_BOLD', prefix: 'md_bold', family: 'MonocraftBold', weight: 700, size: 14, whole: true },
  { enumName: 'DP_FONT_LG_BOLD', prefix: 'lg_bold', family: 'MonocraftBold', weight: 700, size: 20, whole: true },
  { enumName: 'DP_FONT_11', prefix: 's11', family: 'MonocraftReg', weight: 400, size: 11 },
  { enumName: 'DP_FONT_11_5', prefix: 's11_5', family: 'MonocraftReg', weight: 400, size: 11.5 },
  { enumName: 'DP_FONT_12_BOLD', prefix: 's12_bold', family: 'MonocraftBold', weight: 700, size: 12 },
  { enumName: 'DP_FONT_13_5', prefix: 's13_5', family: 'MonocraftReg', weight: 400, size: 13.5 },
  { enumName: 'DP_FONT_13_5_BOLD', prefix: 's13_5_bold', family: 'MonocraftBold', weight: 700, size: 13.5 },
  { enumName: 'DP_FONT_14', prefix: 's14', family: 'MonocraftReg', weight: 400, size: 14 },
  { enumName: 'DP_FONT_14_BOLD', prefix: 's14_bold', family: 'MonocraftBold', weight: 700, size: 14 },
  // Settings' names (.set-label) and its title (.card-title)
  { enumName: 'DP_FONT_15', prefix: 's15', family: 'MonocraftReg', weight: 400, size: 15 },
  { enumName: 'DP_FONT_24', prefix: 's24', family: 'MonocraftReg', weight: 400, size: 24 },
  // a game's page: its name (.ins-title), on a phone, its boxes' headings (.facts h3), and what an extra needs (.x-needs)
  { enumName: 'DP_FONT_30', prefix: 's30', family: 'MonocraftReg', weight: 400, size: 30 },
  { enumName: 'DP_FONT_22', prefix: 's22', family: 'MonocraftReg', weight: 400, size: 22 },
  { enumName: 'DP_FONT_16', prefix: 's16', family: 'MonocraftReg', weight: 400, size: 16 },
  { enumName: 'DP_FONT_12_5', prefix: 's12_5', family: 'MonocraftReg', weight: 400, size: 12.5 },
  // L and R beside the tabs on a narrow window (.shoulder at 560 px wide or less): a letter 7 1/3 px wide in a box 26
  // wide stands 9 1/3 px in, so this face is drawn a third of a pixel on, and a whole 9 puts it where the site's is
  { enumName: 'DP_FONT_11_BOLD_SHOULDER', prefix: 's11_bold_shoulder', family: 'MonocraftBold', weight: 700, size: 11, shift: 1 / 3 },
];

const SYSTEM_IDS = [
  'nes', 'snes', 'gb', 'gbc', 'gba', 'nds',
  'md', 'n64', 'gamecube', 'ps1', 'ps2', 'psp',
];

const ICON_SIZE = 96;

function formatByteArray(name, bytes, perLine = 24) {
  const lines = [`static const uint8_t ${name}[${bytes.length || 1}] = {`];
  if (bytes.length === 0) {
    lines.push('  0u');
  } else {
    for (let i = 0; i < bytes.length; i += perLine) {
      const slice = bytes.slice(i, i + perLine).map(b => `${b}u`).join(', ');
      lines.push(`  ${slice},`);
    }
  }
  lines.push('};');
  return lines.join('\n');
}

async function rasterizeFonts() {
  const regB64 = readFileSync(FONT_REGULAR_PATH).toString('base64');
  const boldB64 = readFileSync(FONT_BOLD_PATH).toString('base64');
  const profileDir = join(REPO, '.dreamports', 'tmp', `chrome-gen-ui-${process.pid}`);
  mkdirSync(dirname(profileDir), { recursive: true });

  const page = await openChrome({ profile: profileDir, headless: true, fresh: true });
  try {
    const payload = await page.evaluate(`(async () => {
      const regFace = new FontFace(
        'MonocraftReg',
        'url(data:font/woff2;base64,${regB64})',
        { weight: '400', style: 'normal' }
      );
      const boldFace = new FontFace(
        'MonocraftBold',
        'url(data:font/woff2;base64,${boldB64})',
        { weight: '700', style: 'normal' }
      );
      await regFace.load();
      await boldFace.load();
      document.fonts.add(regFace);
      document.fonts.add(boldFace);
      await document.fonts.ready;

      const styles = ${JSON.stringify(STYLES)};
      const codepoints = ${JSON.stringify(CODEPOINTS)};
      const W = 64, H = 64, OX = 16, BY = 44;
      const canvas = document.createElement('canvas');
      canvas.width = W;
      canvas.height = H;
      const ctx = canvas.getContext('2d', { willReadFrequently: true });

      const results = [];
      for (const st of styles) {
        const rawGlyphs = [];
        let maxAbove = 1;
        let maxBelow = 0;
        for (const cp of codepoints) {
          const ch = String.fromCodePoint(cp);
          ctx.clearRect(0, 0, W, H);
          ctx.font = st.weight + ' ' + st.size + 'px "' + st.family + '"';
          ctx.textAlign = 'left';
          ctx.textBaseline = 'alphabetic';
          ctx.fillStyle = '#ffffff';
          const metrics = ctx.measureText(ch);
          ctx.fillText(ch, OX + (st.shift ?? 0), BY);
          const img = ctx.getImageData(0, 0, W, H).data;
          let minX = W, minY = H, maxX = -1, maxY = -1;
          for (let y = 0; y < H; y++) {
            for (let x = 0; x < W; x++) {
              const a = img[(y * W + x) * 4 + 3];
              if (a > 0) {
                if (x < minX) minX = x;
                if (y < minY) minY = y;
                if (x > maxX) maxX = x;
                if (y > maxY) maxY = y;
              }
            }
          }
          const adv = st.whole ? Math.max(1, Math.round(metrics.width)) * 64 : Math.max(1, Math.round(metrics.width * 64));
          if (maxX >= minX) {
            const above = BY - minY;
            const below = (maxY + 1) - BY;
            if (above > maxAbove) maxAbove = above;
            if (below > maxBelow) maxBelow = below;
            const gw = maxX - minX + 1;
            const gh = maxY - minY + 1;
            const alpha = [];
            for (let y = minY; y <= maxY; y++) {
              for (let x = minX; x <= maxX; x++) {
                alpha.push(img[(y * W + x) * 4 + 3]);
              }
            }
            rawGlyphs.push({ cp, gw, gh, minX, minY, adv, alpha });
          } else {
            rawGlyphs.push({ cp, gw: 0, gh: 0, minX: OX, minY: BY, adv, alpha: [] });
          }
        }
        const span = maxAbove + maxBelow;
        const lineHeight = Math.max(Math.round(st.size), span);
        const baseline = maxAbove + Math.floor((lineHeight - span) / 2);
        // what a browser lays a line of this size out with: its whole-pixel ascent and descent, as Chrome rounds them
        ctx.font = st.weight + ' ' + st.size + 'px "' + st.family + '"';
        const fm = ctx.measureText('H');
        const cssAscent = Math.round(fm.fontBoundingBoxAscent);
        const cssDescent = Math.round(fm.fontBoundingBoxDescent);
        const topCanvasY = BY - baseline;
        const glyphs = rawGlyphs.map(g => ({
          cp: g.cp,
          w: g.gw,
          h: g.gh,
          x_off: g.gw > 0 ? (g.minX - OX) : 0,
          y_off: g.gw > 0 ? (g.minY - topCanvasY) : 0,
          x_adv_q6: g.adv,
          alpha: g.alpha,
        }));
        results.push({ enumName: st.enumName, prefix: st.prefix, size: st.size, weight: st.weight, lineHeight, baseline,
          cssAscent, cssDescent, glyphs });
      }
      return results;
    })()`);
    return payload;
  } finally {
    try {
      await page.close();
    } catch {
      // ignore close errors during cleanup
    }
    rmSync(profileDir, { recursive: true, force: true });
  }
}

function writeFontHeader(fontStyles) {
  const oflFirst = readFileSync(FONT_OFL_PATH, 'utf8').split('\n')[0].trim();
  const alphaBytes = [];
  const styleStructs = [];
  const glyphTables = [];

  for (const st of fontStyles) {
    const startIdx = styleStructs.length;
    const rows = [];
    for (const g of st.glyphs) {
      const off = alphaBytes.length;
      for (const a of g.alpha) alphaBytes.push(a);
      rows.push(
        `  { ${g.cp}u, ${g.w}u, ${g.h}u, ${g.x_off}, ${g.y_off}, ${g.x_adv_q6}, ${off}u },`
      );
    }
    glyphTables.push(
      `static const dp_monocraft_glyph dp_monocraft_${st.prefix}_glyphs[${st.glyphs.length}] = {\n${rows.join('\n')}\n};`
    );
    styleStructs.push({
      table: `dp_monocraft_${st.prefix}_glyphs`,
      count: st.glyphs.length,
      lineHeight: st.lineHeight,
      baseline: st.baseline,
      cssAscent: st.cssAscent,
      cssDescent: st.cssDescent,
      startIdx,
    });
  }

  const faceLines = styleStructs.map(
    s => `  { ${s.table}, ${s.count}u, ${s.lineHeight}, ${s.baseline}, ${s.cssAscent}, ${s.cssDescent} },`
  );

  const out = [
    '/*',
    ' * Baked Monocraft glyph alpha atlas generated by launcher/tools/gen-ui-assets.mjs.',
    ` * Font: ${oflFirst}`,
    ' * Licensed under the SIL Open Font License, Version 1.1 (src/assets/fonts/OFL.txt).',
    ' * Code structure SPDX-License-Identifier: MIT',
    ' */',
    '',
    '#ifndef DP_LAUNCHER_MONOCRAFT_FONT_H',
    '#define DP_LAUNCHER_MONOCRAFT_FONT_H',
    '',
    '#include <stddef.h>',
    '#include <stdint.h>',
    '',
    'typedef struct dp_monocraft_glyph {',
    '  uint32_t codepoint;',
    '  uint16_t width;',
    '  uint16_t height;',
    '  int16_t x_off;',
    '  int16_t y_off;',
    '  int16_t x_adv_q6; /* how far the pen moves on, in 64ths of a pixel */',
    '  uint32_t data_off;',
    '} dp_monocraft_glyph;',
    '',
    'typedef struct dp_monocraft_face {',
    '  const dp_monocraft_glyph *glyphs;',
    '  size_t count;',
    '  int line_height;',
    '  int baseline;    /* how far under the top a line is drawn from its letters stand */',
    '  int css_ascent;  /* the ascent and descent a browser lays a line of this size out with */',
    '  int css_descent;',
    '} dp_monocraft_face;',
    '',
    formatByteArray('dp_monocraft_alpha', alphaBytes),
    '',
    ...glyphTables,
    '',
    `static const dp_monocraft_face dp_monocraft_faces[${styleStructs.length}] = {`,
    ...faceLines,
    '};',
    '',
    '#endif',
    '',
  ].join('\n');

  writeFileSync(OUT_FONT_H, out, 'utf8');
  return { glyphCount: fontStyles[0].glyphs.length, alphaSize: alphaBytes.length };
}

function encodeRleAlpha(alphaBuf) {
  const rle = [];
  let i = 0;
  while (i < alphaBuf.length) {
    const val = alphaBuf[i];
    let run = 1;
    while (i + run < alphaBuf.length && alphaBuf[i + run] === val && run < 255) {
      run++;
    }
    rle.push(run, val);
    i += run;
  }
  let decoded = 0;
  for (let k = 0; k < rle.length; k += 2) decoded += rle[k];
  if (decoded !== alphaBuf.length) {
    throw new Error(`RLE length mismatch: ${decoded} != ${alphaBuf.length}`);
  }
  return rle;
}

async function generateSystemIconsHeader() {
  const presentSvgs = new Set(readdirSync(SYSTEMS_DIR).filter(f => f.endsWith('.svg')).map(f => f.replace(/\.svg$/, '')));
  for (const id of presentSvgs) {
    if (!SYSTEM_IDS.includes(id)) {
      throw new Error(`Unlisted SVG in public/systems/: ${id}.svg`);
    }
  }

  const allRle = [];
  const entries = [];
  for (const id of SYSTEM_IDS) {
    const svgPath = join(SYSTEMS_DIR, `${id}.svg`);
    const { data, info } = await sharp(svgPath, { density: 384 })
      .resize(ICON_SIZE, ICON_SIZE, { fit: 'contain', background: { r: 0, g: 0, b: 0, alpha: 0 } })
      .ensureAlpha()
      .raw()
      .toBuffer({ resolveWithObject: true });
    if (info.width !== ICON_SIZE || info.height !== ICON_SIZE) {
      throw new Error(`Unexpected size for ${id}.svg: ${info.width}x${info.height}`);
    }
    const alpha = new Uint8Array(ICON_SIZE * ICON_SIZE);
    let nonZero = 0;
    for (let p = 0; p < ICON_SIZE * ICON_SIZE; p++) {
      const a = data[p * 4 + 3];
      alpha[p] = a;
      if (a > 0) nonZero++;
    }
    if (nonZero === 0) throw new Error(`Rasterized ${id}.svg is completely empty`);
    const rle = encodeRleAlpha(alpha);
    const off = allRle.length;
    for (const b of rle) allRle.push(b);
    entries.push({ id, off, len: rle.length });
  }

  const entryLines = entries.map(
    e => `  { "${e.id}", ${ICON_SIZE}u, ${ICON_SIZE}u, ${e.off}u, ${e.len}u },`
  );

  const out = [
    '/*',
    ' * Baked 96x96 RLE alpha masks for console icons generated by launcher/tools/gen-ui-assets.mjs.',
    ' * Source monochrome SVGs (public/systems/<id>.svg): libretro/retroarch-assets monochrome theme (CC BY 4.0).',
    ' * Code structure SPDX-License-Identifier: MIT',
    ' */',
    '',
    '#ifndef DP_LAUNCHER_SYSTEMS_ICONS_H',
    '#define DP_LAUNCHER_SYSTEMS_ICONS_H',
    '',
    '#include <stddef.h>',
    '#include <stdint.h>',
    '',
    `#define DP_SYSTEM_ICON_SIZE ${ICON_SIZE}`,
    '',
    'typedef struct dp_system_icon_entry {',
    '  const char *id;',
    '  uint16_t width;',
    '  uint16_t height;',
    '  uint32_t rle_off;',
    '  uint32_t rle_len;',
    '} dp_system_icon_entry;',
    '',
    formatByteArray('dp_system_icons_rle', allRle),
    '',
    `static const dp_system_icon_entry dp_system_icons[${entries.length}] = {`,
    ...entryLines,
    '};',
    '',
    `#define DP_SYSTEM_ICON_COUNT ((size_t)${entries.length})`,
    '',
    '#endif',
    '',
  ].join('\n');

  writeFileSync(OUT_ICONS_H, out, 'utf8');
  return { count: entries.length, rleSize: allRle.length };
}

/*
 * The site's pixel icons (src/lib/icons.ts), each a 24 by 24 grid drawn with whole-pixel paths, as one row of bits per
 * line: bit x of a row is the square x along it.
 */
async function generatePixelIconsHeader() {
  const source = readFileSync(PIXEL_ICONS_TS, 'utf8');
  const icons = [...source.matchAll(/^\s+'?([a-z-]+)'?: \[((?:\s*"[^"]*",?)+)\],?$/gm)].map((m) => ({
    name: m[1],
    paths: [...m[2].matchAll(/"([^"]*)"/g)].map((p) => p[1]),
  }));
  if (icons.length === 0) throw new Error('found no icons in src/lib/icons.ts');
  const lines = [];
  for (const icon of icons) {
    const svg = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="24" height="24" shape-rendering="crispEdges">${
      icon.paths.map((d) => `<path d="${d}" fill="#000"/>`).join('')}</svg>`;
    const { data, info } = await sharp(Buffer.from(svg)).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
    if (info.width !== 24 || info.height !== 24) throw new Error(`${icon.name} drew at ${info.width}x${info.height}`);
    const rows = [];
    let on = 0;
    for (let y = 0; y < 24; y++) {
      let bits = 0;
      for (let x = 0; x < 24; x++) {
        if (data[(y * 24 + x) * 4 + 3] >= 128) {
          bits |= 1 << x;
          on++;
        }
      }
      rows.push(`0x${(bits >>> 0).toString(16).padStart(6, '0')}u`);
    }
    if (on === 0) throw new Error(`${icon.name} drew nothing`);
    lines.push(`  { "${icon.name}", { ${rows.join(', ')} } },`);
  }
  const out = [
    '/*',
    ' * The site\'s pixel icons (src/lib/icons.ts) as 24x24 bit rows, generated by launcher/tools/gen-ui-assets.mjs.',
    ' * Pixelarticons by Gerrit Halfmann (https://github.com/halfmage/pixelarticons), under the MIT License',
    ' * (public/licenses/pixelarticons-MIT.txt).',
    ' * Code structure SPDX-License-Identifier: MIT',
    ' */',
    '',
    '#ifndef DP_LAUNCHER_PIXEL_ICONS_H',
    '#define DP_LAUNCHER_PIXEL_ICONS_H',
    '',
    '#include <stdint.h>',
    '',
    'typedef struct dp_pixel_icon_entry {',
    '  const char *name;',
    '  uint32_t rows[24]; /* bit x of a row is the square x along it */',
    '} dp_pixel_icon_entry;',
    '',
    `static const dp_pixel_icon_entry dp_pixel_icons[${icons.length}] = {`,
    ...lines,
    '};',
    '',
    `#define DP_PIXEL_ICON_COUNT ${icons.length}`,
    '',
    '#endif',
    '',
  ].join('\n');
  writeFileSync(OUT_PIXEL_ICONS_H, out, 'utf8');
  return icons.length;
}

const fontStyles = await rasterizeFonts();
const fontStats = writeFontHeader(fontStyles);
const iconStats = await generateSystemIconsHeader();
const pixelIconCount = await generatePixelIconsHeader();
console.log(
  `generated monocraft_font.h (${fontStats.glyphCount} glyphs x ${fontStyles.length} styles, ${fontStats.alphaSize} alpha bytes), ` +
  `systems_icons.h (${iconStats.count} icons at ${ICON_SIZE}x${ICON_SIZE}, ${iconStats.rleSize} RLE bytes) ` +
  `and pixel_icons.h (${pixelIconCount} icons at 24x24)`
);
