cmake_minimum_required(VERSION 3.20)

# Standalone: cmake -S Plugins/BarryShape -B <build-dir>
# Workspace:   project() in this subdirectory gives the plugin its own version
# without changing the parent workspace's project scope.
project(BarryShape VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(BARRY_BUILD_PLUGINS "Build the OpenFX plugin target" ON)
option(BARRYSHAPE_BUILD_TESTS "Build BarryShape's standalone tests" ON)

# This also defines BarryShared and the common MSVC runtime policy when building
# standalone.  In a workspace build the root has already included it.
include("${CMAKE_CURRENT_SOURCE_DIR}/../../Shared/cmake/BarryPlugin.cmake")

if(BARRY_BUILD_PLUGINS)
  if(NOT COMMAND barry_find_openfx_sdk)
    include("${CMAKE_CURRENT_SOURCE_DIR}/../../Shared/cmake/BarryOpenFXSDK.cmake")
  endif()
  barry_find_openfx_sdk(
    "${CMAKE_CURRENT_SOURCE_DIR}/../../OpenFX/SDK"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../openfx"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../../openfx")
endif()

# Every test target is prefixed because CMake target names are global in a
# workspace build.  The list includes the legacy duplicate test paths too.
if(BARRYSHAPE_BUILD_TESTS)
  enable_testing()
  find_package(Threads REQUIRED)
  set(_barryshape_test_sources
    tests/FillTest.cpp
    tests/GradientKindsTest.cpp
    tests/GradientTest.cpp
    tests/MaskRowTest.cpp
    tests/MorphTest.cpp
    tests/PixelRowsTest.cpp
    tests/PixelRowsTest_1.cpp
    tests/RoundingTest.cpp
    tests/ShapeTemplatesTest.cpp
    tests/ShapeTrackTest.cpp
    tests/SmoothingTest.cpp)
  foreach(_barryshape_test_source IN LISTS _barryshape_test_sources)
    get_filename_component(_barryshape_test_name "${_barryshape_test_source}" NAME_WE)
    set(_barryshape_test_target "BarryShape${_barryshape_test_name}")
    add_executable(${_barryshape_test_target} "${_barryshape_test_source}")
    target_include_directories(${_barryshape_test_target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(${_barryshape_test_target} PRIVATE Threads::Threads)
    target_compile_features(${_barryshape_test_target} PRIVATE cxx_std_17)
    if(MSVC)
      target_compile_options(${_barryshape_test_target} PRIVATE /W4)
    else()
      target_compile_options(${_barryshape_test_target} PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME ${_barryshape_test_target} COMMAND ${_barryshape_test_target})
  endforeach()

  # This old test lived under src/ rather than tests/.  Keep it buildable and
  # give it a distinct target name instead of dropping or colliding with it.
  add_executable(BarryShapeSrcPixelRowsTest src/PixelRowsTest.cpp)
  target_include_directories(BarryShapeSrcPixelRowsTest PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_link_libraries(BarryShapeSrcPixelRowsTest PRIVATE Threads::Threads)
  target_compile_features(BarryShapeSrcPixelRowsTest PRIVATE cxx_std_17)
  add_test(NAME BarryShapeSrcPixelRowsTest COMMAND BarryShapeSrcPixelRowsTest)
endif()

if(BARRY_BUILD_PLUGINS)
  barry_add_plugin(BarryShape
    VERSION ${PROJECT_VERSION}
    BUNDLE_IDENTIFIER "com.BarryOFXPlugin.BarryShape"
    SOURCES
      src/Plugin.cpp
      src/Host.cpp
      src/Inspector.cpp
      src/Overlay.cpp
      src/ShapeData.cpp
      src/FrameParams.cpp
      src/Render.cpp)
endif()
