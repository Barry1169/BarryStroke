# Shared OFX Foundation — Analysis & Proposal

Status: **Phase 1 complete.** The shared header layer exists at
`Shared/include/barry/` (8 headers, header-only). No plugin source, CMake file,
bundle, parameter name or identity was touched — `git status` shows only new
files. Phases 2-6 below are still proposals.

This document is the "show me what is common / what is different / what should
move" step requested before any restructure, plus the running implementation
log.

---

## 0. The three plugins at a glance

| | BarryShape | BarryStroke | ObjectRemoverPlugin |
|---|---|---|---|
| Folder | `Plugins/BarryShape` | `Plugins/BarryStroke` | `Plugins/ObjectRemoverPlugin` |
| OFX unique ID | `com.BarryOFXPlugin.BarryShape` | `com.BarryOFXPlugin.BarryStroke` | `com.hirdesh1729.aibgremover` |
| Binary / bundle | `BarryShape.ofx` | `BarryStroke.ofx` | `AiBgRemover.ofx` |
| Version | 1.0.0 | 2.1.4 | 1.0.0 |
| Label / grouping | BarryShape / `BarryOFXPlugin` | BarryStroke / `BarryOFXPlugin` | AI Background Remover / `AI Matting` |
| Contexts | Filter | Filter | Filter **+ General** |
| Output components | RGBA | RGBA | RGBA |
| Source components | RGBA | RGBA | RGBA **+ RGB** |
| Pixel depths | Byte, Short, Float | Byte, Short, Float | Byte, Short, **Half**, Float |
| Overlay (viewer UI) | yes — `Overlay.cpp` (Draw suite) | no | yes — `BrushOverlay.cpp` (Interact suite) |
| Tests | 11 in `tests/` + 1 in `src/` | 2 | 16 |
| Extra dependencies | none | none | ONNX Runtime (vendored headers), stb |
| Source layout | flat `src/` | flat `src/` | layered `core/ plugin/ util/ matte/ inference/ guidance/ composite/` |

Two of the three (BarryShape, BarryStroke) are the **same program written twice**.
ObjectRemoverPlugin is a **different, more layered design**. That single fact drives
the whole proposal: share the *plumbing*, do not force the three into one class
hierarchy.

---

## 1. What all three have in common

### 1.1 OFX initialization and registration

Every plugin, without exception:

- Exports exactly two C symbols: **`OfxGetNumberOfPlugins`** and **`OfxGetPlugin`**.
  - BarryShape/BarryStroke use the SDK's `OfxExport` macro.
  - ObjectRemover uses its own `AIBGR_OFX_ENTRY` macro so that `OfxEntry.cpp` is the
    *only* translation unit that defines the exports (deliberate: avoids duplicate
    symbols, and avoids calling OFX functions inside `OfxSetHost`).
