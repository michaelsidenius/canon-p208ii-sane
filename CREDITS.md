# Credits and copyright

- **SANE** (Scanner Access Now Easy), <https://gitlab.com/sane-project/backends>. This project is an addition to its
  `canon_dr` backend, Copyright (C) 2008-2026 m. allan noah and contributors. Their names and sponsors are at the top of
  `backend/canon_dr.c`. `patches/` contains lines of that file as context.
- **Streber0707** found the cause of the pale scans on the P-208II and published it with measurements and a
  proof-of-concept patch in SANE [report 911](https://gitlab.com/sane-project/backends/-/issues/911). This project starts
  from that insight. The code here is written from scratch and tested against our own measurements.
- `src/`, `patches/`, `scripts/`, `tests/`, `packaging/` and `docs/`: Copyright (C) 2026 Michael Sidenius.

## Licence

GNU General Public License, version 2 or (at your option) any later version; the text is in [LICENSE](LICENSE).
As in SANE, with this exception:

> As a special exception, the authors of SANE give permission for additional uses of the libraries contained in this
> release of SANE. The exception is that, if you link a SANE library with other files to produce an executable, this does
> not by itself cause the resulting executable to be covered by the GNU General Public License. Your use of that
> executable is in no way restricted on account of linking the SANE library code into it. This exception does not,
> however, invalidate any other reasons why the executable file might be covered by the GNU General Public License.

Canon and imageFORMULA are trademarks of Canon Inc., used here only to name the scanner.
