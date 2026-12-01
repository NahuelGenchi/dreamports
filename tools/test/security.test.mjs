// Security regression tests for the site sanitizer, static achievements parser, CSP headers,
// local proof server, CUE path containment, and Windows build directory selection.
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { mkdtempSync, mkdirSync, readdirSync, readFileSync, rmSync, symlinkSync, writeFileSync } from 'node:fs';
import { request as httpRequest } from 'node:http';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { after, test } from 'node:test';
import { parseAchievementsList } from '../../src/lib/achievements-parse.mjs';
import { sanitizeProseHtml, unsafeMarkdownIn } from '../../src/lib/sanitize.mjs';
import { windowsBaseDir } from '../gba/windows.mjs';
import { copyFiles } from '../lib/read-copy.mjs';
import { serveRepository } from '../lib/server.mjs';

const work = mkdtempSync(join(tmpdir(), 'dreamports-sec-'));
after(() => rmSync(work, { recursive: true, force: true }));

test('sanitizeProseHtml strips active HTML, handlers, and unsafe URLs while keeping safe prose', () => {
  const dirty = [
    '<h2 id="intro" onclick="alert(1)">Hello</h2>',
    '<p>Read <a href="https://dreamports.net/about/" title="About" onmouseover="evil()">about</a> ',
    'or <a href="javascript:alert(1)">bad</a> ',
    'or <a href="&#106;avascript:alert(1)">entity</a> ',
    'or <a href="//evil.example/x">proto-rel</a>.</p>',
    '<script>alert(1)</script><svg onload="alert(2)"><script>x</script></svg><iframe src="https://evil.example"></iframe>',
    '<img src="x" onerror="alert(3)">',
  ].join('');
  const clean = sanitizeProseHtml(dirty);
  assert.ok(clean.includes('<h2 id="intro">Hello</h2>'));
  assert.ok(clean.includes('<a href="https://dreamports.net/about/" title="About">about</a>'));
  assert.ok(!/script|svg|iframe|img|onclick|onmouseover|onerror|javascript:|evil\.example/i.test(clean), clean);
});

test('unsafeMarkdownIn blocks raw HTML and javascript links while allowing normal prose and code', () => {
  assert.deepEqual(unsafeMarkdownIn('---\ntitle: Test\n---\n\nProgress is <1% right now. Use `<div>` in code.\n\n```html\n<script>x</script>\n```\n'), []);
  assert.ok(unsafeMarkdownIn('---\ntitle: Test\n---\n\nHello <img src=x onerror=alert(1)>').length > 0);
  assert.ok(unsafeMarkdownIn('---\ntitle: Test\n---\n\nClick [here](javascript:alert(1))').length > 0);
});

test('parseAchievementsList reads real game lists as static data and rejects executable JS', () => {
  const real = readFileSync('games/sonic-advance/src/achievements/list.js', 'utf8');
  const items = parseAchievementsList(real, 'sonic-advance');
  assert.ok(items.length >= 20);
  assert.equal(items[0].id, 'hundred-rings');
  assert.equal(items.some(a => a.beaten === true), true);

  assert.throws(() => parseAchievementsList('export const ACHIEVEMENTS = [{ id: "a", title: alert(1), description: "x" }];'), /static string/);
  assert.throws(() => parseAchievementsList('export const ACHIEVEMENTS = [{ id: "../bad", title: "x", description: "y" }];'), /invalid achievement id/);
  assert.throws(() => parseAchievementsList('export const ACHIEVEMENTS = [{ id: "a", title: "x", description: "y", evil: "z" }];'), /unexpected achievement field/);
  assert.throws(() => parseAchievementsList('export const ACHIEVEMENTS = [{ id: "a", title: "x", description: "y" }, { id: "a", title: "x2", description: "y2" }];'), /duplicate achievement id/);
});