- Implements **`pluginMain`** and dispatches the mandatory actions.
- Receives the host via `OfxSetHost` (Barry*) or by storing `const OfxHost*`
  (ObjectRemover's `HostBridge::storeHost`), then fetches suites with
  `host->fetchSuite(host->host, name, version)`.
- Fetches the same **three required suites**: `kOfxImageEffectSuite` v1,
  `kOfxPropertySuite` v1, `kOfxParameterSuite` v1.
- Optional suites differ: Barry* fetch `kOfxDrawSuite` v1; ObjectRemover fetches
  `kOfxInteractSuite` v1, `kOfxMessageSuite` v2 (fallback v1), `kOfxMultiThreadSuite` v1,
  `kOfxMemorySuite` v1.

### 1.2 Entry points and lifecycle

Common action set (all three): `kOfxActionLoad`, `kOfxActionUnload`,
`kOfxActionDescribe`, `kOfxImageEffectActionDescribeInContext`,
`kOfxActionCreateInstance`, `kOfxActionDestroyInstance`, `kOfxImageEffectActionRender`.

Extra actions:

- BarryStroke: `kOfxImageEffectActionGetRegionOfDefinition`,
  `kOfxImageEffectActionGetRegionsOfInterest` (its Outside stroke expands the canvas).
- ObjectRemover: `kOfxActionInstanceChanged`, `kOfxActionPurgeCaches`,
  `kOfxActionSyncPrivateData`, `kOfxImageEffectActionGetClipPreferences`,
  `kOfxImageEffectActionIsIdentity`,
  `kOfxImageEffectActionBeginSequenceRender` / `EndSequenceRender`.
- BarryShape: `kOfxActionInstanceChanged` (applies presets / buttons).

### 1.3 Common interfaces, classes and functions

Same *idea*, different *form*:

| Concept | BarryShape / BarryStroke | ObjectRemoverPlugin |
|---|---|---|
| Global host access | `gHost`, `gPropHost`, `gParamHost`, `gEffectHost`, `gDrawHost` globals in `Host.h/.cpp` | `HostBridge` singleton (`instance()`) |
| Property calls | direct `gPropHost->propSet…` | `Props` wrapper (never fails, logs) |
| Parameter definition | anonymous-namespace `defineBool/Double/Choice/RGB/Int/Group/Button` | `Definer` class + `ParamDefs` table + `pname::` constants |
| Parameter values | `FrameParams` + `getDouble/getInt/getRGB` | `ParamReader` typed reads |
| Logging | `logLine(const char*)` | `Log` class, levels, action trace, `AIBGR_LOG*` |
| Status names | — | `ofxStatusName()` |
| Clip resolution | `clipGetHandle` in `Render.cpp` / `Plugin.cpp` | `PluginInstance::resolveClips()` |
| Frame geometry | `ShapeData::frameExtent` / `Regions.h` | `OfxImageAdapter::readFrameContext` + `FrameContext` |
| Depth → bytes/pixel | `Render.cpp`: 16 / 8 / 4 | `OfxImageAdapter` `parseBitDepth` + `PixelConvert` |
| Describe / DescribeInContext | `Plugin.cpp` / `Inspector.cpp` | `BgRemoverPlugin.cpp` |

### 1.4 Parameter definitions and handling

Identical vocabulary in all three:

- `paramDefine` then `propSet…` for `kOfxPropLabel`, `kOfxParamPropParent`,
  `kOfxParamPropSecret`, `kOfxParamPropGroupOpen`, `kOfxParamPropDefault`,
  `kOfxParamPropMin/Max/DisplayMin/DisplayMax`, `kOfxParamPropChoiceOption`.
- Parameter types used: `Boolean`, `Choice`, `Double`, `Group`, `Integer`,
  `PushButton`, `RGB`. ObjectRemover additionally uses `Page`, `StrChoice`, `String`.
- Reads use `paramGetValueAtTime` in render/overlay/visibility and
  `paramGetValue` inside `InstanceChanged` (the keyframe rule — documented in
  ObjectRemover's `ParamValues.h` and BarryShape's `ParamValues.h`).
- Conditional UI: `kOfxParamPropSecret` for show/hide, `kOfxParamPropGroupOpen`
  for open/close folders. BarryShape/BarryStroke both use a **rule table**
  (`kRules[]`) plus a change signature (`gVisSig`) so the Inspector is only
  touched when something actually changed.
- Parameter script names are treated as permanent ABI in all three
  (`pname::` constants / "never rename" comments).

### 1.5 Rendering and image-processing setup

All three `Render` actions do the same sequence:

1. Read `kOfxPropTime`, `kOfxImageEffectPropRenderWindow`,
   `kOfxImageEffectPropRenderScale` from `inArgs`.
2. `clipGetHandle` for `kOfxImageEffectSimpleSourceClipName` and
   `kOfxImageEffectOutputClipName`.
3. `getParamSet`, read parameters once per frame.
4. `clipGetImage` for source and destination.
5. Read `kOfxImagePropData`, `kOfxImagePropBounds`, `kOfxImagePropRowBytes`,
   pixel depth; compute bytes-per-pixel.
6. Clamp the write region to the destination bounds, run the pixel loop, write out.

Shared declarations: `kOfxImageEffectPropSupportsMultipleClipDepths = 0`,
`kOfxImageEffectPluginPropSingleInstance = 0`,
`kOfxImageEffectPluginRenderThreadSafety = kOfxImageEffectRenderInstanceSafe`,
`kOfxImageEffectPluginPropHostFrameThreading = 0`.

Differences: BarryShape composites a vector shape; BarryStroke builds a distance
field from the source alpha; ObjectRemover converts to a host-agnostic float image,
runs an AI/matte pipeline, and composites back (with explicit premultiplication
control).

### 1.6 Build configuration, CMake and dependencies

Already largely unified in this workspace:

- C++17, CMake ≥ 3.20, **64-bit only**, `MODULE` library with `PREFIX ""` and
  `SUFFIX ".ofx"`.
- One shared SDK lookup: `Shared/cmake/BarryOpenFXSDK.cmake`
  (`barry_find_openfx_sdk`).
- One shared target/bundle helper: `Shared/cmake/BarryPlugin.cmake`
  (`barry_add_plugin`) → stages `build/bundle/<Name>.ofx.bundle/Contents/<arch>/<Name>.ofx`
  + `Contents/Info.plist`, static MSVC runtime, install rules.
- `resources/Info.plist.in` is **byte-identical in all three plugins**.
- `build-install.bat` per plugin + a workspace `build-install.bat`; BarryStroke
  also has `build-install.sh` (Linux/macOS).
- Tests via `add_test`, all target names prefixed with the plugin name.
- ObjectRemover adds: a static `ObjectRemoverPluginCore` library, an
  `OFX_SANITIZERS` option, `OFX_TRACE_ACTIONS`, and vendored
  `third_party/onnxruntime` + `third_party/stb` headers.

### 1.7 Other files every OFX plugin needs

`resources/Info.plist.in`, the `.ofx.bundle` folder with the platform subfolder,
a build script, a README, and (in this workspace) the SDK placeholder +
`.gitignore` rules. Nothing else is strictly required by the host.

---

## 2. Mandatory OFX requirements vs optional choices

### 2.1 To build successfully

**Mandatory**

- 64-bit C++17 (Resolve is 64-bit only).
- A `MODULE` library whose output is `<Name>.ofx` (no `lib` prefix).
- Exactly one definition of `OfxGetNumberOfPlugins` and `OfxGetPlugin`
  (C linkage, correct calling convention).
- Link against the OFX SDK headers only (the SDK is header-only for plugins; no
  OFX lib to link).
- On Windows: `/SUBSYSTEM` defaults are fine, but the C++ runtime must match
  what Resolve expects (this workspace pins the static CRT).

**Optional**

- Static vs dynamic CRT (`OFX_STATIC_CRT`), `/W4`, `/permissive-`, sanitizers,
  `-Wl,--no-undefined`, `CMAKE_EXPORT_COMPILE_COMMANDS`, version macros.

### 2.2 To load correctly in DaVinci Resolve

**Mandatory**

- `pluginMain` returns `kOfxStatOK` for `Load`, `Unload`, `Describe`,
  `DescribeInContext`, `CreateInstance`, `DestroyInstance`, `Render`.
- **`CreateInstance` / `DestroyInstance` must return `kOfxStatOK`, not
  `kOfxStatReplyDefault`** — Resolve Free otherwise reports "No parameter is
  supported" and the plugin appears broken (recorded in ObjectRemover's code).
- Fetch the required suites during `Load` (never inside `OfxSetHost`; the host
  pointer may only be stored there).
- Do not call OFX functions from `OfxSetHost`.
- Respect the bundle layout: `Contents/<Win64|MacOS|Linux-x86-64>/<Name>.ofx` and
  `Contents/Info.plist` with a valid `CFBundleIdentifier` / `CFBundleVersion`.

**Optional**

- `kOfxActionPurgeCaches`, `SyncPrivateData`, `IsIdentity`, `GetClipPreferences`,
  `BeginSequenceRender`/`EndSequenceRender`, `InstanceChanged` handling,
  message/memory/multithread suites.

### 2.3 To register and appear in the Effects panel

**Mandatory** (in `kOfxActionDescribe`)

- `kOfxPropLabel` (the name shown), `kOfxImageEffectPluginPropGrouping`
  (the Effects-panel folder), `kOfxPropPluginDescription`.
- `kOfxImageEffectPluginPropSingleInstance`, `…RenderThreadSafety`,
  `…HostFrameThreading`.
- `kOfxImageEffectPropSupportedContexts` (at least one of Filter/General/Generator/
  Transition/Reader/Writer).
- `kOfxImageEffectPropSupportedPixelDepths` (non-empty).
- `kOfxImageEffectPropSupportsMultipleClipDepths` (0 is fine).

**Mandatory** (in `DescribeInContext`)

- `clipDefine` the output clip and the source clip, with
  `kOfxImageEffectPropSupportedComponents`.
- `getParamSet` and define at least one parameter (a plugin with none is legal but
  useless).

**Optional**

- `kOfxImageEffectPluginPropOverlayInteractV1` (viewer overlay),
  `kOfxImageEffectFrameVarying`, `kOfxImageEffectInstancePropSequentialRender`,
  `kOfxImageEffectPluginPropFieldRenderTwiceAlways`,
  `kOfxImageEffectPropSupportedComponents` on the effect itself.

### 2.4 To expose parameters in the Inspector

**Mandatory**

- `paramDefine(type, name, &props)` with a **unique, permanent script name** — the
  host stores that string in the project file, so renaming it silently discards
  the user's settings in old projects.
- Set `kOfxPropLabel`. Define a group **before** its children and set
  `kOfxParamPropParent` on the children. Call order *is* Inspector order.
- Set a default value.
- Mark persisted/hidden state appropriately (`kOfxParamPropPersistant` for values
  the host should save; `kOfxParamPropSecret` for hidden controls).

**Optional**

- Min/max/display-min/display-max, hints, `kOfxParamPropGroupOpen`,
  `kOfxParamPropChoiceOption`, `StrChoice` (string-valued choices, safer when the
  option list can change), `Page` parameters, custom `kOfxParamPropDoubleType`.

### 2.5 To process and render images correctly

**Mandatory**

- In `Render`: honour `kOfxImageEffectPropRenderWindow`, `…RenderScale`, the image
  `Bounds`, `RowBytes` and pixel depth; write only inside the destination bounds.
- Use `paramGetValueAtTime` during render so keyframes are honoured; use
  `paramGetValue` only inside `InstanceChanged`.
- Handle a failed/missing source image (write transparent black) instead of
  crashing.
- Declare `SupportsMultipleClipDepths = 0` unless you truly convert depths.
- Be thread-safe at the declared level (`RenderInstanceSafe` = no shared mutable
  state between instances).

**Optional**

- `GetRegionOfDefinition` / `GetRegionsOfInterest` (needed only when the output
  canvas differs from the input — BarryStroke's Outside stroke),
  `GetClipPreferences`, `IsIdentity`, temporal/sequential render, tiles,
  multiresolution, GPU suites, premultiplication control, custom components.

---

## 3. What can be extracted into a shared foundation

Guiding rule: **share utilities, not architecture.** No base `Plugin` class with
virtuals, no framework, no dynamic loading. The shared layer is a small set of
header-mostly helpers plus the CMake that already exists.

### 3.1 Recommended shared modules (`Shared/include/barry/`)

| Module | Contents | Taken from |
|---|---|---|
| `Host.h` | suite pointers + `ensureSuites()` + `setHost()` | Barry* `Host.h` (merge with `HostBridge::acquireSuites`) |
| `Props.h/.cpp` | failure-tolerant property wrapper (get/set with fallbacks) | ObjectRemover `Props` (the most robust of the three) |
| `ParamDefs.h` | `defineBool/Double/Choice/RGB/Int/Group/Button/Page` one-liners | Barry* anonymous helpers + ObjectRemover `Definer` |
| `ParamValues.h/.cpp` | typed read/write bound to one param set + time, keyframe rule | ObjectRemover `ParamReader` + Barry* `FrameParams` getters |
| `FrameGeometry.h` | `getRenderScale`, `getFrameExtent`, `getSourceRod`, `finiteRod`, `unionRod` | BarryStroke `Regions.h` + BarryShape `ShapeData::frameExtent` |
| `PixelFormat.h` | `BitDepth`/`ComponentSet` enums, bytes-per-pixel, pixel read/write | ObjectRemover `Types.h`/`OfxImageAdapter` + Barry* `bpp` logic |
| `Logger.h/.cpp` | file logger with levels + action trace | ObjectRemover `Log` (adapt `logLine` to it) |
| `Status.h/.cpp` | `ofxStatusName()` | ObjectRemover `HostBridge.cpp` |
| `PluginEntry.h` | `pluginMain` dispatch skeleton + `OfxGetPlugin` boilerplate (optional) | all three `Plugin.cpp` / `OfxEntry.cpp` |

Deliberately **not** shared: `Inspector.cpp` rule tables, `Render.cpp`, feature
maths (`Fill`, `Gradient`, `AlphaDist`, `Stroke`, `Morph`, `Rounding`,
`ShapeTemplates`, `Overlay`, `ShapeData`, `BrushOverlay`), `FrameParams` structs,
and everything under ObjectRemover's `core/`.

### 3.2 What each plugin keeps

- **BarryShape**: `Overlay.*`, `ShapeData.*`, `ShapeTemplates.h`, `Morph.h`,
  `Rounding.h`, `Gradient.h`, `Fill.h`, `MaskRow.h`, `PixelRows.h`, `Geometry.h`,
  `ShapeTrack.h`, its `Inspector` rule table, `FrameParams`, `Render`.
- **BarryStroke**: `Regions.h`, `Stroke.h`, `AlphaDist.h`, its `Inspector` rule
  table, `FrameParams`, `Render`.
- **ObjectRemoverPlugin**: its whole layered layout, `core/`, `plugin/`, `util/`,
  `matte/`, `inference/`, `guidance/`, `composite/`, `third_party/`. It should keep
  its host-agnostic `core/` boundary (no OFX headers there) — shared pixel code must
  stay host-agnostic to preserve that.

### 3.3 What each plugin gains

- BarryShape/BarryStroke: one `Host`/`Props`/`ParamDefs`/`ParamValues` instead of
  two hand-written copies; shared frame-geometry helpers replace the duplicated
  extent/RoD code.
- ObjectRemoverPlugin: optionally adopts the shared `Props`/logger/status helpers
  behind its existing interfaces. **Recommended: leave it structurally as-is.**

---

## 4. Proposed folder structure

```
DaVinciPlugins/
├── CMakeLists.txt                 workspace root; BARRY_ENABLED_PLUGINS
├── README.md
├── build-install.bat              builds + installs every enabled plugin
├── Shared/
│   ├── cmake/
│   │   ├── BarryPlugin.cmake       barry_add_plugin() — target + bundle staging
│   │   └── BarryOpenFXSDK.cmake    barry_find_openfx_sdk()
│   ├── include/barry/             NEW shared headers (see 3.1)
│   ├── src/                        NEW shared .cpp (Logger, Status, Props, ParamValues)
│   └── README.md
├── Templates/
│   └── NewPlugin/                  copy-me starter, wired to Shared/
│       ├── CMakeLists.txt
│       ├── README.md
│       ├── build-install.bat
│       ├── resources/Info.plist.in
│       ├── src/  Plugin.cpp Host.cpp/.h Inspector.cpp/.h
│       │         FrameParams.cpp/.h Render.cpp/.h
│       └── tests/SmokeTest.cpp
├── Plugins/
│   ├── BarryShape/                 unchanged layout
│   ├── BarryStroke/                unchanged layout
│   └── ObjectRemoverPlugin/        unchanged layout
├── OpenFX/SDK/                     one git-ignored SDK checkout
├── Distribution/                   release staging
├── build/                          generated (git-ignored)
└── docs/
    └── SharedOFXFoundation-Proposal.md
```

Notes on the "Build" and "SDK" asks:

- **Build**: the workspace already uses a single generated `build/` tree (and
  per-plugin `build/` for standalone builds), git-ignored. Renaming it to `Build/`
  would churn every script and CI line for no gain — recommend keeping `build/`.
- **SDK**: already exactly where it should be — `OpenFX/SDK/`, git-ignored, found
  by `barry_find_openfx_sdk()`.

---

## 5. Files to move / share / keep

| Action | Files | Destination |
|---|---|---|
| **Move** | BarryShape `Host.h/.cpp`, BarryStroke `Host.h/.cpp` | merge → `Shared/include/barry/Host.h` |
| **Move** | Barry* `Inspector.cpp` anonymous define helpers | → `Shared/include/barry/ParamDefs.h` |
| **Move** | Barry* `FrameParams.cpp` getDouble/getInt/getRGB | → `Shared/include/barry/ParamValues.h` |
| **Move** | BarryStroke `Regions.h` geometry part | → `Shared/include/barry/FrameGeometry.h` |
| **Move** | ObjectRemover `Props`, `Log`, `ofxStatusName` | → `Shared/include/barry/{Props,Logger,Status}` |
| **Move** | Barry* `bpp` depth logic | → `Shared/include/barry/PixelFormat.h` |
| **Keep** | BarryShape feature headers/sources | `Plugins/BarryShape/src/` |
| **Keep** | BarryStroke `Regions.h` stroke metrics, `Stroke.h`, `AlphaDist.h` | `Plugins/BarryStroke/src/` |
| **Keep** | ObjectRemover entire layout | `Plugins/ObjectRemoverPlugin/` |
| **Keep** | all `Inspector.cpp` rule tables, all `Render.cpp`, all `FrameParams.h` structs | plugin `src/` |
| **Keep** | `resources/Info.plist.in` | plugin `resources/` (byte-identical today) |
| **Add** | `Templates/NewPlugin/` | new |
| **Add** | `Shared/include/barry/`, `Shared/src/` | new |

`resources/Info.plist.in` could be lifted into `Shared/` as a single template with
`barry_add_plugin()` filling the substitutions — a small, safe deduplication. Not
required.

---

## 6. Compatibility issues to watch

1. **Saved-project ABI.** Parameter script names, the OFX unique ID, the bundle
   identifier and the version must never change. Shared helpers must take names as
   arguments; they must not hardcode any plugin's parameters.
2. **Header name collisions.** `Shared/include` is on every target's include path
   via the `BarryShared` INTERFACE target. A shared header named `Host.h` or
   `Render.h` would shadow each plugin's own header. Shared headers must live in a
   `barry/` subfolder or use distinct names (`BarryHost.h`).
3. **Two host-access styles.** Barry* use globals; ObjectRemover uses a singleton.
   The shared `Host` must pick one; migrating ObjectRemover onto it is optional and
   should not be done for its own sake.
4. **ObjectRemover's `core/` must stay OFX-free.** Shared pixel code must remain
   host-agnostic (enums, no `ofx*.h` includes) or that boundary breaks and the
   headless tests stop working.
5. **MSVC runtime.** Shared code compiled into a plugin must respect
   `CMAKE_MSVC_RUNTIME_LIBRARY`; the workspace already enforces this.
6. **SDK version.** CI pins `OFX_Release_1.5.1`. Shared code must not use newer APIs
   unless guarded by `#if defined(...)`.
7. **Standalone + workspace builds.** Every plugin `CMakeLists.txt` must keep
   working both ways (`project()` guard, `include_guard` on the SDK helper). Shared
   includes must not break a standalone configure.
8. **Target/test name collisions.** All targets and tests stay prefixed with the
   plugin name; shared code adds no global targets.
9. **Tests without the SDK.** Pure-math headers are testable standalone; shared
   code that touches OFX types is not. Keep shared helpers thin so the testable
   logic stays in headers with no OFX dependency.
10. **ObjectRemover's exports.** It intentionally keeps `OfxEntry.cpp` as the only
    exporting TU. Do not "simplify" that into `OfxExport` in a shared header, or the
    export table changes.

---

## 7. Implementation plan (phased, non-destructive)

Each phase ends with a green build + tests, so any step can be reverted alone.

**Phase 0 — Baseline (no changes).** Run the existing workspace tests and record the
result. Confirm the branch state. *Nothing is modified.*

**Phase 1 — Shared scaffolding only. ✅ DONE.**

Created `Shared/include/barry/` with eight header-only modules: `Status.h`,
`Logger.h`, `PixelFormat.h`, `HostSuites.h`, `Props.h`, `ParamDefs.h`,
`ParamValues.h`, `FrameGeometry.h`. `Shared/src/` was deliberately left empty —
header-only means no plugin links an extra library and `BarryShared` stays an
INTERFACE target, which matters because that target is also on
ObjectRemoverPlugin's link line. `PluginEntry.h` was deferred (see
`Shared/include/barry/README.md`).

No CMake file changed: `BarryShared` already puts `Shared/include` on every
plugin's include path, so `#include "barry/Props.h"` works today.

Verified against the real `OFX_Release_1.5.1` headers with
`-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion` (clean), and
by running a fake-host functional check under AddressSanitizer and UBSan. That
check caught two real compile bugs and one real crash hazard — see the README.

Not yet done: no in-repo test for the shared layer. The headers are currently
verified only by the throwaway check; the recommendation is to add a real
`Shared/tests/` target alongside Phase 2, when the headers get a first consumer.

**Phase 2 — Adopt in BarryStroke** (smallest: 2 tests). Point its `Host`,
`Inspector` define helpers, `FrameParams` getters and `Regions` geometry at the
shared modules. Keep `Stroke.h`, `AlphaDist.h`, `Regions.h` stroke metrics,
`Inspector` rules, `Render.cpp` untouched. Verify tests + bundle.

**Phase 3 — Adopt in BarryShape** (11 tests). Same migration, keeping
`Overlay`, `ShapeData`, `ShapeTemplates`, `Morph`, `Rounding`, `Gradient`, `Fill`
and its `Inspector` rules.

*Status: DONE.* `Host` → `barry::HostSuites` + `barry::Logger` (debug log still
off by default); `onLoad` → `loadSuites()`; `Inspector` define helpers →
`barry::ParamDefs` (colours keep BarryShape's 0..1 range via a local helper,
because the shared `rgb()` sets defaults only); `FrameParams` → `barry::ParamValues`.
Kept on purpose: `Overlay`, `ShapeData`, `Render`, the shape maths, the visibility
table, and BarryShape's own `frameExtent` (it also falls back to the Output clip,
so it is not identical to `barry::getFrameExtent` and swapping it would change
behaviour). Verified: a fake-host dump of all 70 parameters with every property
is byte-identical before and after; `readFrameParams` output is identical against
default and altered values; standalone build 12/12, workspace 17/17, SDK-free 15/15.

