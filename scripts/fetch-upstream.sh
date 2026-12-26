#!/bin/bash
# fetch-upstream.sh - get the pinned SANE source and apply patches/ to it.
#
# Usage: scripts/fetch-upstream.sh
#
# The result is a git checkout in $BUILD_DIR/upstream with one commit per patch, so
# "git log" and "git diff" there show exactly what this project changes. The commit
# id in upstream.lock is a hash of the content, so a changed source is noticed.
. "$(dirname -- "$0")/common.sh"

commit=$(lock commit)
mkdir -p -- "$UPSTREAM_DIR"
cd -- "$UPSTREAM_DIR"
[ -d .git ] || git init --quiet
if ! git cat-file -e "$commit^{commit}" 2>/dev/null; then
    say "fetching sane-backends $commit"
    git fetch --quiet --depth 1 -- "$(lock repository)" "$commit"
fi
if [ -n "$(git status --porcelain --untracked-files=no 2>/dev/null)" ]; then
    fail "$UPSTREAM_DIR has changes that are not committed; run scripts/refresh-patches.sh or discard them"
fi
git checkout --quiet --detach "$commit"

# The build takes SANE's version from this file, because there are no tags here. Its
# first number becomes the library's (libsane-canon_dr.so.1), which SANE looks for.
printf '%s\n' "$(lock version).p208" > .tarball-version

cp -- "$ROOT"/src/canon_dr-p208.[ch] backend/
git add backend/canon_dr-p208.c backend/canon_dr-p208.h
identity=(-c user.name=canon-p208ii-sane -c user.email=none@example.invalid -c commit.gpgsign=false)
git "${identity[@]}" commit --quiet -m "Add src/ from canon-p208ii-sane"
git "${identity[@]}" am --quiet --keep-non-patch -- "$ROOT"/patches/*.patch
say "ready: $UPSTREAM_DIR ($(git rev-list --count "$commit"..HEAD) commits on top of SANE)"
