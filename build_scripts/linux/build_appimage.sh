#!/bin/bash
# Builds the xSchedule AppImage from this checkout (whatever commit or tag is checked out), in the
# ghcr.io/xlightssequencer/xlights-build-docker image or any machine with the same packages.
#
#   build_scripts/linux/build_appimage.sh [version]
#
# version names the file (xSchedule-<version>-x86_64.AppImage); it defaults to git describe.
# The AppImage is left in AppImage/ at the top of the checkout.
set -euo pipefail

SRCDIR="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$SRCDIR"
# the checkout can belong to another user (a CI container runs as root)
gitc() { git -c safe.directory="$SRCDIR" "$@"; }

VERSION="${1:-}"
if [ -z "$VERSION" ]; then
    VERSION="$(gitc describe --tags 2>/dev/null || echo "0.0.0-$(gitc log --pretty=format:'%h' -n 1)")"
fi
echo "Building xSchedule $VERSION AppImage from $(gitc log --pretty=format:'%h %s' -n 1)"

make -j"$(nproc)"
if [ ! -e bin/xSchedule ]; then
    echo "** Build Failed **"
    exit 1
fi

WORK="$SRCDIR/AppImageBuild"
APPDIR="$WORK/xSchedule.AppDir"
rm -rf "$WORK" AppImage
mkdir -p "$WORK" AppImage
make install DESTDIR="$APPDIR" PREFIX=/usr

cd "$WORK"
wget -q https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
wget -q https://raw.githubusercontent.com/linuxdeploy/linuxdeploy-plugin-gtk/master/linuxdeploy-plugin-gtk.sh
chmod +x linuxdeploy-x86_64.AppImage linuxdeploy-plugin-gtk.sh
./linuxdeploy-x86_64.AppImage --appimage-extract-and-run --appdir="$APPDIR" -o appimage \
    --desktop-file="$APPDIR/usr/share/applications/xschedule.desktop" \
    --icon-file="$APPDIR/usr/share/icons/hicolor/256x256/apps/xschedule.png" --plugin gtk

mv xSchedule*.AppImage "$SRCDIR/AppImage/xSchedule-$VERSION-x86_64.AppImage"
ls -lh "$SRCDIR/AppImage"
