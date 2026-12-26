# Configuration

`/etc/canon-p208ii-sane/` is read by programs started with `p208-sane-run`, and by nothing else.

- `dll.conf`: which SANE drivers these programs see. Only `canon_dr`, so they do not search for other scanners.
- `canon_dr.conf`: the scanner and the settings below.

A setting counts for the `usb` line after it, and after that line everything is back to the defaults:

```
option p208-white 200
usb 0x1083 0x165f
```

| Setting | Default | Range | Meaning |
|---|---|---|---|
| `p208-white` | 190 | 60-255 | Level of the built-in white target in the finished image. White paper is up to 1.25 times as bright. **Higher** gives whiter paper and cuts off the palest print; **lower** keeps everything and looks grayer. |
| `p208-gain` | 0 | 0-63 | Analogue gain, 1-63. Less gain needs more light and gives less noise. 0 starts low (36 at 300 dpi, 52 at 600) and raises it if the lamp is too weak. |
| `p208-target` | 200 | 60-240 | Level of the target in the raw data. Too high cuts off bright paper before the correction, too low wastes accuracy. |
| `p208-max-exposure` | 3400 | 1-4000 | Longest exposure. On our scanner the light stopped increasing at about 3500 (300 dpi). |
| `p208-fine-lines` | 48 | 8-256 | Lines averaged for the correction of single sensor cells. More lines take longer and give fewer faint stripes. |

A wrong name or value is reported in the log and ignored. To see the log:

```bash
SANE_DEBUG_CANON_DR=5 p208-sane-run scanimage -L 2>&1 | grep p208
```

**White paper as white background:** for documents rather than faded receipts, set `p208-white 235`, which is what
Ubuntu's driver aims at. The noise stays lower than there.

## Another folder

`P208_SANE_LIB` and `P208_SANE_CONFIG` tell `p208-sane-run` to use other folders, for example to try a new build or to give
one program settings of its own:

```bash
cp -r /etc/canon-p208ii-sane ~/my-scan-settings      # then edit ~/my-scan-settings/canon_dr.conf
P208_SANE_CONFIG=~/my-scan-settings p208-sane-run scanimage -L
```
