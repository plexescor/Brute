cmake_minimum_required(VERSION 3.20)
project(Brute VERSION 0.1.0 LANGUAGES C CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# Framework build options.
option(BRUTE_BUILD_SHARED     "Build Brute as a shared library (DLL / .so)" OFF)
option(BRUTE_BUILD_EXAMPLES   "Build example applications"                    ON)
option(BRUTE_BUILD_BENCHMARKS "Build rasterizer benchmarks"                   ON)
option(BRUTE_INSTALL          "Generate install and CMake package rules"      ON)
set(BRUTE_SIMD_MODE "AVX512" CACHE STRING "SIMD mode for SimdRasterizer: AVX512, AVX2, NATIVE, or SCALAR")
set_property(CACHE BRUTE_SIMD_MODE PROPERTY STRINGS AVX512 AVX2 NATIVE SCALAR)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "Brute currently supports Windows only. Linux (Wayland) support is planned later.")
endif()

# Generate public Version.hpp into the build tree.
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Version.hpp.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/Brute/Version.hpp"
    @ONLY
)

# --- Third-party dependencies (100% private to Brute) ---

set(BRUTE_STB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb")
if(NOT EXISTS "${BRUTE_STB_DIR}/stb_truetype.h" OR NOT EXISTS "${BRUTE_STB_DIR}/stb_image.h")
    include(FetchContent)
    FetchContent_Declare(
        stb
        GIT_REPOSITORY https://github.com/nothings/stb.git
        GIT_TAG master
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(stb)
    set(BRUTE_STB_DIR "${stb_SOURCE_DIR}")
endif()

set(BRUTE_NANOSVG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/nanosvg")
if(NOT EXISTS "${BRUTE_NANOSVG_DIR}/nanosvg.h" OR NOT EXISTS "${BRUTE_NANOSVG_DIR}/nanosvgrast.h")
    include(FetchContent)
    FetchContent_Declare(
        nanosvg
        GIT_REPOSITORY https://github.com/memononen/nanosvg.git
        GIT_TAG master
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(nanosvg)
    set(BRUTE_NANOSVG_DIR "${nanosvg_SOURCE_DIR}/src")
endif()

set(BRUTE_LUA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua")
if(NOT EXISTS "${BRUTE_LUA_DIR}/lua.h")
    include(FetchContent)
    FetchContent_Declare(
        lua
        URL https://www.lua.org/ftp/lua-5.4.7.tar.gz
    )
    FetchContent_MakeAvailable(lua)
    set(BRUTE_LUA_DIR "${lua_SOURCE_DIR}/src")
endif()

set(BRUTE_SOL2_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sol2")
if(NOT EXISTS "${BRUTE_SOL2_DIR}/sol/sol.hpp")
    include(FetchContent)
    FetchContent_Declare(
        sol2
        GIT_REPOSITORY https://github.com/ThePhD/sol2.git
        GIT_TAG v3.3.0
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(sol2)
    set(BRUTE_SOL2_DIR "${sol2_SOURCE_DIR}/single/include")
endif()

# Compile Lua 5.4 C sources as an OBJECT library so static Brute.lib is a
# single self-contained archive with no separate lua_lib.lib dependency.
file(GLOB BRUTE_LUA_SOURCES CONFIGURE_DEPENDS "${BRUTE_LUA_DIR}/*.c")
list(FILTER BRUTE_LUA_SOURCES EXCLUDE REGEX ".*/(lua|luac|onelua)\\.c$")

add_library(brute_lua_c OBJECT ${BRUTE_LUA_SOURCES})
target_include_directories(brute_lua_c SYSTEM PRIVATE "${BRUTE_LUA_DIR}")
if(MSVC)
    target_compile_options(brute_lua_c PRIVATE /w)
else()
    target_compile_options(brute_lua_c PRIVATE -w)
endif()

# --- Primary Brute library target (single STATIC .lib or SHARED .dll) ---

set(BRUTE_LIB_SOURCES
    src/Application.cpp
    src/platform/win32/Win32Window.hpp
    src/platform/win32/Win32Window.cpp
    src/render/CPUBackend.cpp
    src/render/SoftwareRasterizer.cpp
    src/render/SimdRasterizer.cpp
    src/render/GlyphCache.cpp
    src/render/ImageCache.cpp
    src/render/TextRenderer.cpp
    src/widget/Widget.cpp
    src/widget/Animation.cpp
    src/widget/WindowWidget.cpp
    src/widget/VerticalBox.cpp
    src/widget/HorizontalBox.cpp
    src/widget/Panel.cpp
    src/widget/ScrollContainer.cpp
    src/widget/TextWidget.cpp
    src/widget/Button.cpp
    src/widget/ImageWidget.cpp
    src/widget/ListWidget.cpp
    src/widget/TextInput.cpp
    src/widget/TextArea.cpp
    src/widget/ToggleSwitch.cpp
    src/widget/Slider.cpp
    src/widget/ResizeHandle.cpp
    src/widget/Popup.cpp
    src/widget/ProgressBar.cpp
    src/widget/TimelineCanvas.cpp
    src/lua/UiRuntime.cpp
    src/lua/FileWatcher.cpp
)

if(BRUTE_BUILD_SHARED)
    add_library(Brute SHARED ${BRUTE_LIB_SOURCES} $<TARGET_OBJECTS:brute_lua_c>)
    target_compile_definitions(Brute PRIVATE BRUTE_EXPORTS)
    if(MSVC)
        # Suppress STL-member DLL-interface warnings for MSVC consumers on same toolchain/CRT.
        target_compile_options(Brute PRIVATE /wd4251)
    endif()
    set_target_properties(brute_lua_c PROPERTIES POSITION_INDEPENDENT_CODE ON)
else()
    add_library(Brute STATIC ${BRUTE_LIB_SOURCES} $<TARGET_OBJECTS:brute_lua_c>)
    target_compile_definitions(Brute PUBLIC BRUTE_STATIC_DEFINE)
endif()

add_library(Brute::Brute ALIAS Brute)

set_target_properties(Brute PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    WINDOWS_EXPORT_ALL_SYMBOLS OFF
)

target_include_directories(Brute
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/generated>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_include_directories(Brute SYSTEM PRIVATE
    "${BRUTE_STB_DIR}"
    "${BRUTE_NANOSVG_DIR}"
    "${BRUTE_SOL2_DIR}"
    "${BRUTE_LUA_DIR}"
)

target_compile_features(Brute PUBLIC cxx_std_20)

target_compile_definitions(Brute PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    UNICODE
    _UNICODE
)

target_link_libraries(Brute PRIVATE user32 gdi32 shell32)

# SIMD flags isolated to SimdRasterizer.cpp so SoftwareRasterizer.cpp stays scalar.
if(MSVC)
    target_compile_options(Brute PRIVATE /W4 /permissive-)
    if(BRUTE_SIMD_MODE STREQUAL "AVX512")
        set_source_files_properties(src/render/SimdRasterizer.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX512")
    elseif(BRUTE_SIMD_MODE STREQUAL "AVX2")
        set_source_files_properties(src/render/SimdRasterizer.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
    endif()
else()
    target_compile_options(Brute PRIVATE -Wall -Wextra -Wpedantic)
    if(BRUTE_SIMD_MODE STREQUAL "AVX512")
        set_source_files_properties(src/render/SimdRasterizer.cpp PROPERTIES COMPILE_OPTIONS "-mavx512f -mavx512bw")
    elseif(BRUTE_SIMD_MODE STREQUAL "AVX2")
        set_source_files_properties(src/render/SimdRasterizer.cpp PROPERTIES COMPILE_OPTIONS "-mavx2")
    elseif(BRUTE_SIMD_MODE STREQUAL "NATIVE")
        set_source_files_properties(src/render/SimdRasterizer.cpp PROPERTIES COMPILE_OPTIONS "-march=native")
    endif()
endif()

# --- Install & CMake Package Export ---

if(BRUTE_INSTALL)
    install(TARGETS Brute
        EXPORT BruteTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )

    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/Brute"
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )

    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/generated/Brute/Version.hpp"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/Brute"
    )

    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/types"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/brute"
    )

    install(EXPORT BruteTargets
        FILE BruteTargets.cmake
        NAMESPACE Brute::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/Brute"
    )

    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/BruteConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/BruteConfig.cmake"
        INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/Brute"
    )

    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/BruteConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )

    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/BruteConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/BruteConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/Brute"
    )
endif()

# --- Optional example applications ---

if(BRUTE_BUILD_EXAMPLES)
    add_executable(brute_sandbox examples/sandbox/main.cpp)
    target_link_libraries(brute_sandbox PRIVATE Brute::Brute)
    if(MSVC)
        target_compile_options(brute_sandbox PRIVATE /W4 /permissive-)
        if(BRUTE_BUILD_SHARED)
            add_custom_command(TARGET brute_sandbox POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_FILE:Brute>
                    $<TARGET_FILE_DIR:brute_sandbox>
            )
        endif()
    else()
        target_compile_options(brute_sandbox PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

# --- Optional rasterizer benchmark ---

if(BRUTE_BUILD_BENCHMARKS)
    add_executable(brute_bench benchmarks/RasterBench.cpp)
    target_link_libraries(brute_bench PRIVATE Brute::Brute)
    if(MSVC)
        target_compile_options(brute_bench PRIVATE /W4 /permissive-)
        if(BRUTE_BUILD_SHARED)
            add_custom_command(TARGET brute_bench POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_FILE:Brute>
                    $<TARGET_FILE_DIR:brute_bench>
            )
        endif()
    else()
        target_compile_options(brute_bench PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()
