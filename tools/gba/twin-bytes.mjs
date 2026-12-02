// A byte a twin writes into the palette, the video memory or the sprites' list, as the console takes it there (#2164).
//
// The console takes those memories 16 bits at a time: a byte written to the palette or among the backgrounds' tiles
// lands in both halves of its halfword, and one written among the sprites' tiles or to the sprites' list is lost
// (mGBA's GBAStore8, and the kit's gba_vram_write8). A twin is plain C, where a byte lands as written. The function
// check makes up pointers, and when it points one into those memories, as it can a task's map entity, the original's
// byte goes the console's way and the twin's as written: the call differs though the twin does what the original
// does, and a function that writes a byte through a pointer it's given can never be proven.
//
// So the check builds each file of a version to LLVM's IR first, and makes every byte the C writes through a pointer
// it followed, one it read from memory, was given or got back from a call, a call of STORE8, which the check links in
// (STORE8_C): that lands it as the console does in those memories, and as written anywhere else. A byte the C writes by
// an address it names, the console's own as the kit's gba_vram, gba_pal and gba_oam name them, or a value's, stays as
// written, as it lands so in the game too: a twin that should write such a byte as the console does, with
// gba_vram_write8, is still found to differ. Only the check does this: the game writes a byte through a pointer as
// written, which matters only where its pointers lead into those memories, and prove's frames say whether they do.

/** What the check calls for a byte the C writes through a pointer it followed. */
export const STORE8 = '__twin_store8';

/** The C of STORE8, for the check's own file, built beside the twins and the kit and left as it's written. */
export const STORE8_C = `void gba_vram_write8(unsigned at, unsigned char value);
void ${STORE8}(unsigned char *at, unsigned char value) {
  unsigned address = (unsigned)at;
  if (address - 0x05000000u < 0x400u) {
    unsigned char *pair = (unsigned char *)(address & ~1u);
    pair[0] = pair[1] = value;
  } else if (address - 0x06000000u < 0x18000u) {
    gba_vram_write8(address - 0x06000000u, value);
  } else if (address - 0x07000000u >= 0x400u) {
    *at = value;
  }
}
`;

