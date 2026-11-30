// npm run test:capture-window: tries the capture's window (tools/capture/) in a real browser, with a stand-in for the
// tool behind it, so it needs no emulator and no copy of any game. A person who has never seen it has to know what it's
// for before anything plays, and it must never wait for good on a tool that failed or has gone, as it once did on
// "Finding the best moments…" (#2133).

import { join } from 'node:path';
import { LOCAL } from '../lib/paths.mjs';
import { serveRepository } from '../lib/server.mjs';
import { openChrome, go, until } from '../lib/chrome.mjs';
import { consoleOf } from '../consoles.mjs';

const wait = ms => new Promise(resolve => setTimeout(resolve, ms));
const failures = [];
const check = (ok, what) => {
  console.log(`  ${ok ? 'ok' : 'FAILED'}: ${what}`);
  if (!ok) failures.push(what);
};

const machine = consoleOf('made-up'), [WIDTH, HEIGHT] = machine.screen, MOMENT = 10;
// a picture that changes each frame, as play does
const picture = frame => Buffer.from(Uint16Array.from({ length: WIDTH * HEIGHT }, (_, i) => (i + frame * 7) & 0x7FFF).buffer);
const WONT = 'The original didn\'t draw frame 7 the same way again, so these moments can\'t be trusted.';

// what the tool answers (tools/capture.mjs), with `finish` set to how it ends this time
const tool = { frames: 0, finish: 'found', chosen: null, asked: 0 };
const json = (response, value) => {
  response.writeHead(200, { 'content-type': 'application/json' });
  response.end(JSON.stringify(value));
};
async function answer(request, response, path) {
  if (!path.startsWith('/capture/')) return false;
  const step = path.slice('/capture/'.length);
  if (step === 'console') json(response, { id: machine.id, screen: machine.screen, frame: machine.frame, sound: machine.sound, keys: machine.keys });
  else if (step === 'about') json(response, { name: 'Made-up Game', choosing: false });
  else if (step === 'state') json(response, { idle: 0, finding: 0.5 });
  else if (step === 'frame') {
    response.writeHead(200, { 'content-type': 'application/octet-stream' });
    response.end(picture(tool.frames++));
  } else if (step === 'finish') {
    tool.asked++;
    // long enough for the page to ask how far it is
    await wait(1200);
    // the tool has ended, and its server with it
    if (tool.finish === 'gone') server.close();
    else if (tool.finish === 'wont') {
      response.writeHead(500, { 'content-type': 'text/plain; charset=utf-8' });
      response.end(WONT);
    } else json(response, tool.finish === 'none' ? [] : [{ frames: MOMENT, size: machine.screen, last: false }, { frames: MOMENT, size: machine.screen, last: true }]);
  } else if (step === 'moment/0' || step === 'moment/1') {
    response.writeHead(200, { 'content-type': 'application/octet-stream' });
    response.end(Buffer.concat(Array.from({ length: MOMENT }, (_, frame) => picture(frame))));
  } else if (step === 'choose/0') {
    tool.chosen = 0;
    json(response, true);
  } else return false;
  return true;
}

const server = await serveRepository({ answer });
let page;
try {
  page = await openChrome({ profile: join(LOCAL, 'chrome', 'capture-window-test'), headless: true });
  const where = () => page.evaluate('__capture.where()');
  const text = id => page.evaluate(`document.getElementById('${id}').innerText`);
  const shown = id => page.evaluate(`!document.getElementById('${id}').hidden`);
  const reaches = (phase, ms = 8000) => until(page, `window.__capture?.where().phase === '${phase}'`, `the window to show "${phase}"`, ms).then(() => true, () => false);
  const key = async name => {
    for (const type of ['keyDown', 'keyUp']) await page.send('Input.dispatchKeyEvent', { type, code: name, key: name });
  };
  const open = async () => {
    await go(page, `${server.url}/tools/capture/index.html`);
    return reaches('intro');
  };
  const finish = async how => {
    tool.finish = how;
    await key('Escape');
  };

  console.log('The capture\'s window');
  check(await open(), 'it opens on what it\'s for, not on the game');
  const intro = await text('intro');
  check(intro.includes('Made-up Game') && /card/.test(intro) && /Finish/.test(intro) && /Choose/i.test(intro), 'which names the game and says what to do: play, finish, choose');
  check(/Start playing/.test(intro) && (await page.evaluate(`document.querySelectorAll('#intro .keys kbd').length`)) > 0, 'with the keys and a button that starts it');
  await wait(800);
  check(tool.frames === 0, 'and nothing plays until the person starts it');

  await key('Enter');
  check(await reaches('play') && await shown('screen'), 'Enter starts the game');
  await until(page, '__capture.where().played > 20', 'the game to play', 8000).catch(() => {});
  check(tool.frames > 20, `which plays: ${tool.frames} frames`);

  await finish('wont');
  await until(page, `/\\d+%/.test(__capture.where().waiting)`, 'how far finding the moments is', 4000).then(() => check(true, 'finishing says how far finding the moments has got'), () => check(false, 'finishing says how far finding the moments has got'));
  check(await reaches('play'), 'a tool that couldn\'t find the moments sends the person back to the game');
  check((await where()).said.includes(WONT), `and the window says why: ${(await where()).said}`);

  await finish('none');
  check(await reaches('play') && /Nothing to choose from yet/.test((await where()).said), 'with too little played it says to play a few seconds');

  await finish('found');
  check(await reaches('choose') && (await where()).moments === 2, 'with moments found it shows them to choose from');
  const lasts = await page.evaluate(`[...document.querySelectorAll('.moment')].map(m => [m.classList.contains('last'), m.getAttribute('aria-label'), getComputedStyle(m, '::after').content])`);
  check(!lasts[0][0] && lasts[1][0] && /last seconds you played/.test(lasts[1][1]) && /last seconds you played/.test(lasts[1][2]), `and the last seconds played come after them, named on their picture: ${lasts[1][1]}`);
  await page.evaluate(`document.querySelector('.moment').click()`);
  await until(page, `__capture.where().waiting.startsWith('Keeping')`, 'the choice', 4000).catch(() => {});
  check(tool.chosen === 0, 'and the one chosen reaches the tool');

  check(await open(), 'opened again');
  await page.evaluate('__capture.start()');
  await reaches('play');
  await finish('gone');
  const gone = await until(page, `/stopped/.test(__capture.where().waiting)`, 'the window to say the tool stopped', 8000).then(() => true, () => false);
  check(gone, `a tool that has gone is said to have stopped, and nothing waits for it${gone ? '' : `: ${JSON.stringify(await where())}, asked ${tool.asked} times`}`);
} finally {
  await page?.close();
  await server.close();
}

console.log(failures.length ? `\n${failures.length} failed` : '\nThe capture\'s window does what it should.');
process.exit(failures.length ? 1 : 0);
