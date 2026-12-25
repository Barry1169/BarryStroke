# BarryStroke workspace checkout

The DaVinci Plugins workspace is in [`DaVinciPlugins/`](DaVinciPlugins/README.md).

The outer directory is the fixed Git checkout name; use the `DaVinciPlugins/`
folder as the workspace root for all CMake and build/install commands. The
workspace contains BarryShape, BarryStroke, and ObjectRemoverPlugin with one
shared OpenFX SDK and shared CMake helpers.

The regular `build-and-test` workflow runs SDK-free workspace tests and a full
SDK build on Ubuntu and Windows. The tag-driven `release` workflow retains
BarryStroke's existing release process.

License: [MIT](LICENSE). The same license is retained in the standalone
BarryStroke plugin folder.
