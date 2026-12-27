#!/bin/bash
# install.sh - install the built driver next to the one of the distribution.
#
# Usage: scripts/install.sh               install (needs root for the default folders)
#        scripts/install.sh --uninstall   remove it; the configuration is kept
#
# Environment:
#   PREFIX    default /usr/local
#   CONFDIR   default /etc/canon-p208ii-sane
#   DESTDIR   put in front of every path, for packages and tests
#
# Nothing of the distribution is replaced, so removing this brings back the old state.
# On Debian and Ubuntu, scripts/package.sh makes a .deb instead.
. "$(dirname -- "$0")/common.sh"

PREFIX="${PREFIX:-/usr/local}" CONFDIR="${CONFDIR:-/etc/canon-p208ii-sane}" DESTDIR="${DESTDIR:-}"
libdir="$PREFIX/lib/canon-p208ii-sane" program="$PREFIX/bin/p208-sane-run"

if [ "${1:-}" = "--uninstall" ]; then
    rm -f -- "$DESTDIR$program" "$DESTDIR$libdir/libsane-canon_dr.so.1"
    if [ -d "$DESTDIR$libdir" ]; then rmdir -- "$DESTDIR$libdir"; fi
    say "removed; the configuration is still in $DESTDIR$CONFDIR"
    exit
fi
[ $# -eq 0 ] || fail "unknown argument '$1'"

driver="$BUILD_DIR/out/libsane-canon_dr.so.1"
[ -e "$driver" ] || fail "run scripts/build.sh first"
for path in "$libdir" "$CONFDIR"; do
    case "$path" in
        /*:* ) fail "$path contains a colon, which separates folders in LD_LIBRARY_PATH" ;;
        /*) ;;
        *) fail "$path is not an absolute path" ;;
    esac
done

install -d -- "$DESTDIR$libdir" "$DESTDIR$PREFIX/bin" "$DESTDIR$CONFDIR"
install -m 644 -- "$driver" "$DESTDIR$libdir/libsane-canon_dr.so.1.new"
mv -f -- "$DESTDIR$libdir/libsane-canon_dr.so.1.new" "$DESTDIR$libdir/libsane-canon_dr.so.1"

# The folders go into the program between single quotes, where only ' is special.
quoted() { printf "'%s'" "${1//\'/\'\\\'\'}"; }
while IFS= read -r line; do
    case "$line" in
        default_lib=*) printf 'default_lib=%s\n' "$(quoted "$libdir")" ;;
        default_conf=*) printf 'default_conf=%s\n' "$(quoted "$CONFDIR")" ;;
        *) printf '%s\n' "$line" ;;
    esac
done < "$ROOT/packaging/p208-sane-run" > "$DESTDIR$program.new"
# Not "install /dev/stdin": the one of Ubuntu 26.04 cannot replace a file with what comes from a pipe.
chmod 755 -- "$DESTDIR$program.new"
mv -f -- "$DESTDIR$program.new" "$DESTDIR$program"

for name in dll.conf canon_dr.conf; do
    if [ -e "$DESTDIR$CONFDIR/$name" ]; then
        cmp -s -- "$ROOT/config/$name" "$DESTDIR$CONFDIR/$name" || say "kept your $CONFDIR/$name"
    else
        install -m 644 -- "$ROOT/config/$name" "$DESTDIR$CONFDIR/$name"
    fi
done
say "installed; try: $program scanimage -L"
