#!/usr/bin/env bash
# Installs the toolchains PeerType builds with, at pinned versions: Rust, and Qt for this
# computer (Linux or macOS) in ~/Qt. Anything already installed is left alone.
#
#   tools/setup.sh
set -euo pipefail

readonly qt_version=6.11.2 aqt_version=3.3.0 rust_version=1.96.1
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
readonly root qt_root=$HOME/Qt

aqt() {
    if [ ! -x "$root/.tools/aqt/bin/aqt" ]; then
        python3 -m venv "$root/.tools/aqt"
        "$root/.tools/aqt/bin/pip" install --quiet "aqtinstall==$aqt_version"
    fi
    (cd "$root/.tools" && "$root/.tools/aqt/bin/aqt" "$@")
}

# install_qt FOLDER ARGUMENTS...: installs a kit unless ~/Qt already has FOLDER.
install_qt() {
    local folder=$1
    shift
    [ -d "$qt_root/$qt_version/$folder" ] && return
    local attempt
    for attempt in 1 2 3; do # downloads occasionally arrive damaged
        aqt install-qt "$@" -O "$qt_root" && return
        printf 'tools/setup.sh: Qt download attempt %s failed\n' "$attempt" >&2
        rm -rf "${qt_root:?}/$qt_version/$folder"
        sleep 10
    done
    return 1
}

# Qt for this computer: Linux on x86_64 or ARM, or macOS (one kit for Intel and Apple Silicon).
# On Linux only the parts PeerType uses: the full ARM kit includes a damaged archive.
install_desktop_qt() {
    local linux_archives=(qtbase qtsvg qtdeclarative qtwayland qttranslations icu)
    case "$(uname -s)-$(uname -m)" in
        Linux-x86_64) install_qt gcc_64 linux desktop "$qt_version" linux_gcc_64 \
            --archives "${linux_archives[@]}" ;;
        Linux-aarch64) install_qt gcc_arm64 linux_arm64 desktop "$qt_version" linux_gcc_arm64 \
            --archives "${linux_archives[@]}" ;;
        Darwin-*) install_qt macos mac desktop "$qt_version" clang_64 ;;
        *) printf 'tools/setup.sh: no Qt kit for %s\n' "$(uname -sm)" >&2; exit 1 ;;
    esac
}

main() {
    mkdir -p "$root/.tools"
    rustup toolchain install "$rust_version" --profile minimal --component clippy,rustfmt
    install_desktop_qt
}

main "$@"
