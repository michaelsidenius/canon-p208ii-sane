# common.sh - settings shared by the scripts in this folder; source it, do not run it.
#
# Environment:
#   BUILD_DIR   where SANE's source is fetched and built
#               (default: canon-p208ii-sane in the user's cache folder)
# shellcheck shell=bash
set -euo pipefail

ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
BUILD_DIR="${BUILD_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/canon-p208ii-sane}"
# shellcheck disable=SC2034  # used by the scripts that source this file
UPSTREAM_DIR="$BUILD_DIR/upstream"

say() { printf '%s\n' "$*"; }
fail() { printf 'error: %s\n' "$*" >&2; exit 1; }

# Prints one value from upstream.lock.
lock() {  # $1 = name
    local name value
    while read -r name value; do
        [ "$name" = "$1" ] && { printf '%s\n' "$value"; return; }
    done < "$ROOT/upstream.lock"
    fail "upstream.lock has no entry '$1'"
}