// what the C names as an address: a number as big as the console's addresses, from 0x01000000 up, or a value of its own
const ADDRESS = 0x01000000;
const NUMBERS = /(?<![\w.%!#@$-])-?\d+(?![\w.])/g;
const names = text => text.includes('@') || [...text.matchAll(NUMBERS)].some(([n]) => Math.abs(Number(n)) >= ADDRESS);
// what gives a pointer the C followed: a load, what a call gives back, an atomic's old value or a local of its own
const FOLLOWED = /^(load|(tail |musttail |notail )?call|invoke|atomicrmw|cmpxchg|alloca|extractvalue)\b/;
const VALUE = /%[-\w.$]+/g;

// a list split at its commas outside brackets
function split(text) {
  const parts = [];
  let depth = 0, from = 0;
  for (let i = 0; i < text.length; i++) {
    const c = text[i];
    if ('([{<'.includes(c)) depth++;
    else if (')]}>'.includes(c)) depth--;
    else if (c === ',' && !depth) {
      parts.push(text.slice(from, i).trim());
      from = i + 1;
    }
  }
  parts.push(text.slice(from).trim());
  return parts;
}

// whether an operand of a function whose values are `defs` names an address, in itself or in what made it: a value
// with no instruction that makes it is one of the function's own parameters, which it was given
function named(operand, defs, seen) {
  if (names(operand.replace(VALUE, ''))) return true;
  for (const [value] of operand.matchAll(VALUE)) {
    if (seen.has(value)) continue;
    seen.add(value);
    const made = defs.get(value);
    if (made === undefined || FOLLOWED.test(made)) continue;
    if (named(made, defs, seen)) return true;
  }
  return false;
}

/** The IR of a file with every byte its C writes through a pointer it followed made a call of STORE8, and how many. */
export function byteStores(ir) {
  const lines = ir.split('\n');
  let made = 0;
  for (let start = 0; start < lines.length; start++) {
    if (!lines[start].startsWith('define ')) continue;
    let end = start + 1;
    while (end < lines.length && lines[end] !== '}') end++;
    // each value the function makes, by the instruction that makes it
    const defs = new Map();
    for (let i = start + 1; i < end; i++) {
      const found = /^\s+(%[-\w.$]+) = (.*)$/.exec(lines[i]);
      if (found) defs.set(found[1], found[2]);
    }
    for (let i = start + 1; i < end; i++) {
      const found = /^(\s+)store (volatile )?i8 (.*)$/.exec(lines[i]);
      if (!found) continue;
      const [value, pointer, ...rest] = split(found[3]);
      if (!pointer?.startsWith('ptr ') || named(pointer.slice(4), defs, new Set())) continue;
      const debug = rest.find(part => part.startsWith('!dbg '));
      lines[i] = `${found[1]}call void @${STORE8}(${pointer}, i8 ${value})${debug ? `, ${debug}` : ''}`;
      made++;
    }
    start = end;
  }
  if (made) lines.push(`declare void @${STORE8}(ptr, i8)`, '');
  return { ir: lines.join('\n'), made };
}

// Every read and write a twin's C makes through a pointer, as it's written (#2170). The console's compiler reads a
// value again after a store through a pointer that could lead to it, and a twin built by clang, which takes a pointer
// worked out from a number for one that can't lead to a value the C names, can keep what it read before: a hook rail
// that writes its sprite's place and then works out the player's place on the screen again reads the player's place
// once, where the original reads it again, and on a call the check moves the rail's data over the player, as it may,
// the two go different ways. So the check builds each file to IR unoptimised and makes every load and store volatile
// but those of the function's own locals, which it then makes faster as ever: each is then made, once and in order, as
// the C says. A function the compiler isn't to inline at all keeps that, and the rest may be inlined again.

// what a pointer of a function whose values are `defs` is: true when it's one of its own locals, or a place in one
function local(pointer, defs, seen = new Set()) {
  if (!pointer.startsWith('%') || seen.has(pointer)) return false;
  seen.add(pointer);
  const made = defs.get(pointer);
  if (made === undefined) return false;
  if (/^alloca\b/.test(made)) return true;
  const through = /^(getelementptr|bitcast|addrspacecast)\b(?: inbounds| nuw| nusw| inrange\(\d+, ?\d+\))*\s*(.*)$/.exec(made);
  if (!through) return false;
  const parts = split(through[2].replace(/ to .*$/, ''));
  const base = through[1] === 'getelementptr' ? parts[1] : parts[0];
  return Boolean(base?.startsWith('ptr ')) && local(base.slice(4).trim(), defs, seen);
}

/** The IR of a file built with -O0, every load and store not of a local made volatile, and inlining let be again. */
export function asWritten(ir) {
  const lines = ir.split('\n');
  for (let start = 0; start < lines.length; start++) {
    if (!lines[start].startsWith('define ')) continue;
    let end = start + 1;
    while (end < lines.length && lines[end] !== '}') end++;
    const defs = new Map();
    for (let i = start + 1; i < end; i++) {
      const found = /^\s+(%[-\w.$]+) = (.*)$/.exec(lines[i]);
      if (found) defs.set(found[1], found[2]);
    }
    for (let i = start + 1; i < end; i++) {
      const load = /^(\s+%[-\w.$]+ = )load (?!volatile|atomic)(.*)$/.exec(lines[i]);
      if (load) {
        const pointer = split(load[2])[1];
        if (pointer?.startsWith('ptr ') && !local(pointer.slice(4).trim(), defs)) lines[i] = `${load[1]}load volatile ${load[2]}`;
        continue;
      }
      const store = /^(\s+)store (?!volatile|atomic)(.*)$/.exec(lines[i]);
      if (store) {
        const pointer = split(store[2])[1];
        if (pointer?.startsWith('ptr ') && !local(pointer.slice(4).trim(), defs)) lines[i] = `${store[1]}store volatile ${store[2]}`;
      }
    }
    start = end;
  }
  // -O0 asks for no inlining of anything; a function marked not to be made faster keeps it
  return lines.map(line => (/^attributes #\d+ = \{/.test(line) && !/\boptnone\b/.test(line) ? line.replace(/ noinline\b/, '') : line)).join('\n');
}
