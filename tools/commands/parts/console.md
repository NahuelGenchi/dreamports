# When the console comes first

For the `/dreamport` command: its step 4, and any task that needs more of a console's kit than one fix.

A game is made on its console's kit, in `kit/<console>/`, and proven against the console's emulator, which the tools build. When the game they asked for is on a console that has less than that, the console comes first, and you make it. Never stop for it, never ask them whether to, and never offer a game on another console: they asked for this game. A kit is made a task at a time, as a game is, so others can take pieces of it too.

## Where the console stands

`npm run dp -- kit <the console's name>` says what the console has here, and lists its kit's open tasks with who has each. A game needs three things of its console, in this order:

1. **The tools know it.** It's in `kit/consoles.js` and `tools/consoles.mjs`, with an emulator whose source anyone may build, and `rom` tells a copy of its games (`docs/CONSOLES.md`, Adding a console).
2. **Its kit in C is started.** `kit/<console>/c/` runs a small program of the project's own, and `prove` finds it the same as the emulator on every frame, picture and sound, in a test that runs on every pull request (`kit/c/README.md`).
3. **The kit does what the game's next part needs**, such as a kind of background, the sound chip or the controller.

## Tell them

In step 5's message, add this as the last sentence of *What I'll do*, with the console's name: `<Console> is new here, so I'll build its base first, and your game comes on top of it. That takes longer.` Say it only when the first or the second of the three is missing. It isn't a question, so don't wait for an answer to it. Nothing public happens before that message, and their copy is checked with `rom` only once the tools know the console.

## Its tasks

Open a task for each thing that's missing and has no task yet, in the order above, and only what this game's next part needs: a kit grows by what a game asks for, never ahead of one.

```text
npm run dp -- kit <console> --task "<what it is>" --done "<what shows it's finished>" --for "<the game>" --yes
```

For a console the tools don't know, `<console>` is its kit's new folder, a short name in lowercase such as `saturn`, with `--name "<the console's name>"`. Name a task by what the console has, never by the game, such as *The sound chip's FM channels*, so the next game on the console finds it done. `--done` is what proves it: a program of the project's own that the tools find the same as the emulator on every frame, in a test of its own. The claims bot gives each task its kit's labels and puts it under the kit's issue, which it opens when the kit has none.

## Take them

Take the first that's free with `npm run dp -- claim <its number>`, which waits for the bot's answer, and make it. Then take the next, one at a time, until the game's next part has what it needs. Each is a piece of its own, made as `tools/commands/parts/gaps.md` says under Fix it: its own branch from the latest `main`, named `feat/<the task's number>-<a few words>`, with nothing of the game on it, its three rules, a test with a program of the project's own, and its own pull request with `Closes #<the task>`, not as a draft. Merge its branch into the game's and write `Builds on #<its pull request>` in the game's pull request.

When someone else has a kit task the game needs, don't make it again. If it has a pull request, build on that, as `gaps.md` says under Look first. If it has none yet, take another free kit task the game needs, or a part of the game that doesn't need it. Only when nothing can be made without it, tell them who has what, and stop.

## Then the game

With the three in place, carry on from the step you were at. The game is claimed and made as any other, on top of the kit's branches, and its first task is the only one you take of it.

A whole console is far more than one session makes. When your agent tells you its memory of this session is nearly full, finish the kit task you're in or leave it as `tools/commands/parts/unfinished.md` says under Not finished, with the kit task as the task, and say which kit tasks are done and which are still open.

## Tell them at the end

Under Done or Not finished in your last message, one line for each kit task you made: `<Console> needed <what>, so I added it: <its pull request>.` And one line for what's left, when something is: `Its kit still needs <what>, which anyone can take: <the kit's issue>.`
