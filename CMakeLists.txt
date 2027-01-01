cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(FrameCheck VERSION 1.0.0)

file(GLOB_RECURSE SOURCES src/*.cpp)
add_library(${PROJECT_NAME} SHARED ${SOURCES})

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Set the GEODE_SDK environment variable.")
else()
    message(STATUS "Found Geode: $ENV{GEODE_SDK}")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

# The same code is built for two Geometry Dash versions. mod.json is written for the newest one. With
# the Geode 5 SDK this makes a copy of it for Geometry Dash 2.2081, which that SDK is for.
file(READ mod.json MOD_JSON)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS mod.json about.md changelog.md logo.png resources/waltuh.png)
if (GEODE_COMP_GD_VERSION EQUAL 22081)
    string(REGEX REPLACE "\"geode\": \"[^\"]*\"" "\"geode\": \"5.11.2\"" MOD_JSON "${MOD_JSON}")
    string(REGEX REPLACE "\"gd\": {[^}]*}" "\"gd\": { \"win\": \"2.2081\" }" MOD_JSON "${MOD_JSON}")
    set(MOD_DIR ${CMAKE_CURRENT_BINARY_DIR}/gd2.2081)
    file(COPY about.md changelog.md logo.png resources DESTINATION ${MOD_DIR})
    file(CONFIGURE OUTPUT ${MOD_DIR}/mod.json CONTENT "${MOD_JSON}" @ONLY)
else()
    set(MOD_DIR ${CMAKE_CURRENT_SOURCE_DIR})
endif()

# setup_geode_mod takes everything for the package from the "current source dir".
function(setup_mod_from dir)
    set(CMAKE_CURRENT_SOURCE_DIR ${dir})
    setup_geode_mod(${PROJECT_NAME})
endfunction()
setup_mod_from(${MOD_DIR})

# Microsoft's compiler crashes on this file when it uses the shared precompiled header.
set_source_files_properties(src/updater.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)

# RelWithDebInfo only inlines functions marked inline. This doesn't change any results, it's just faster.
if (MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE $<$<CONFIG:RelWithDebInfo>:/Ob2>)
endif()
