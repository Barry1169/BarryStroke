cmake_minimum_required(VERSION 3.20)

# Keep the release version in the original project() line.  Calling project()
# in a subdirectory is intentional: it gives the plugin its own version while
# the parent workspace retains its own project scope.
project(BarryStroke VERSION 2.1.4 LANGUAGES CXX)

# Preserve the original standalone default; multi-config generators choose per
# configuration and are left alone.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(BARRY_BUILD_PLUGINS "Build the OpenFX plugin target" ON)
option(BARRYSTROKE_BUILD_TESTS "Build BarryStroke's standalone maths tests" ON)

include("${CMAKE_CURRENT_SOURCE_DIR}/../../Shared/cmake/BarryPlugin.cmake")
find_package(Threads REQUIRED)

if(BARRY_BUILD_PLUGINS)
  if(NOT COMMAND barry_find_openfx_sdk)
    include("${CMAKE_CURRENT_SOURCE_DIR}/../../Shared/cmake/BarryOpenFXSDK.cmake")
  endif()
  barry_find_openfx_sdk(
    "${CMAKE_CURRENT_SOURCE_DIR}/../../OpenFX/SDK"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../openfx"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../../openfx")
endif()

if(BARRYSTROKE_BUILD_TESTS)
  enable_testing()
  add_executable(BarryStrokeAlphaDistTest tests/AlphaDistTest.cpp)
  add_executable(BarryStrokeStrokeTest tests/StrokeTest.cpp)
  foreach(_barrystroke_test IN ITEMS BarryStrokeAlphaDistTest BarryStrokeStrokeTest)
    target_include_directories(${_barrystroke_test} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(${_barrystroke_test} PRIVATE Threads::Threads)
    target_compile_features(${_barrystroke_test} PRIVATE cxx_std_17)
    if(MSVC)
      target_compile_options(${_barrystroke_test} PRIVATE /W4)
    else()
      target_compile_options(${_barrystroke_test} PRIVATE -Wall -Wextra)
    endif()
  endforeach()
  add_test(NAME BarryStrokeAlphaDistTest COMMAND BarryStrokeAlphaDistTest)
  add_test(NAME BarryStrokeStrokeTest COMMAND BarryStrokeStrokeTest)
endif()

if(BARRY_BUILD_PLUGINS)
  # Use the same project version for the bundle and the host-visible macros.
  barry_add_plugin(BarryStroke
    VERSION ${PROJECT_VERSION}
    BUNDLE_IDENTIFIER "com.BarryOFXPlugin.BarryStroke"
    COMPILE_DEFINITIONS
      BARRYSTROKE_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
      BARRYSTROKE_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    LINK_LIBRARIES Threads::Threads
    SOURCES
      src/Plugin.cpp
      src/Host.cpp
      src/Inspector.cpp
      src/FrameParams.cpp
      src/Render.cpp)
endif()
