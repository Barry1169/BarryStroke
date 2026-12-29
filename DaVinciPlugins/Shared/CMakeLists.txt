# Shared-layer tests.
#
# The fake-host self-check needs the OpenFX headers, so it is added only when
# the plugin targets are being built. With BARRY_BUILD_PLUGINS=OFF (the SDK-free
# CI job) the shared layer is still compiled into every plugin test, so it is
# not untested — it is only not independently checked.
#
# No target here is plugin-specific. Names carry the BarryShared prefix because
# CMake target names are global across the workspace build.

if(NOT BARRY_BUILD_PLUGINS OR NOT OPENFX_INCLUDE_DIR)
  return()
endif()

add_executable(BarrySharedFoundationTest tests/SharedFoundationTest.cpp)
target_link_libraries(BarrySharedFoundationTest PRIVATE BarryShared)
target_include_directories(BarrySharedFoundationTest PRIVATE "${OPENFX_INCLUDE_DIR}")
target_compile_features(BarrySharedFoundationTest PRIVATE cxx_std_17)
if(MSVC)
  target_compile_options(BarrySharedFoundationTest PRIVATE /W4)
else()
  target_compile_options(BarrySharedFoundationTest PRIVATE -Wall -Wextra)
endif()
add_test(NAME BarrySharedFoundationTest COMMAND BarrySharedFoundationTest)
