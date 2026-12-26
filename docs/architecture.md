# Architecture

The driver is SANE's `canon_dr` with one module added. This page shows the parts, what happens during a scan, and how it is tested.

## Parts

```mermaid
flowchart LR
    prog["Program<br/>scanimage, simple-scan, ..."] --> run
    run["p208-sane-run"] -->|"points to our folders"| sane["SANE of the<br/>distribution"]
    sane -->|loads| drv
    conf["canon_dr.conf"] --> drv
    subgraph drv["libsane-canon_dr.so.1 (this project)"]
        up["canon_dr.c from SANE<br/>+ patches/"] <-->|"measure, correct"| cal["src/canon_dr-p208.c<br/>calibration"]
    end
    drv <-->|USB| scanner["P-208II"]
```

| Part | Job | Knows about |
|---|---|---|
| `src/canon_dr-p208.c` | Finds offset, gain and exposure; corrects scan lines | Numbers only: no USB, no SANE, no files |
| `patches/` | Connect the module, leave out what the scanner cannot do | SANE's `canon_dr.c` |
| `packaging/p208-sane-run` | Starts a program with this driver | Two folders |
| `config/` | Settings with their explanation | |
| `scripts/` | Fetch, build, install, package, refresh patches | `upstream.lock` |

## A scan

```mermaid
sequenceDiagram
    participant P as Program
    participant D as canon_dr.c
    participant C as canon_dr-p208.c
    participant S as Scanner
    P->>D: start
    D->>C: p208_tune(settings, resolution, measure)
    loop until dark and light levels fit
        C->>D: measure(offset, gain, exposure, lamp)
        D->>S: set values, scan 16 lines
        S-->>D: lines
        D-->>C: levels
    end
    C-->>D: values to use
    D->>S: scan 48 lines, lamp off and on
    D->>C: p208_table_add, p208_table_finish
    D->>S: feed paper, scan
    loop every line
        S-->>D: raw line, both sides mixed
        D->>C: p208_table_apply(line)
    end
    D-->>P: front, then back
```

The calibration is kept as long as resolution, mode and size stay the same, so it is made once for a batch of pages.

## The patches

| Patch | Purpose | Only P-208? |
|---|---|---|
| 0001 | Stop when the scanner disappears during calibration | No, a general fix |
| 0002 | No imprinter question, no 400 dpi, no colour dropout | Yes |
| 0003 | Use the module for calibration and correction | Yes |
| 0004 | Read `p208-...` from `canon_dr.conf` | Yes |

## Tests

```mermaid
flowchart TB
    t1["test_calibration"] --> cal["src/canon_dr-p208.c"] --> sensor["simulated sensor"]
    t2["test_backend"] --> drv["the whole driver,<br/>as built"] --> fake["simulated scanner<br/>instead of USB"] --> sensor
    t3["test_install"] --> run["install, package,<br/>p208-sane-run"]
```

- `test_calibration`: 300 scanners that differ in lamp, colour balance, black level and noise, and broken ones.
- `test_backend`: scans pages through SANE's own interface and checks what arrives, including unplugging the scanner at
  every step. The simulated scanner refuses what the real one refuses.
- Both run with checks for memory errors and undefined behaviour (ASan, UBSan).
- What no simulation shows, such as moving paper and real lamps, is in [calibration.md](calibration.md#measurements).
