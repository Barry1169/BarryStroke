cmake_minimum_required(VERSION 3.15)
# The version lives here and only here. It is passed to the compiler so the
# plugin reports the same number to the host that the release tag says, and the
# release workflow checks the tag against it before publishing.
project(BarryStroke VERSION 2.1.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# AlphaDist.h spreads the distance-field maths over std::thread when the image
# is large enough to be worth it. Threads must be linked explicitly on Linux
# (-pthread); MSVC and macOS link them implicitly, and the imported target
# handles all three. THREADS_PREFER_PTHREAD_FLAG makes CMake use -pthread
# rather than -lpthread, which is what the standard library needs.
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# Single-config generators (Makefiles, Ninja) default to an empty build type,
# which produces an unoptimised plugin. Default to Release so `cmake -B build`
# gives a usable plugin without extra flags. Multi-config generators (Visual
# Studio, Xcode) already choose per configuration and are left alone.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Where the OpenFX SDK lives. Change this one line if the SDK moves.
set(OFX_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../openfx" CACHE PATH "Path to the OpenFX SDK")

# ===========================================================================
# Tests
#
# The maths headers (src/Stroke.h, src/AlphaDist.h) are plain C++ with no
# OpenFX types, so these build and run without the SDK, without DaVinci
# Resolve and without Windows:
#   cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
# Turn them off with -DBARRYSTROKE_BUILD_TESTS=OFF.
#
# The plugin target is only created when the SDK is present, so this file can
# be configured on a machine that only wants to run the maths tests.
# ===========================================================================
option(BARRYSTROKE_BUILD_TESTS "Build the standalone maths tests" ON)

if(BARRYSTROKE_BUILD_TESTS)
  enable_testing()

  add_executable(AlphaDistTest tests/AlphaDistTest.cpp)
  add_executable(StrokeTest    tests/StrokeTest.cpp)

  target_include_directories(AlphaDistTest PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_include_directories(StrokeTest    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

  target_link_libraries(AlphaDistTest PRIVATE Threads::Threads)
  target_link_libraries(StrokeTest    PRIVATE Threads::Threads)

  if(MSVC)
    target_compile_options(AlphaDistTest PRIVATE /W4)
    target_compile_options(StrokeTest    PRIVATE /W4)
  else()
    target_compile_options(AlphaDistTest PRIVATE -Wall -Wextra)
    target_compile_options(StrokeTest    PRIVATE -Wall -Wextra)
  endif()

  add_test(NAME maths.alphadist COMMAND AlphaDistTest)
  add_test(NAME maths.stroke    COMMAND StrokeTest)
endif()

# ===========================================================================
# The plugin (needs the OpenFX SDK)
# ===========================================================================
if(EXISTS "${OFX_SDK_DIR}/include/ofxImageEffect.h")

  # An OFX plugin is a DLL that the host loads at runtime: a MODULE library.
  # Add new .cpp files to this list.
  add_library(BarryStroke MODULE
      src/Plugin.cpp
      src/Host.cpp
      src/Inspector.cpp
      src/FrameParams.cpp
      src/Render.cpp
  )

  # Where to find ofxImageEffect.h, ofxCore.h and the other OpenFX headers.
  target_include_directories(BarryStroke PRIVATE "${OFX_SDK_DIR}/include")

  target_link_libraries(BarryStroke PRIVATE Threads::Threads)

  # The host shows this version in its "about plug-in" panel, and it is the only
  # way to tell two installed builds apart. Before this it was hard-coded to 1.0,
  # so a plugin with a year of fixes looked identical to the first release.
  target_compile_definitions(BarryStroke PRIVATE
      BARRYSTROKE_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
      BARRYSTROKE_VERSION_MINOR=${PROJECT_VERSION_MINOR})

  # Name the file BarryStroke.ofx instead of libBarryStroke.dll.
  set_target_properties(BarryStroke PROPERTIES PREFIX "" SUFFIX ".ofx")

  # Link the C++ runtime statically so the .ofx doesn't depend on VCRUNTIME140*.dll.
  if(MSVC)
    set_property(TARGET BarryStroke PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  endif()

else()

  # No SDK: that is only fatal if the caller actually wanted the plugin.
  # Configure with -DBARRYSTROKE_BUILD_TESTS=ON to build just the tests.
  if(BARRYSTROKE_BUILD_TESTS)
    message(STATUS
      "OpenFX SDK not found at ${OFX_SDK_DIR}/include - building the maths "
      "tests only. Pass -DOFX_SDK_DIR=<path> to also build BarryStroke.ofx.")
  else()
    message(FATAL_ERROR
      "OpenFX SDK headers not found under OFX_SDK_DIR.\n"
      "  Looked for: ${OFX_SDK_DIR}/include/ofxImageEffect.h\n"
      "Point CMake at your SDK checkout, for example:\n"
      "  cmake -S . -B build -DOFX_SDK_DIR=\"../openfx\"\n"
      "Get the SDK from https://github.com/AcademySoftwareFoundation/openfx")
  endif()

endif()
