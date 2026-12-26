# Light calibration

## Why the scans were pale

The scanner delivers 8 bits per colour: a level from 0 to 255. Before the image is digitised, an analogue circuit adds an
**offset** and multiplies by a **gain**, and the lamps are lit for a certain time, the **exposure**. The driver has to
choose all three for every scan. It does this with the paper path empty, looking at a white target in the scanner.

SANE's driver uses a method made for its bigger relatives. On the P-208II it arrives at an offset of -2, sent as 254, near
the top of the range, and a gain beyond what the register can do. The image comes out too bright, and paper is brighter than the target. Everything from
light gray up, pale print included, becomes 255. No later processing can bring it back.
[SANE report 911](https://gitlab.com/sane-project/backends/-/issues/911) describes this with measurements.

## What this driver does

`src/canon_dr-p208.c` works in two steps.

**Coarse** (`p208_tune`): three to twelve short scans of 16 lines.

1. Lamp off: move the offset until the darkest cells read just above 0. What lies below 0 would be lost.
2. Lamp on: set the exposure of each colour and side so that the target reads 200. Light and level are proportional, so this
   takes two or three rounds.
3. If the longest exposure is not enough, raise the gain by what is missing and start again.

**Fine** (`p208_table_*`): 48 lines with the lamp off and on. Each of the 2 x 7632 sensor cells gets its own offset and factor,
because they differ in sensitivity by almost a factor of two. Every scan line is corrected with them.

The most extreme 0.5 % of the cells are ignored in the coarse step, so dust does not steer it.

## Measurements

One P-208II, 300 dpi, colour, both sides. "Noise" is how much a cell varies from line to line on the target, in
levels, average of all cells, front/back.

### Gain against light

| Gain | Exposure needed (range over colours and sides) | Noise |
|---|---|---|
| 63 | not recorded | 2.29 / 2.37 |
| 55 | 1050-1480 | 1.82 / 1.90 |
| 48 | not recorded | 1.58 / 1.65 |
| 40 | not recorded | 1.42 / 1.47 |
| **36** | 2100-2580 at the first accepted level | **1.34 / 1.38** |
| 30 | 2110-3620 | 1.25 / 1.29 |
| 20 | limit of 4000 reached | 1.13 / 1.14 |

At gain 30 one colour of one side stopped getting brighter at an exposure of about 3500: from 3528 to 3621 the level went
from 195 to 196, where 200 was expected. Gain 36 keeps clear of that.

600 dpi: 1.77 / 1.79 at gain 55, and **1.65 / 1.71** at gain 52, the default there.

### On paper

Five receipts, each scanned once with gain 55 and once with gain 30:

- Noise in the paper itself 1.51 against 1.04 levels.
- Same sharpness along and across the page, same length (within 8 lines of 3070), same time: the longer exposure does not blur moving paper.
- Text recognition on the untreated scans did not differ beyond chance.

### Level of white

White paper was up to 1.25 times as bright as the target. Pixels with a colour at full white, worst of ten sides:

| `p208-white` | Clipped |
|---|---|
| 235, as SANE's driver aims at | 32 % (calculated from the scan at 200; 12 % on the best side) |
| 200 | 3.7 % |
| **190** | below 1 % (estimated: from level 245 to 255 the area halves every five levels) |

### Time until paper moves

| | Calibration scans | Seconds |
|---|---|---|
| SANE 1.2.1 | | 2.0 |
| First version of this module | 16 | 5.7 |
| **This version**, 300 dpi | 4 + 2 | 2.4-2.6 |
| **This version**, 600 dpi | 5 + 2 | 3.0 |

It is this quick because it starts from values that are right for a typical scanner, not from the end of the range.

### Gray

In gray mode the scanner lights all colours at once, so the coarse step aims at half the level. Calibration works (4 + 2 scans,
noise 1.49 / 1.47); a scan with paper has not been tried.

## Trying it on your scanner

```bash
SANE_DEBUG_CANON_DR=5 p208-sane-run scanimage --source "ADF Duplex" --mode Color --resolution 300 \
     --format=pnm --batch=/dev/null 2>&1 | grep p208
```

without paper shows the values found, and ends with "out of documents".
