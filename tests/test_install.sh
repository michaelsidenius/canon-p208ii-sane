#!/bin/bash
# test_install.sh - installs into temporary folders and starts programs with the driver.
#
# Usage: tests/test_install.sh      needs scripts/build.sh first; changes nothing outside /tmp
. "$(dirname -- "$0")/../scripts/common.sh"

work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
checks=0 failed=0
check() {  # $1 = what should be true, rest = command
    local what=$1; shift
    checks=$((checks + 1))
    if ! "$@"; then failed=$((failed + 1)); printf 'FAILED: %s\n' "$what" >&2; fi
}
# A place with spaces, quotes, Danish letters and characters that mean something to sed
odd="$work/Æble & Øl's #1 *|\$HOME }\"\\+"
export PREFIX="$odd/usr" CONFDIR="$odd/etc"
"$ROOT/scripts/install.sh" > /dev/null
run="$odd/usr/bin/p208-sane-run"
check "the driver is installed" cmp -s -- "$BUILD_DIR/out/libsane-canon_dr.so.1" "$odd/usr/lib/canon-p208ii-sane/libsane-canon_dr.so.1"
# shellcheck disable=SC2016  # $HOME must arrive as text
check "arguments arrive unchanged" [ "$("$run" printf '<%s>' 'a  b' '' '$HOME' '-n' 'æ"'"'")" = "<a  b><><\$HOME><-n><æ\"'>" ]
# shellcheck disable=SC2016  # the inner shell shall expand it
check "the configuration folder is set" [ "$("$run" sh -c 'printf %s "$SANE_CONFIG_DIR"')" = "$odd/etc" ]
# shellcheck disable=SC2016
check "an existing library path is kept" [ "$(LD_LIBRARY_PATH=/x "$run" sh -c 'printf %s "$LD_LIBRARY_PATH"')" = "$odd/usr/lib/canon-p208ii-sane:/x" ]
check "the exit code is passed on" [ "$("$run" sh -c 'exit 7'; echo $?)" = 7 ]
check "no program: usage" [ "$("$run" 2>/dev/null; echo $?)" = 2 ]
check "missing driver: a message" [ "$(P208_SANE_LIB=/nowhere "$run" true 2>/dev/null; echo $?)" = 127 ]

echo "# mine" >> "$odd/etc/canon_dr.conf"
"$ROOT/scripts/install.sh" > /dev/null
check "a changed configuration is kept" grep -q '^# mine' "$odd/etc/canon_dr.conf"
"$ROOT/scripts/install.sh" --uninstall > /dev/null
check "uninstall removes program and driver" [ "$(find "$odd/usr" -type f | wc -l)" = 0 ]
check "uninstall keeps the configuration" [ -e "$odd/etc/canon_dr.conf" ]
check "a folder name that cannot work is refused" [ "$(CONFDIR="/tmp/a:b" "$ROOT/scripts/install.sh" >/dev/null 2>&1; echo $?)" = 1 ]
unset PREFIX CONFDIR

if command -v dpkg-deb > /dev/null; then
    package=$("$ROOT/scripts/package.sh" | sed -n 's/^package: //p')
    check "the package is made" [ -s "$package" ]
    dpkg-deb -x "$package" "$work/deb"
    check "the package names the libraries it needs" grep -q 'libusb-1.0-0' <(dpkg-deb -f "$package" Depends)
    check "files belong to root" [ -z "$(dpkg-deb -c "$package" | grep -v ' root/root ')" ]
    if command -v scanimage > /dev/null; then
        # no "usb" line: a scanner on this computer is left alone
        mkdir "$work/conf"
        cp "$work/deb/etc/canon-p208ii-sane/dll.conf" "$work/conf/"
        : > "$work/conf/canon_dr.conf"
        P208_SANE_LIB="$work/deb/usr/lib/canon-p208ii-sane" P208_SANE_CONFIG="$work/conf" \
            SANE_DEBUG_DLL=3 "$work/deb/usr/bin/p208-sane-run" timeout 60 scanimage -L > "$work/log" 2>&1 || true
        check "SANE of this system loads the driver" grep -aqF "dlopen()ing \`$work/deb/usr/lib/canon-p208ii-sane/libsane-canon_dr.so.1'" "$work/log"
        check "it starts" grep -aqF "calling backend \`canon_dr's exit function" "$work/log"
        check "and no other driver" [ "$(grep -ac 'load: searching backend' "$work/log")" = 1 ]
    fi
fi
printf 'install: %d checks, %d failed\n' "$checks" "$failed"
[ "$failed" = 0 ]
