# Shared OpenFX SDK

All plugins use one OpenFX SDK checkout. The SDK is third-party and is not
committed. Put your existing download at `OpenFX/SDK/` so these files exist:

```
OpenFX/SDK/
├── include/ofxImageEffect.h
├── include/ofxCore.h
└── Support/
```

You can copy or symlink your existing SDK there. If you need a new checkout,
clone it to a separate folder first (the workspace folder already contains
tracked placeholders), then copy its contents or pass its path to CMake:

```bat
git clone https://github.com/AcademySoftwareFoundation/openfx C:\path\to\openfx
```

CMake also accepts your existing location without copying it:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DOFX_SDK_DIR="D:\path\to\openfx"
```

The legacy `OPENFX_SDK_DIR` variable and the corresponding environment variables
are accepted too. The lookup order is explicit CMake variable, environment
variable, then `OpenFX/SDK`. Only `OpenFX/SDK/README.md` and the `.gitkeep`
placeholders are tracked in the SDK folder; real headers and Support contents
are ignored.
