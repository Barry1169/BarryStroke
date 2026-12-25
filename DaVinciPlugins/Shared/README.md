# Shared workspace code

`include/` and `src/` are intentional extension points for code genuinely shared
by multiple plugins. They are empty placeholders; no working plugin sources were
moved here just to fill the structure.

`cmake/BarryOpenFXSDK.cmake` finds the one shared SDK.  
`cmake/BarryPlugin.cmake` defines `barry_add_plugin()`, which creates the MODULE
`.ofx` target and stages its bundle. Each plugin calls that function and keeps
its own tests and resources.
