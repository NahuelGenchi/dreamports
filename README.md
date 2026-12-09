<div align="center">

<img src=".github/readme/launcher.webp" width="640" alt="The Dreamports launcher: a row of games with Sonic Advance 3 Dreamport in the middle, showing real play, under the Dreamports and Make tabs.">

<br>

### Every game ever made, in modern code, on every system.

Bring your own copy of the game · **[dreamports.net](https://dreamports.net)**

</div>

<br>

Dreamports rebuilds games in modern programming languages, piece by piece, and plays them all from one launcher. A **Dreamport** is the port fans always dreamed of: the game you remember, with the extras you wished it had.

## Make a Dreamport

**No coding needed.** You bring the game, and your coding agent does the work.

You need your own copy of the game as a file, a free GitHub, Codeberg, or Radicle account, and a coding agent on your computer, such as Claude Code, Codex, Cursor, Gemini CLI, Antigravity CLI or OpenCode.

**1. Paste one sentence.** Open your agent in a new, empty folder and paste this, with your game's name in it:

```text
Set up https://dreamports.net/code and help me make Sonic Battle Dreamport.
```

Or, to start a game nobody has picked yet:

```text
Set up https://dreamports.net/code and help me start a Dreamport.
```

**2. Say where your copy of the game is.** Your agent gets everything ready, and asks before it installs anything.

**3. Wait for your pull request.** Your agent takes a free piece of the game, makes it, checks every frame against the original, and sends it to the Dreamports team or the game's lead. If a frame still differs, it says what and why.

**Next time,** open your agent in the `dreamports` folder and type `/dreamport <game>` (`$dreamport` in Codex).

**Good to know.** Your copy of the game stays on your computer. The only part of it that leaves is any function your agent reads, which goes to the company that runs its model. What your agent sends is public and in your name on whichever host is active (GitHub, Codeberg, or Radicle), and pasting the sentence is your yes to that. If the game has no card on the site yet, a window opens where you can play and pick the moment it shows.

Every game being made is in the [Make tab](https://dreamports.net/make/), with its sentence ready to copy. Every Dreamport keeps the same rules, the [Dreamport standard](docs/STANDARD.md), and [CONTRIBUTING.md](CONTRIBUTING.md#make-a-dreamport) says what happens behind the scenes.

**For coding agents.** If someone asked you to set up https://dreamports.net/code, clone from `https://dreamports.net/code` (or the live repository listed in `forge.json`: GitHub, Codeberg, or Radicle) into a folder called `dreamports` in the folder you were opened in, or use the Dreamports folder you're already in. Then read its [docs/MAKING.md](docs/MAKING.md) and follow Getting ready.

## What a finished Dreamport can bring

The game you remember, matching the original on every frame, plus:

- **Extras:** new stages, mechanics and other content, each one optional.
- **Online multiplayer:** play with friends anywhere.
- **Achievements:** earn them and keep them on your profile, on any device.
- **The launcher:** starts and works like every other game in it.
- **Xbox controller:** plays fully with your controller.
- **Better performance:** higher frame rates and smoother play.

### The best example so far: Sonic Advance Dreamport

It isn't finished yet, but it already has extras, achievements, the launcher and Xbox controller support. Online multiplayer and better performance are still to come. [Play it](https://dreamports.net/play/sonic-advance/) or [read more about it](games/sonic-advance/README.md).

<table>
  <tr>
    <td width="33%"><img src=".github/readme/sonic-advance/widescreen.webp" alt="Sonic on a grind rail in the optional widescreen view, with an outline marking the original screen inside the wider picture"></td>
    <td width="33%"><img src=".github/readme/sonic-advance/rush-boost.webp" alt="Sonic blasting along a beach with the optional Sonic Rush boost, wrapped in a blue aura and trail"></td>
    <td width="33%"><img src=".github/readme/sonic-advance/achievements.webp" alt="The game's Achievements page in the launcher, with 32 to earn and a trophy beside each"></td>
  </tr>
  <tr>
    <td align="center"><sub><b>Extra:</b>&nbsp;widescreen&nbsp;view</sub></td>
    <td align="center"><sub><b>Extra:</b>&nbsp;Sonic&nbsp;Rush&nbsp;boost</sub></td>
    <td align="center"><sub><b>Achievements:</b>&nbsp;32&nbsp;to&nbsp;earn</sub></td>
  </tr>
  <tr>
    <td><img src=".github/readme/sonic-advance/launcher.webp" alt="The game's page in the launcher, with its recording, the Play button and its five extras"></td>
    <td><img src=".github/readme/sonic-advance/controller.webp" alt="The launcher with a controller connected: a controller icon at the top, and the hints showing the controller's buttons"></td>
    <td><img src=".github/readme/sonic-advance/own-copy.webp" alt="The game's Insert cartridge screen, which says your ROMs stay on this device, and lists the required and the optional copies"></td>
  </tr>
  <tr>
    <td align="center"><sub><b>The&nbsp;launcher:</b>&nbsp;its&nbsp;own&nbsp;page</sub></td>
    <td align="center"><sub><b>Xbox&nbsp;controller:</b>&nbsp;matching&nbsp;hints</sub></td>
    <td align="center"><sub><b>Your&nbsp;copy:</b>&nbsp;stays&nbsp;on&nbsp;your&nbsp;device</sub></td>
  </tr>
</table>

## The goal

Port every game that has ever existed to modern programming languages, and make the Dreamports launcher the place with the most games, in the most languages, on the most platforms.

| | Today | The plan |
| :--- | :--- | :--- |
| **Languages** | C (compiled to WebAssembly for browsers and natively on computers), plus earlier JavaScript versions | Additional languages such as Rust, alongside C |
| **Platforms** | The web at dreamports.net, and all ten console kits in C running natively on computers ([native launcher plan](docs/NATIVE-LAUNCHER.md)) | Native launcher apps for Android, Linux, Windows and macOS, and for older systems such as Nintendo 3DS, PSP and PS Vita, among many others |

Every platform should fully support the launcher's features and every game its hardware can run.

## Why it matters

**Games stop depending on old machines.** Today, an old game lives on as long as its console or an emulator does. Rebuilt in modern code, it can run wherever that code runs, and be fixed and improved for as long as people care.

**One launcher, everywhere.** The same launcher on a new phone or an old PSP, with every game that device can run.

**Anyone can help.** Porting a game used to take rare skills and years. Here anyone with a game and a coding agent can move it forward a piece at a time, and every piece is checked against the original, frame by frame.

**Every port makes the next one easier.** What people find on one game is written down for the next, and a proven Dreamport in readable C is a head start for every device and future language.

If this works, no game ever has to disappear again, and the gaming industry changes forever.

## Where it stands

See the [status of every Dreamport](docs/STATUS.md): how much of each game is ported and proven, who leads it and where to play it.

Code that many games of a console share is written once and proven in each: [the maps of shared code](docs/STATUS.md#shared-code) show how much of each console's is proven.

Every Dreamport is made on its console's kit, the code all the games of one console share. These are the consoles so far. Anyone can help with a kit (or inspect tasks on any host with `npm run dp -- kit <console>`), and when someone asks for a game on a console that has none, its kit is started first.

<!-- The proof tools write this table from kit/: npm run dp -- kit --write. -->

| Console | Its kit | Help with it |
| :--- | :--- | :--- |
| Game Boy Advance | [`kit/gba/`](kit/gba/README.md) | [Open tasks](https://github.com/NahuelGenchi/dreamports/issues?q=is%3Aissue%20state%3Aopen%20label%3Akit-gba) |
| NES | [`kit/nes/`](kit/nes/c/README.md) | [Open tasks](https://github.com/NahuelGenchi/dreamports/issues?q=is%3Aissue%20state%3Aopen%20label%3Akit-nes) |
| Super Nintendo | [`kit/snes/`](kit/snes/c/README.md) | [Open tasks](https://github.com/NahuelGenchi/dreamports/issues?q=is%3Aissue%20state%3Aopen%20label%3Akit-snes) |
| Game Boy | [`kit/gbc/`](kit/gbc/c/README.md), the Game Boy Color's | [Open tasks](https://github.com/NahuelGenchi/dreamports/issues?q=is%3Aissue%20state%3Aopen%20label%3Akit-gbc) |
| Game Boy Color | [`kit/gbc/`](kit/gbc/c/README.md) | [Open tasks](https://github.com/NahuelGenchi/dreamports/issues?q=is%3Aissue%20state%3Aopen%20label%3Akit-gbc) |
| Mega Drive | Not started yet | [Open tasks](https://github.com/NahuelGenchi/dreamports/issues?q=is%3Aissue%20state%3Aopen%20label%3Akit-md) |
| Nintendo 64 | [`kit/n64/`](kit/n64/c/README.md) | [Open tasks](https://github.com/NahuelGenchi/dreamports/issues?q=is%3Aissue%20state%3Aopen%20label%3Akit-n64) |
| PlayStation | [`kit/ps1/`](kit/ps1/c/README.md) | [Open tasks](https://github.com/NahuelGenchi/dreamports/issues?q=is%3Aissue%20state%3Aopen%20label%3Akit-ps1) |
| PlayStation 2 | [`kit/ps2/`](kit/ps2/c/README.md) | [Open tasks](https://github.com/NahuelGenchi/dreamports/issues?q=is%3Aissue%20state%3Aopen%20label%3Akit-ps2) |
| Nintendo GameCube | [`kit/gamecube/`](kit/gamecube/c/README.md) | [Open tasks](https://github.com/NahuelGenchi/dreamports/issues?q=is%3Aissue%20state%3Aopen%20label%3Akit-gamecube) |
| Nintendo DS | [`kit/nds/`](kit/nds/c/README.md) | [Open tasks](https://github.com/NahuelGenchi/dreamports/issues?q=is%3Aissue%20state%3Aopen%20label%3Akit-nds) |
| PlayStation Portable | [`kit/psp/`](kit/psp/c/README.md) | [Open tasks](https://github.com/NahuelGenchi/dreamports/issues?q=is%3Aissue%20state%3Aopen%20label%3Akit-psp) |

<!-- End of the table of kits. -->

The work on Dreamports itself is tracked with portable milestone labels across GitHub, Codeberg, and Radicle ([work tracking](docs/TRACKING.md)).

## The golden rule: bring your own game

> [!IMPORTANT]
> **Dreamports never hosts game files.** No ROMs, no game data, and nothing taken from a game, ever. Every game needs **your own legal copy** of the original, which stays on your device.

## Help out

Follow the repository on GitHub, Codeberg, or Radicle, or open an issue to report a problem ([work tracking](docs/TRACKING.md)). Developers can start with [CONTRIBUTING.md](CONTRIBUTING.md).

## For publishers

If you hold the rights to a classic game, the Dreamports team would like to make its Dreamport with you: rebuilt to run on every device strong enough for it, proven to play like the original, and released only under your license and with your approval. Write to [hello@dreamports.net](mailto:hello@dreamports.net?subject=Working%20together) with "Working together" in the subject. [Working with publishers](docs/PUBLISHERS.md) says what the team offers and how it goes.

## Questions

<details>
<summary><b>Is it free?</b></summary>
<br>

Yes. The site and every Dreamport are free.

</details>

<details>
<summary><b>Where do I get the games?</b></summary>
<br>

From cartridges or discs you own. You copy the game to your computer with a reader or a dumping tool. Dreamports can't give you games or tell you where to download them.

</details>

<details>
<summary><b>Is it legal?</b></summary>
<br>

Dreamports never hosts game files, and every game asks for your own copy. The rules about copying games you own differ from country to country, so check the ones where you live. This isn't legal advice. Rights holders can reach the Dreamports team at hello@dreamports.net, as [docs/RIGHTS.md](docs/RIGHTS.md) explains.

</details>

<details>
<summary><b>Does the site track me?</b></summary>
<br>

No. Nothing follows you around the web, and the labels behind the menu are free pictures people asked for, not tracking ads. The site's [privacy section](https://dreamports.net/about/#privacy) has the details.

</details>

<details>
<summary><b>Can I put my art or brand behind the menu?</b></summary>
<br>

Yes, for free. Labels are faint pictures of 240 by 60 pixels that drift behind the menu for 30 days, and a person checks each one first. The site's [Labels section](https://dreamports.net/about/#labels) says how to ask.

</details>

<details>
<summary><b>I found a security problem. Where do I report it?</b></summary>
<br>

Privately, please. [SECURITY.md](SECURITY.md) explains how to reach the team directly or open a private security report.

</details>

## Mirrors and backup

Dreamports is kept in three places so an outage on one host never stops the project: [GitHub](https://github.com/NahuelGenchi/dreamports) (primary), [Codeberg](https://codeberg.org/dreamports/dreamports) (read-only failover mirror), and [Radicle](https://app.radicle.xyz/nodes/iris.radicle.xyz/rad:z4RM3Dzp3YbfKwRXg2Y98cVrXn13P) (peer-to-peer copy, ID `rad:z4RM3Dzp3YbfKwRXg2Y98cVrXn13P`). To clone and seed the Radicle copy on your own computer, run `rad clone rad:z4RM3Dzp3YbfKwRXg2Y98cVrXn13P`. [Mirrors and backup](docs/MIRRORS.md) explains how syncing, failover and rights-holder removals work across all three.

## License and credits

The code is free and open source under the [MIT License](LICENSE). These aren't covered by it:

- The pictures on this page and the recordings in [`public/media/`](public/media/) are captures of play, and show the games they come from.
- The small stars are the [Pixel Art Animated Star](https://soulofkiran.itch.io/pixel-art-animated-star) by Narik, recolored and used under Narik's terms. Thank you, Narik!

The site and the social preview are set in [Monocraft](https://github.com/IdreesInc/Monocraft) by Idrees Hassan, under the SIL Open Font License, in [`src/assets/fonts/OFL.txt`](src/assets/fonts/OFL.txt).

Game names and trademarks belong to their owners. Dreamports is an unofficial fan project, not affiliated with or endorsed by Sega, Nintendo, or any other publisher.
