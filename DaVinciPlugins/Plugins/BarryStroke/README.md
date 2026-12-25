# BarryStroke

> **Workspace layout:** this plugin now lives at
> `DaVinciPlugins/Plugins/BarryStroke/`. Build it standalone from that folder,
> or build it with BarryShape and ObjectRemoverPlugin from the workspace root
> `DaVinciPlugins/`. The OFX identity and plugin behavior are unchanged.

A fast, standalone auto-stroke OpenFX plugin for DaVinci Resolve.
Drop it onto any transparent PNG, graphic, or alpha node and it automatically outlines the visible boundaries — no shapes to draw, no points to edit.

## Features

- **Automatic Alpha Edge Detection** — instantly outlines any transparent image or alpha-enabled node
- **Stroke Settings** — Width (%), Position (**Inside / Center / Outside**), Opacity (%), Feather (%), **Roundness**, and **Blend Mode** (**Normal, Add, Screen, Multiply, Overlay**)
- **Round the image too** — optionally cut the picture itself to the rounded outline, so the subject's own corners are rounded and not just the stroke's
- **Style** — **Solid** or **Dashed** with integer **Dash count**, **Dash length (%)** (0–100% for write-on effects), and **Dash angle (deg)**
- **Color** — **Solid** or **Gradient** (2-color linear gradient with **Gradient angle**)
- **Glow** — optional outer bloom (**Glow size (%)** and **Glow intensity (%)**) that follows dashed strokes
- **Sharp Corners** — Chebyshev distance transform keeps 90° corners crisp
- **Multi-threaded distance field** — large frames are split across CPU cores, with output identical to a single-threaded render

## Install (Linux and macOS)

The source is portable C++17 with no platform-specific code, and the OpenFX
plugin format is the same on all three platforms — only the bundle's inner
folder name differs (`Win64`, `Linux-x86-64`, `MacOS`).

```bash
git clone https://github.com/Barry1169/BarryStroke.git
cd BarryStroke/DaVinciPlugins/Plugins/BarryStroke
# Copy or symlink an existing SDK to ../../OpenFX/SDK, or set OFX_SDK_DIR.
./build-install.sh --user
```

`--user` installs into `~/.OFX/Plugins`. **DaVinci Resolve on Linux only loads
third-party OFX plugins from there**, not from `/usr/OFX/Plugins`, so `--user`
is usually the one you want. Without it the script installs system-wide with
`sudo` (`/usr/OFX/Plugins` on Linux, `/Library/OFX/Plugins` on macOS), which
other hosts accept.

The script builds, writes the bundle with a versioned `Info.plist`, and copies it
into place. Restart Resolve afterwards.

### Or download a prebuilt binary

The release workflow builds Windows and Linux and attempts macOS, all from the
same commit and CMake project. **No source code differs between them** — only
the bundle's inner folder name (`Win64`, `Linux-x86-64`, `MacOS`) and the archive
format. A macOS download appears only when its runner is available.

| Download | So, it is |
|---|---|
| `..._Setup.exe` | the Windows installer (recommended on Windows) |
| `...-Windows.zip` | `.ofx` = a DLL, for a manual copy |
| `...-Linux-x86_64.tar.gz` | `.ofx` = an ELF shared object |
| `...-macOS-universal.tar.gz` | `.ofx` = a Mach-O dylib, arm64 + x86_64 |

Extract the tarball rather than a zip on Linux and macOS, so the plugin keeps its
executable permission:

```bash
tar -xzf BarryStroke-<version>-Linux-x86_64.tar.gz -C ~/.OFX/Plugins
```

**What is tested and what is not.** Windows is built and tested in CI, and has
been used in Resolve. Linux compiles and links cleanly — verified here, producing
a valid 64-bit ELF shared object that exports `OfxGetPlugin` and
`OfxGetNumberOfPlugins` — but has **not been loaded into Resolve on Linux**, so
treat the download as a beta. macOS is built in CI as a universal binary but has
never been run, because no Mac is available to check it on. Reports from either
platform are welcome.

## Install (Windows)

Current version: **2.1.3**

**The easy way** — no tools, no folders to find:

