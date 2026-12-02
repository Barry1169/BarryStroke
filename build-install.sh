#!/usr/bin/env bash
# build-install.sh - build the Release .ofx, stage it into an OFX bundle and
# install it into the shared OFX plug-in folder. Linux and macOS.
#
#   ./build-install.sh                 # install into the standard system folder
#   ./build-install.sh --user          # install into your own OFX folder (no sudo)
#   OFX_PLUGIN_DIR=/some/path ./build-install.sh
#
# --user matters for DaVinci Resolve on Linux, which refuses to load third-party
# plug-ins from the system folder. See the README.
set -euo pipefail

PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUNDLE="$PROJ/bundle/BarryStroke.ofx.bundle"
VERSION="$(sed -nE 's/^[[:space:]]*project\([^)]*VERSION[[:space:]]+([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' "$PROJ/CMakeLists.txt" | head -1)"

# Where the host looks. The bundle's inner folder name comes from the OpenFX
# convention: Contents/Win64, Contents/Linux-x86-64, Contents/MacOS.
case "$(uname -s)" in
    Linux*)   INNER="Linux-x86-64" ;;
    Darwin*)  INNER="MacOS" ;;
    *)        echo "Unsupported platform: $(uname -s). Use build-install.bat on Windows." >&2; exit 1 ;;
esac

USER_INSTALL=0
for arg in "$@"; do
    case "$arg" in
        --user) USER_INSTALL=1 ;;
        -h|--help) sed -n '2,12p' "${BASH_SOURCE[0]}"; exit 0 ;;
        *) echo "Unknown argument: $arg" >&2; exit 1 ;;
    esac
done

if [ -z "${OFX_PLUGIN_DIR:-}" ]; then
    if [ "$USER_INSTALL" -eq 1 ]; then
        OFX_PLUGIN_DIR="$HOME/.OFX/Plugins"
    elif [ "$(uname -s)" = "Darwin" ]; then
        OFX_PLUGIN_DIR="/Library/OFX/Plugins"
    else
        OFX_PLUGIN_DIR="/usr/OFX/Plugins"
    fi
fi

echo "[1/5] Building Release (version ${VERSION:-unknown})..."
# Configure on first run so a fresh checkout needs one command, not two.
if [ ! -f "$PROJ/build/CMakeCache.txt" ]; then
    echo "      No build folder yet; configuring."
    if [ -n "${OFX_SDK_DIR:-}" ]; then
        cmake -S "$PROJ" -B "$PROJ/build" -DOFX_SDK_DIR="$OFX_SDK_DIR"
    else
        # CMakeLists.txt defaults to ../openfx next to the checkout.
        cmake -S "$PROJ" -B "$PROJ/build"
    fi
fi
cmake --build "$PROJ/build" --config Release

echo "[2/5] Creating the bundle folders..."
mkdir -p "$BUNDLE/Contents/$INNER"

echo "[3/5] Staging into the bundle..."
# The library name differs per platform: .ofx everywhere, but CMake writes a
# plain .ofx for a MODULE target on all three, so search build/ rather than
# guessing a per-config subfolder.
OFX_FILE="$(find "$PROJ/build" -name 'BarryStroke.ofx' -type f -print -quit)"
if [ -z "$OFX_FILE" ]; then
    # The usual cause is a build folder configured before the SDK was present:
    # CMake skips the plugin target entirely in that case and builds only tests.
    echo "No BarryStroke.ofx was produced - the OpenFX SDK was not found." >&2
    echo >&2
    echo "Point the build at an SDK checkout and re-run:" >&2
    echo "  rm -rf \"$PROJ/build\"" >&2
    echo "  OFX_SDK_DIR=/path/to/openfx ./build-install.sh" >&2
    echo >&2
    echo "Get the SDK with:" >&2
    echo "  git clone https://github.com/AcademySoftwareFoundation/openfx" >&2
    exit 1
fi
cp -f "$OFX_FILE" "$BUNDLE/Contents/$INNER/"

# The Info.plist is what makes the bundle a bundle. build-install.bat never
# wrote one; this does, so a locally built install matches the release zip.
cat > "$BUNDLE/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleIdentifier</key>
    <string>com.BarryOFXPlugin.BarryStroke</string>
    <key>CFBundleName</key>
    <string>BarryStroke</string>
    <key>CFBundleVersion</key>
    <string>${VERSION:-0.0.0}</string>
</dict>
</plist>
PLIST

echo "[4/5] Installing into $OFX_PLUGIN_DIR ..."
if [ ! -d "$OFX_PLUGIN_DIR" ]; then
    if [ "$USER_INSTALL" -eq 0 ] && [ "$(uname -s)" = "Linux" ]; then
        sudo mkdir -p "$OFX_PLUGIN_DIR"
    else
        mkdir -p "$OFX_PLUGIN_DIR"
    fi
fi
rm -rf "${OFX_PLUGIN_DIR:?}/BarryStroke.ofx.bundle"
if [ "$USER_INSTALL" -eq 0 ]; then
    # A system folder is root-owned on both platforms.
    sudo cp -R "$BUNDLE" "$OFX_PLUGIN_DIR/"
else
    cp -R "$BUNDLE" "$OFX_PLUGIN_DIR/"
fi

echo "[5/5] Done."
echo
echo "Installed: $OFX_PLUGIN_DIR/BarryStroke.ofx.bundle"
echo "Restart DaVinci Resolve to pick up the new build."
echo "The plug-in should report version ${VERSION:-unknown} in the Inspector."
if [ "$(uname -s)" = "Linux" ] && [ "$USER_INSTALL" -eq 0 ]; then
    echo
    echo "NOTE: DaVinci Resolve on Linux only loads third-party OFX plug-ins from"
    echo "      \$HOME/.OFX/Plugins. If BarryStroke does not appear, run"
    echo "      ./build-install.sh --user instead."
fi
