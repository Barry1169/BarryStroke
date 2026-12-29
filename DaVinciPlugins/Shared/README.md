# Shared workspace code

`cmake/BarryOpenFXSDK.cmake` finds the one shared SDK.
`cmake/BarryPlugin.cmake` defines `barry_add_plugin()`, which creates the MODULE
`.ofx` target and stages its bundle. Each plugin calls that function and keeps
its own tests and resources.

## `include/barry/` — the shared OFX foundation

Header-only helpers shared by the plugins: host suite fetching, a
failure-tolerant property wrapper, parameter definition and typed value access,
frame geometry, pixel-format vocabulary, a logger and status-code names.

See `include/barry/README.md` for the module list and the rules that keep this
folder generic. `BarryShared` (an INTERFACE target defined in
`cmake/BarryPlugin.cmake`) already puts `include/` on every plugin's include
path, so a plugin uses these with `#include "barry/Props.h"` and no CMake edit.

`src/` is still an empty placeholder, deliberately: the shared layer is
header-only so that no plugin has to link an extra library. It stays empty unless
a module genuinely needs a `.cpp`, which would be a decision to change
`BarryShared` from INTERFACE to a real target and would affect every plugin's
link line.