test('public/_headers enforces strict CSP and matches every inline script in games/', () => {
  const headers = readFileSync('public/_headers', 'utf8');
  const [siteBlock, playBlock] = headers.split(/^\/play\/\*$/m);
  assert.ok(siteBlock && playBlock, 'both /* and /play/* rules exist');
  assert.match(siteBlock, /X-Frame-Options:\s*DENY/);
  assert.match(siteBlock, /frame-ancestors 'none'/);
  assert.doesNotMatch(siteBlock, /script-src[^;\n]*'unsafe-inline'/);
  assert.match(playBlock, /!\s*X-Frame-Options/);
  assert.match(playBlock, /X-Frame-Options:\s*SAMEORIGIN/);
  assert.match(playBlock, /!\s*Content-Security-Policy/);
  assert.match(playBlock, /frame-ancestors 'self'/);
  assert.match(playBlock, /connect-src 'self' https:\/\/challenges\.cloudflare\.com/);
  assert.doesNotMatch(playBlock, /script-src[^;\n]*'unsafe-inline'/);

  // Every inline <script> in games/**/*.html must have its SHA-256 listed in /play/* CSP
  const walkHtml = (dir, out = []) => {
    for (const entry of readdirSync(dir, { withFileTypes: true })) {
      if (entry.name.startsWith('.')) continue;
      const full = join(dir, entry.name);
      if (entry.isDirectory()) walkHtml(full, out);
      else if (entry.name.endsWith('.html')) out.push(full);
    }
    return out;
  };
  for (const file of walkHtml('games')) {
    const html = readFileSync(file, 'utf8');
    for (const match of html.matchAll(/<script(?![^>]*\bsrc=)[^>]*>([\s\S]*?)<\/script>/gi)) {
      const hash = `'sha256-${createHash('sha256').update(match[1], 'utf8').digest('base64')}'`;
      assert.ok(playBlock.includes(hash), `${file} inline script hash ${hash} missing from public/_headers /play/* CSP`);
    }
  }
});

test('local proof server blocks Host rebinding, malformed URLs, and symlink escapes', async () => {
  const root = join(work, 'www');
  const outside = join(work, 'secret.txt');
  mkdirSync(root, { recursive: true });
  writeFileSync(join(root, 'hello.txt'), 'ok');
  writeFileSync(join(root, '.env'), 'SECRET=1');
  writeFileSync(outside, 'TOP_SECRET');
  symlinkSync(outside, join(root, 'escape.txt'));
  symlinkSync(join(root, '.env'), join(root, 'dotlink.txt'));

  const server = await serveRepository({ root });
  const port = Number(new URL(server.url).port);
  const rawGet = (path, host) => new Promise((resolve, reject) => {
    const req = httpRequest({ hostname: '127.0.0.1', port, path, headers: host ? { Host: host } : {} }, res => {
      let body = '';
      res.on('data', chunk => { body += chunk; });
      res.on('end', () => resolve({ status: res.statusCode, headers: res.headers, body }));
    });
    req.on('error', reject);
    req.end();
  });

  try {
    const ok = await rawGet('/hello.txt', `127.0.0.1:${port}`);
    assert.equal(ok.status, 200);
    assert.equal(ok.body, 'ok');
    assert.equal(ok.headers['x-content-type-options'], 'nosniff');
    assert.equal(ok.headers['cross-origin-resource-policy'], 'same-origin');

    const rebind = await rawGet('/hello.txt', 'evil.example');
    assert.equal(rebind.status, 403);

    const badPct = await rawGet('/%E0%A4%A', `127.0.0.1:${port}`);
    assert.equal(badPct.status, 400);

    const escaped = await rawGet('/escape.txt', `127.0.0.1:${port}`);
    assert.equal(escaped.status, 404);
    assert.ok(!escaped.body.includes('TOP_SECRET'));

    const dotlink = await rawGet('/dotlink.txt', `127.0.0.1:${port}`);
    assert.equal(dotlink.status, 404);
    assert.ok(!dotlink.body.includes('SECRET=1'));
  } finally {
    await server.close();
  }
});

test('copyFiles blocks CUE path traversal out of the cue directory', async () => {
  const dir = join(work, 'disc');
  mkdirSync(dir, { recursive: true });
  writeFileSync(join(work, 'outside.bin'), Buffer.alloc(16));
  const cue = join(dir, 'evil.cue');
  writeFileSync(cue, 'FILE "../outside.bin" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n');
  assert.deepEqual(await copyFiles(cue), [cue]);
});

test('windowsBaseDir prefers per-user ASCII LOCALAPPDATA over shared ProgramData', () => {
  assert.equal(windowsBaseDir({ LOCALAPPDATA: 'C:\\Users\\alice\\AppData\\Local', ProgramData: 'C:\\ProgramData' }), join('C:\\Users\\alice\\AppData\\Local', 'dreamports'));
  assert.equal(windowsBaseDir({ LOCALAPPDATA: 'C:\\Users\\josé\\AppData\\Local', ProgramData: 'C:\\ProgramData' }), 'C:\\ProgramData');
});

