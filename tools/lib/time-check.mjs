// A frame's instructions as the original ran them and as a Dreamport's clock was told them, side by side, for `prove
// --time` (tools/prove.mjs). A game made the stricter way does the work of a run of the original's instructions in C,
// then says which they were (kit/gba/c/clock.c, gba_clock_run): a run it doesn't say leaves the clock short of the
// console's time, and one it says wrong puts it somewhere else. Each side gives the frame's instructions in the
// cartridge and the work memory, three 32-bit words each: the address (+1 for Thumb code) and the cycle it started at
// from power-on, low word first (tools/gba/original.c, DP_TIME; kit/gba/c/native.c, DP_TIME_CLOCK).

// how far ahead in the original's a told instruction is looked for, and how many after it have to follow it there too,
// so a run's first instruction isn't taken for the same address on another way through a loop
const FOLLOWING = 3;

/** The words of a file of instructions as a list: where each is, odd in Thumb code, and when it started. */
export function instructionsOf(words) {
  const list = [];
  for (let i = 0; i + 2 < words.length; i += 3) list.push({ at: words[i] >>> 0, when: (words[i + 1] >>> 0) + (words[i + 2] >>> 0) * 2 ** 32 });
  return list;
}

/**
 * The two frames compared, an instruction at a time: the original's that the clock wasn't told, by the function they're
 * in, the first the clock was told where the original went somewhere else, and the first both have that the clock
 * starts at another cycle. `functionOf(address)` names the function an address is in: { key, name }, or null.
 */
export function compareTimes(original, told, functionOf = () => null) {
  // where each address comes in the original's, in order, to find a told instruction ahead of where the two are
  const places = new Map();
  original.forEach(({ at }, i) => {
    if (!places.has(at)) places.set(at, []);
    places.get(at).push(i);
  });
  const ahead = (at, from) => {
    const list = places.get(at);
    if (!list) return -1;
    let low = 0, high = list.length;
    while (low < high) {
      const middle = (low + high) >> 1;
      if (list[middle] < from) low = middle + 1;
      else high = middle;
    }
    return low < list.length ? list[low] : -1;
  };
  const follows = (i, j) => {
    for (let n = 1; n < FOLLOWING; n++) {
      if (j + n >= told.length || i + n >= original.length) return true;
      if (original[i + n].at !== told[j + n].at) return false;
    }
    return true;
  };
  const untimed = new Map(), add = (from, to) => {
    // the original's instructions from `from` up to `to` that the clock wasn't told, each to its function, with the
    // cycles until the next one started
    let stretch = null;
    for (let i = from; i < to; i++) {
      const f = functionOf(original[i].at & ~1);
      const key = f?.key ?? (original[i].at >>> 24 === 8 ? 'outside the code map, in the cartridge' : 'outside the code map, in the work memory');
      if (!untimed.has(key)) untimed.set(key, { function: f, where: key, instructions: 0, cycles: 0, stretches: 0 });
      const kept = untimed.get(key);
      kept.instructions++;
      kept.cycles += (i + 1 < original.length ? original[i + 1].when : original[i].when + 1) - original[i].when;
      if (stretch !== key) kept.stretches++;
      stretch = key;
    }
  };
  let i = 0, j = 0, both = 0, elsewhere = null, earlier = null, timedUntil = null;
  while (i < original.length && j < told.length) {
    if (original[i].at === told[j].at) {
      if (!earlier && original[i].when !== told[j].when) earlier = { at: original[i].at, original: original[i].when, told: told[j].when, index: both };
      both++;
      i++;
      j++;
      continue;
    }
    let k = ahead(told[j].at, i);
    while (k >= 0 && !follows(k, j)) k = ahead(told[j].at, k + 1);
    if (k >= 0) {
      if (timedUntil === null) timedUntil = i;
      add(i, k);
      i = k;
      continue;
    }
    // told what the original doesn't run from here: a run said wrong
    if (!elsewhere) elsewhere = { after: j ? told[j - 1].at : null, told: told[j].at, original: original[i].at, index: j };
    j++;
  }
  if (i < original.length) add(i, original.length);
  const extra = told.length - j;
  return {
    original: original.length,
    told: told.length,
    both,
    extra,
    untimed: [...untimed.values()].sort((a, b) => b.cycles - a.cycles),
    elsewhere,
    earlier,
    firstUntimed: timedUntil === null ? null : original[timedUntil],
    originalEnd: original.length ? original[original.length - 1].when : null,
    toldEnd: told.length ? told[told.length - 1].when : null,
    frameStart: original.length ? original[0].when : null,
  };
}

