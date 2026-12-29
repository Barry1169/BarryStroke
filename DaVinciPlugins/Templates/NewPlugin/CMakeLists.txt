cmake_minimum_required(VERSION 3.20)

# NewPlugin build. The lines below that load Shared/cmake are the common
# boilerplate every plugin uses; edit _plugin_sources when you add a source file.
project(NewPlugin VERSION 1.0.0 LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(BARRY_BUILD_PLUGINS "Build the OpenFX plugin target" ON)
option(BARRY_BUILD_TESTS "Build this plugin's smoke test" ON)

# Shared helpers: barry_add_plugin, the BarryShared include path, MSVC runtime.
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

set(_plugin_sources
  src/Plugin.cpp
  src/Host.cpp
  src/Inspector.cpp
  src/FrameParams.cpp
  src/Render.cpp)

if(BARRY_BUILD_PLUGINS)
  barry_add_plugin(NewPlugin
    VERSION ${PROJECT_VERSION}
    BUNDLE_IDENTIFIER "com.BarryOFXPlugin.NewPlugin"
    SOURCES ${_plugin_sources})

  if(BARRY_BUILD_TESTS)
    # The smoke test drives the real entry point through a fake host, so it
    # compiles the plugin sources too.
    enable_testing()
    add_executable(NewPluginSmokeTest tests/SmokeTest.cpp ${_plugin_sources})
    target_include_directories(NewPluginSmokeTest PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/src" "${OFX_SDK_DIR}/include")
    target_link_libraries(NewPluginSmokeTest PRIVATE BarryShared)
    if(MSVC)
      target_compile_options(NewPluginSmokeTest PRIVATE /W4)
    else()
      target_compile_options(NewPluginSmokeTest PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME NewPluginSmokeTest COMMAND NewPluginSmokeTest)
  endif()
endif()
