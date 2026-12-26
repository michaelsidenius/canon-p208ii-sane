# canon-p208ii-sane

A better Linux driver for the **Canon imageFORMULA P-208II** (and P-208), the small duplex document scanner.
It is SANE's own `canon_dr` driver plus one new part: a light calibration made for this scanner.

| | SANE's driver | this driver |
|---|---|---|
| Pale print, for example a faded receipt | lost in the white paper | stays visible |
| Area that ends at full white, nothing left to recover* | 12-32 % | below 1 % |
| "Invalid argument" when starting a scan | now and then | not seen in 27 starts |
| Settings that lock the scanner until its power is cut | offered | left out |

Measured on one P-208II with ordinary and faded shop receipts, 300 dpi, colour, both sides
([how](docs/calibration.md)). *Worked out from scans made with `p208-white 200`; the default is 190.

**Status:** used daily with one P-208II (USB `1083:165f`) on Ubuntu 24.04. The older P-208 is expected to work the
same way but has not been tried.

## Install

Ubuntu 22.04 or later, or Debian 12 or later. The driver of the distribution stays as it is: this one is installed
beside it and used only by programs you start with `p208-sane-run`.

```bash
sudo apt install build-essential git pkg-config autoconf automake autoconf-archive autopoint gettext libtool \
     libusb-1.0-0-dev sane-utils dpkg-dev
git clone https://github.com/michaelsidenius/canon-p208ii-sane.git
cd canon-p208ii-sane
scripts/fetch-upstream.sh        # gets the pinned SANE source, applies patches/
scripts/build.sh                 # one driver, about a minute
scripts/package.sh               # prints the path of a .deb
sudo apt install /path/to/canon-p208ii-sane_*.deb
```

On other distributions, run `sudo scripts/install.sh` instead of the last two steps.

## Use

Set the **Auto Start switch on the side of the scanner to OFF**, otherwise it presents itself as a USB disk.

```bash
p208-sane-run scanimage -L
p208-sane-run scanimage --source "ADF Duplex" --mode Color --resolution 300 \
     --page-height 355.5 -y 355.5 --format=png --batch=page_%d.png
```

`p208-sane-run` starts any program that uses SANE, for example `p208-sane-run simple-scan`.
To make one for good, change `Exec=` in its desktop file, or call it from your own script.

Settings are in `/etc/canon-p208ii-sane/canon_dr.conf`; see [docs/configuration.md](docs/configuration.md).
If something is odd, read [docs/hardware.md](docs/hardware.md) first: this scanner has its peculiarities.

## Remove

`sudo apt purge canon-p208ii-sane`, or `sudo scripts/install.sh --uninstall`. Nothing else was changed.

## Documentation

- [Architecture](docs/architecture.md): the parts and what happens during a scan
- [Calibration](docs/calibration.md): why scans were pale, what the new part does, and the measurements
- [Configuration](docs/configuration.md): every setting
- [Hardware](docs/hardware.md): what we learned about the scanner
- [Maintenance](docs/maintenance.md): moving to a newer SANE, changing the driver, releasing
- [Decisions](docs/decisions/): why it is built this way

Turning the scans into straight, clean, searchable PDF files is the job of a separate project, `receipt-scan-pipeline`.

## Licence and credits

GPL-2.0-or-later with the SANE exception, like SANE itself: [LICENSE](LICENSE), [CREDITS.md](CREDITS.md).
Not connected with or approved by Canon.
