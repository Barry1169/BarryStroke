#!/usr/bin/env bash
# Standalone BarryStroke Release build, test, bundle, and install (Linux/macOS).
#   ./build-install.sh                 install into the system OFX folder
#   ./build-install.sh --user          install into the user's OFX folder
#   OFX_PLUGIN_DIR=/some/path ./build-install.sh
#   OFX_SDK_DIR=/path/to/openfx ./build-install.sh --user
set -euo pipefail

PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
VERSION="$(sed -nE 's/^[[:space:]]*project\([^)]*VERSION[[:space:]]+([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' "$PROJ/CMakeLists.txt" | head -1)"
BUNDLE="$PROJ/build/bundle/BarryStroke.ofx.bundle"

case "$(uname -s)" in
    Linux*)   INNER="Linux-x86-64" ;;
    Darwin*)  INNER="MacOS" ;;
    *)        echo "Unsupported platform: $(uname -s). Use build-install.bat on Windows." >&2; exit 1 ;;
esac

USER_INSTALL=0
for arg in "$@"; do
    case "$arg" in
        --user) USER_INSTALL=1 ;;
        -h|--help) sed -n '2,8p' "${BASH_SOURCE[0]}"; exit 0 ;;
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

echo "[1/5] Configuring and building BarryStroke ${VERSION:-Release}..."
CMAKE_SDK_ARGS=()
if [ -n "${OFX_SDK_DIR:-}" ]; then
    CMAKE_SDK_ARGS+=("-DOFX_SDK_DIR=$OFX_SDK_DIR")
elif [ -n "${OPENFX_SDK_DIR:-}" ]; then
    CMAKE_SDK_ARGS+=("-DOFX_SDK_DIR=$OPENFX_SDK_DIR")
fi
cmake -S "$PROJ" -B "$PROJ/build" -DCMAKE_BUILD_TYPE=Release "${CMAKE_SDK_ARGS[@]}"
cmake --build "$PROJ/build" --config Release --parallel
ctest --test-dir "$PROJ/build" -C Release --output-on-failure

echo "[2/5] Checking the staged bundle..."
OFX_FILE="$BUNDLE/Contents/$INNER/BarryStroke.ofx"
if [ ! -f "$OFX_FILE" ] || [ ! -f "$BUNDLE/Contents/Info.plist" ]; then
    echo "The expected bundle is incomplete: $BUNDLE" >&2
    echo "Point CMake at an OpenFX SDK with OFX_SDK_DIR and reconfigure." >&2
    exit 1
fi

echo "[3/5] Installing into $OFX_PLUGIN_DIR ..."
if [ ! -d "$OFX_PLUGIN_DIR" ]; then
    if [ "$USER_INSTALL" -eq 0 ] && [ "$(uname -s)" = "Linux" ]; then
        sudo mkdir -p "$OFX_PLUGIN_DIR"
    else
        mkdir -p "$OFX_PLUGIN_DIR"
    fi
fi
rm -rf "${OFX_PLUGIN_DIR:?}/BarryStroke.ofx.bundle"
if [ "$USER_INSTALL" -eq 0 ]; then
    sudo cp -R "$BUNDLE" "$OFX_PLUGIN_DIR/"
else
    cp -R "$BUNDLE" "$OFX_PLUGIN_DIR/"
fi

echo "[4/5] Done."
echo "Installed: $OFX_PLUGIN_DIR/BarryStroke.ofx.bundle"
echo "Restart DaVinci Resolve completely to rescan OFX plugins."
echo "The plug-in should report version ${VERSION:-unknown} in the Inspector."
if [ "$(uname -s)" = "Linux" ] && [ "$USER_INSTALL" -eq 0 ]; then
    echo "NOTE: Resolve on Linux may require --user (~/.OFX/Plugins)."
fi
