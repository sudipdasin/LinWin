#!/usr/bin/env bash
set -euo pipefail

repo_root="$(git rev-parse --show-toplevel)"
cd "$repo_root"

mode="${1:-}"
build_dir="$repo_root/build/appveyor"
release_dir="$build_dir/release"

fail() {
    printf 'AppVeyor LinWin: %s\n' "$1" >&2
    exit 1
}

check_source_boundary() {
    if git ls-files | grep -Eq '(^|/)(private-pro|proprietary|linwin-pro|pro-assets)(/|$)'; then
        fail 'private-only paths are tracked in the public repository'
    fi
}

check_dependencies() {
    local required=(cmake g++ pkg-config dpkg-deb dpkg-query cpack python3 timeout xvfb-run)
    local missing=()
    local command_name
    for command_name in "${required[@]}"; do
        command -v "$command_name" >/dev/null 2>&1 || missing+=("$command_name")
    done
    if ((${#missing[@]})); then
        fail "missing build tools: ${missing[*]}"
    fi
    pkg-config --exists gio-unix-2.0 || fail 'gio-unix-2.0 development metadata is missing'
    pkg-config --exists Qt6Widgets Qt6Concurrent || fail 'Qt 6 Widgets/Concurrent development metadata is missing'
}

prepare() {
    check_source_boundary
    if [[ "${APPVEYOR:-}" != true ]]; then
        fail 'prepare mode is only for a verified AppVeyor Ubuntu worker'
    fi
    if ! command -v sudo >/dev/null 2>&1; then
        fail 'sudo is required to install build dependencies on the disposable worker'
    fi
    sudo apt-get update
    sudo DEBIAN_FRONTEND=noninteractive apt-get install -y \
        cmake g++ pkg-config libglib2.0-dev qt6-base-dev dpkg-dev file \
        xvfb xauth python3
    check_dependencies
}

build_and_verify() {
    check_source_boundary
    check_dependencies
    [[ "${APPVEYOR:-}" == true ]] || fail 'build mode is restricted to the AppVeyor worker'

    python3 -m unittest discover -s tests -p 'test_*.py' -v

    rm -rf "$build_dir"
    cmake -S "$repo_root" -B "$build_dir" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr
    cmake --build "$build_dir" --parallel 2
    ctest --test-dir "$build_dir" --output-on-failure

    QT_QPA_PLATFORM=offscreen "$build_dir/linwin" --version
    local status=0
    timeout 5s xvfb-run -a env XDG_SESSION_TYPE=x11 "$build_dir/linwin" --shell || status=$?
    [[ "$status" -eq 124 ]] || fail "full-screen shell smoke test exited with status $status"
    status=0
    timeout 5s xvfb-run -a env XDG_SESSION_TYPE=x11 "$build_dir/linwin" || status=$?
    [[ "$status" -eq 124 ]] || fail "desktop overlay smoke test exited with status $status"

    local stage="$build_dir/stage"
    DESTDIR="$stage" cmake --install "$build_dir"
    test -x "$stage/usr/bin/linwin"
    test -f "$stage/usr/share/applications/linwin.desktop"
    test -x "$stage/usr/libexec/linwin-session-helper"
    test -x "$stage/usr/libexec/linwin-session"

    mkdir -p "$release_dir"
    cpack --config "$build_dir/CPackConfig.cmake" -G DEB -B "$release_dir"
    local package
    package="$(find "$release_dir" -maxdepth 1 -type f -name '*.deb' -print -quit)"
    [[ -n "$package" ]] || fail 'CPack did not produce a DEB package'
    dpkg-deb --info "$package" >/dev/null
    dpkg-deb -f "$package" Package | grep -Fx linwin
    dpkg-deb -f "$package" Version | grep -Fx '1.0.0-10'
    dpkg-deb -c "$package" | grep -F 'usr/bin/linwin' >/dev/null
    dpkg-deb -c "$package" | grep -F 'usr/libexec/linwin-session-helper' >/dev/null

    local normalized="$release_dir/linwin-1.0.0-10-appveyor-ubuntu-24.04-amd64.deb"
    mv "$package" "$normalized"
    (cd "$release_dir" && sha256sum "$(basename "$normalized")" > SHA256SUMS)
    (cd "$release_dir" && sha256sum --check SHA256SUMS)
    printf 'Validated evaluation artifact: %s\n' "$normalized"
}

case "$mode" in
    prepare) prepare ;;
    build) build_and_verify ;;
    *) fail 'usage: ci/appveyor-linwin.sh {prepare|build}' ;;
esac