test('Worker enforces OAuth POST/Origin/link binding, constant-time REPORTS_KEY, Turnstile-before-unpack, and achievement ID allowlist', async () => {
  const { build } = await import('esbuild');
  const out = join(work, 'worker-bundle.mjs');
  await build({
    entryPoints: ['worker/index.ts'],
    bundle: true,
    format: 'esm',
    platform: 'browser',
    outfile: out,
  });
  const worker = (await import(`file://${out}`)).default;

  // Minimal in-memory D1 mock sufficient for auth/reports/achievements security paths
  const state = {
    signedInPlayer: null,
    dbQueries: [],
    achievementInserts: [],
  };
  const makeStmt = (sql, binds = []) => ({
    bind(...args) { return makeStmt(sql, args); },
    async first(col) {
      state.dbQueries.push({ sql, binds });
      if (sql.includes('FROM sessions s JOIN players p')) return state.signedInPlayer;
      if (sql.includes('SELECT player FROM ways')) return null;
      if (sql.includes('COUNT(*)') || sql.includes('SUM(bytes)')) return col ? 0 : { n: 0 };
      return null;
    },
    async all() {
      state.dbQueries.push({ sql, binds });
      if (sql.includes('FROM reports')) return { results: [] };
      if (sql.includes('FROM achievements')) return { results: [] };
      if (sql.includes('FROM ways')) return { results: [] };
      return { results: [] };
    },
    async run() {
      state.dbQueries.push({ sql, binds });
      if (sql.includes('INSERT INTO achievements')) state.achievementInserts.push(binds);
      return { meta: { changes: 1 } };
    },
  });
  const db = {
    prepare(sql) { return makeStmt(sql); },
    async batch(stmts) {
      const results = [];
      for (const s of stmts) {
        const res = await s.all();
        results.push(res);
      }
      return results;
    },
  };
  const assets = {
    async fetch(req) {
      const u = req instanceof URL ? req : new URL(typeof req === 'string' ? req : req.url);
      if (u.pathname === '/achievements/sonic-advance.json') {
        return new Response(JSON.stringify([{ id: 'hundred-rings', title: 'Hundred Rings', description: 'Hold 100 rings' }]), {
          headers: { 'Content-Type': 'application/json' },
        });
      }
      return new Response('Not found', { status: 404 });
    },
  };
  const env = {
    ASSETS: assets,
    DB: db,
    GITHUB_CLIENT_ID: 'gh-client-id',
    GITHUB_CLIENT_SECRET: 'gh-client-secret',
    TURNSTILE_SECRET: 'real-secret-value',
    REPORTS_KEY: '0123456789abcdef0123456789abcdef',
  };
  const SESSION_COOKIE = '__Host-dreamports=' + 'A'.repeat(43);

  // 1. OAuth start rejects GET (405) and cross-site POST (403)
  const getStart = await worker.fetch(new Request('https://dreamports.net/api/oauth/github/start', { method: 'GET' }), env);
  assert.equal(getStart.status, 405);
  assert.equal(getStart.headers.get('Allow'), 'POST');

  const crossOriginStart = await worker.fetch(new Request('https://dreamports.net/api/oauth/github/start', {
    method: 'POST',
    headers: { Origin: 'https://evil.example' },
  }), env);
  assert.equal(crossOriginStart.status, 403);

  // 2. OAuth link start requires an active session
  state.signedInPlayer = null;
  const linkSignedOut = await worker.fetch(new Request('https://dreamports.net/api/oauth/github/start?link', {
    method: 'POST',
    headers: { Origin: 'https://dreamports.net' },
  }), env);
  assert.equal(linkSignedOut.status, 303);
  assert.match(linkSignedOut.headers.get('Location'), /trouble=expired/);

  // 3. OAuth link start binds player ID, and callback fails closed if session changed
  state.signedInPlayer = { id: 'playerA_123456789012', name: 'alice', public: 0, created: 1700000000000 };
  const linkStart = await worker.fetch(new Request('https://dreamports.net/api/oauth/github/start?link', {
    method: 'POST',
    headers: { Origin: 'https://dreamports.net', Cookie: SESSION_COOKIE },
  }), env);
  assert.equal(linkStart.status, 303);
  assert.equal(linkStart.headers.get('Referrer-Policy'), 'no-referrer');
  const setCookie = linkStart.headers.get('Set-Cookie');
  const flightCookie = setCookie.split(';')[0];
  const stateParam = new URL(linkStart.headers.get('Location')).searchParams.get('state');
  assert.ok(flightCookie.includes('.1.playerA_123456789012'), 'link cookie binds player id');

  const realFetch = globalThis.fetch;
  try {
    // Mock GitHub token + user responses for callback
    globalThis.fetch = async (input) => {
      const target = String(input);
      if (target.includes('github.com/login/oauth/access_token')) return new Response(JSON.stringify({ access_token: 'tok' }));
      if (target.includes('api.github.com/user')) return new Response(JSON.stringify({ id: 99999 }));
      if (target.includes('challenges.cloudflare.com/turnstile/v0/siteverify')) {
        return new Response(JSON.stringify({ success: true, hostname: 'evil.example' }));
      }
      throw new Error(`Unexpected fetch: ${target}`);
    };

    // Session expired or switched before callback: MUST fail closed with trouble=expired, never sign in/up
    state.signedInPlayer = { id: 'playerB_987654321098', name: 'bob', public: 0, created: 1700000000000 };
    const linkMismatch = await worker.fetch(new Request(`https://dreamports.net/api/oauth/github/callback?code=abc&state=${stateParam}`, {
      method: 'GET',
      headers: { Cookie: `${SESSION_COOKIE}; ${flightCookie}` },
    }), env);
    assert.equal(linkMismatch.status, 302);
    assert.match(linkMismatch.headers.get('Location'), /trouble=expired/);

    // 4. REPORTS_KEY cannot bypass Origin check on non-GET /api/* routes
    const bypassAttempt = await worker.fetch(new Request('https://dreamports.net/api/sign-out', {
      method: 'POST',
      headers: { Origin: 'https://evil.example', Authorization: `Bearer ${env.REPORTS_KEY}` },
    }), env);
    assert.equal(bypassAttempt.status, 403);

    // 5. GET /api/reports requires valid REPORTS_KEY
    const badKey = await worker.fetch(new Request('https://dreamports.net/api/reports', {
      headers: { Authorization: 'Bearer wrong-key' },
    }), env);
    assert.equal(badKey.status, 404);
    const goodKey = await worker.fetch(new Request('https://dreamports.net/api/reports', {
      headers: { Authorization: `Bearer ${env.REPORTS_KEY}` },
    }), env);
    assert.equal(goodKey.status, 200);

    // 6. POST /api/reports rejects oversized Content-Length immediately (413)
    const tooBig = await worker.fetch(new Request('https://dreamports.net/api/reports', {
      method: 'POST',
      headers: { Origin: 'https://dreamports.net', 'Content-Length': '999999999' },
      body: '{}',
    }), env);
    assert.equal(tooBig.status, 413);

    // 7. POST /api/reports rejects mismatched Turnstile hostname (403) BEFORE unpacking saves
    const badHostReport = await worker.fetch(new Request('https://dreamports.net/api/reports', {
      method: 'POST',
      headers: { Origin: 'https://dreamports.net', 'Content-Type': 'application/json' },
      body: JSON.stringify({
        token: 'some-token',
        report: {
          game: 'sonic-advance/c',
          reason: 'looked',
          frames: 600,
          buttons: ['A'],
          held: '0.0,1e.1',
          saves: [{ key: 'made-up', packed: 'AAAA' }],
        },
      }),
    }), env);
    assert.equal(badHostReport.status, 403);

    // 8. POST /api/achievements rejects unknown achievement IDs and accepts known ones
    state.signedInPlayer = { id: 'playerA_123456789012', name: 'alice', public: 0, created: 1700000000000 };
    const fakeAch = await worker.fetch(new Request('https://dreamports.net/api/achievements', {
      method: 'POST',
      headers: { Origin: 'https://dreamports.net', Cookie: SESSION_COOKIE, 'Content-Type': 'application/json' },
      body: JSON.stringify({ game: 'sonic-advance', earned: { 'not-a-real-achievement': Date.now() } }),
    }), env);
    assert.equal(fakeAch.status, 200);
    assert.equal((await fakeAch.json()).saved, 0);

    const realAch = await worker.fetch(new Request('https://dreamports.net/api/achievements', {
      method: 'POST',
      headers: { Origin: 'https://dreamports.net', Cookie: SESSION_COOKIE, 'Content-Type': 'application/json' },
      body: JSON.stringify({ game: 'sonic-advance', earned: { 'hundred-rings': Date.now() } }),
    }), env);
    assert.equal(realAch.status, 200);
    assert.equal((await realAch.json()).saved, 1);

    // 9. Steam OpenID callback without valid openid.ns is rejected
    const steamStart = await worker.fetch(new Request('https://dreamports.net/api/oauth/steam/start', {
      method: 'POST',
      headers: { Origin: 'https://dreamports.net' },
    }), env);
    const steamCookie = steamStart.headers.get('Set-Cookie').split(';')[0];
    const steamReturnTo = new URL(steamStart.headers.get('Location')).searchParams.get('openid.return_to');
    const steamState = new URL(steamReturnTo).searchParams.get('state');
    const badSteam = await worker.fetch(new Request(
      `https://dreamports.net/api/oauth/steam/callback?state=${steamState}&openid.ns=http://evil.example&openid.mode=id_res&openid.op_endpoint=https://steamcommunity.com/openid/login&openid.return_to=${encodeURIComponent(steamReturnTo)}&openid.claimed_id=https://steamcommunity.com/openid/id/76561198000000000&openid.identity=https://steamcommunity.com/openid/id/76561198000000000&openid.signed=op_endpoint,claimed_id,identity,return_to,response_nonce&openid.response_nonce=1`,
      { headers: { Cookie: steamCookie } },
    ), env);
    assert.equal(badSteam.status, 302);
    assert.match(badSteam.headers.get('Location'), /trouble=failed/);
  } finally {
    globalThis.fetch = realFetch;
  }
});
