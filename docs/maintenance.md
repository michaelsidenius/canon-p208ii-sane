# Maintenance

## Where things are

`scripts/fetch-upstream.sh` makes a git checkout in `~/.cache/canon-p208ii-sane/upstream` (or `$BUILD_DIR/upstream`): the
pinned SANE commit, then one commit that adds `src/`, then one commit per file in `patches/`.

## Changing the module (`src/`)

1. Edit `src/` and `tests/` here.
2. `scripts/fetch-upstream.sh`, `scripts/build.sh`, `scripts/build.sh --sanitize`, `tests/run.sh`.

## Changing a patch

1. In the working copy, edit `backend/canon_dr.c` and commit, or change an older commit with
   `git commit --fixup` and `git rebase --autosquash`.
2. `scripts/refresh-patches.sh` writes the commits back to `patches/`.
3. Build and test as above.

One patch, one purpose, and a message that would make sense to a SANE developer.

## Moving to a newer SANE

1. Look at what changed: `git log <old>..<new> -- backend/canon_dr.c backend/canon_dr.h backend/canon_dr-cmd.h`
   in a clone of SANE.
2. Put the new commit, its date and SANE's version in `upstream.lock`, then run `scripts/fetch-upstream.sh`.
3. If a patch no longer fits, `git am` stops there. Repair it in the working copy, `git am --continue`, and run
   `scripts/refresh-patches.sh`.
4. A patch that SANE has accepted in the meantime disappears: drop it.
5. Build, run the tests, then scan with paper: 300 and 600 dpi, a faded receipt among them.

## Checking with a scanner

Without paper, this must end with "out of documents" and show `result 0`:

```bash
P208_SANE_LIB=~/.cache/canon-p208ii-sane/out SANE_DEBUG_CANON_DR=5 p208-sane-run scanimage \
     --source "ADF Duplex" --mode Color --resolution 300 --format=pnm --batch=/dev/null
```

## Releasing

1. Put version and date in `CHANGELOG.md` (the package takes its version from there) and commit.
2. When CI is green: `git tag -s v<version>` and `git push origin v<version>`.
3. Make a release on GitHub and attach the packages that CI built for that commit.