1. Download `BarryStroke_2.1.3_Setup.exe` from the [Releases](https://github.com/Barry1169/BarryStroke/releases) page.
2. Run it. Windows will say **Unknown publisher** — that is expected for an
   unsigned installer, and it means Windows cannot verify who built the file, not
   that it found a problem. Click **More info → Run anyway**, then accept the
   Administrator prompt (it writes to a protected folder).
   See [docs/CODE_SIGNING.md](docs/CODE_SIGNING.md) for why, how to verify the
   download with a checksum, and the plan to sign future releases.
3. Restart DaVinci Resolve. **BarryStroke** appears under **Effects → Open FX → BarryOFXPlugin**.
4. Check the version in the Inspector reads **2.1**, so you know it is not an older install.

Uninstall it from **Settings → Apps** like any other program.

*(No C++, Python, or Visual Studio required — the C++ runtime is statically linked.)*

**The manual way** — if you would rather place the file yourself, download
`BarryStroke-2.1.3-Windows.zip` instead, unzip it, and copy the
`BarryStroke.ofx.bundle` folder into:

```
C:\Program Files\Common Files\OFX\Plugins
```

Delete any older `BarryStroke.ofx.bundle` first, or the two will coexist and you
will not know which one Resolve loaded.

### If the installer says the plugin is missing

It should not - a released `.exe` contains the plugin, and Setup checks it landed
before it finishes. If it does report a missing file, the install is rolled back
rather than left half-done, so nothing is broken; run the installer again as
Administrator and check antivirus software has not quarantined the file.

Building the installer yourself requires the bundle to exist first:
`build-install.bat` stages it, then
`iscc /DVersion=2.1.3 installer\BarryStroke.iss`. ISCC refuses to compile if the
bundle is not there, which is where that mistake should be caught.

### How the installer is built

`installer/BarryStroke.iss` is an [Inno Setup](https://jrsoftware.org/isinfo.php) 6
script. The release workflow compiles it on a Windows runner; run
`iscc /DVersion=2.1.3 installer\BarryStroke.iss` yourself after
`build-install.bat` to produce one locally. Inno Setup writes a real Windows
executable and cannot cross-compile, so this step is Windows-only — Linux and
macOS users get the tarball instead.

## Parameters

All sizes marked **%** are a percentage of the frame height, so a setting looks
the same at HD, UHD and 4K. Percentages do not scale with the project aspect
ratio or with non-square pixels.

Where two ranges are listed, the first is the value the parameter accepts and
the second is the span the Inspector's slider covers. Typing a value beyond the
slider range still works.

### Stroke

| Parameter | Default | Range | What it does |
|---|---|---|---|
| Stroke width (%) | 1.0 | 0–100 (slider 0–5) | Thickness of the stroke band. 0 = no stroke. |
| Stroke position | Center | Inside / Center / Outside | Whether the band sits on the edge, inside it, or outside it. |
| Stroke opacity (%) | 100 | 0–100 | Overall transparency of the stroke. |
| Feather (%) | 0 | 0–100 (slider 0–20) | Softness of the stroke's edge. The effective minimum is one pixel. |
| Roundness (%) | 0 | 0–100 (slider 0–55) | 0 keeps sharp corners; higher values round them off with a circular arc. See the note below. |
| Round the image too | Off | On / Off (shown above Roundness 0) | Cuts the picture itself to the rounded outline instead of only rounding the stroke. See the note below. |
| Blend mode | Normal | Normal / Add / Screen / Multiply / Overlay | How the stroke combines with the picture underneath. |

### Style

| Parameter | Default | Range | What it does |
|---|---|---|---|
| Stroke style | Solid | Solid / Dashed | Solid draws a continuous outline; Dashed breaks it up. |
| Dash count | 24 | 1–200 (slider 1–80) | Number of dashes around the subject. |
| Dash length (%) | 50 | 0–100 | Duty cycle. 0 = invisible, 100 = effectively solid. Low values with animation give write-on effects. |
| Dash angle (deg) | 0 | −360–360 (slider 0–360) | Rotates where the dash pattern starts. |
| Dash cap | Flat | Flat / Round | Rounds the two ends of every dash. |

The dash parameters are only shown when Stroke style is **Dashed**.

### Color

| Parameter | Default | Range | What it does |
|---|---|---|---|
| Color mode | Solid | Solid / Gradient | Solid uses one color; Gradient blends two across the frame. |
| Color 1 | White | RGB | The stroke color, or the start of the gradient. |
| Color 2 | (0, 0.6, 1) | RGB | The end of the gradient. |
| Gradient angle (deg) | 0 | −360–360 (slider 0–360) | Direction of the gradient sweep. |

Color 2 and Gradient angle are only shown when Color mode is **Gradient**.

### Glow

| Parameter | Default | Range | What it does |
|---|---|---|---|
| Glow | off | on/off | Adds a soft bloom around the outside of the stroke. |
| Glow size (%) | 2 | 0–50 (slider 0–10) | How far the bloom reaches. |
| Glow intensity (%) | 60 | 0–100 | How bright the bloom is. |

Glow size and Glow intensity are only shown when Glow is on.

### A note on Roundness

Roundness morphologically **opens** the alpha mask before measuring the stroke,
so the outline follows a rounded version of the shape. The value is a percentage
of the frame height: **100% means a rounding radius of a quarter of the height**.

Because it is an opening, anything thinner than **twice the radius** is removed
entirely. That is what makes the corners circular, and it is also why a very
high setting erodes thin features:

| Roundness | Radius at 1080p | Features thinner than this are removed |
|---|---|---|
| 25% | 17 px | 34 px (3% of the height) |
| 50% | 34 px | 68 px (6%) |
| 55% (slider max) | 37 px | 74 px (7%) |
| 100% | 68 px | 135 px (12.5%) |

The radius is additionally capped at 45% of the subject's smaller half-extent,
so **no setting can make the stroke disappear** — the worst case is a heavily
rounded outline. If you still lose a thin limb, lower Roundness.

The slider stops at 55%, where corners on any subject smaller than the frame are
already circular. Values above that are still accepted, so projects saved with a
higher number keep loading.

The rounded corner is quantised to the pixel grid, like every other edge in the
render. It follows a true circular arc to within about half a pixel at radius 6px
and above; below that the arc is only a pixel or two across, so it reads as a
slightly softened corner rather than a visible curve.

### Rounding the image itself

By default Roundness shapes the **stroke only** — the picture inside is passed
through untouched, because the stroke is drawn on top of the input. Turn on
**Round the image too** to cut the picture to that same rounded outline: the
subject's corners are then genuinely rounded away and everything outside them
becomes transparent, so the effect can sit over another layer.

Two things follow from that:

- The switch does nothing on its own: Roundness decides where the new edge
  goes, and the switch decides whether the picture is cut to it. Because of
  that, **the switch is only shown while Roundness is above 0** — a tick that
  can be flipped with no visible result would just look broken. Whatever you set
  it to is kept, so turning Roundness back up brings the switch back as you left
  it.
- The cut edge is antialiased over one pixel and never grows beyond the input,
  so a rounded picture cannot pick up a halo or bleed past its original bounds.

With **Round the image too** off, nothing about the picture changes, so projects
that don't use it render exactly as before.

## Behaviour worth knowing

- **Fully opaque input.** If the source has no transparency at all (a JPEG, a
  video clip, an already-composited image), there is no alpha edge to follow.
  BarryStroke detects this and strokes the **frame border** instead, which suits
  letterboxing and vignette effects. Roundness rounds that frame rectangle too,
  and **Round the image too** crops the picture to it — handy for a rounded
  frame over another layer. If you expected an outline around a *subject*,
  add an alpha channel or a matte first.
- **Input format.** The plugin composites in 32-bit float RGBA and expects the
  picture to be premultiplied. Non-float projects are passed through unchanged —
  if you see no stroke, check the timeline's processing depth.
- **Alpha threshold.** A pixel counts as "visible" when its alpha is above 0.5.
  Semi-transparent edges therefore snap to that threshold; raise the input's
  contrast or pre-matte if you need finer control.

## Releasing

The CMake version is declared in `project(BarryStroke VERSION x.y.z)` in
`Plugins/BarryStroke/CMakeLists.txt`; the bundle and compile definitions read
that value. The fallback macros in `src/Plugin.cpp` are only for direct builds
outside CMake and should be kept in sync for those manual builds.

```bash
# 1. bump the version in CMakeLists.txt, commit, merge to main
# 2. tag it
git tag -a v2.0.1 -m "BarryStroke 2.0.1"
git push origin v2.0.1
```

Pushing the tag builds the `.ofx` for **Windows, Linux and macOS** in parallel on
GitHub's runners, runs the tests on each, assembles a bundle per platform and
attaches all three to one release. Windows gets a zip, Linux and macOS get
tarballs so the executable bit survives. The
workflow **refuses to publish if the tag and `CMakeLists.txt` disagree**, because
the number baked into the `.ofx` is what the host shows the user.

Note: a tag created through the GitHub API rather than a normal `git push` won't
fire the `push` trigger — GitHub suppresses push events for refs made with
`GITHUB_TOKEN`. Use `gh workflow run release.yml --ref <tag> -f tag=<tag>`.

## Build from Source

Requires CMake **3.20 or newer**, a C++17 compiler, and one OpenFX SDK. The
plugin is built and tested against **OFX 1.5.1**.

From the `DaVinciPlugins` workspace root on Windows:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
  -DOFX_SDK_DIR="D:\path\to\openfx"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Or build only this plugin standalone:

```bat
cmake -S Plugins\BarryStroke -B build-barry-stroke -G "Visual Studio 17 2022" -A x64 ^
  -DOFX_SDK_DIR="D:\path\to\openfx"
cmake --build build-barry-stroke --config Release
ctest --test-dir build-barry-stroke -C Release --output-on-failure
```

The SDK can instead be placed in `DaVinciPlugins/OpenFX/SDK`, or supplied through
the `OFX_SDK_DIR` / `OPENFX_SDK_DIR` environment variables. The shared lookup
order is explicit CMake variable, environment variable, then `OpenFX/SDK`.

On Linux or macOS, use `./build-install.sh --user` from this plugin folder. The
script configures the standalone build, runs the tests, and installs the
CMake-staged bundle. Use `-DBARRY_BUILD_PLUGINS=OFF` for a tests-only build on a
machine without an SDK.

`build-install.bat` builds, tests, stages `build/bundle/BarryStroke.ofx.bundle`,
and copies it to `%CommonProgramFiles%\OFX\Plugins`. Set `OFX_PLUGIN_DIR` to
override the destination. Close Resolve completely before installing and restart
it afterward.

## Tests

The maths in `src/Stroke.h` and `src/AlphaDist.h` is plain C++ with no OpenFX
types, so these tests need no Resolve. The test target and CTest names are
prefixed to avoid collisions in the workspace:

```bat
cmake -S Plugins\BarryStroke -B build-barry-stroke -DBARRY_BUILD_PLUGINS=OFF
cmake --build build-barry-stroke --config Release
ctest --test-dir build-barry-stroke -C Release --output-on-failure
```

Two suites run: `BarryStrokeAlphaDistTest` and `BarryStrokeStrokeTest`. Pass
`-DBARRYSTROKE_BUILD_TESTS=OFF` to skip them.

**A note on `-C`.** Visual Studio and Xcode are multi-config generators: the
test executables go into a per-configuration folder such as `build\Release`,
so CTest has to be told which one with `-C <config>`. Makefiles and Ninja are
single-config and ignore `-C`, so the same command works there.

## Debugging

`src/Host.cpp` has a `logLine()` helper. It is compiled out by default. Enable it
by defining `OFX_DEBUG_LOG=1`; the log is then written as `BarryStroke.log` in
the user's temporary folder (`%TEMP%` on Windows, `$TMPDIR` on Linux/macOS),
rather than to a hard-coded project path.

```bat
cmake -S Plugins\BarryStroke -B build-barry-stroke ^
  -DOFX_SDK_DIR="D:\path\to\openfx" -DCMAKE_CXX_FLAGS="/DOFX_DEBUG_LOG=1"
```

## License

[MIT](LICENSE)