**Phase 4 — ObjectRemoverPlugin: share only, restructure never.** Optionally let it
use the shared `Props`/logger/status behind its own interfaces. Its folder layout,
`core/` boundary, `ParamDefs`/`ParamValues` and `OfxEntry.cpp` stay exactly as they
are. If any step looks risky, stop at "it already builds against the shared CMake".

*Status: DONE, no code changes.* Investigation found no safe, worthwhile swap:
ObjectRemoverPlugin's `Props`, `Log` (`util/Log.*`) and `ParamDefs`/`ParamValues`
are the originals the shared `barry/` headers were taken from. Replacing its
`aibgr::Log` would touch about 108 logging call sites and its action trace. Its
`aibgr::Status`/`Result` is an internal result type, not the OFX status names that
`barry/Status.h` maps, so there is no one-to-one replacement. The plugin already
builds against the shared CMake (`BarryPlugin.cmake`, `BarryOpenFXSDK.cmake`).
Verified: no files changed under `Plugins/ObjectRemoverPlugin/`; full workspace
build passes; `ObjectRemoverPluginCoreTest` and `ObjectRemoverPluginOfxTest` pass.

**Phase 5 — Template.** Create `Templates/NewPlugin` from the BarryStroke pattern,
wired to `Shared/`, with a smoke test. Add a `new-plugin.bat`/`new-plugin.sh` that
copies the template into `Plugins/<Name>` and rewrites the identity strings.

