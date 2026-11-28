import importlib.util
import json
import unittest
from pathlib import Path
from urllib.request import Request
from unittest.mock import patch


MODULE_PATH = Path(__file__).parents[1] / "scripts" / "linwin_updater.py"
spec = importlib.util.spec_from_file_location("linwin_updater", MODULE_PATH)
updater = importlib.util.module_from_spec(spec)
spec.loader.exec_module(updater)


def release(tag, files):
    assets = []
    for filename in files:
        assets.append({
            "name": filename,
            "browser_download_url": f"{updater.DOWNLOAD_ROOT}/{tag}/{filename}",
        })
    return {"tag_name": tag, "draft": False, "assets": assets}


class UpdaterTests(unittest.TestCase):
    def test_platform_routing_is_narrow_and_uses_mint_ubuntu_package(self):
        self.assertEqual(updater.package_target({"ID": "linuxmint", "VERSION_ID": "22.3"}), "ubuntu")
        self.assertEqual(updater.package_target({"ID": "ubuntu", "VERSION_ID": "24.04"}), "ubuntu")
        self.assertEqual(updater.package_target({"ID": "debian", "VERSION_ID": "13"}), "debian")
        with self.assertRaisesRegex(ValueError, "support Linux Mint 22"):
            updater.package_target({"ID": "debian", "VERSION_ID": "12"})

    def test_beta_versions_are_sorted_numerically(self):
        self.assertGreater(updater.tag_key("v1.0.0-beta.10"), updater.tag_key("v1.0.0-beta.9"))
        self.assertGreater(updater.tag_key("v1.0.0"), updater.tag_key("v1.0.0-beta.99"))
        self.assertEqual(updater.package_version_for_tag("v1.0.0-beta.10"), "1.0.0-10")

    def test_beta10_feed_supersedes_beta9_for_both_targets(self):
        beta9 = release("v1.0.0-beta.9", [
            "linwin-1.0.0-beta.9-ubuntu-24.04.deb", "linwin-1.0.0-beta.9-debian-13.deb", "SHA256SUMS"
        ])
        beta10 = release("v1.0.0-beta.10", [
            "linwin-1.0.0-beta.10-ubuntu-24.04.deb", "linwin-1.0.0-beta.10-debian-13.deb", "SHA256SUMS"
        ])
        for target, suffix in (("ubuntu", "ubuntu-24.04"), ("debian", "debian-13")):
            selected = updater.choose_release([beta9, beta10], target)
            self.assertEqual(selected["tag"], "v1.0.0-beta.10")
            self.assertEqual(selected["version"], "1.0.0-10")
            self.assertEqual(selected["asset"], f"linwin-1.0.0-beta.10-{suffix}.deb")
            self.assertEqual(
                selected["asset_url"],
                f"{updater.DOWNLOAD_ROOT}/v1.0.0-beta.10/linwin-1.0.0-beta.10-{suffix}.deb",
            )
            self.assertEqual(
                selected["checksums_url"],
                f"{updater.DOWNLOAD_ROOT}/v1.0.0-beta.10/SHA256SUMS",
            )

    def test_github_feed_and_asset_redirects_are_host_pinned(self):
        self.assertEqual(
            updater.FEED_URL,
            f"https://api.github.com/repos/{updater.REPOSITORY}/releases?per_page=100",
        )
        self.assertTrue(updater.trusted_update_url(updater.FEED_URL))
        self.assertFalse(updater.trusted_update_url("https://attacker.invalid/releases.json"))
        self.assertFalse(updater.trusted_update_url("https://api.github.com.evil.invalid/releases"))
        self.assertFalse(updater.trusted_update_url(f"https://{updater.API_HOST}:8443/repos/{updater.REPOSITORY}/releases?per_page=100"))
        self.assertFalse(updater.trusted_update_url(f"https://{updater.API_HOST}:bad/repos/{updater.REPOSITORY}/releases?per_page=100"))
        self.assertFalse(updater.trusted_update_url(f"{updater.FEED_URL}#fragment"))
        self.assertFalse(updater.trusted_update_url(f"https://{updater.RELEASE_HOST}/attacker/repo/releases/download/v1/a.deb"))
        self.assertTrue(updater.trusted_update_url(f"https://{updater.RELEASE_ASSET_HOST}/signed-asset"))
        handler = updater.HttpsRedirectHandler()
        request = Request(updater.FEED_URL)
        self.assertIsNotNone(handler.redirect_request(request, None, 302, "Found", {}, updater.FEED_URL))
        asset_url = f"{updater.DOWNLOAD_ROOT}/v1.0.0-beta.10/file.deb"
        self.assertIsNotNone(handler.redirect_request(
            Request(asset_url), None, 302, "Found", {},
            f"https://{updater.RELEASE_ASSET_HOST}/signed-asset",
        ))
        with self.assertRaisesRegex(ValueError, "insecure update redirect"):
            handler.redirect_request(Request(asset_url), None, 302, "Found", {}, "https://attacker.invalid/release.deb")
        with self.assertRaisesRegex(ValueError, "insecure update redirect"):
            handler.redirect_request(Request(asset_url), None, 302, "Found", {}, "http://github.com/file.deb")

    @patch.object(updater, "build_opener")
    def test_fetch_pins_the_github_api_version_header(self, build_opener):
        class FakeResponse:
            headers = {}

            def __enter__(self):
                return self

            def __exit__(self, *_args):
                return False

            def geturl(self):
                return updater.FEED_URL

            def read(self, _limit):
                return b"[]"

        build_opener.return_value.open.return_value = FakeResponse()
        self.assertEqual(updater.fetch(updater.FEED_URL, limit=1024), b"[]")
        request = build_opener.return_value.open.call_args.args[0]
        self.assertEqual(request.get_header("X-github-api-version"), updater.GITHUB_API_VERSION)
        self.assertEqual(request.get_header("Accept"), "application/vnd.github+json")

    @patch.object(updater, "is_newer", return_value=True)
    @patch.object(updater, "fetch")
    def test_update_check_reads_the_github_releases_api(self, fetch, _is_newer):
        fetch.return_value = json.dumps([release("v1.0.0-beta.10", [
            "linwin-1.0.0-beta.10-ubuntu-24.04.deb", "SHA256SUMS"
        ])]).encode()
        result = updater.release_info("ubuntu", "1.0.0-9")
        self.assertEqual(result["status"], "update")
        self.assertEqual(result["version"], "1.0.0-10")
        fetch.assert_called_once_with(updater.FEED_URL, limit=1024 * 1024)

    def test_incomplete_beta7_is_skipped_for_complete_beta8(self):
        beta7 = release("v1.0.0-beta.7", [])
        beta8 = release("v1.0.0-beta.8", [
            "linwin-1.0.0-beta.8-ubuntu-24.04.deb", "SHA256SUMS"
        ])
        selected = updater.choose_release([beta8, beta7], "ubuntu")
        self.assertEqual(selected["tag"], "v1.0.0-beta.8")
        self.assertEqual(selected["asset"], "linwin-1.0.0-beta.8-ubuntu-24.04.deb")

    def test_stable_release_is_not_used_until_package_version_policy_is_defined(self):
        stable = release("v1.0.0", ["linwin-1.0.0-ubuntu-24.04.deb", "SHA256SUMS"])
        with self.assertRaisesRegex(ValueError, "No complete published"):
            updater.choose_release([stable], "ubuntu")

    def test_release_asset_url_must_match_tag_and_expected_filename(self):
        bad = release("v1.0.0-beta.8", [
            "linwin-1.0.0-beta.8-ubuntu-24.04.deb", "SHA256SUMS"
        ])
        bad["assets"][0]["browser_download_url"] = "https://attacker.invalid/linwin.deb"
        with self.assertRaisesRegex(ValueError, "No complete published"):
            updater.choose_release([bad], "ubuntu")

    def test_release_assets_must_use_exact_tagged_github_paths(self):
        for bad_url in (
            "https://attacker.invalid/linwin-1.0.0-beta.10-ubuntu-24.04.deb",
            f"{updater.DOWNLOAD_ROOT}/linwin-1.0.0-beta.10-ubuntu-24.04.deb",
        ):
            bad = release("v1.0.0-beta.10", [
                "linwin-1.0.0-beta.10-ubuntu-24.04.deb", "SHA256SUMS"
            ])
            bad["assets"][0]["browser_download_url"] = bad_url
            with self.assertRaisesRegex(ValueError, "No complete published"):
                updater.choose_release([bad], "ubuntu")

    def test_github_asset_digest_is_carried_and_malformed_values_are_rejected(self):
        item = release("v1.0.0-beta.10", [
            "linwin-1.0.0-beta.10-ubuntu-24.04.deb", "SHA256SUMS"
        ])
        digest = "a" * 64
        item["assets"][0]["digest"] = f"sha256:{digest}"
        selected = updater.choose_release([item], "ubuntu")
        self.assertEqual(selected["asset_digest"], digest)

        item["assets"][0]["digest"] = "sha512:" + digest
        with self.assertRaisesRegex(ValueError, "No complete published"):
            updater.choose_release([item], "ubuntu")

    def test_malformed_or_ambiguous_release_assets_are_skipped(self):
        ambiguous = release("v1.0.0-beta.10", [
            "linwin-1.0.0-beta.10-ubuntu-24.04.deb", "SHA256SUMS"
        ])
        ambiguous["assets"].append(ambiguous["assets"][0].copy())
        malformed = release("v1.0.0-beta.9", [
            "linwin-1.0.0-beta.9-ubuntu-24.04.deb", "SHA256SUMS"
        ])
        malformed["assets"] = "not-an-array"
        with self.assertRaisesRegex(ValueError, "No complete published"):
            updater.choose_release([ambiguous, malformed], "ubuntu")

    def test_unknown_package_target_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "Unsupported package target"):
            updater.expected_asset("v1.0.0-beta.10", "fedora")

    def test_sha256_entry_is_unique_and_matches_filename(self):
        name = "linwin-1.0.0-beta.8-ubuntu-24.04.deb"
        digest = "a" * 64
        self.assertEqual(updater.expected_checksum(f"{digest}  {name}\n", name), digest)
        with self.assertRaisesRegex(ValueError, "exactly one"):
            updater.expected_checksum(f"{digest}  {name}\n{digest} *{name}\n", name)
        with self.assertRaisesRegex(ValueError, "exactly one"):
            updater.expected_checksum(f"{digest}  another.deb\n", name)

    def test_package_digest_must_match_release_checksum(self):
        name = "linwin-1.0.0-beta.8-ubuntu-24.04.deb"
        data = b"package bytes"
        digest = updater.hashlib.sha256(data).hexdigest()
        updater.verify_checksum(data, f"{digest}  {name}\n", name)
        with self.assertRaisesRegex(ValueError, "does not match"):
            updater.verify_checksum(data + b"tampered", f"{digest}  {name}\n", name)

    def test_manifest_must_match_github_asset_digest_when_available(self):
        name = "linwin-1.0.0-beta.8-ubuntu-24.04.deb"
        data = b"package bytes"
        digest = updater.hashlib.sha256(data).hexdigest()
        checksums = f"{digest}  {name}\n"
        updater.verify_checksum(data, checksums, name, digest)
        with self.assertRaisesRegex(ValueError, "does not match GitHub's asset digest"):
            updater.verify_checksum(data, checksums, name, "b" * 64)

    def test_target_specific_package_dependencies(self):
        ubuntu = (
            "libqt6core6t64 (>= 6.4.0), libqt6gui6t64 (>= 6.1.2), "
            "libqt6widgets6t64 (>= 6.3.0), libqt6concurrent6t64, libstdc++6 (>= 5)"
        )
        debian = (
            "libqt6core6t64 (>= 6.8.2), libqt6gui6 (>= 6.1.2), "
            "libqt6widgets6 (>= 6.3.0), libqt6concurrent6, libstdc++6 (>= 14)"
        )
        updater.validate_target_dependencies("ubuntu", ubuntu)
        updater.validate_target_dependencies("debian", debian)
        with self.assertRaisesRegex(ValueError, "supported range"):
            updater.validate_target_dependencies("ubuntu", debian)
        with self.assertRaisesRegex(ValueError, "expected at least 6.8.2"):
            updater.validate_target_dependencies("debian", ubuntu)
        with self.assertRaisesRegex(ValueError, "Qt Concurrent"):
            updater.validate_target_dependencies("ubuntu", ubuntu.replace(", libqt6concurrent6t64", ""))
        with self.assertRaisesRegex(ValueError, "Qt Concurrent"):
            updater.validate_target_dependencies("debian", debian.replace(", libqt6concurrent6", ""))

    @patch.object(updater.subprocess, "run")
    def test_update_comparison_uses_debian_version_ordering(self, run):
        run.return_value.returncode = 0
        self.assertTrue(updater.is_newer("1.0.0-10", "1.0.0-9"))
        self.assertEqual(run.call_args.args[0], ["/usr/bin/dpkg", "--compare-versions", "1.0.0-9", "lt", "1.0.0-10"])


if __name__ == "__main__":
    unittest.main()
