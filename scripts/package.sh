#!/bin/bash
# package.sh - make a Debian package of the built driver.
#
# Usage: scripts/package.sh
#
# Result: $BUILD_DIR/dist/canon-p208ii-sane_<version>_<release>_<architecture>.deb
# The package fits the release it is built on, because it links to its libraries.
. "$(dirname -- "$0")/common.sh"

version=$(sed -n 's/^## \[\([0-9.]*\)\].*/\1/p' "$ROOT/CHANGELOG.md" | head -1)
[ -n "$version" ] || fail "no version in CHANGELOG.md"
# shellcheck source=/dev/null
release=$(. /etc/os-release && printf '%s%s' "$ID" "$VERSION_ID")
architecture=$(dpkg --print-architecture)
dist="$BUILD_DIR/dist"
mkdir -p -- "$dist"
work=$(mktemp -d -- "$dist/work.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
chmod 755 -- "$work"
tree="$work/root"
doc="$tree/usr/share/doc/canon-p208ii-sane"

DESTDIR="$tree" PREFIX=/usr "$ROOT/scripts/install.sh" >/dev/null
library="$tree/usr/lib/canon-p208ii-sane/libsane-canon_dr.so.1"
strip --strip-unneeded -- "$library"
install -d -- "$doc" "$tree/DEBIAN" "$work/debian"
install -m 644 -- "$ROOT"/{README.md,CREDITS.md} "$doc/"
install -m 644 -- "$ROOT/LICENSE" "$doc/copyright"
gzip -9n < "$ROOT/CHANGELOG.md" > "$doc/changelog.gz"
chmod 644 -- "$doc/changelog.gz"

# dpkg-shlibdeps names the packages the driver needs, but wants a source package.
printf 'Source: canon-p208ii-sane\n\nPackage: canon-p208ii-sane\nArchitecture: any\n' > "$work/debian/control"
depends=$(cd -- "$work" && dpkg-shlibdeps -O "$library" 2>/dev/null | sed -n 's/^shlibs:Depends=//p')
[ -n "$depends" ] || fail "dpkg-shlibdeps found no dependencies"

size=$(du -sk --exclude=DEBIAN -- "$tree" | cut -f1)
cat > "$tree/DEBIAN/control" <<CONTROL
Package: canon-p208ii-sane
Version: $version~$release
Architecture: $architecture
Maintainer: Michael Sidenius <2191937+michaelsidenius@users.noreply.github.com>
Installed-Size: $size
Depends: libsane1, $depends
Section: graphics
Priority: optional
Homepage: https://github.com/michaelsidenius/canon-p208ii-sane
Description: improved SANE driver for the Canon imageFORMULA P-208II
 A build of SANE's canon_dr backend with its own light calibration for the
 P-208 and P-208II, so that pale print stays visible. It is installed next to
 the driver of the distribution and used only by programs started with
 p208-sane-run.
CONTROL
printf '%s\n' /etc/canon-p208ii-sane/dll.conf /etc/canon-p208ii-sane/canon_dr.conf > "$tree/DEBIAN/conffiles"
(cd -- "$tree" && find usr -type f -exec md5sum -- {} + > DEBIAN/md5sums)

package="$dist/canon-p208ii-sane_${version}_${release}_$architecture.deb"
dpkg-deb --root-owner-group --build "$tree" "$package" >/dev/null
say "package: $package"
