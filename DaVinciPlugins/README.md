# DaVinciPlugins

One workspace for Barry's DaVinci Resolve **OpenFX plugins**, with a single
shared OpenFX SDK and shared CMake helpers. In this Git checkout the workspace
root is the `DaVinciPlugins/` directory; the outer checkout directory name does
not affect any build path.

## Plugins

| Folder | OFX target / installed bundle | Notes |
| --- | --- | --- |
| `Plugins/BarryShape` | `BarryShape` / `BarryShape.ofx.bundle` | Editable shape plugin; original OFX ID retained. |
| `Plugins/BarryStroke` | `BarryStroke` / `BarryStroke.ofx.bundle` | Automatic stroke plugin; original OFX ID and version retained. |
| `Plugins/ObjectRemoverPlugin` | `AiBgRemover` / `AiBgRemover.ofx.bundle` | Background remover; original `com.hirdesh1729.aibgremover` ID retained. |

BarryShape includes the source fixes from its existing readable repair
revision; its zero-filled test implementations were restored and its two legacy
duplicate test paths remain runnable wrappers. ObjectRemoverPlugin retains the
imported `main` source layout. No unrelated feature or licensing branch is
merged by this workspace reorganization.

The real repository names are used for the folders. For compatibility with the
original workspace proposal, `BarryStoke` is accepted as an alias for
`BarryStroke`, and `BarryRemoveBg` or `AiBgRemover` is accepted as an alias for
`ObjectRemoverPlugin` in `BARRY_ENABLED_PLUGINS`. No duplicate source trees are
created for those aliases.

## Layout

```
DaVinciPlugins/
├── OpenFX/SDK/                 shared, user-supplied SDK (git-ignored)
├── Shared/
│   ├── include/barry/          shared headers used by every plugin (header-only)
│   ├── cmake/
│   │   ├── BarryOpenFXSDK.cmake
│   │   └── BarryPlugin.cmake   barry_add_plugin(): target, bundle, install
│   └── tests/                  tests for the shared headers
├── Templates/
│   ├── NewPlugin/              working starter effect (copied by new-plugin.py)
│   └── new-plugin.py           creates Plugins/<Name> from the template
├── Plugins/
│   ├── BarryShape/
│   ├── BarryStroke/
│   └── ObjectRemoverPlugin/
├── docs/
│   ├── ADDING-A-PLUGIN.md      step-by-step guide for a new plugin
│   └── SharedOFXFoundation-Proposal.md  design notes and phase log
├── build/                      generated; .gitkeep is tracked
├── Distribution/               release staging, git-ignored except README
├── CMakeLists.txt
├── build-install.bat
└── .gitignore
```

Each plugin has its own `src/`, `tests/`, `resources/Info.plist.in`,
`CMakeLists.txt`, `build-install.bat`, and `README.md`. ObjectRemoverPlugin
retains its original multi-folder source layout; its `src/README.md` is a
placeholder for future sources. Existing documentation, installers, fixtures,
third-party headers, and other assets are retained.

## Prerequisites

- **Windows x64**, **Visual Studio 2022** with *Desktop development with C++*
  and a Windows SDK.
- **CMake 3.20 or newer** and `ctest` on `PATH`.
- One **OpenFX SDK** checkout containing `include/ofxImageEffect.h`,
  `include/ofxCore.h`, and (for a full SDK) `Support/`.
- For ObjectRemoverPlugin's optional AI features: its ONNX Runtime and model
  files. These are intentionally not committed; see its README and `tools/`.

## Put your existing SDK in the workspace

Copy or symlink your existing SDK to `OpenFX/SDK/`, or pass its current location
with `-DOFX_SDK_DIR`. The lookup order is:

1. `-DOFX_SDK_DIR=<path>` (the legacy `-DOPENFX_SDK_DIR=<path>` also works);
2. the `OFX_SDK_DIR` / `OPENFX_SDK_DIR` environment variables;
3. `OpenFX/SDK/` in this workspace.

For example, from an **x64 Native Tools Command Prompt for VS 2022**:

```bat
cd /d C:\path\to\DaVinciPlugins
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
  -DOFX_SDK_DIR="D:\path\to\your\openfx"
```

If you prefer the workspace folder, copy or symlink the SDK there (or clone it
to a separate folder first) and omit that last argument. The SDK contents are
ignored by Git; only `OpenFX/SDK/README.md` and `.gitkeep` placeholders are
tracked.

## Build and test the workspace

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The default `BARRY_ENABLED_PLUGINS` list enables all three available plugins.
To select a subset, use a semicolon-separated list, for example:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
  -DBARRY_ENABLED_PLUGINS="BarryShape;ObjectRemoverPlugin"
```

Use `-DBARRY_BUILD_PLUGINS=OFF` for a tests-only configuration without an SDK.
Test targets and CTest names are prefixed by plugin (`BarryShapeFillTest`,
`BarryStrokeStrokeTest`, `ObjectRemoverPluginCoreTest`, and so on), so they never
collide in a workspace build.

A Windows build stages:

```
build/bundle/BarryShape.ofx.bundle/
    Contents/Info.plist
    Contents/Win64/BarryShape.ofx
build/bundle/BarryStroke.ofx.bundle/
    Contents/Info.plist
    Contents/Win64/BarryStroke.ofx
build/bundle/AiBgRemover.ofx.bundle/
    Contents/Info.plist
    Contents/Win64/AiBgRemover.ofx
    Contents/Win64/THIRD_PARTY_LICENSES.txt
```

`Shared/cmake/BarryPlugin.cmake` provides the single `barry_add_plugin()` function
used by every plugin. It creates the MODULE `.ofx` target, applies the shared
SDK includes and static MSVC runtime policy, rejects 32-bit builds, and stages
the bundle after linking.

## Install all enabled plugins

Close DaVinci Resolve completely, then run from an **Administrator** x64 Native
Tools prompt:

```bat
build-install.bat
```

The script configures, builds Release, runs CTest, and copies **every staged
bundle** to `%CommonProgramFiles%\OFX\Plugins` (normally
`C:\Program Files\Common Files\OFX\Plugins`). Set `OFX_PLUGIN_DIR` to override
the destination. Restart Resolve after installation.

Each plugin can also be built and installed standalone:

```bat
cmake -S Plugins\BarryShape -B build-barry-shape -G "Visual Studio 17 2022" -A x64
cmake --build build-barry-shape --config Release
ctest --test-dir build-barry-shape -C Release --output-on-failure
```

The same pattern applies to `Plugins\BarryStroke` and
`Plugins\ObjectRemoverPlugin`. Their `build-install.bat` files provide a
one-command standalone build/install; ObjectRemoverPlugin's existing
`tools\build-install.bat` additionally retains export checks and `uninstall`.
BarryStroke's `build-install.sh` retains its Linux/macOS `--user` workflow.

## Adding another plugin

Start from the template and follow [`docs/ADDING-A-PLUGIN.md`](docs/ADDING-A-PLUGIN.md).
In short:

```bat
python Templates\new-plugin.py MyEffect
```

This creates `Plugins/MyEffect` from `Templates/NewPlugin`, with the identifiers
renamed. Then add `MyEffect` to `BARRY_ENABLED_PLUGINS`, and build and test it
both in the workspace and standalone. Do not copy the target or bundle logic into
the new plugin; `barry_add_plugin()` does that.

See `OpenFX/README.md`, `Shared/README.md`, `Templates/README.md`, and each plugin's
README for details.
