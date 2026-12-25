# AI Background Remover for DaVinci Resolve

An experimental Windows OpenFX plugin for making an AI-assisted selection inside
DaVinci Resolve. Draw a rough box around an object in the viewer and use more
boxes to add or remove areas. The selector uses the EfficientSAM-Ti ONNX models
on the CPU; it does **not** require GIMP, a guidance PNG, or a dedicated GPU.

This project removes backgrounds using a matte. It does **not** currently fill
in the background behind a removed object (inpainting), and it does not track
objects through a video.

> **Project status:** Experimental, not a polished installer. A Windows build has
> been used in Resolve, but behavior and stability have not been verified across
> all machines, hosts, footage or Resolve versions. Previously reported playback
> crashes have not been proven fixed. Back up your project and any installed
> plugin bundle, and try a disposable project before relying on it for work.

## What it can do

- **AI box selection:** draw up to 32 ordered add/remove box prompts in the
  Resolve viewer. EfficientSAM guesses a mask for each prompt. Boxes are prompts,
  not precise clipping boundaries.
- **Detail recovery:** an optional alternate-mask mode can recover some missed
  foliage or branches, but can also include unwanted sky or objects.
- **Viewer controls:** add, remove, undo, clear, stop drawing, and toggle detail
  recovery. The image is unchanged until an add box is drawn.
- **Other experimental modes:** manual brush corrections, guided selection,
  optional PNG guidance, a legacy automatic U2NetP matte, and a simple
  border-colour key. These are separate from the AI box workflow.

**Limitations:** Fine branches, hair, fences and similar details may be missed;
background can remain; a box may select the wrong subject. Results vary with the
image. There is no motion tracking or GPU inference. CPU processing can be slow,
especially on video or with several effect instances. Model input is limited to
at most 1024 pixels on the long edge before the result is upscaled. Check the
final render, project reload and proxy/full-resolution alignment yourself.

## Installation in the DaVinciPlugins workspace

This repository is imported as `DaVinciPlugins/Plugins/ObjectRemoverPlugin/`.
Its original multi-folder source layout is preserved; `src/README.md` is a
placeholder for future sources, not a moved or rewritten source tree.
The installed OFX identity is intentionally unchanged: the target and bundle are
`AiBgRemover`, and the permanent unique ID is `com.hirdesh1729.aibgremover`.
Existing Resolve projects therefore do not need to be migrated because of the
folder reorganization.

### 1. Prerequisites

- Windows x64 and DaVinci Resolve with OFX support.
- Visual Studio **2022** with *Desktop development with C++* and a Windows SDK.
- CMake **3.20 or newer**, `ctest`, and one OpenFX SDK checkout.
- Internet access only for the optional initial AI runtime/model downloads.

Close Resolve fully before installing. The SDK can be placed in
`DaVinciPlugins/OpenFX/SDK`, or supplied with `OFX_SDK_DIR` (the legacy
`OPENFX_SDK_DIR` spelling is also accepted).

From the `DaVinciPlugins` workspace root in an x64 Native Tools Command Prompt
for VS 2022:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
  -DOFX_SDK_DIR="D:\path\to\openfx"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

To build only this plugin standalone, use `cmake -S Plugins\ObjectRemoverPlugin`
with the same generator and SDK argument. The shared helpers stage
`build/bundle/AiBgRemover.ofx.bundle` with `Contents/Info.plist`,
`Contents/Win64/AiBgRemover.ofx`, and the third-party license notice.

### 2. Download the optional AI runtime and models

From this plugin folder (`DaVinciPlugins/Plugins/ObjectRemoverPlugin`), run:

```bat
powershell -NoProfile -ExecutionPolicy Bypass -File tools\setup-ai.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools\setup-selection.ps1
```

The scripts verify hashes and do not overwrite existing assets. The first script
installs a CPU ONNX Runtime and the legacy U2NetP model; the second downloads the
EfficientSAM-Ti encoder and decoder. Review the upstream model and runtime terms
before commercial use or redistribution. If you do not need the legacy U2NetP
export, install a compatible x64 CPU ONNX Runtime 1.16+ yourself and run only
`setup-selection.ps1`.

The compiled plugin looks for these files under this plugin folder by default:

```text
runtime\onnxruntime.dll
models\efficientsam_ti_encoder.onnx
models\efficientsam_ti_decoder.onnx
models\u2netp.onnx                 (optional legacy model)
```

`AIBGR_WORK_DIR` can override that asset folder at configure time. Runtime and
model binaries are not committed to Git. Keep the folder in place or rebuild and
reinstall after moving it.

