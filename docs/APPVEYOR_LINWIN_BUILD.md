# LinWin AppVeyor evaluation build

This branch adds a project-specific, free AppVeyor Linux build recipe for
LinWin's Qt 6 application. It builds on Ubuntu 24.04, runs CTest and virtual
display startup checks, validates the staged install tree, and packages a
checksummed DEB as an evaluation artifact. It does not publish a release or
deploy anything.

The first AppVeyor project setup must use the free open-source plan and the
public `sudipdasin/LinWin` repository. Configure the project for manual builds
only: disable push, pull-request, tag and scheduled triggers; allow one job at
a time; configure no deployment or production secrets. The repository-side
branch filter is restricted to `codex/appveyor-linwin-evaluation`. Confirm the
account has no active hosted build before submitting one reviewed commit.

On AppVeyor's Ubuntu 24.04 worker, the same phases can be run manually using:

```sh
bash ci/appveyor-linwin.sh prepare
bash ci/appveyor-linwin.sh build
```

Both commands intentionally require `APPVEYOR=true`; `prepare` also installs
packages with `sudo` and is meant only for AppVeyor's disposable Linux worker.
The local workspace currently lacks the Qt 6 development toolchain, so a
native build must be validated by the hosted evaluation job after manual-only
project settings are verified.
