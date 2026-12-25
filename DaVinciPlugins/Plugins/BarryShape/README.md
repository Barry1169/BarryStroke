# BarryShape

An editable, keyframeable polygon shape layer for **DaVinci Resolve**, built as
an OpenFX image-effect plugin. It includes fill/gradient, stroke, corner
radius, feather, transforms, per-corner radii, presets, custom points, and
shape-keyframe morphing.

This folder is `DaVinciPlugins/Plugins/BarryShape/`. It builds as part of the
workspace (recommended) or standalone. The OFX identifier remains
`com.BarryOFXPlugin.BarryShape`; BarryShape sources come from the existing
readable repair revision.

## Build

You need **CMake 3.20+**, a C++ compiler, and the shared OpenFX SDK. On Windows,
use **Visual Studio 2022** with “Desktop development with C++” and an x64
Native Tools Command Prompt.

From the `DaVinciPlugins` workspace root:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

To build only BarryShape:

```bat
cmake -S Plugins\BarryShape -B build-barry-shape -G "Visual Studio 17 2022" -A x64 ^
  -DOFX_SDK_DIR="D:\path\to\openfx"
cmake --build build-barry-shape --config Release --parallel
ctest --test-dir build-barry-shape -C Release --output-on-failure
```

Omit `-DOFX_SDK_DIR` when the SDK is in `DaVinciPlugins/OpenFX/SDK` or when the
`OFX_SDK_DIR` environment variable is set. The legacy `OPENFX_SDK_DIR` spelling
is accepted too. A legacy `openfx` folder next to the workspace or plugin folder
is also found automatically. The build requires 64-bit and uses the static MSVC
runtime. It stages:

```
<build>/bundle/BarryShape.ofx.bundle/
    Contents/Info.plist
    Contents/Win64/BarryShape.ofx        (Contents/MacOS or Contents/Linux elsewhere)
```

## Install

Run `build-install.bat` in this folder for a standalone build/install, or run
the workspace root `build-install.bat` for every enabled plugin. The default
destination is `%CommonProgramFiles%\OFX\Plugins\BarryShape.ofx.bundle`;
set `OFX_PLUGIN_DIR` to override it.

Manually, copy the **complete bundle** into your host's OFX Plugins folder:

| Host/OS | Folder |
| --- | --- |
| Resolve / Windows | `C:\Program Files\Common Files\OFX\Plugins\` |
| Resolve / macOS | `/Library/OFX/Plugins/` (or `~/Library/OFX/Plugins/`) |
| Linux (Resolve/Nuke) | `/usr/OFX/Plugins/` (or `~/.local/OFX/Plugins/`) |

**Restart the host after installing.** Resolve and other OFX hosts scan for
plugins at startup. Install the bundle, not only the `.ofx` file.

## Use

1. In Resolve's **Effects** library open **OFX > BarryOFXPlugin** and drag
   **BarryShape** onto a clip (or use it as a node effect in Fusion).
2. A triangle appears by default. Pick another **Shape** preset, or switch to
   **Custom** and click in the viewer to add points. Click and drag a point to
   move it; Alt-click deletes it on Windows. In Resolve, you can also edit the
   raw points under **Points (advanced)**.
3. Adjust Fill, Stroke, Corner radius, and Transform in the Inspector. With Auto
   Key on, keyframe the Shape dropdown to morph between presets.

## Troubleshooting

**BarryShape does not appear in Resolve**

- Restart Resolve after installing.
- Check that the bundle contains both
  `Contents\Win64\BarryShape.ofx` **and** `Contents\Info.plist`; a bare `.ofx`
  file dropped in the Plugins folder is ignored.
- Build x64 (`-A x64` on Windows) and remove any older bundle before
  re-installing. Use `build-install.bat` to derive paths from its own location.

**It appears but draws nothing**

- If you cleared the shape, pick a preset again; a new effect starts with a
  triangle.
- Set `OFX_DEBUG_LOG` to `1` in `src/Host.cpp`, rebuild/reinstall, and restart
  Resolve. The log is `BarryShape.log` in your `%TEMP%` folder.

**Build errors**

- *“OpenFX SDK not found”* — place the SDK in
  `<workspace>/OpenFX/SDK/` or pass `-DOFX_SDK_DIR=<path>` (see
  `<workspace>/OpenFX/README.md`).
- *“must be built as 64-bit”* — reconfigure with `-A x64` on Windows.

## Tests and layout

All test target and CTest names are prefixed with `BarryShape`, for example
`BarryShapeFillTest` and `BarryShapeMaskRowTest`. The original legacy duplicate
test paths are retained as runnable wrappers. Three zero-filled test
implementations were restored from BarryShape’s existing readable repair
revision; the two legacy duplicate paths use those wrappers.

| File | What it does |
| --- | --- |
| `src/Plugin.cpp` | Plugin identity and action dispatch |
| `src/Inspector.cpp` | Parameter definitions and visibility |
| `src/Overlay.cpp` | Viewer overlay and point editing |
| `src/ShapeData.cpp` | Points, order, presets, and frame-size fallback |
| `src/FrameParams.cpp` | Reads plain parameters once per frame |
| `src/Render.cpp` | Per-pixel rendering, including Byte/Short/Float paths |
| `src/*.h` | Pure maths helpers covered by `tests/` |
| `resources/Info.plist.in` | Bundle metadata template |
| `build-install.bat` | Windows standalone build/install |
| `CMakeLists.txt` | Tests, SDK lookup, and `barry_add_plugin()` bundle staging |
