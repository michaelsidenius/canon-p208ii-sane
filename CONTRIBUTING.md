# Contributing

Reports from other P-208 and P-208II scanners are especially welcome. Please include the firmware version and the
calibration lines of the log, which contain nothing from your documents:

```bash
SANE_DEBUG_CANON_DR=5 p208-sane-run scanimage --source "ADF Duplex" --mode Color --resolution 300 \
     --format=pnm --batch=/dev/null 2>&1 | grep p208
```

Do not attach scans of real documents.

## Changing the code

- Logic belongs in `src/`, which knows nothing about USB or SANE. Patches only connect it, so that they still fit when
  SANE changes. See [docs/maintenance.md](docs/maintenance.md) for the way to edit them.
- `scripts/build.sh && scripts/build.sh --sanitize && tests/run.sh && tests/test_install.sh` must pass. No scanner needed.
- `scripts/test-on-clean-system.sh` does all of that and installs the package, starting with an empty system. Run it only on
  one that you throw away: GitHub uses containers, [vm-testbed](https://github.com/michaelsidenius/vm-testbed) virtual
  machines.
- A bug fix comes with a test that fails without it.
- Text, code and commit messages are in English. Documentation changes in the same commit as the code.
- By contributing you agree to the licence in [CREDITS.md](CREDITS.md), exception included.

Do not contribute code or tables taken from Canon's software, or from reading it.
