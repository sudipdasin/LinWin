#!/usr/bin/env bash
set -euo pipefail

repo_root="$(git rev-parse --show-toplevel)"
cd "$repo_root"

mode="${1:-}"
build_dir="$repo_root/build/appveyor-candidate"

fail() {
    printf 'AppVeyor candidate review: %s\n' "$1" >&2
    exit 1
}

check_dependencies() {
    local required=(cmake g++ gdb pkg-config python3 timeout xvfb-run ctest)
    local missing=()
    local command_name
    for command_name in "${required[@]}"; do
        command -v "$command_name" >/dev/null 2>&1 || missing+=("$command_name")
    done
    if ((${#missing[@]})); then
        fail "missing build tools: ${missing[*]}"
    fi
    pkg-config --exists gio-unix-2.0 || fail 'gio-unix-2.0 development metadata is missing'
    pkg-config --exists xcb || fail 'xcb development metadata is missing'
    pkg-config --exists Qt6Widgets Qt6Network || fail 'Qt 6 Widgets/Network development metadata is missing'
}

prepare() {
    [[ "${APPVEYOR:-}" == true ]] || fail 'prepare mode is restricted to the AppVeyor worker'
    command -v sudo >/dev/null 2>&1 || fail 'sudo is required on the disposable worker'
    sudo apt-get update
    sudo DEBIAN_FRONTEND=noninteractive apt-get install -y \
        cmake g++ pkg-config libglib2.0-dev libxcb1-dev qt6-base-dev \
        xvfb xauth python3 gdb
    check_dependencies
}

build_and_verify() {
    [[ "${APPVEYOR:-}" == true ]] || fail 'build mode is restricted to the AppVeyor worker'
    check_dependencies

    python3 -m unittest discover -s scripts -p 'test_*.py' -v
    python3 -m unittest discover -s updater -p 'test_*.py' -v
    python3 -m compileall -q scripts updater
    sh tests/test_session_wrapper.sh data/linwin-session

    rm -rf "$build_dir"
    cmake -S "$repo_root" -B "$build_dir" \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo \
        -DCMAKE_INSTALL_PREFIX=/usr \
        -DBUILD_TESTING=ON
    cmake --build "$build_dir" --parallel 1
    if ! ctest --test-dir "$build_dir" --output-on-failure; then
        printf 'CTest failed; collecting a native backtrace for the responsive taskbar integration test.\\n' >&2
        QT_QPA_PLATFORM=offscreen gdb --batch -ex run -ex 'thread apply all bt full' \\
            --args "$build_dir/linwin-taskbar-layout-tests" || true
        exit 1
    fi

    local version
    version="$(QT_QPA_PLATFORM=offscreen "$build_dir/linwin" --version)"
    [[ "$version" == 'LinWin 1.0.1' ]] || fail "unexpected candidate version: $version"

    local mode_name status
    for mode_name in shell overlay; do
        status=0
        if [[ "$mode_name" == shell ]]; then
            timeout 5s xvfb-run -a env QT_QPA_PLATFORM=xcb XDG_SESSION_TYPE=x11 \
                "$build_dir/linwin" --shell || status=$?
        else
            timeout 5s xvfb-run -a env QT_QPA_PLATFORM=xcb XDG_SESSION_TYPE=x11 \
                "$build_dir/linwin" || status=$?
        fi
        [[ "$status" -eq 124 ]] || fail "$mode_name startup smoke test exited with status $status"
    done

    local stage="$build_dir/stage"
    DESTDIR="$stage" cmake --install "$build_dir"
    test -x "$stage/usr/bin/linwin"
    test -f "$stage/usr/share/applications/linwin.desktop"
    test -x "$stage/usr/libexec/linwin-session-helper"
}

case "$mode" in
    prepare) prepare ;;
    build) build_and_verify ;;
    *) fail 'usage: ci/appveyor-candidate.sh {prepare|build}' ;;
esac
