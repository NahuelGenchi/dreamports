# Mirrors and backup

[Back to README](../README.md) · [Notices from rights holders](RIGHTS.md) · [Working with publishers](PUBLISHERS.md) · [Written in: #2192](https://github.com/NahuelGenchi/dreamports/issues/2192)

## In plain words

Dreamports keeps its source code in three places so no outage, account lockout or collateral takedown on one host can take the project down:

| Tier | Where it lives | Role |
| :--- | :--- | :--- |
| **Tier 1 (primary)** | [GitHub](https://github.com/NahuelGenchi/dreamports) | Active home for code, issues, pull requests and automated checks |
| **Tier 2 (failover mirror)** | [Codeberg](https://codeberg.org/dreamports/dreamports) | Read-only mirror on an EU non-profit Forgejo host, with Issues and Pull Requests switched off while GitHub is active so discussions never split |
| **Tier 3 (peer-to-peer)** | [Radicle](https://app.radicle.xyz/nodes/iris.radicle.xyz/rad:z4RM3Dzp3YbfKwRXg2Y98cVrXn13P) (`rad:z4RM3Dzp3YbfKwRXg2Y98cVrXn13P`) | Cryptographically signed peer-to-peer Git repository (`rad clone rad:z4RM3Dzp3YbfKwRXg2Y98cVrXn13P`) with delegate threshold `1` protecting `main` and `refs/tags/*`, seeded to public Radicle nodes |

Every tier is free and needs no paid server or Cloudflare dependency for the repository or `/dreamport`.

## Rights holders and publishers

Mirrors exist strictly for outage, account-lockout and collateral-takedown resilience, never to dodge a rights holder's request. When a rights holder asks for a game or clip to be removed under [Notices from rights holders](RIGHTS.md), the removal is merged into `main` and synced cleanly to Codeberg and Radicle so removed games do not stay hosted on mirrors. Rights holders who want to build an official Dreamport under their own license can still reach the team as [Working with publishers](PUBLISHERS.md) explains.

## Syncing all three tiers from your machine

No Radicle keys or mirror tokens ever go in GitHub Actions or in the repository. After changes merge into `main` on GitHub, the maintainer updates all tiers from their own computer:

```bash
git sync-mirrors
```

That local Git alias fetches `origin/main` and pushes `main` and all tags to `codeberg` (SSH deploy key) and `rad` (when configured), then runs `rad sync --announce`.

To set up the alias on a new maintainer machine:

```bash
git remote add codeberg git@codeberg.org:dreamports/dreamports.git
git config --local alias.sync-mirrors '!f() { git fetch origin main && git push codeberg refs/remotes/origin/main:refs/heads/main && git push codeberg --tags && (git remote get-url rad >/dev/null 2>&1 && git push rad refs/remotes/origin/main:refs/heads/main && git push rad --tags && rad sync --announce || true); }; f'
```

## How `/dreamport`, claims and code maps work across all three tiers

`forge.json` at the top of the repository lists all three tiers and names the single active tier (`"active"`).

- **Code maps and progress maps** (`games/*/proof/`, `docs/progress/*.svg`, `docs/STATUS.md`, each Dreamport's `games/<game>/README.md`, and console kit READMEs with shared-code maps) live inside Git itself and render on GitHub, Codeberg, Radicle and offline.
- **Live tier detection (`npm run dp -- forge probe`)** checks GitHub, Codeberg, and Radicle in priority order for Git reachability, tracker read/write capability, and current `main` commit. Writes never go to a read-only mirror (such as Codeberg while its issues and pull requests are turned off), preventing split-brain claims while automatically falling through to a live writable tier when GitHub is down.
- **Updating `main` (`npm run dp -- newest` and `npm run dp -- update`)** tries `upstream`, `origin`, `codeberg`, and `rad` in order (falling back to direct URLs from `forge.json` even on fresh clones without extra remotes), so `/dreamport` still reaches the latest `main` if GitHub is unreachable.
- **3-way fast-forward recovery (`npm run dp -- forge sync --yes`)** compares `refs/heads/main` across all reachable tiers and fast-forwards every lagging live tier to the strictly newest descendant commit (so when GitHub or Codeberg comes back online after an outage, it automatically receives work merged on another tier without ever force-pushing on divergence).
- **End-to-end work without GitHub (`forge issue`, `forge submit`, `forge readme`, `share`, `tasks`)** opens issues, submits PRs or Radicle patches, publishes Codeberg Pages (`pages` branch) or local Radicle preview commits, supports Radicle hex issue IDs in `entry.md` and branch names, and regenerates `docs/STATUS.md`, `docs/progress/*.svg`, and game/kit READMEs locally with zero GitHub Actions dependency.
- **Tasks and console kits (`tools/lib/forge.mjs`, `tools/lib/claims.mjs`, `tools/kit.mjs`)** discover a game's tasks by label and `### Game folder` without needing GitHub Sub-issues, and `src/lib/claims-state.mjs` resolves `/claim` and `/release` comments deterministically (14-day expiry, 7 days for foundations) with no bot or server required.
- **Milestones on Radicle** are stored as `milestone:<slug>` labels and a `Milestone:` line so grouping stays consistent across all three tiers.

## Mirroring issues, pull requests, and failing over

Git mirrors copy code and history, while issues, comments, labels, and pull requests can also be mirrored 1:1 across GitHub, Codeberg, and Radicle:

- **Codeberg (24/7 via GitHub Actions)**: for true 1:1 historical issue and merged PR numbers (`#1` onward), run Codeberg's built-in **New Migration -> GitHub** once into `dreamports/dreamports` (checking Issues, Pull Requests, Labels, and Comments), then add a `CODEBERG_TOKEN` secret in GitHub repository Settings → Secrets and variables → Actions. [`.github/workflows/mirror-codeberg.yml`](../.github/workflows/mirror-codeberg.yml) then keeps `main`, tags, new/updated issues, comments, labels, and open pull requests synced to Codeberg 24/7 even when no local computer is on (and skips cleanly while `CODEBERG_TOKEN` is unset or Codeberg Issues are turned off).
- **Radicle (local signing with TPM2 background sync)**: `npm run dp -- forge mirror --to radicle --all` mirrors all historical and active GitHub issues (with `gh:<N>` labels, comments, and open/closed state) plus live open pull requests as Radicle patches using `--no-announce` batching and a single `rad sync --announce` at the end. Subsequent incremental runs (`npm run dp -- forge mirror --to radicle`) sync only changes since the last checkpoint in `.dreamports/mirror-state-radicle.json` (gitignored), keeping your Radicle signing key strictly on your own machine.
- **Offline JSON snapshot**: back up the active forge locally at any time (never commit the backup file):

```bash
npm run dp -- forge status
npm run dp -- forge backup
```

If GitHub becomes unavailable and you decide to fail over to Codeberg or Radicle:

1. **On Codeberg**, enable Issues and Pull Requests in repository settings (keep them disabled while GitHub is healthy).
2. **Replay active issues, labels, milestones and claims** from your latest backup (add `--yes` after reviewing the dry run):
   ```bash
   npm run dp -- forge restore --to codeberg --open-only
   ```
   *(Or `--to radicle` for peer-to-peer failover with `rad issue` and `rad patch`.)*
3. **Switch the active forge** (updates `forge.json`, `public/_redirects` for `dreamports.net/code`, and the kit tables in `README.md`, `docs/STATUS.md` and `games/README.md`):
   ```bash
   npm run dp -- forge failover codeberg --yes
   ```
4. **Commit, push to all reachable tiers, and publish the static site** (`npm run build` produces static `dist/` files that can be deployed to Cloudflare, Codeberg Pages, or any static host).

## What stays GitHub-hosted while GitHub is Tier 1

Claims, task discovery, progress maps, and milestone labels now work identically across GitHub, Codeberg, and Radicle using only plain issues, plain labels, `/claim` comments, pull requests or patches, and Git files — with zero reliance on GitHub Sub-issues, `issue-maps.yml`, `claims.yml` bot polling, or native GitHub Milestones. While GitHub is active, convenience workflows in `.github/workflows/` (CI emulator checks, moderation bot, first-entry bot, `project-tracking.yml` label helper, `readme.yml`, and `live-site.yml`) and GitHub Pages previews run on GitHub. On Codeberg or Radicle, every proof and check still runs locally with `npm run dp -- ready`, `npm run check` and `npm run build`; Codeberg Pages (`pages` branch) hosts playable previews, and a self-hosted runner is optional if remote CI is wanted later.

## Offline Radicle key backup and recovery

Your Radicle identity in `~/.radicle/keys/` controls who can publish canonical `main` commits and tags on Tier 3. Never commit `~/.radicle` or put keys in CI.

- Back up `~/.radicle/keys/radicle` (encrypted private key) and `~/.radicle/keys/radicle.pub` to encrypted offline storage (such as an encrypted USB drive kept off this computer).
- Store your `rad auth` passphrase separately in a password manager or offline recovery sheet.
- To recover on a new computer: install Radicle (`curl -sSLf https://radicle.xyz/install | sh`), copy `radicle` and `radicle.pub` into `~/.radicle/keys/` (`chmod 700 ~/.radicle/keys && chmod 600 ~/.radicle/keys/radicle`), run `rad auth` to unlock the key, run `rad node start`, and clone the repository with `rad clone rad:z4RM3Dzp3YbfKwRXg2Y98cVrXn13P`.
