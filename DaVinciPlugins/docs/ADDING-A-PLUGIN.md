# Adding a new plugin

This guide takes you from nothing to a new OpenFX effect in DaVinci Resolve. It
uses the template in `Templates/NewPlugin`, which is a working effect with one
Opacity control, so you can build and test it before you change anything.

Commands are shown for Windows (`py` or `python`). On Linux or macOS use
`python3`. Run them from the `DaVinciPlugins/` folder unless a step says
otherwise.

## 1. Create the plugin

```bat
python Templates\new-plugin.py MyEffect
```

The name may use letters and digits only, and must start with a letter. The
script:

- copies `Templates/NewPlugin` to `Plugins/MyEffect`;
- renames every `NewPlugin` in file names and file contents to `MyEffect`,
  including the OFX identifier (`com.BarryOFXPlugin.MyEffect`) and the bundle
  identifier;
- refuses to overwrite an existing folder, and refuses the name `NewPlugin`.

It changes nothing else. The next steps are yours.

## 2. Check that it builds and passes its test

Build the new plugin on its own first. This needs the OpenFX SDK (see the
workspace README for where to put it).

```bat
cmake -S Plugins\MyEffect -B build-myeffect -G "Visual Studio 17 2022" -A x64 -DOFX_SDK_DIR="D:\path\to\openfx"
cmake --build build-myeffect --config Release
ctest --test-dir build-myeffect -C Release --output-on-failure
```

The smoke test should report all checks passing. If it does not, fix that
before you change the plugin.

## 3. Add it to the workspace

Open `CMakeLists.txt` in `DaVinciPlugins/` and add `MyEffect` to the default
`BARRY_ENABLED_PLUGINS` list, or pass it on the command line:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DBARRY_ENABLED_PLUGINS="BarryShape;BarryStroke;ObjectRemoverPlugin;MyEffect"
```

Then build and test the whole workspace:

```bat
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The workspace build fails on purpose if a name in the list has no
`Plugins/<Name>/CMakeLists.txt`.

## 4. Make it yours

Edit the files in `Plugins/MyEffect/src/`. The template's own README has a table
of which file does what, and a short recipe for adding a control. In short:

1. Add a control in `Inspector.cpp` (`defs.real(...)`, `defs.choice(...)`, and so on).
2. Add a field with its default in `FrameParams.h`, and read it in `FrameParams.cpp`.
3. Use the field in `Render.cpp`. Put the pure per-pixel maths in `PixelMath.h`
   so it can be tested without a host.
4. Add a check for it in `tests/SmokeTest.cpp`.

Keep the shared helpers from `Shared/include/barry/`. Do not copy them into your
plugin. The helper headers are described in `Shared/include/barry/README.md`.

## Rules to keep

These matter because they are stored outside the code, in people's projects and
installed copies.

- **Parameter script names are permanent.** Resolve saves each control's script
  name in every project that uses it. Renaming one silently resets that control
  in old projects. Choose the name once and never change it.
- **The OFX identifier and bundle identifier are permanent after release.** Hosts
  use them to tell plugins apart. Set them before you ship, and do not change them
  afterwards.
- **The version is shown to the user.** Bump it for each release, and keep the
  release tag in step with it, as BarryStroke's release workflow does.
- **Do not call OFX functions from `OfxSetHost`.** Store the host pointer there,
  and fetch suites in `Load` (the template already does this in `Host.cpp`).
- **Always return `kOfxStatOK` from `CreateInstance` and `DestroyInstance`.** Resolve
  Free reports the plugin as broken if they return anything else.

## 5. Install and test in Resolve

Close DaVinci Resolve, then from an Administrator x64 prompt run
`build-install.bat` in `DaVinciPlugins/`. It builds every plugin in
`BARRY_ENABLED_PLUGINS`, runs the tests, and copies each bundle to the OFX
plugin folder. Set `OFX_PLUGIN_DIR` to choose another folder. Restart Resolve
and look for your effect in the Effects panel under its grouping.

## Checklist

- [ ] `python Templates\new-plugin.py <Name>` ran without errors
- [ ] The plugin builds and its smoke test passes on its own
- [ ] `<Name>` is in `BARRY_ENABLED_PLUGINS`, and the workspace builds and tests
- [ ] Each new control has a smoke-test check
- [ ] The OFX identifier, bundle identifier, and parameter names are final
- [ ] `Plugins/<Name>/README.md` describes what the effect does
- [ ] Installed and checked in Resolve on Windows

The template is not in `BARRY_ENABLED_PLUGINS`, so a normal workspace build
does not compile it. The CI job `template-check` builds it and a freshly
generated plugin on every push, so the template cannot quietly break.
