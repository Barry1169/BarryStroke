# ObjectRemoverPlugin source directory

The original ObjectRemoverPlugin source layout is intentionally preserved in
`core/`, `plugin/`, `matte/`, `inference/`, `guidance/`, `composite/`, `util/`,
and `third_party/`. No working source files were moved into this directory or
rewritten to fit a new layout.

This `src/` directory is reserved for future plugin-specific sources. The
current CMake target lists those original source directories explicitly.