*Status: DONE.* `Templates/NewPlugin/` is a working pass-through effect with one
Opacity control, built on `Shared/` (`barry_add_plugin`, `barry/` headers) with the
same host rules as BarryStroke. `Templates/new-plugin.py <Name>` creates
`Plugins/<Name>` and renames every token. Deviation from the plan: one Python
script instead of `.bat` + `.sh`, because it runs on Windows as well and two
scripts would drift apart. Verified in a scratch copy: the template builds with
zero warnings and its smoke test passes (26 checks, which include Byte, Short and
Float renders and a partly covered source; a deliberately broken scale line is
caught). The script rejects bad names and existing plugins. A generated plugin
builds in the full workspace beside the other three, with 18/18 tests passing.
The template is not in `BARRY_ENABLED_PLUGINS`, so the normal build does not
compile it.

**Phase 6 — Docs + CI.** Update `README.md`, `docs/ADDING-A-PLUGIN.md`, and the
workflows (they already build all three plugins and check the `.ofx` outputs).

*Status: DONE.* `README.md` (root and `DaVinciPlugins/`) now describe the current
layout, the template and the CI jobs. `docs/ADDING-A-PLUGIN.md` is the step-by-step
guide. `build-and-test.yml` gains a `template-check` job (Ubuntu and Windows) that
builds `Templates/NewPlugin` as shipped, runs the generator on a copy of the
workspace, and builds and tests the plugin it makes. `release.yml` is unchanged.
Verified locally: the release workflow's BarryStroke commands (Linux) build and pass
2/2; the template check's steps pass in a scratch copy (template smoke test passes,
generated plugin has no `NewPlugin` left and passes its test, zero new warnings).
Found and fixed by that run: the generated plugin's README linked back to the
template folder by its old name, so it now links to `Templates/README.md`.
Not verified here: the Windows CI jobs, since GitHub Actions cannot run in this
sandbox.

**Explicitly out of scope** (avoid overengineering): a common `PluginBase` class, a
parameter-declaration DSL, automatic Inspector generation, a plugin registry, or
rewriting ObjectRemover into the Barry pattern.

---

## 8. Bottom line

- The three plugins share **all** of the OFX plumbing: exports, `pluginMain`,
  suite fetching, Describe/DescribeInContext, parameter define/read, the Render
  action sequence, the depth/bounds/rowbytes handling, the bundle layout and the
  CMake helpers.
- BarryShape and BarryStroke are the same skeleton twice — that is where extraction
  pays off immediately and safely.
- ObjectRemoverPlugin is a genuinely different, well-layered design. It should keep
  its structure and only borrow shared utilities. Forcing it into the Barry pattern
  would be the overengineering the brief warns against.
- The shared layer should be **utilities, not a framework**: a handful of headers in
  `Shared/include/barry/`, the CMake that already exists, and a `Templates/`
  starter. No base classes, no DSLs, no rewrites.