### 3. Build, test, and install

The workspace root `build-install.bat` builds all enabled plugins, runs CTest,
and installs every staged bundle. To build only ObjectRemoverPlugin, use either:

```bat
build-install.bat
rem or the original advanced entry point:
tools\build-install.bat build
```

The ordinary `build` mode verifies the staged binary and exports but does not
install. `tools\build-install.bat uninstall` retains the original uninstall and
Resolve-cache handling. Installation needs Administrator rights and Resolve must
be completely closed. Restart Resolve after installation.

The test targets are prefixed as `ObjectRemoverPluginCoreTest` and
`ObjectRemoverPluginOfxTest`; the latter exercises the OFX dispatcher with a fake
host and does not require the AI runtime or models.

## Use the AI box selector

1. In a new test project, place a clip or image on the Edit page. Add **AI
   Background Remover** from **Effects → OpenFX → AI Matting** to the clip.
2. Select the clip/effect and enable **Open FX Overlay** in the viewer. A new
   effect starts in **Ready**, with the source unchanged.
3. Click **ADD BOX** and drag a loose rectangle around the subject. Releasing
   the first add box activates AI box selection. Allow time for CPU inference.
4. Draw more **ADD BOX** prompts to union selections, or **REMOVE BOX** prompts
   to subtract them. The order matters. **UNDO** removes the last action;
   **CLEAR** removes all saved actions; **OFF** stops drawing but doesn't turn
   off the effect. Boxes disappear on release.
5. Try **DETAIL ON** if details are missing, and turn it off if it makes the
   mask worse. Inspect **Matte Only** or **Foreground Only** in the Inspector
   and check the final output.

If the toolbar is not visible, ensure the effect is selected and Open FX Overlay
is enabled, then try zooming out or fitting the image. Inspector controls are
also available. Clearing all boxes returns box mode to the unchanged image.
See [the AI box guide](docs/08-ai-box-selection.md) for further detail.

## Troubleshooting and updates

- **Plugin missing:** make sure the build/install succeeded, Resolve was closed,
  and the bundle is in the OFX Plugins folder. Restart Resolve. See the
  [Windows guide](docs/05-build-install-test-windows.md).
- **Image remains unchanged after a box:** confirm the effect is enabled and the
  runtime and both model files exist at the workspace paths above. Box mode
  passes the source through if loading or inference fails rather than silently
  applying the legacy colour key. Read `log.txt` in the checkout; after
  installing missing files use **Retry AI Load** or restart Resolve. Fallback
  log locations include `%ProgramData%\AiBgRemover\log.txt` and
  `%LOCALAPPDATA%\AiBgRemover\log.txt`.
- **Output is inaccurate:** try a different loose box, add/remove prompts, or
  toggle detail recovery. None of these guarantees a correct matte.
- **Update an existing checkout:** back up projects and the installed bundle,
  close Resolve, pull the intended branch using `git pull --ff-only`, then
  rebuild and reinstall. Test old projects: the `AIBGR4` box format is not
  readable by older plugin builds, and defaults in old projects may differ.
- **Remove the plugin:** close Resolve and use `tools\build-install.bat uninstall`
  from an Administrator command prompt. This removes the installed bundle; it
  does not delete your checkout, model files, or runtime.

## Licenses and commercial use

The repository currently has **no top-level project LICENSE file**. Individual
source files contain MIT SPDX headers, but that is not a substitute for a clear
project-wide license and copyright review. The repository being public does not
by itself grant everyone permission to use or redistribute the whole project.
The owner should select a project license before presenting it as open source.

Third-party components have their own terms. The official
[EfficientSAM repository](https://github.com/yformer/EfficientSAM) is Apache-2.0,
a permissive license that allows commercial use subject to its conditions.
Review the precise ONNX weights, provenance, notices and any applicable training
or data terms for your distribution. ONNX Runtime and the OpenFX SDK have their
own license obligations, and the compiled plugin includes `stb_image`. The
optional legacy U2NetP export has unresolved weights licensing; do not assume
its code license automatically clears those weights. No BRIA model is used by
the current box selector.

See [third-party notices](packaging/THIRD_PARTY_LICENSES.txt) and the upstream
licenses. Before selling or distributing a binary, review rights for **every**
component and model, include required notices, and consider professional legal
advice. This README is not legal advice or a grant of rights.

## More documentation

- [AI box selection and limitations](docs/08-ai-box-selection.md)
- [Experimental viewer brush](docs/07-viewer-brush.md)
- [Windows build, installation and diagnostics](docs/05-build-install-test-windows.md)
- [Documentation index](docs/README.md)
