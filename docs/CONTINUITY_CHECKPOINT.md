# LinWin continuity checkpoint

Updated: 2026-11-29

## Project objective

Build a Windows-familiar Linux desktop experience for XFCE while keeping the
host desktop recoverable. LinWin is an experimental overlay and optional
XFCE/X11 session adapter; it is not yet a feature-complete or visually exact
Windows shell.

## Current repository state

- The active checkout is `/workspace/scratch/b409785e0910/LinWin` on
  `codex/shell-ux-milestone-1` at `c351b8335a4a670af2bf18e1040105ebac09ced4`.
- PR #28 merged the evaluated desktop milestone into the development branch.
  The merged tree matches the tested AppVeyor head
  `b074fef851c2b6d586d407909535e25194777d57`.
- PR #29 refreshed this checkpoint after the merge. The local checkout was
  restored from the remote development branch, is synced to its current head,
  and is clean. The earlier local-only checkpoint `ac88d54` was
  not found as a remote commit; do not assume unpushed work from the pruned
  workspace has been recovered.
- `main` remains at `a0772e16b548526c4daf24ef9d2072fb1440a3ff`; no changes
  were merged to `main`.
- GitHub Actions and CircleCI were not invoked. AppVeyor remains a manually
  triggered evaluation build, restricted to
  `codex/appveyor-linwin-evaluation`; push and PR webhooks are disabled.

## Verification

- AppVeyor build `55186912` succeeded on exact source head `b074fef` using
  Ubuntu 24.04. It passed 29 Python tests, 11/11 CTest tests, version and Xvfb
  startup checks, staged-install checks, DEB metadata checks, and SHA-256
  validation. The merge commit has the same Git tree as that tested head.
- A fresh local run also passed all 29 Python tests. The local runtime lacks
  Qt 6 and GLib/GIO development packages, so a second native C++ build cannot
  run in this workspace; use the successful hosted C++ build as the build
  evidence.
- AppVeyor produced an evaluation DEB artifact. It was not published as a
  GitHub release and must not be described as an official release package.

## Branch and version review

- The repository currently has 140 remote branches. Representative branch
  comparisons against the development branch found several already-merged,
  behind, or substantially diverged candidates. Large branches such as
  `build/render-xfce-candidate`, `fix/preview7-regression-compile`, and
  `test/preview18-independent-dock` remain unreviewed and unmerged; review
  each for unique changes and run its tests before integrating it.
- The source changelog identifies the GitHub-release updater work as
  unreleased. Source/package metadata is at beta.10 / Debian revision 10, but
  the latest published GitHub release is still `v1.0.0-beta.8`. Do not treat
  the evaluation DEB as a published beta.10 release.
- The updater reads GitHub Releases directly, validates tagged asset URLs and
  checksums, and supports target-specific package dependencies. Existing
  installations pinned to the retired Vercel feed need one manual package
  update before the new in-app updater can run.

## Continuing work

- Keep `main` unchanged until a separately verified release candidate is
  approved. No production release or deployment was performed by PR #28.
- Continue functional work on the development branch. Review divergent feature
  branches individually; do not merge them solely because their names sound
  relevant.
- The requested visual direction selection remains an owner gate. Continue
  independent reliability and functional work while it is pending.
- The application still uses an overlay and optional X11/XFCE adapter. Full
  Windows-shell fidelity, Wayland session support, multi-monitor behavior,
  and production-ready rollback remain unverified or incomplete.
