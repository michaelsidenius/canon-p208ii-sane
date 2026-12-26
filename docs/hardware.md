# The scanner: what we learned

All of this was seen on one P-208II (firmware 2.03) unless a source is given.

## Connecting

| `lsusb` shows | Meaning |
|---|---|
| `1083:165f` | Ready to scan |
| `1083:1660` | The **Auto Start** switch on the side is ON: a USB disk with Canon's Windows program. Switch it OFF |
| nothing, but the light is on | The cable carries power only. Use a data cable |

- There is no power button. The scanner is on while the tray is open.
- It turned itself off after about four hours without use. Close the tray and open it again.
- Its number on the USB bus (`libusb:001:016`) changes every time. Look it up for each scan instead of storing it.

## Paper

- The paper sensor is in the middle of the tray. Put narrow paper in the middle.
- The longest page is 355.5 mm. In `scanimage`, `--page-height` must come before `-y`.
- A longer page is cut off and ends in "Document feeder jammed" (exit code 6), because paper is still in the scanner.
- Both sides are read about 4.8 mm apart, so the same moment shows different places on front and back.
- Narrow receipts are often pulled in slightly askew.
- Print from the other side shines through thin paper; on receipts this is stronger than the faintest real print.

## After a jam

Take the paper out. If the next scan fails too, close the tray, unplug the USB cable for five seconds, plug it in
and open the tray.

## A locked scanner

After certain settings the scanner rejected every scan with "Invalid argument" (sense key 5, code 26 hex):

- 400 dpi
- colour dropout (`--dropout-front Blue`)

Each was seen once. Resetting USB, turning USB power management off and on, and cancelling the scan did not help. Cutting the power
did. This driver therefore does not offer them. Resolutions known to work: **300 and 600 dpi**. The others
(100 to 240) are offered as in SANE and have not been tried.

## Failed starts

SANE's driver asks for an imprinter, a part that prints numbers on scanned pages and that larger scanners have. The P-208II
rejects the question, and the USB pipe has to be cleared. SANE 1.2.1 then reads a reply that was never written.
With that version we saw starts fail with "Invalid argument" now and then, and the next attempt succeed. This is a likely reason, not
a proven one. Here the question is not asked.

## Speed

A receipt of 22 cm takes about 9 seconds from start to end at 300 dpi and both sides, 2.5 of them for the calibration. At
600 dpi the paper moves about eight times as slowly. The calibration is repeated for every start of a program, but not
between pages of a batch.
