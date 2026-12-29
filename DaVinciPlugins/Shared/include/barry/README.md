# barry/ — the shared OFX foundation

Headers only. Copy nothing into a plugin; include these.

```cpp
#include "barry/HostSuites.h"   // fetch the host's suites once, on Load
#include "barry/Props.h"        // a property set that cannot fail
#include "barry/ParamDefs.h"    // one line per Inspector control
#include "barry/ParamValues.h"  // typed parameter read/write at a time
#include "barry/FrameGeometry.h"// render scale, frame extent, source RoD
#include "barry/PixelFormat.h"  // depth/component vocabulary (no OFX types)
#include "barry/Logger.h"       // thread-safe log file
#include "barry/Status.h"       // "ErrBadHandle" instead of "9"
```

Reach them through the existing `BarryShared` INTERFACE target, which is
already on every plugin's include path — no CMake change is needed to use them.

## The modules

| Header | Replaces, in each plugin |
|---|---|
| `HostSuites.h` | `Host.h/.cpp` globals, and `HostBridge::acquireSuites()` |
| `Props.h` | hand-checked `propGet*` calls that assume the property exists |
| `ParamDefs.h` | the anonymous `defineBool/defineDouble/...` block, and `Definer` |
| `ParamValues.h` | `FrameParams.cpp`'s `getDouble/getInt/getRGB`, and `ParamReader` |
| `FrameGeometry.h` | `Regions.h`'s geometry half, and `ShapeData::frameExtent` |
| `PixelFormat.h` | the `bpp = 16 / 8 / 4` ladder in `Render.cpp` |
| `Logger.h` | `logLine()` with no levels, and `Log` |
| `Status.h` | `ofxStatusName()` |

## Rules — read before adding to this folder

1. **Header-only.** Everything is `inline` or in an `enum`/`class` defined in the
   header. No `.cpp`, so no plugin has to link an extra library and
   `BarryShared` stays an INTERFACE target. If a future module genuinely needs a
   `.cpp`, that is a deliberate decision to change `BarryShared` — discuss it
   first, because it changes every plugin's link line, including
   ObjectRemoverPlugin's.

2. **No plugin-specific strings.** No parameter name, label, plugin ID, file
   path, log file name or version may appear here. Everything is a function
   argument. This is what keeps the shared code from silently becoming
   "BarryStroke's code that the others link".

3. **Namespaced `barry`, in a `barry/` folder.** `Shared/include` is on every
   plugin's include path. A header called `Host.h` or `Render.h` here would
   shadow the plugin's own header of the same name. The folder and the namespace
   both exist to make that impossible.

4. **Host-agnostic code stays host-agnostic.** `PixelFormat.h` includes no OFX
   header on purpose. ObjectRemoverPlugin's `core/` must stay OFX-free so its
   pipeline can be unit-tested without a host; shared code that wants to live
   there must respect the same boundary.

5. **Never fatal.** Every helper tolerates a null suite, a null handle, a
   missing optional property and a missing parameter. A host that omits
   something routine must not produce an error dialog.

6. **No ABI.** Nothing here stores or renames a parameter script name, a plugin
   identifier or a version. Those belong to the plugin.

7. **Warning-clean under `-Wall -Wextra -Wpedantic -Wshadow`.** MSVC builds use
   `/W4 /permissive- /Zc:__cplusplus`. Do not add a suppression here; fix it.

## Deferred on purpose

`PluginEntry.h` (a `pluginMain` dispatch skeleton) is **not** in the proposal's
module list yet. The three plugins dispatch differently enough — BarryShape and
BarryStroke use `OfxExport`, ObjectRemoverPlugin deliberately keeps
`OfxEntry.cpp` as the only exporting translation unit — that a shared skeleton
would be a framework rather than a helper. It gets designed when the first
plugin actually migrates, not before.

## How this was verified

Compiled against the real `OFX_Release_1.5.1` headers with
`-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion`, plus a
functional check against a fake host under AddressSanitizer and UBSan. That
check found two real bugs (a `const char* + const char*` concatenation, and a
`paramGetNumKeys` call passing `int*` where the SDK declares `unsigned int*`)
and one real hazard: `paramGetValueAtTime` is variadic, so `getString()` now
refuses a non-string parameter instead of letting the host write an int into a
pointer slot.
