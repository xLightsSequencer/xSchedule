#!/bin/bash
# Builds the xSchedule AppImage from this checkout (whatever commit or tag is checked out) for the machine's
# architecture (x86_64 or aarch64), in the ghcr.io/xlightssequencer/xlights-build-docker image (amd64 and arm64)
# or on any machine with the packages Ubuntu_CI.yml installs (wxWidgets is then built by make).
#
#   build_scripts/linux/build_appimage.sh [version]
#
# version names the file (xSchedule-<version>-<arch>.AppImage); it defaults to git describe.
# The AppImage is left in AppImage/ at the top of the checkout.
set -euo pipefail

SRCDIR="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$SRCDIR"
# the checkout can belong to another user (a CI container runs as root)
gitc() { git -c safe.directory="$SRCDIR" "$@"; }

ARCH="$(uname -m)"
VERSION="${1:-}"
if [ -z "$VERSION" ]; then
    VERSION="$(gitc describe --tags 2>/dev/null || echo "0.0.0-$(gitc log --pretty=format:'%h' -n 1)")"
fi
# The version goes into the file name: a branch name such as fix/47-foo must not become a directory
VERSION="${VERSION//\//-}"
echo "Building xSchedule $VERSION $ARCH AppImage from $(gitc log --pretty=format:'%h %s' -n 1)"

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
wget -q https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-$ARCH.AppImage
wget -q https://raw.githubusercontent.com/linuxdeploy/linuxdeploy-plugin-gtk/master/linuxdeploy-plugin-gtk.sh
chmod +x linuxdeploy-$ARCH.AppImage linuxdeploy-plugin-gtk.sh
./linuxdeploy-$ARCH.AppImage --appimage-extract-and-run --appdir="$APPDIR" -o appimage \
    --desktop-file="$APPDIR/usr/share/applications/xschedule.desktop" \
    --icon-file="$APPDIR/usr/share/icons/hicolor/256x256/apps/xschedule.png" --plugin gtk

mv xSchedule*.AppImage "$SRCDIR/AppImage/xSchedule-$VERSION-$ARCH.AppImage"
ls -lh "$SRCDIR/AppImage"
