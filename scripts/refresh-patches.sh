#!/bin/bash
# refresh-patches.sh - write the commits in the working copy back to patches/ and src/.
#
# Usage: edit and commit in $BUILD_DIR/upstream, then run scripts/refresh-patches.sh
. "$(dirname -- "$0")/common.sh"

cd -- "$UPSTREAM_DIR"
[ -z "$(git status --porcelain --untracked-files=no)" ] || fail "commit the changes in $UPSTREAM_DIR first"
first=$(git rev-list --reverse "$(lock commit)"..HEAD | head -1)
[ -n "$first" ] || fail "no commits on top of SANE"
git diff --quiet "$first" HEAD -- backend/canon_dr-p208.c backend/canon_dr-p208.h ||
    fail "change src/ in this project, not the copy of it in the working copy"
rm -f -- "$ROOT"/patches/*.patch
git format-patch --quiet --zero-commit --no-signature --no-numbered --output-directory "$ROOT/patches" "$first"
say "patches/: $(find "$ROOT/patches" -name '*.patch' | wc -l) files"
