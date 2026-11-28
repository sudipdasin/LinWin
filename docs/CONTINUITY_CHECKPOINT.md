# LinWin continuity checkpoint

Updated: 2026-11-28

## Core objective

Build a Windows-familiar Linux desktop experience for XFCE that can be entered,
returned from, or closed while keeping the host desktop recoverable. LinWin is
still an experimental overlay and optional XFCE/X11 session adapter; it is not
yet a feature-complete or visually exact Windows shell.

## Current workspace and source state

- Active project checkout: `/workspace/scratch/b409785e0910/LinWin`.
- Integration branch: `codex/shell-ux-milestone-1`.
- Latest code integration commit: `ac88d54` (GitHub asset-digest verification).
- At code merge HEAD `ac88d54`, the local branch was 25 commits ahead of the
  cached `origin/codex/shell-ux-milestone-1` (`a23f4d4`) and 30 commits ahead
  of cached `origin/main` (`a0772e1`). Tracking refs were not refreshed. The
  recorded `origin/main` is an ancestor of the local branch. No remote refs
  were changed, pushed, or merged.
- The updater, bounded file search, Start menu, and snap-layout milestones are
  integrated locally. The release-asset validator was merged from
  `codex/package-validation-beta8` as `ba52ca2`; its eight focused Python tests
  pass. Python bytecode/test caches are now ignored by `.gitignore`.
- GitHub Actions and CircleCI have not been invoked. Do not push this branch,
  publish a release, or deploy through a Git-based workflow while those gates
  remain disabled.

## Verification evidence and build blocker

- At the earlier updater checkpoint `0ecafac`, updater tests passed 22/22 and
  Ubuntu 24.04 and Debian 13 CTest passed 9/9; package metadata, checksums,
  updater target, and runtime-library checks passed for both distro packages.
- Later recorded sequential results: file search completed a Debian build and
  9/9 CTest after the hidden-file fix; Start menu completed a build and 10/10
  tests; the snap-layout unit test passed. The full snap application build,
  full native suite, and multi-monitor behavior are still unverified.
- The release validator and updater now both require the Qt Concurrent runtime
  package (`libqt6concurrent6t64` on Ubuntu/Mint and `libqt6concurrent6` on
  Debian 13). Release JSON parsing also reports malformed/duplicate entries
  instead of crashing or silently replacing an asset. This fix was developed
  on `codex/release-validator-concurrent`, passed the full Python suite, and
  was merged locally as `c1d70f0`.
- The updater no longer depends on the unavailable Vercel JSON feed. It now
  reads the public GitHub Releases API, validates each tagged asset URL, and
  permits redirects only to GitHub's documented release-asset host. When the
  API provides a well-formed asset SHA-256, the updater also cross-checks it
  against the `SHA256SUMS` entry. The README now points to the GitHub Releases
  page. Existing packages that still pin the
  old Vercel feed need one manual install of a package containing this change
  before in-app updates can resume. The Vercel portal itself remains
  unavailable; no release or deployment was performed.
- At the latest integration HEAD, the full Python suite passed 29/29, all
  project Python files parsed, the session-wrapper check passed, `git
  diff --check origin/main..HEAD` passed, and `git fsck --full --no-reflogs`
  found no unreachable objects. Git reports zero garbage objects. GitHub
  Actions and CircleCI were not invoked.
- The active Debian 13 workspace has no CMake or Qt 6 development packages and
  no restored Noble sysroot/build directory. `apt-get download cmake` cannot
  locate the package in the current package index. Do not claim a new C++ build
  or full CTest run passed here.
- Next native verification, once a supported Qt 6.4.2 toolchain is restored:
  configure from the exact integration HEAD; build/run
  `linwin-snap-layout-tests`; inspect X11 multi-monitor behavior; build the
  complete app and run all CTest; confirm Qt Concurrent packaging; then build
  distro packages. Work serially to avoid the previous resource exhaustion.

## Pending merge ledger

- `codex/clipboard-windows-mode` has two unique commits for Windows-style
  middle-click paste semantics. A read-only merge-tree check reports content
  conflicts in `src/clipboard_history_widget.cpp` and
  `tests/test_clipboard_center.cpp`; its Qt tests have not been run against the
  current integration branch. Resolve and validate after restoring the Qt
  toolchain.
- `codex/desktop-canvas-identity` has two unique source commits and one
  patch-equivalent test commit. A read-only merge-tree check reports conflicts
  in `CHANGELOG.md`, `CMakeLists.txt`, `README.md`, and
  `src/app_launcher_widget.cpp`. Review and test the source changes before
  considering a local merge.
- `feature/major-user-experience-1.0.0-beta5` has a patch-equivalent clipboard
  quick-picker change already represented in the current history; do not merge
  a duplicate.
- Three older work areas contain uncommitted changes and remain untouched:
  `LinWin-next` (stale `main`, 12 behind its recorded remote, with setup-wizard
  work), `LinWin-major` (clipboard/desktop work), and `LinWin-latest`
  (modular-shell/taskbar work). Preserve their working copies; inspect and
  checkpoint their exact diffs before moving any of that work.
- Clean redundant worktrees for already integrated milestones were removed;
  their local branch refs remain available. The two clean, unmerged clipboard
  branches and all dirty work areas were retained.

## Visual approval gate

The owner requested six desktop, Start-menu, and logo variations and approval
before visual selection. That choice remains outstanding. Continue independent
functional and reliability work; do not select or implement a new visual
direction until the owner chooses one.

## Durable beta.10 packages

- Mint 22.x / Ubuntu 24.04 amd64 package: Library ID
  `libfile_a355f469faf08191b778eae83e65be0c`; SHA-256
  `747123d431493b5367c04fe6ea3d653c8ef3add8fb08c1a46f501611821153d6`.
- Debian 13 amd64 package: Library ID
  `libfile_27de78fb10308191b01f20579a158c25`; SHA-256
  `c3e9404e6986783255e38d2216a6d7c3f586e653ec092e351b33365171e25822`.
- Checksum file Library ID: `libfile_d90497199ee881918a5a425815034316`.
- These packages predate the integrated file-search, Start-menu, snap-layout,
  and release-asset-validation changes.

## Live deployment blocker

The public portal `https://linwin-beta9-downloads.vercel.app/` remains at beta.9;
`/releases.json` returned 404 in the last recorded check and Vercel returned
`402 payment_required` for its 100 deployments/day limit. The new local updater
code uses GitHub directly, so portal deployment is no longer required for
update discovery. Older installed packages still require a manual update to
receive this code. Do not change billing/security settings or trigger a
Git-based deployment.

## Latest recovery artifact

- Updated full snapshot (including the latest integration refs and all
  previously preserved dirty worktree patches):
  `/workspace/scratch/b409785e0910/LinWin-workspace-recovery-20261128-r7.tar.gz`.
- Its adjacent `.sha256` file records the verified checksum. The Git bundle
  was verified. This is a local recovery artifact; no repository files were
  copied into the project tree.
