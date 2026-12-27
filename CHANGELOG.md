# Changelog

Versions follow [Semantic Versioning](https://semver.org).

## [0.1.0] - unreleased

First version, on SANE of 2026-12-24 (1.4.0 and later changes).

- Light calibration for the P-208 and P-208II in a module of its own, with settings in `canon_dr.conf`.
- Low noise by default: little gain, much light; the gain is raised by itself if the lamp is weak.
- The paper moves about 2.5 seconds after the start (300 dpi).
- No question about an imprinter, which the scanner rejects.
- 400 dpi and colour dropout are not offered, because they locked the scanner.
- A scanner unplugged during calibration ends the scan instead of hanging the program.
- Installed beside the driver of the distribution; `p208-sane-run` starts a program with it.
- `scripts/install.sh` can be run again on Ubuntu 26.04, whose `install` cannot replace a file with what comes from a pipe.