const address = at => `0x${(at >>> 0).toString(16).toUpperCase().padStart(8, '0')}`;
const named = (at, functionOf) => {
  const f = functionOf(at & ~1);
  return f ? `${address(at & ~1)} (${f.name ?? address(f.address)})` : address(at & ~1);
};

/** The comparison in plain lines, for the terminal. */
export function describeTimes(compared, frame, functionOf = () => null, shown = 20) {
  const lines = [];
  const { original, told, both, extra, untimed, elsewhere, earlier, firstUntimed } = compared;
  lines.push(`Frame ${frame}: the original ran ${original.toLocaleString('en-US')} instructions in the cartridge and the work memory, and the clock was told ${both.toLocaleString('en-US')} of them in the same order${told > both ? `, and ${(told - both).toLocaleString('en-US')} it didn't run there` : ''}.`);
  if (compared.originalEnd !== null && compared.toldEnd !== null) {
    const start = compared.frameStart;
    lines.push(`Its last such instruction starts ${(compared.originalEnd - start).toLocaleString('en-US')} cycles into the frame in the original, and the clock's ${(compared.toldEnd - start).toLocaleString('en-US')}.`);
  }
  if (elsewhere) lines.push(`The two first go different ways at the clock's ${(elsewhere.index + 1).toLocaleString('en-US')}th instruction: it was told ${named(elsewhere.told, functionOf)}${elsewhere.after !== null ? `, after ${named(elsewhere.after, functionOf)}` : ''}, where the original went on to ${named(elsewhere.original, functionOf)}. Either a run there names instructions the original didn't run, or the C went another way, as a wait on the console's registers does when the clock is behind the console's time.`);
  else lines.push('Every instruction the clock was told is one the original ran there, in its order.');
  if (earlier) lines.push(`The first both have that starts at another cycle is ${named(earlier.at, functionOf)}: ${(earlier.original - compared.frameStart).toLocaleString('en-US')} cycles into the frame in the original, ${(earlier.told - compared.frameStart).toLocaleString('en-US')} on the clock.`);
  if (firstUntimed) lines.push(`The first the clock wasn't told is ${named(firstUntimed.at, functionOf)}.`);
  if (!untimed.length) lines.push('The clock was told every instruction the original ran.');
  else {
    const cycles = untimed.reduce((sum, u) => sum + u.cycles, 0), instructions = untimed.reduce((sum, u) => sum + u.instructions, 0);
    lines.push(`Not told: ${instructions.toLocaleString('en-US')} instructions, ${cycles.toLocaleString('en-US')} cycles, in ${untimed.length} functions, the most first:`);
    for (const u of untimed.slice(0, shown)) {
      const f = u.function;
      const where = f ? `${address(f.address)}${f.name ? ` ${f.name}` : ''}${f.twin ? `, ${f.twin}` : ', no twin yet'}` : u.where;
      lines.push(`  ${where}: ${u.instructions.toLocaleString('en-US')} instructions, ${u.cycles.toLocaleString('en-US')} cycles${u.stretches > 1 ? `, in ${u.stretches} stretches` : ''}`);
    }
    if (untimed.length > shown) lines.push(`  and ${untimed.length - shown} more.`);
  }
  if (extra) lines.push(`The clock was told ${extra.toLocaleString('en-US')} more after the original's last.`);
  return lines;
}
