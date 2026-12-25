# Distribution

Copy finished `.ofx.bundle` folders here when preparing a release or sharing a
build. Normal builds stage them under `build/bundle/`; generated bundles and
binaries are ignored by Git.

Each bundle has this layout (the architecture directory is platform-specific):

```
<Name>.ofx.bundle/
└── Contents/
    ├── Info.plist
    └── Win64/<Name>.ofx       # Windows x64
```

Install the complete bundle folder, not just the `.ofx` binary.
