# GitHub situation and sandbox constraints

## Repository layout (github.com/Bfreak/TrackHat-Opentrack, from 2026-12-31)
A fork of `opentrack/opentrack`, used one way only: we pull upstream releases in when we decide to; nothing
ever goes back upstream (no pushes, no PRs). **One line for Windows and Linux**: both are built from the same
commits and released from the same tag, so they always have the same version and code.

| Branch | Role |
|---|---|
| `main` (default) | The only line for both platforms (`trackhat-2026.1` until the owner renames it on GitHub). Every push builds the Windows installer + zip and the Linux AppImage. Platform-only code is kept apart in the code (`#ifdef`, installer, `scripts/linux/`), never by branch. |
| `fix/<topic>`, `feature/<topic>` | One topic per branch, e.g. `fix/usb-selective-suspend`. Draft PR into `main`, merged when both CI workflows are green, then deleted. |
| `experiment/<topic>` | Long-running prototypes (`experiment/mediapipe`). Merge `main` in to stay current; land via PR into `main`. |
| `release/<version>` | Only when a shipped release needs a hotfix after `main` has moved on: branch from its tag, fix, tag again, merge back into `main`. None exists yet. |
| `claude/<topic>` | Cloud sessions' own branches (also built by CI). Tell a cloud session which `fix/`/`feature/` branch to use instead when you can. |

- **Releases:** push a tag `trackhat-opentrack-<version>` on `main` (e.g. `trackhat-opentrack-2026.1-beta3`).
  `trackhat-release.yml` creates one **draft** release (pre-release for `-beta`/`-rc`/`-alpha`), notes from
  `docs/trackhat/RELEASE-NOTES-<version>.md` if it exists; the Windows workflow attaches the installer and zip, the
  Linux workflow the AppImage and X-Plane plugin (only after the distro tests pass). Publish the draft by hand once
  both platforms are on it. A manual run with `release_tag` still attaches to an existing release.
- **Changelog:** one `CHANGELOG.md` for both platforms; mark entries that apply to one platform only with
  "(Windows)" or "(Linux)".
- Tags: `trackhat-opentrack-<version>` for Trackhat releases. Keep upstream's `opentrack-2026.1.0`: it is the
  base of `main` and `git describe` needs it for the version string.
- Upstream code: `git fetch upstream` (the fork's old `master` mirror was deleted on 2026-12-31). Taking a new
  opentrack: merge the upstream release *tag* (not upstream `master`) into `main` on a `feature/` branch.
- CI: "Trackhat Windows (MSVC)" and "Trackhat Linux (AppImage)" build pushes to `main`, `fix/**`, `feature/**`,
  `experiment/**`, `release/**`, `claude/**` and release tags. Windows skips PRs from branches in this repo (their
  push already built them). Upstream's "CMake" workflow is disabled in the Actions UI.
- Old branches, all merged into the main line or split (2026-12-31), to be deleted: `trackhat-setup-wizard`,
  `trackhat-linux`, `trackhat-linux-xs8q55` (split into `fix/usb-selective-suspend` and `feature/tilt-recorder`),
  `master`; `trackhat-mediapipe-prototype` to be renamed `experiment/mediapipe`.
- **Cloud sessions can push commits and open PRs, but GitHub refuses them renaming or deleting branches**
  (HTTP 403 from the session's proxy, 2026-12-31). The owner does those in the GitHub web UI (Branches page).

### Updating a clone made before 2026-12-31
    git branch -m trackhat-2026.1 main
    git fetch origin --prune
    git branch -u origin/main main
    git remote set-head origin -a

## Local clone conventions
- `origin` = `Bfreak/TrackHat-Opentrack` (push here); `upstream` = `opentrack/opentrack` with push URL `DISABLED`.
- `gh` default repo is the fork (`remote.origin.gh-resolved=base`), so `gh pr create` never targets upstream.
- New clone: `git clone https://github.com/Bfreak/TrackHat-Opentrack.git`, then
  `git remote add upstream https://github.com/opentrack/opentrack.git && git remote set-url --push upstream DISABLED`
  and `gh repo set-default Bfreak/TrackHat-Opentrack`.

## Registry is virtualised for Claude Code in the desktop app (owner's PC)
The Claude desktop app is a packaged (MSIX) Windows app. Every process it starts (PowerShell, `reg`, and opentrack
itself when launched from there) sees a **private copy of HKCU**: reads fall through to the real registry until the
first write, writes and deletes stay private. So `Remove-Item HKCU:\Software\trackhat-v3` from a Claude shell does
nothing to what the owner's opentrack sees, and an opentrack started from a Claude shell doesn't see the owner's
settings. Found 2026-11-19: the setup wizard "never opened" because the real `trackhat-setup-wizard-done` was still set.
- To read or change the **real** HKCU, put the `reg query` / `reg export` / `reg delete` commands in a `.bat` and
  start it through Explorer: `Start-Process explorer.exe -ArgumentList '"C:\path\script.bat"'`; have it write its
  output to a file under Documents.
- To test what the owner gets, start opentrack the same way (through Explorer, e.g. the Start menu `.lnk`). It
  then has no foreground rights, so its windows may sit behind others in screenshots.
- Files are not affected (Documents, Program Files); installers/uninstallers run elevated, outside the package.

## Cloud sandbox (only if a session runs there)
- GitHub access is a repo-scoped allowlist via the session proxy; attach `Bfreak/TrackHat-Opentrack` with `add_repo`.
- Don't try to bypass the proxy policy (curl with tokens, alternate hosts). Report the denial instead.

## Sandbox facts (cloud Linux, only relevant if you resume there)
- Network from the shell is an allowlist (package registries + GitHub via proxy); other sites are refused.
- Work lived under `/home/claude/work/`: `opentrack-upstream` (repo), `qt/6.8.3/{gcc_64,mingw_64}`, `cv-win/install`, `oscpack-win`,
  `ort-win`, `ort-dl`, `build` (Linux), `build-win`, `install-win`. None of this persists beyond the session; rebuild with the docs.
- Real camera/Windows testing is impossible there; Wine 9 is available for GUI smoke tests.
