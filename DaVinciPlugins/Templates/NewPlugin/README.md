# NewPlugin: template for a new OpenFX plugin

This folder is the starting point for a new DaVinci Resolve effect. It is a
working plugin: a pass-through with one control, **Opacity (%)**.

You can build this folder to check the template works (its smoke test should
pass), but do not install it: it uses the template's own identifier. Create your
plugin with the script, which copies the folder into `Plugins/<Name>` and renames
it:

```
python3 DaVinciPlugins/Templates/new-plugin.py MyEffect
```

Then add `MyEffect` to `BARRY_ENABLED_PLUGINS` in `DaVinciPlugins/CMakeLists.txt`.

## What is shared and what you write

| File | Shared or yours | Purpose |
|---|---|---|
| `src/Host.*` | copy, keep | Suite lookup (`barry::HostSuites`), debug log |
| `src/Plugin.cpp` | yours to edit | Identity, Describe, the action dispatch |
| `src/Inspector.cpp` | yours | The clips and parameters, in order |
| `src/FrameParams.*` | yours | Every parameter the render reads, once per frame |
| `src/Render.cpp` | yours | The pixel loop (depths, bounds, rowBytes are handled) |
| `src/PixelMath.h` | yours | Pure per-pixel maths, unit testable |
| `tests/SmokeTest.cpp` | yours | Runs the real entry point through a fake host |
| `resources/Info.plist.in` | copy | Bundle metadata |
| `CMakeLists.txt` | copy, edit sources | Uses `Shared/cmake` for the `.ofx` bundle |

The helpers come from `Shared/include/barry/`: `Status.h`, `Logger.h`,
`Props.h`, `HostSuites.h`, `ParamDefs.h`, `ParamValues.h`, `FrameGeometry.h`.
See `Shared/include/barry/README.md` for each one.

## Adding a control

1. In `Inspector.cpp`, add one `defs.real(...)`, `defs.choice(...)` or
   `defs.boolBox(...)` line in the section you want. Call order is Inspector order.
2. In `FrameParams.h`, add a field with its default.
3. In `FrameParams.cpp`, add one `pv.realOr(...)` (or `intOr`, `getRGB`) line.
4. Use the field in `Render.cpp`.

## Rules that caused real failures before

- `CreateInstance` and `DestroyInstance` return `kOfxStatOK`, not `ReplyDefault`.
- Suites are fetched in `Load`, never in `setHost`.
- Parameter script names are saved-project data. Never rename one.
- Render reads parameters with `paramGetValueAtTime`, and honours the render
  window, bounds and rowBytes.
- `ProjectExtent` can be `(0,0)` in Resolve. Use the shared `barry::getFrameExtent`
  when you need the frame size.

## Test

After the script has copied the template into `Plugins/<Name>`:

```
cmake -S DaVinciPlugins -B build -DOFX_SDK_DIR=<path-to-openfx> -DBARRY_ENABLED_PLUGINS=<Name>
cmake --build build --config Release
ctest --test-dir build -C Release
```

The smoke test needs the OpenFX SDK headers (`OFX_SDK_DIR`), like the other plugins.
