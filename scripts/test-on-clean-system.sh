#!/bin/bash
# test-on-clean-system.sh - installs what this project needs on a new system, builds and tests the driver, then installs
# the package and tries that. Changes the system. No scanner is needed.
#
# Usage: scripts/test-on-clean-system.sh      on a machine or container that is thrown away afterwards; Debian or Ubuntu
#
# Environment: BUILD_DIR   where to build; the package is in its folder dist afterwards
#
# GitHub runs it in containers. On whole virtual machines, with systemd and udev:
# testbed test (https://github.com/michaelsidenius/vm-testbed)
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
as_root=()
[ "$(id -u)" = 0 ] || as_root=(sudo)
export DEBIAN_FRONTEND=noninteractive
install=("${as_root[@]}" apt-get install -yq --no-install-recommends)

"${as_root[@]}" apt-get update -q
"${install[@]}" build-essential ca-certificates git pkg-config autoconf automake autoconf-archive autopoint gettext \
    libtool python3 libusb-1.0-0-dev sane-utils dpkg-dev file
export BUILD_DIR="${BUILD_DIR:-/tmp/build}"
scripts/fetch-upstream.sh
scripts/build.sh
scripts/build.sh --sanitize
tests/run.sh
tests/test_install.sh
scripts/package.sh
"${install[@]}" "$BUILD_DIR"/dist/*.deb
p208-sane-run scanimage --version
