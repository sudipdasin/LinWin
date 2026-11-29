# In-app updates

The update center checks once per day by default and can also be run manually
from **Settings → App updates**. It only notifies about an update; it never
installs one without the user's confirmation. Installation runs through
`pkexec` and `apt-get`, so the desktop shows the normal system authorization
prompt and package-manager errors remain visible in LinWin.

The updater reads published releases from the public GitHub Releases API at
`api.github.com/repos/sudipdasin/LinWin/releases`. This removes the Vercel feed
deployment from the update path. GitHub documents this public release listing
as available without authentication and exposes each asset's browser download
URL. The updater supports amd64 packages on Linux Mint 22.x and Ubuntu 24.04
(the Ubuntu package), and Debian 13 (the Debian package). Other distributions,
architectures, and Wayland-specific session integrations are not supported by
this updater milestone. The updater selects the newest complete `beta.N`
release numerically, so `beta.10` sorts after `beta.9`; it skips entries
without the correct package and `SHA256SUMS` file.

The updater accepts HTTPS metadata only from the GitHub API endpoint for this
repository, asset URLs only from this repository's tagged release path, and
asset redirects only to GitHub's documented release-asset host. Before
installation it requires the exact expected release download URL, downloads the
matching package and checksum over HTTPS, checks the SHA-256 digest, inspects
package name/version/architecture and Qt runtime dependencies, and compares
the Debian package version with the installed one using `dpkg`. When GitHub's
release metadata includes an asset digest, LinWin also requires it to match the
release `SHA256SUMS` entry. The checksum file is not currently signed, so these
checks detect download corruption and manifest disagreement but do not
independently authenticate the release publisher. Stable tags are intentionally
skipped until their Debian package-version mapping is documented and tested.

Packages installed before the GitHub API migration still use the previous
Vercel endpoint. Install the first GitHub-API-enabled package manually from the
[LinWin Releases page](https://github.com/sudipdasin/LinWin/releases); later
updates can then be discovered and installed from LinWin.

Manual checks remain available when automatic checks are disabled. Network
failures do not block LinWin's normal shell features. If the package manager is
busy, authorization is cancelled, or installation fails, LinWin reports the
failure and leaves the currently installed package in place.
