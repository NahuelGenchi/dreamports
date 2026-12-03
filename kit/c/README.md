# The kits in C

[Back to README](../../README.md) · [Other consoles](../../docs/CONSOLES.md) · [The Dreamport standard](../../docs/STANDARD.md) · [Written in: #613](https://github.com/NahuelGenchi/dreamports/issues/613)

This folder is what every console's kit in C shares, so a game can be written in C on any console in [`kit/consoles.js`](../consoles.js). A game in C runs in the browser with nothing to install: it's built to WebAssembly, and its page is the one every console's games share, with the same start screen, settings, controller drawn on touch screens and proof mode. The same C also builds for a computer, with no browser.

A console with a kit in C of its own builds on this one, as the Game Boy Advance's does in [`kit/gba/c/`](../gba/c/README.md) the NES's in [`kit/nes/c/`](../nes/c/README.md), the Game Boy's and Game Boy Color's in [`kit/gbc/c/`](../gbc/c/README.md) and the Nintendo DS's in [`kit/nds/c/`](../nds/c/README.md), which draw and play as the console's hardware does, the PlayStation 2's in [`kit/ps2/c/`](../ps2/c/README.md), which draws as its graphics chip is written, the PlayStation Portable's in [`kit/psp/c/`](../psp/c/README.md), which keeps the console's time and runs a game in the console's threads, and the Nintendo 64's in [`kit/n64/c/`](../n64/c/README.md), whose chips do what a game's writes ask, its signal processor running the game's own microcode. A game on any other console stands on this alone, and draws its own picture at its own size, and makes its own sound, as a JavaScript game on such a console does ([Other consoles](../../docs/CONSOLES.md)).

Like the rest of the kits it's under [GPL-3.0-or-later](LICENSE), and nothing from any game is in it.

## What's in it

| File | What it does |
| :--- | :--- |
| `kit.h`, `kit.c` | The player's copy, the save memory, the words of the page's address, memory for the game and the picture the page shows, and what the page calls to give the game the copy and the words |
| `page.h` | What a kit uses to meet the page, which a game doesn't need |
| `libc.c` | The few C library functions the compiler calls on its own, as WebAssembly has no C library |
| `pause.c` | `kit_wait_frame()` and `kit_run()`: ending a frame from anywhere in a game's C and going on from there in the next, for a game that waits for the screen from inside its functions as its original does ([the same-memory build](../../tools/README.md#the-same-memory-build)), `kit_pause()`, pausing partway through a frame until the page has what the game waits for, and `kit_run_beside()` and `kit_wait_beside()`, a second program run beside the game's in turns, as a console's sound processor runs one, which the kit can run from inside the game's own code. As WebAssembly the build's Asyncify pass makes them work; on a computer the game runs on a stack of its own, with a page below it that nothing may touch ([Waiting on a computer](#waiting-on-a-computer)). A game that doesn't call them has none of it |
| `minicoro.h` | What switches between a waiting game's stack and its caller's on a computer, kept as its author wrote it ([Waiting on a computer](#waiting-on-a-computer)) |
| `disc.h`, `disc.c` | The player's disc, read as the console's drive reads it, a few sectors at a time, on a console whose games come on discs ([The player's disc](#the-players-disc)) |
| `game.js` | The page's side: it loads the game's WebAssembly, hands it the copy, the save memory and the words, and plays sound on an audio thread of its own. A console's kit builds on it, and `loadGame` runs a game on a console with none |
| `console.c` | A game on a console with no kit in C of its own: what the page calls to start it, run its frames, draw them and hear them |
| `worklet.js` | That game's sound on its audio thread: the samples each frame made, played as they come |
| `host.h`, `host.c` | What the page does for a game, on a computer, where there is no page: the player's copy from a file, the start point's words, the save memory in a file, and a frame called again while the game is paused partway through it ([The host on a computer](#the-host-on-a-computer)) |
| `host-disc.h`, `host-disc.c` | The player's disc from a file, on a computer, for a console whose games come on discs: an ISO, a BIN, or a .cue with its files beside it, read as the page's reader reads them ([The disc on a computer](#the-disc-on-a-computer)) |
| `native.c` | That game on a computer, a small program on the host: it plays a list of button presses, with the words of a start point if it's given them, and writes every frame, and its sound if asked, for tests |

## A game on a console with no kit of its own

A game includes `"console.h"`, which the build writes from `kit/consoles.js`, so the two always agree, and nothing of it is kept in the repository. It holds the console's screen as `SCREEN_W` and `SCREEN_H`, its frame as `CONSOLE_FRAME_TICKS` ticks of a clock of `CONSOLE_CLOCK` a second, its sound's rate as `CONSOLE_SOUND_RATE`, and its buttons as bits, `BUTTON_A` and the rest, one for each in `kit/consoles.js`, in its order. Where the rate isn't a whole number, as the Nintendo DS's, `CONSOLE_SOUND_MOST` is the most samples a second can hold. A console with more screens than one has each one's place in the picture, `SCREEN_0_X`, `SCREEN_0_Y`, `SCREEN_0_W` and `SCREEN_0_H` and so on, and `TOUCHED_SCREEN`, the one that's touched: `kit_touch(&x, &y)` says whether it's touched this frame and at which of its pixels, from a finger or the mouse on that screen of the page, or from a recording's `TOUCH@x,y` under the proof tools.

It defines four functions. `game_start()` runs once, with the player's copy in `kit_copy`, `kit_copy_size` bytes. `game_step(buttons)` runs every frame, with the buttons held. `game_draw()` draws the last frame the page ran, into `kit_screen(width, height)`, which gives the picture's words at the size the game shows now, red in the lowest byte and 0xFF above blue, as an ImageData holds them. A game that changes its size partway, as its original does, gives `kit_screen` the new size. `game_sound(left, right, count)` fills `count` samples of what plays next, each -1 to 1, which start as silence. The proof tools hear the samples a frame's time holds after each frame, at the console's rate, and a player hears the same samples, on an audio thread that plays them as they come.

`kit_save(size)` gives the save memory with what the browser kept of it, or 0xFF in every byte the first time, as a cartridge never written holds, and `kit_save_write()` keeps it, when the original writes it. `kit_start_point(name)` and `kit_start_number(name, absent)` read the words of the page's address, and so a recording's [start point](../../tools/README.md#start-points), as the page's `URLSearchParams` and `Number` read them. `kit_alloc(size)` gives memory that lasts as long as the page.

Its folder, `games/<game>/c/`, holds its page and its code, with its C in `src/`: `src/main.c` and any other `.c` files there. `src/main.js` is the page's script, which is the JavaScript starting point's with `loadGame()` from `game.js` in place of the game's own code, and it runs `src/game.wasm`. `npm run dp -- new <game>/c` writes that starting point on any console, from `startingFiles(game, original, { language: 'c' })` in [`tools/lib/new-game.mjs`](../../tools/lib/new-game.mjs), whose `main.c` paints the screen blue at the game's size, and green while a button is held, as the JavaScript one does.

## The player's disc

A console whose games come on discs, the PlayStation, the PlayStation 2 and the PlayStation Portable (`disc` in `kit/consoles.js`), has `disc.c` in its kit as well, and a game reads its disc through `"disc.h"` as the console's drive gives it, however large it is. The page never holds the disc: it reads its sectors from the player's file as the game asks for them ([`kit/copy/`](../copy/README.md)), whether it's an ISO, a BIN and its `.cue`, a CHD or a CSO, and the kit keeps the last 4 MB of them.

`kit_disc_read(lba, count, from, size, to)` copies `count` sectors from `lba`, `size` bytes of each from byte `from` of the whole sector as the drive reads it: 2352 bytes on a CD, its sync at 0, its header at 12, a Mode 2 sector's subheader at 16 and data at 24, a Mode 1 sector's data at 16, and 2048 bytes on a DVD. What an ISO leaves out of a CD's sectors, their sync, header, subheader, EDC and ECC, is made again as the disc holds them. `kit_disc_kind()`, `kit_disc_sectors()`, `kit_disc_layer_break()` and `kit_disc_track(number)` give the disc's layout and table of contents, `kit_disc_q(lba, q)` the subchannel Q a CD's drive reads beside a sector, and `kit_disc_ahead(lba, count)` says the drive was told to seek there, so the page fetches those sectors between frames.

How long the console's drive takes to seek and read, in the console's time, is the console's kit's to count: `kit_disc_read` gives the bytes at once, as far as the game can tell. When the page hasn't fetched them yet, the game pauses partway through its frame with `kit_pause()`, the page fetches them, and calls the frame again, which goes on from where it paused, so nothing the game sees depends on how fast the player's computer reads. That pause is the same Asyncify wait as `kit_wait_frame()`, so a disc is read from code that runs under `kit_run()`, which returns 0 when it paused partway: `game_step` then returns at once, doing nothing it does after a frame, and a console's kit does its own work before and after the frame only when `kit_frame_paused()` says the frame isn't paused. On a computer the same pause is answered from the player's file, where the page would fetch the sectors, so a game that reads a disc is the same C there too ([The disc on a computer](#the-disc-on-a-computer)).

## Waiting on a computer

A game that waits from inside a function is the same C on a computer as in the browser. There `pause.c` gives the game a stack of its own, 1 MB unless a build says otherwise with `KIT_STACK_BYTES`, and a wait switches back to the stack that called `kit_run`, in a few instructions and with no thread and no clock, so everything happens in the order it does as WebAssembly. The second program of `kit_run_beside` has a stack of its own too. `npm run test:c-kit` builds a game that waits both ways and fails on any frame or sample that differs.

Below each stack is a page of memory that nothing may read or write, which `pause.c` asks the system for (`mprotect`, or `VirtualProtect` on Windows). A game that uses more stack than it has is stopped there by the system, where it would otherwise write over whatever came next without a word.

The switch itself is [minicoro](https://github.com/edubart/minicoro)'s, in `minicoro.h`: version 0.2.0, the file as it is at that project's commit `ff5321d93fe2a3fb067a8dd97a37dd623337b9c0`, unchanged, SHA-256 `c4205e8db0a95456dfde9f73f071609c6d2cad2ebfd1d74ed0a9254f121caa2f`. Its author gives it as public domain or under MIT No Attribution, as the end of the file says, and either fits the kits' GPL-3.0-or-later. It has the instructions for x86_64, arm64, 32-bit ARM and RISC-V, and uses the system's own way where it has none. Only `pause.c` includes it, and only when it's built for a computer: nothing of it is in a game's WebAssembly, which is the same bytes as before.

`npm run test:c-kit` runs on Linux on an Intel chip in Check. Its checks of a build for a computer next to WebAssembly, which need no browser, also run by themselves as `npm run test:c-kit-computer`, on Linux on an ARM chip and on a Mac with Apple's chip, whose pages of memory are 16 KB, in the Game Boy Advance's workflow (`.github/workflows/gba.yml`). `pause.c` asks the system how big a page is and never takes 4 KB for granted. For Windows it's built with MinGW, not run.

A build for a computer keeps a multiply and an add as two steps, each rounded (`-ffp-contract=off`, `COMPUTER_FLAGS` in [`tools/lib/c.mjs`](../../tools/lib/c.mjs)), as WebAssembly has them: an ARM chip and a newer Intel one can do both in one, rounded once, and Clang joins them unless told, which gives other last bits than the browser's. The test has a game of sums of products, shown and played to their last bits, that such a build fails.

## The host on a computer

In the browser, `game.js` is what stands between the page and a game: it hands the game its copy, keeps its save, and calls its frames. On a computer `host.c` does that, and a program stands on it: the kits' own, which play a list of button presses for the tests (`native.c` here and the Game Boy Advance's), and later a launcher with a window. A game never includes `host.h`, and nothing of it is in a game's WebAssembly.

| Function | What it does |
| :--- | :--- |
| `kit_host_copy(path)` | Reads the player's copy from a file and gives it to the game whole. A file that can't be read to its end, or that changes while it's read, gives the game nothing, never part of a copy |
| `kit_host_start_point(words)` | Gives the game the words the page's address would give it |
| `kit_host_save_at(path)` | Says which file keeps the save memory. It holds the cartridge's bytes and nothing else, so it's the file an emulator keeps |
| `kit_host_saves()`, `kit_host_saves_lost()` | How many times the save was kept, and how many times it couldn't be |
| `kit_host_frame(buttons, answer, with)` | Runs one frame, and while the game is paused partway through it, asks `answer` and calls the frame again. It gives back how many times, or -1 when `answer` couldn't, and then the next call goes on with the same frame |
| `kit_host_problem()`, `kit_host_forget()` | What last went wrong, in words, with the file's path |

**A save is always a whole save.** Each time the game writes its save memory, the bytes go to a second file beside the save, with `.tmp` after its name, are sent to the disk, and then take the first file's place in one step (`rename`, or `MoveFileEx` on Windows, where `rename` won't take a name that's in use). Whatever stops the program, the save file is the new save or the one before, never half of one. A second file left behind by a program that was stopped is never read as the save.

**A pause is the program's to answer.** A game that waits for something partway through its frame, as one that reads its disc does, pauses with `kit_pause()`. `kit_host_frame` asks the program's `answer` each time, with whatever the program handed it, and calls the frame again. That is where reading a disc's sectors from a file goes, with nothing else of the loop to change. A program with nothing to fetch gives no `answer`, and the frame is just called again.

Nothing in the host ends the program or prints: a function says what went wrong by what it gives back, so a launcher can tell the player in its own way. `npm run test:c-kit-computer` tries all of it on Linux on an Intel and an ARM chip and on a Mac.

## The disc on a computer

On a console whose games come on discs, `host-disc.c` is on a computer what the page's reader is in the browser ([`kit/copy/disc.js`](../copy/disc.js), [`kit/copy/cd.js`](../copy/cd.js)), carried into C. `disc.c`, the game's side, is the same file in both, and so is every game's C.

| Function | What it does |
| :--- | :--- |
| `kit_host_disc(path)` | Opens the disc in a file and tells the game its layout, before the game starts. 1 for a disc, 0 for a file that isn't one, so a program can read it as a cartridge's copy, and -1 for a disc that can't be read |
| `kit_host_disc_serve()` | Gives the game every run of sectors it has asked for, from the file. A program calls it once the game has started and after each frame, as the page does |
| `kit_host_disc_answer` | The same, as `kit_host_frame`'s answer to a pause: a game that waits for its sectors is given them and goes on in the same frame |
| `kit_host_disc_read(lba, count, to)` | The sectors themselves, as the drive reads them, for a program that wants them |
| `kit_host_disc_close()` | Lets go of the disc's files |

**What it reads.** An ISO, of a CD or of a DVD of any size, two layers and more than 4 GB among them; a BIN, raw sectors of 2352 bytes, in Mode 1 or Mode 2; and a .cue with its files, of data kept as 2048, 2324, 2336 or 2352 bytes a sector and of sound, with the pregaps a file keeps and the ones it doesn't, gaps after a track, and sound kept with its bytes the other way round. Whatever the file leaves out of a CD's sectors is made again as the disc holds it: sync, header, subheader, EDC and both layers of ECC. A CHD, a CSO and a ZSO aren't read on a computer yet, and say so.

**A .cue opens only what's beside it.** A .cue is a file a player was given, and it names other files to open. One it names by a path from the top of the computer, with `..` in it, or with a drive's letter is refused, and that file is never opened, whatever it would have reached. Files in a folder beside the .cue are read.

**How it's known to be the same.** `npm run test:c-kit-computer` opens made-up discs of every kind above both ways, as a program for a computer does and as the page's reader does, and fails on any difference in what the game is told of the disc or in any byte of any sector. Then it plays the two made-up discs `test:ps1-kit` proves against the PlayStation's emulator, on the PlayStation's kit built for the computer and as WebAssembly, and fails on any frame or sample that differs.

Only a console whose games come on discs has any of this: `cKit()` builds `host-disc.c` for those alone, with `KIT_DISC` defined, which is how the kits' program for a computer (`native.c`) knows to try a file as a disc first.

## How it's built

`buildGame(folder)` in [`tools/lib/c.mjs`](../../tools/lib/c.mjs) builds `src/game.wasm` from the game's C and its console's kit, which it takes from the console the game's `proof/original.json` names: this folder, with the console's own kit on top where it has one. It uses Clang and its linker built as WebAssembly themselves, from npm ([`@yowasp/clang`](https://yowasp.org)), so `npm ci` is all it needs, the same on every computer. `buildNative()` builds the same C for the computer it runs on, with that computer's C compiler, the one the proof tools already need. `game.wasm` isn't kept in the repository: the site builds it as it copies the games, `share` as it makes a preview, and the proof tools before they open one. A build inside the repository's folder is left as it is while nothing it comes from has changed: the game's C, the kit's, how the compiler is asked and which compiler it is, which `.dreamports/c/built.json` remembers on that computer. Each of the kit's own sources is built to an object once and kept in `.dreamports/c/objects/` by everything it's built from, so a game's build compiles only the game's own C and links the kit's kept objects, and the function check takes the same ones: the PlayStation's `draw.c`, which builds psx_gpu, takes a minute and a half to build to WebAssembly. A kept object no build has taken in two weeks goes.

## Shared libraries

Code that many games of a console share without having written it, such as its maker's libraries, is written once as twins in a folder of its own, `lib/<name>/` in a console's kit in C, or `kit/c/lib/<name>/` for C that several consoles' games share. A game takes one through its `proof/libraries.json`, and its build links the library's C with its own ([Shared libraries](../../tools/README.md#shared-libraries)). The kit's own sources never include a library, so a game that takes none is built as before.

## How it's checked

`npm run test:game` tries the starting point in C on every console in `kit/consoles.js`, in a real browser: the start screen, the keys, a controller, the settings and the touch screen. `npm run test:consoles` writes a game in C for the made-up console, which does what the JavaScript one does, and proves it against the console's emulator as it proves the JavaScript one, every frame, picture and sound, from power-on and from a start point. `npm run test:c-kit` builds the same game for the computer and as WebAssembly, and fails on any frame or sample that differs, besides what it checks of the Game Boy Advance's kit.
