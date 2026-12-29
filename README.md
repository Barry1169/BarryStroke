# BarryStroke workspace checkout

The DaVinci Plugins workspace is in [`DaVinciPlugins/`](DaVinciPlugins/README.md).

The outer directory is the fixed Git checkout name; use the `DaVinciPlugins/`
folder as the workspace root for all CMake and build/install commands. The
workspace contains BarryShape, BarryStroke, and ObjectRemoverPlugin with one
shared OpenFX SDK and shared CMake helpers. To start a new effect, use the
template and follow [`docs/ADDING-A-PLUGIN.md`](DaVinciPlugins/docs/ADDING-A-PLUGIN.md).

Continuous integration (`.github/workflows/build-and-test.yml`) runs the SDK-free
workspace tests, a full SDK build of all three plugins on Ubuntu and Windows, and
a template check that builds the starter effect and a freshly generated plugin.
The tag-driven `release` workflow retains BarryStroke's existing release process.

License: [MIT](LICENSE). The same license is retained in the standalone
BarryStroke plugin folder.
