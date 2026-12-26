#!/bin/bash
# build.sh - build the driver from the working copy made by fetch-upstream.sh.
#
# Usage: scripts/build.sh [--sanitize]
#   --sanitize   add checks for memory errors and undefined behaviour (for tests;
#                builds in a copy of its own)
#
# Result: $BUILD_DIR/out/libsane-canon_dr.so.1. Only this one backend is built.
. "$(dirname -- "$0")/common.sh"

source_dir="$UPSTREAM_DIR" out="$BUILD_DIR/out" cflags="-O2 -g -Wall"
if [ "${1:-}" = "--sanitize" ]; then
    source_dir="$BUILD_DIR/sanitize" out="$BUILD_DIR/out-sanitize"
    cflags="-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined"
    mkdir -p -- "$source_dir"
fi
[ -e "$UPSTREAM_DIR/backend/canon_dr-p208.c" ] || fail "run scripts/fetch-upstream.sh first"
for tool in autoconf automake libtoolize autopoint pkg-config make gcc; do
    command -v "$tool" >/dev/null || fail "$tool is missing; see README.md for the packages to install"
done
if [ "$source_dir" != "$UPSTREAM_DIR" ]; then
    # the source only, not what was built there; tar keeps file times, so an
    # unchanged file is not compiled again
    git -C "$UPSTREAM_DIR" ls-files -z | tar -C "$UPSTREAM_DIR" --null -T - -cf - | tar -C "$source_dir" -xf -
    cp -p -- "$UPSTREAM_DIR/.tarball-version" "$source_dir/"
fi

mkdir -p -- "$out"
log="$out/build.log"
cd -- "$source_dir"
{
    [ -x configure ] || ./autogen.sh
    if [ ! -e Makefile ] || [ configure -nt Makefile ]; then
        # Paths as in Debian and Ubuntu: the installed SANE loads the result.
        BACKENDS=canon_dr PRELOADABLE_BACKENDS="" CFLAGS="$cflags" ./configure --prefix=/usr --sysconfdir=/etc \
            --localstatedir=/var --disable-static --without-gphoto2 --without-v4l --without-snmp --without-avahi \
            --without-libcurl --without-poppler-glib
    fi
    make -j"$(nproc)" -C lib
    make -j"$(nproc)" -C sanei
    make -j"$(nproc)" -C backend libsane-canon_dr.la
} > "$log" 2>&1 || { tail -20 -- "$log" >&2; fail "build failed, see $log"; }
if grep -E 'canon_dr[^:]*:[0-9]+:[0-9]+: warning' "$log"; then
    fail "the compiler has warnings about the driver, see above"
fi
cp -L -- backend/.libs/libsane-canon_dr.so.1 "$out/"
say "built: $out/libsane-canon_dr.so.1"
