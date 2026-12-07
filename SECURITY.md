# Security

## How dreamports.net works

Dreamports is served from Cloudflare Static Assets alongside a small Cloudflare Worker (`worker/`) and a Cloudflare D1 database:

- **Static pages and games.** The site's pages, media, console kits (`/kit/`), and Dreamports (`/play/<game>/`) are built as static files with security headers and Content Security Policy rules (`public/_headers`). Players' own ROMs, discs, and saves stay in their browser and are never uploaded to Dreamports.
- **Profiles and sign-in (`/api/*`, `/players/*`).** Players can optionally sign in with Google, Discord, or GitHub (OAuth 2.0 with PKCE) or Steam (OpenID 2.0). Dreamports stores only the provider's account ID, never passwords, email addresses, provider tokens, or friends lists. Sessions use `__Host-` `HttpOnly`, `Secure`, `SameSite=Lax` cookies backed by SHA-256 token hashes in D1, and state-changing browser endpoints require same-origin requests. Desktop and handheld apps sign in with explicit browser consent via `127.0.0.1` loopback PKCE or short-lived `XXXX-XXXX` device codes (`app_grants`) to receive hashed, revocable `dpa_` bearer tokens (`app_tokens`) strictly scoped to achievement sync (`GET`/`POST /api/app/achievements`, `POST /api/app/sign-out`), rejected on all `/api/me*` routes and cross-site `Origin`/`Sec-Fetch-Site` requests.
- **Achievements.** Achievements earned while signed in are stored in D1 and validated against static per-game lists generated at build time (`/achievements/<game>.json`).
- **Gameplay bug reports (`POST /api/reports`).** Reports sent from a game's settings menu carry compressed input recordings and optional save-state snapshots (never ROMs). They are guarded by Cloudflare Turnstile, payload size limits, and per-sender/global rate limits using daily salted hashes rather than stored IP addresses. Reading reports (`GET /api/reports`) requires the owner's `REPORTS_KEY` secret.
- **Local tools and automation.** Contributor proof tools (`tools/`) run only on contributors' computers, and repository workflows (`.github/`) handle checks, claims, and moderation.
- **Signed native launcher modules.** Official Dreamports release modules and manifests are signed offline with Ed25519 (`launcher/sign.mjs`); the private signing key never lives on release servers or in the repository. The launcher ships only the built-in public key (`DP_RELEASE_PUBKEY` in `launcher/verify.h`) and verifies Ed25519 signatures before parsing release manifests or dynamically loading modules (`dlopen` / `LoadLibrary`). Where a file came from is never what is trusted: a release's files may be read from any web address or plain folder the player names, a source whose list is not signed by the release key is passed over and named, and every game's file is still checked against the signed list and its own signature before it is installed.

## Reporting a problem

If you find a security issue in the live site, the Worker API, a Dreamport under `/play/`, the local contributor tools, repository workflows, or a leaked credential, please report it privately:

1. Open the [**Security** tab](https://github.com/NahuelGenchi/dreamports/security) of this repository.
2. Choose **Report a vulnerability** and describe what you found and how to reproduce it.

Please do not open a public issue or pull request with exploit details. Only the repository owner can see private vulnerability reports.

## Projects listed on the site

Dreamports also links to external ports and games that live in their own repositories. Report bugs or vulnerabilities in those projects to their maintainers. Tell us here too if a listed project starts shipping ROMs or harmful downloads so its listing can be removed.
