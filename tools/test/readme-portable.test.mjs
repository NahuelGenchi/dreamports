// Tests forge-portable README generation for Dreamports and console kits (tools/readme.mjs).
import assert from 'node:assert/strict';
import { test } from 'node:test';
import {
  GAME_STATUS_END,
  GAME_STATUS_START,
  KIT_SHARED_END,
  KIT_SHARED_START,
  gameReadme,
  kitReadme,
  table,
} from '../readme.mjs';

const sampleDreamport = {
  game: 'pixel-quest',
  name: 'pixel-quest',
  language: 'js',
  proof: { ported: { percent: 12.5 }, gameplay: { percent: 25, proven: 1, total: 4 } },
  versions: [
    { name: 'pixel-quest/c', language: 'c', proof: { ported: { percent: 50 }, gameplay: { percent: 50, proven: 2, total: 4 } } },
  ],
  entry: {
    title: 'Pixel Quest Dreamport',
    platform: 'Game Boy Advance',
    summary: 'A classic adventure in your browser.',
    needs: 'A Pixel Quest (USA) ROM (.gba)',
    issue: 42,
    lead: 'alice',
    team: ['bob'],
    ownCopy: { links: [{ label: 'Play', href: 'https://dreamports.net/play/pixel-quest/', icon: 'play' }] },
  },
};

test('gameReadme creates a forge-portable README with C primary map and folded JS map', () => {
  const md = gameReadme(sampleDreamport, null, { tier: 'codeberg' });
  assert.ok(md.startsWith('# Pixel Quest Dreamport\n'));
  assert.ok(md.includes(GAME_STATUS_START) && md.includes(GAME_STATUS_END));
  assert.ok(md.includes('](../../docs/progress/pixel-quest-c.svg)'));
  assert.ok(md.includes('<details>\n<summary>JavaScript version: code ported 12.5%, gameplay proven 25%</summary>'));
  assert.ok(md.includes('](../../docs/progress/pixel-quest.svg)'));
  assert.ok(md.includes('[alice](https://codeberg.org/alice), with [bob](https://codeberg.org/bob)'));
  assert.ok(md.includes('[Tracking issue #42](https://codeberg.org/dreamports/dreamports/issues/42)'));
});

test('gameReadme preserves hand-written prose and replaces only the marker block on update', () => {
  const handWritten = '# Custom Header\n\nKeep every word here.\n';
  const first = gameReadme(sampleDreamport, handWritten, { tier: 'radicle' });
  assert.ok(first.startsWith(handWritten));
  assert.ok(first.includes('Lead: alice, with bob'));
  assert.ok(first.includes('app.radicle.xyz/nodes/iris.radicle.xyz/rad:'));

  const updated = gameReadme({
    ...sampleDreamport,
    versions: [{ name: 'pixel-quest/c', language: 'c', proof: { ported: { percent: 75 }, gameplay: { percent: 75, proven: 3, total: 4 } } }],
  }, first, { tier: 'radicle' });
  assert.ok(updated.startsWith(handWritten));
  assert.equal(updated.split(GAME_STATUS_START).length, 2, 'marker block appears once');
  assert.ok(updated.includes('| C | [`c/`](c/) | 75% | 75% (3 of 4 parts) |'));
});

test('kitReadme embeds shared map with relative depth for root and nested kit READMEs', () => {
  const drawn = { alt: 'GBA shared code map', svg: '<svg/>' };
  const gba = kitReadme({ id: 'gba' }, '# GBA kit\n\nBody.\n', 'kit/gba/README.md', drawn);
  assert.ok(gba.includes(`${KIT_SHARED_START}\n\n![GBA shared code map](../../docs/progress/shared.gba.svg)\n\n${KIT_SHARED_END}`));

  const ps1 = kitReadme({ id: 'ps1' }, '# PS1 kit\n\nBody.\n', 'kit/ps1/c/README.md', { alt: 'PS1 shared code map', svg: '<svg/>' });
  assert.ok(ps1.includes(`${KIT_SHARED_START}\n\n![PS1 shared code map](../../../docs/progress/shared.ps1.svg)\n\n${KIT_SHARED_END}`));

  // Idempotent re-run replaces the block in place
  const again = kitReadme({ id: 'ps1' }, ps1, 'kit/ps1/c/README.md', { alt: 'PS1 updated', svg: '<svg/>' });
  assert.equal(again.split(KIT_SHARED_START).length, 2);
  assert.ok(again.includes('![PS1 updated](../../../docs/progress/shared.ps1.svg)'));
});

test('table links Code ported to in-repo game README and respects active forge for profiles', () => {
  const rows = table([sampleDreamport], undefined, { tier: 'radicle' });
  assert.ok(rows.includes('[50%](../games/pixel-quest/README.md)'));
  assert.ok(rows.includes('[50%, 2 of 4 parts](../docs/progress/pixel-quest-c.svg)'));
  assert.ok(rows.includes('| alice, with bob |'));
  assert.ok(!rows.includes('https://github.com/'));
});

test('gameReadme accepts Radicle hex issue IDs cleanly', () => {
  const radDreamport = {
    ...sampleDreamport,
    entry: { ...sampleDreamport.entry, issue: 'a1b2c3d4e5f6' },
  };
  const md = gameReadme(radDreamport, null, { tier: 'radicle' });
  assert.ok(md.includes('[Tracking issue #a1b2c3d4e5f6](https://app.radicle.xyz/nodes/iris.radicle.xyz/rad:'));
});
