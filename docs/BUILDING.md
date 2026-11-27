# Building PeerType

These steps start from a clean checkout. The build downloads its dependencies at pinned versions.

## What you install yourself

CMake 3.25 or newer, Ninja, Git, a C++20 compiler, pkg-config, Meson, Python 3, rustup, OpenSSL
and the development files below.

On Arch Linux or Manjaro:

```sh
sudo pacman -S --needed base-devel cmake ninja git pkgconf meson python rustup glib2 openssl \
  gnutls nettle argon2 fmt gtest
```

On Ubuntu 24.04:

```sh
sudo apt-get install build-essential cmake ninja-build git pkg-config meson python3-venv \
  libglib2.0-dev libssl-dev libgnutls28-dev nettle-dev libargon2-dev libfmt-dev libgtest-dev \
  libgmock-dev libgl1-mesa-dev libegl1 libxkbcommon-dev libvulkan-dev libfontconfig1 libfreetype6
```

## Linux

```sh
tools/setup.sh
cmake --workflow --preset deps
cmake --workflow --preset linux
build/linux/bin/peertype
```

- `tools/setup.sh` installs Rust 1.96.1 (with clippy and rustfmt) and, using aqtinstall, Qt 6.11.2
  into `~/Qt`.
- The `deps` preset downloads p2p-discovery-connect at the commit in `cmake/P2pdcSource.cmake`
  and builds its dependencies and Yrs into `build/prefix-linux`. Run it again when `deps/` or that
  commit changes.
- The `linux` preset builds the Typst engine with Cargo (into `engine/target`, shared by every
  build folder: it is large), the app, and runs the tests.

To keep the computer responsive, limit the work done at once:

```sh
export CMAKE_BUILD_PARALLEL_LEVEL=2
```

## The Typst engine alone

```sh
cd engine
cargo test
cargo clippy --all-targets -- -D warnings
cargo fmt --check
```

## Working on p2p-discovery-connect at the same time

```sh
cmake --preset linux -DFETCHCONTENT_SOURCE_DIR_P2PDC=/path/to/p2pdc
```
