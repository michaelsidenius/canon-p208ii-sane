# CLAUDE.md

SANE driver for the Canon P-208II: `src/` and `patches/` on a pinned SANE commit. Start with README.md and
docs/architecture.md.

- Build and test: `scripts/fetch-upstream.sh`, `scripts/build.sh`, `scripts/build.sh --sanitize`, `tests/run.sh`,
  `tests/test_install.sh`; `shellcheck` on every script, `cppcheck` as in `.github/workflows/ci.yml`.
- Working copy and build output are in `~/.cache/canon-p208ii-sane`, never in this folder.
- Edit `src/` here. Edit `backend/canon_dr.c` in the working copy, commit there, run `scripts/refresh-patches.sh`.
- Never publish: scans of real documents, machine names or addresses, and anything from Canon's software.
- 400 dpi and the colour dropout options locked the scanner; do not try them without someone who can cut its power.
