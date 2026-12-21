# ===========================================================================
# SIREngine MPLv2 Source Code
# Copyright (C) 2023-2027 Noah Van Til
#
# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.
#
# This software is provided "as is", without warranty of any kind,
# express or implied, including but not limited to the warranties
# of merchantability, fitness for a particular purpose and noninfringement.
# ===========================================================================

include("${CMAKE_CURRENT_LIST_DIR}/../../Build/CMake/SIRBuildTreeGuard.cmake")
include("${PROJECT_SOURCE_DIR}/Build/CMake/SIRSourceDiscovery.cmake")
sir_discover_cpp(_sir_core_root ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.")
sir_discover_cpp(_sir_core_algorithms ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Algorithms" RECURSE)
sir_discover_cpp(_sir_core_systems ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Systems")
sir_discover_cpp(_sir_core_diagnostics ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Diagnostics" RECURSE)
sir_discover_cpp(_sir_core_hardware ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Hardware" RECURSE)
sir_discover_cpp(_sir_core_hashing ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Hashing" RECURSE)
sir_discover_cpp(_sir_core_input ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Input")
sir_discover_cpp(_sir_core_compression ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Compression")
sir_discover_cpp(_sir_core_io ROOT "${CMAKE_CURRENT_SOURCE_DIR}/IO")
sir_discover_cpp(_sir_core_io_backends ROOT "${CMAKE_CURRENT_SOURCE_DIR}/IO/Backends")
sir_discover_cpp(_sir_core_memory ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Memory" RECURSE)
sir_discover_cpp(_sir_core_objects ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Objects")
sir_discover_cpp(_sir_core_events ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Events" RECURSE)
sir_discover_cpp(_sir_core_config ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Config")
sir_discover_cpp(_sir_core_delimited ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Config/Formats/Delimited")
sir_discover_cpp(_sir_core_ini ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Config/Formats/INI")
sir_discover_cpp(_sir_core_containers ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Containers" RECURSE ALLOW_EMPTY)
sir_discover_cpp(_sir_core_strings ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Strings" RECURSE)
sir_discover_cpp(_sir_core_console ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Console")
sir_discover_cpp(_sir_core_jobs ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Jobs")
sir_discover_cpp(_sir_core_vfs ROOT "${CMAKE_CURRENT_SOURCE_DIR}/VFS" RECURSE)
sir_discover_cpp(_sir_core_scheduling ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Scheduling")
sir_discover_cpp(_sir_core_simd ROOT "${CMAKE_CURRENT_SOURCE_DIR}/SIMD" RECURSE)
sir_discover_cpp(_sir_core_math_bvh ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Math/BVH" RECURSE)
add_library(SIRCore STATIC
    ${_sir_core_root} ${_sir_core_algorithms} ${_sir_core_systems} ${_sir_core_diagnostics} ${_sir_core_hardware} ${_sir_core_hashing} ${_sir_core_input} ${_sir_core_compression} ${_sir_core_io} ${_sir_core_io_backends} ${_sir_core_memory} ${_sir_core_objects} ${_sir_core_events} ${_sir_core_config} ${_sir_core_delimited} ${_sir_core_ini} ${_sir_core_containers} ${_sir_core_strings} ${_sir_core_console} ${_sir_core_jobs} ${_sir_core_vfs} ${_sir_core_scheduling} ${_sir_core_simd})
add_library(SIR::Core ALIAS SIRCore)
target_sources(SIRCore PRIVATE ${_sir_core_math_bvh})

target_include_directories(SIRCore PUBLIC
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRCore PUBLIC cxx_std_17)
# Use the repository's pinned, unmodified fmt submodule.
set(SIR_FMT_SOURCE_DIR "${PROJECT_SOURCE_DIR}/ThirdParty/fmt" CACHE PATH "Path to the pinned fmt source checkout")
if(NOT EXISTS "${SIR_FMT_SOURCE_DIR}/src/format.cc" OR NOT EXISTS "${SIR_FMT_SOURCE_DIR}/include/fmt/format.h")
    message(FATAL_ERROR "Missing fmt checkout at ${SIR_FMT_SOURCE_DIR}; initialize ThirdParty/fmt from the repository root")
endif()
add_library(SIRFmt STATIC "${SIR_FMT_SOURCE_DIR}/src/format.cc")
target_include_directories(SIRFmt SYSTEM PUBLIC "${SIR_FMT_SOURCE_DIR}/include")
target_compile_features(SIRFmt PUBLIC cxx_std_17)
target_compile_definitions(SIRFmt PUBLIC FMT_USE_LOCALE=0 FMT_ENFORCE_COMPILE_STRING=1)
if(MSVC)
    target_compile_options(SIRFmt PRIVATE /utf-8)
endif()
target_link_libraries(SIRCore PUBLIC SIRFmt)

set(SIR_DIAGNOSTIC_ASSERT_ENABLED "1" CACHE STRING "Enable active diagnostic assertions for SIREngine targets")
set_property(CACHE SIR_DIAGNOSTIC_ASSERT_ENABLED PROPERTY STRINGS 0 1)
target_compile_definitions(SIRCore PUBLIC SIR_DIAGNOSTIC_ASSERT_ENABLED=${SIR_DIAGNOSTIC_ASSERT_ENABLED})

include("${PROJECT_SOURCE_DIR}/Build/CMake/SIRCompressionDependencies.cmake")
target_link_libraries(SIRCore PRIVATE BZip2::BZip2 ZLIB::ZLIB SIR::LZ4 SIR::Zstd)
if(MSVC)
    target_compile_options(SIRCore PRIVATE /W4)
else()
    target_compile_options(SIRCore PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Keep the baseline Core target portable: only the translation units that
# contain a given ISA may be compiled with that ISA enabled.
if(MSVC AND (CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|x86|i[3-6]86|X86)$" OR CMAKE_GENERATOR_PLATFORM MATCHES "^(Win32|x64)$") AND NOT CMAKE_GENERATOR_PLATFORM MATCHES "ARM")
    foreach(_sir_simd_isa_source IN LISTS _sir_core_simd)
        if(_sir_simd_isa_source MATCHES "/X86/SIRSIMDAVX\\.cpp$")
            set_source_files_properties("${_sir_simd_isa_source}" PROPERTIES COMPILE_OPTIONS "/arch:AVX")
        elseif(_sir_simd_isa_source MATCHES "/X86/SIRSIMDAVX2\\.cpp$")
            set_source_files_properties("${_sir_simd_isa_source}" PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
        endif()
    endforeach()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|x86|i[3-6]86|X86)$")
    foreach(_sir_simd_isa_source IN LISTS _sir_core_simd)
        if(_sir_simd_isa_source MATCHES "/X86/SIRSIMDSSE3\\.cpp$")
            set_source_files_properties("${_sir_simd_isa_source}" PROPERTIES COMPILE_OPTIONS "-msse3")
        elseif(_sir_simd_isa_source MATCHES "/X86/SIRSIMDSSSE3\\.cpp$")
            set_source_files_properties("${_sir_simd_isa_source}" PROPERTIES COMPILE_OPTIONS "-mssse3")
        elseif(_sir_simd_isa_source MATCHES "/X86/SIRSIMDSSE41\\.cpp$")
            set_source_files_properties("${_sir_simd_isa_source}" PROPERTIES COMPILE_OPTIONS "-msse4.1")
        elseif(_sir_simd_isa_source MATCHES "/X86/SIRSIMDSSE42\\.cpp$")
            set_source_files_properties("${_sir_simd_isa_source}" PROPERTIES COMPILE_OPTIONS "-msse4.2")
        elseif(_sir_simd_isa_source MATCHES "/X86/SIRSIMDAVX\\.cpp$")
            set_source_files_properties("${_sir_simd_isa_source}" PROPERTIES COMPILE_OPTIONS "-mavx")
        elseif(_sir_simd_isa_source MATCHES "/X86/SIRSIMDAVX2\\.cpp$")
            set_source_files_properties("${_sir_simd_isa_source}" PROPERTIES COMPILE_OPTIONS "-mavx2")
        elseif(_sir_simd_isa_source MATCHES "/X86/SIRSIMDBMI2\\.cpp$" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
            set_source_files_properties("${_sir_simd_isa_source}" PROPERTIES COMPILE_OPTIONS "-mbmi2")
        elseif(_sir_simd_isa_source MATCHES "/X86/SIRSIMDPOPCNT\\.cpp$")
            set_source_files_properties("${_sir_simd_isa_source}" PROPERTIES COMPILE_OPTIONS "-mpopcnt")
        elseif(_sir_simd_isa_source MATCHES "/X86/SIRSIMDSSE2\\.cpp$" AND CMAKE_SIZEOF_VOID_P EQUAL 4)
            set_source_files_properties("${_sir_simd_isa_source}" PROPERTIES COMPILE_OPTIONS "-msse2")
        endif()
    endforeach()
endif()

block(SCOPE_FOR VARIABLES)
# -- Core/Input --
# Logical input services belong to Core independent of the native OS providers.
endblock()
block(SCOPE_FOR VARIABLES)
# -- Core/Platform --
# Native OS services belong to the Core library and share its lifecycle.
# Common native providers have one clear owner. Native platform trees are
# selected by backend role to avoid compiling unrequested implementations.
sir_discover_cpp(_sir_platform_headless
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Headless")
sir_discover_cpp(_sir_platform_shared
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Shared" RECURSE)
set(SIR_CORE_PLATFORM_COMMON ${_sir_platform_headless} ${_sir_platform_shared})

if(WIN32)
    # Exclude application bootstrap and the optional GameInput v1 provider.
    sir_discover_cpp(_sir_platform_windows
        ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Windows" RECURSE
        EXCLUDE_REGEX "/[^/]*(Application|GameInput)[^/]*\\.cpp$")
    set(SIR_CORE_PLATFORM_OS ${_sir_platform_windows})
    # GameInput is first-party Windows controller I/O. The runtime is loaded
    # from the OS, while its v1 SDK header is an explicitly pinned build input.
    if(SIR_WITH_GAMEINPUT)
        find_path(SIR_GAMEINPUT_INCLUDE_DIR NAMES GameInput.h HINTS "$ENV{SIR_GAMEINPUT_SDK_INCLUDE}")
        if(SIR_GAMEINPUT_INCLUDE_DIR)
            # Some Windows SDKs expose a different, incompatible GameInput.h.
            # Compile the actual v1 symbols before enabling the native backend.
            include(CheckCXXSourceCompiles)
            include(CMakePushCheckState)
            cmake_push_check_state(RESET)
            set(CMAKE_REQUIRED_INCLUDES "${SIR_GAMEINPUT_INCLUDE_DIR}")
            unset(SIR_GAMEINPUT_SDK_IS_V1 CACHE)
            check_cxx_source_compiles([=[
                #include <Windows.h>
                #include <GameInput.h>
                #if !defined(GAMEINPUT_API_VERSION) || GAMEINPUT_API_VERSION != 1
                    #error SIREngine requires the GameInput v1 SDK
                #endif
                static_assert(GameInput::v1::GameInputGamepadA == 0x00000004);
                int main() { return 0; }
            ]=] SIR_GAMEINPUT_SDK_IS_V1)
            cmake_pop_check_state()
        endif()
        if(SIR_GAMEINPUT_INCLUDE_DIR AND SIR_GAMEINPUT_SDK_IS_V1)
            sir_discover_cpp(_sir_gameinput_sources
                ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Windows/Input"
                INCLUDE_REGEX "/[^/]*GameInput[^/]*\\.cpp$")
            list(APPEND SIR_CORE_PLATFORM_OS ${_sir_gameinput_sources})
            target_include_directories(SIRCore PRIVATE "${SIR_GAMEINPUT_INCLUDE_DIR}")
            target_compile_definitions(SIRCore PUBLIC SIR_INPUT_GAMEINPUT_AVAILABLE=1)
        elseif(SIR_REQUIRE_GAMEINPUT_SDK)
            message(FATAL_ERROR "GameInput v1 SDK required but the selected GameInput.h is missing or incompatible")
        elseif(SIR_GAMEINPUT_INCLUDE_DIR)
            message(STATUS "GameInput.h is not the v1 SDK; native GameInput disabled (XInput fallback remains available)")
        endif()
    elseif(SIR_REQUIRE_GAMEINPUT_SDK)
        message(FATAL_ERROR "SIR_REQUIRE_GAMEINPUT_SDK requires SIR_WITH_GAMEINPUT=ON")
    endif()
    target_link_libraries(SIRCore PRIVATE psapi user32 imm32 gdi32 dbghelp)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Exclude application bootstrap and optional X11/Wayland/GLX backends.
    sir_discover_cpp(_sir_platform_linux
        ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Linux" RECURSE
        EXCLUDE_REGEX "/[^/]*(Application|X11|Wayland|GLX)[^/]*\\.cpp$")
    set(SIR_CORE_PLATFORM_OS ${_sir_platform_linux})
    if(SIR_WITH_WAYLAND_WINDOW)
        sir_discover_cpp(_sir_wayland_window_sources
            ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Linux/Window"
            INCLUDE_REGEX "/[^/]*(Window[^/]*Wayland|Wayland[^/]*Window)[^/]*\\.cpp$"
            ALLOW_EMPTY)
        if(NOT _sir_wayland_window_sources)
            message(FATAL_ERROR "Wayland window backend is enabled but has no window implementation sources")
        endif()
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(SIR_WAYLAND_CLIENT QUIET IMPORTED_TARGET wayland-client)
            pkg_get_variable(SIR_WAYLAND_PROTOCOL_DATA wayland-protocols pkgdatadir)
        endif()
        find_program(SIR_WAYLAND_SCANNER NAMES wayland-scanner)
        set(SIR_XDG_SHELL_PROTOCOL "${SIR_WAYLAND_PROTOCOL_DATA}/stable/xdg-shell/xdg-shell.xml")
        set(SIR_POINTER_CONSTRAINTS_PROTOCOL "${SIR_WAYLAND_PROTOCOL_DATA}/unstable/pointer-constraints/pointer-constraints-unstable-v1.xml")
        set(SIR_RELATIVE_POINTER_PROTOCOL "${SIR_WAYLAND_PROTOCOL_DATA}/unstable/relative-pointer/relative-pointer-unstable-v1.xml")
        set(SIR_FRACTIONAL_SCALE_PROTOCOL "${SIR_WAYLAND_PROTOCOL_DATA}/staging/fractional-scale/fractional-scale-v1.xml")
        set(SIR_VIEWPORTER_PROTOCOL "${SIR_WAYLAND_PROTOCOL_DATA}/stable/viewporter/viewporter.xml")
        if(SIR_WAYLAND_CLIENT_FOUND AND SIR_WAYLAND_SCANNER AND EXISTS "${SIR_XDG_SHELL_PROTOCOL}")
            set(SIR_WAYLAND_GENERATED "${PROJECT_BINARY_DIR}/Source/Core/Platform/WaylandGenerated")
            set(SIR_WAYLAND_PROTOCOL_H "${SIR_WAYLAND_GENERATED}/xdg-shell-client-protocol.h")
            set(SIR_WAYLAND_PROTOCOL_C "${SIR_WAYLAND_GENERATED}/xdg-shell-protocol.c")
            file(MAKE_DIRECTORY "${SIR_WAYLAND_GENERATED}")
            add_custom_command(
                OUTPUT "${SIR_WAYLAND_PROTOCOL_H}" "${SIR_WAYLAND_PROTOCOL_C}"
                COMMAND "${SIR_WAYLAND_SCANNER}" client-header "${SIR_XDG_SHELL_PROTOCOL}" "${SIR_WAYLAND_PROTOCOL_H}"
                COMMAND "${SIR_WAYLAND_SCANNER}" private-code "${SIR_XDG_SHELL_PROTOCOL}" "${SIR_WAYLAND_PROTOCOL_C}"
                DEPENDS "${SIR_XDG_SHELL_PROTOCOL}"
                VERBATIM)
            set(SIR_WAYLAND_POINTER_GENERATED)
            if(EXISTS "${SIR_POINTER_CONSTRAINTS_PROTOCOL}" AND EXISTS "${SIR_RELATIVE_POINTER_PROTOCOL}")
                set(SIR_POINTER_CONSTRAINTS_H "${SIR_WAYLAND_GENERATED}/pointer-constraints-unstable-v1-client-protocol.h")
                set(SIR_POINTER_CONSTRAINTS_C "${SIR_WAYLAND_GENERATED}/pointer-constraints-unstable-v1-protocol.c")
                set(SIR_RELATIVE_POINTER_H "${SIR_WAYLAND_GENERATED}/relative-pointer-unstable-v1-client-protocol.h")
                set(SIR_RELATIVE_POINTER_C "${SIR_WAYLAND_GENERATED}/relative-pointer-unstable-v1-protocol.c")
                add_custom_command(
                    OUTPUT "${SIR_POINTER_CONSTRAINTS_H}" "${SIR_POINTER_CONSTRAINTS_C}"
                           "${SIR_RELATIVE_POINTER_H}" "${SIR_RELATIVE_POINTER_C}"
                    COMMAND "${SIR_WAYLAND_SCANNER}" client-header "${SIR_POINTER_CONSTRAINTS_PROTOCOL}" "${SIR_POINTER_CONSTRAINTS_H}"
                    COMMAND "${SIR_WAYLAND_SCANNER}" private-code "${SIR_POINTER_CONSTRAINTS_PROTOCOL}" "${SIR_POINTER_CONSTRAINTS_C}"
                    COMMAND "${SIR_WAYLAND_SCANNER}" client-header "${SIR_RELATIVE_POINTER_PROTOCOL}" "${SIR_RELATIVE_POINTER_H}"
                    COMMAND "${SIR_WAYLAND_SCANNER}" private-code "${SIR_RELATIVE_POINTER_PROTOCOL}" "${SIR_RELATIVE_POINTER_C}"
                    DEPENDS "${SIR_POINTER_CONSTRAINTS_PROTOCOL}" "${SIR_RELATIVE_POINTER_PROTOCOL}"
                    VERBATIM)
                set(SIR_WAYLAND_POINTER_GENERATED "${SIR_POINTER_CONSTRAINTS_H}" "${SIR_POINTER_CONSTRAINTS_C}"
                    "${SIR_RELATIVE_POINTER_H}" "${SIR_RELATIVE_POINTER_C}")
                target_compile_definitions(SIRCore PRIVATE SIR_WAYLAND_POINTER_PROTOCOLS_AVAILABLE=1)
            endif()
            set(SIR_WAYLAND_FRACTIONAL_GENERATED)
            if(EXISTS "${SIR_FRACTIONAL_SCALE_PROTOCOL}" AND EXISTS "${SIR_VIEWPORTER_PROTOCOL}")
                set(SIR_FRACTIONAL_H "${SIR_WAYLAND_GENERATED}/fractional-scale-v1-client-protocol.h")
                set(SIR_FRACTIONAL_C "${SIR_WAYLAND_GENERATED}/fractional-scale-v1-protocol.c")
                set(SIR_VIEWPORTER_H "${SIR_WAYLAND_GENERATED}/viewporter-client-protocol.h")
                set(SIR_VIEWPORTER_C "${SIR_WAYLAND_GENERATED}/viewporter-protocol.c")
                add_custom_command(
                    OUTPUT "${SIR_FRACTIONAL_H}" "${SIR_FRACTIONAL_C}" "${SIR_VIEWPORTER_H}" "${SIR_VIEWPORTER_C}"
                    COMMAND "${SIR_WAYLAND_SCANNER}" client-header "${SIR_FRACTIONAL_SCALE_PROTOCOL}" "${SIR_FRACTIONAL_H}"
                    COMMAND "${SIR_WAYLAND_SCANNER}" private-code "${SIR_FRACTIONAL_SCALE_PROTOCOL}" "${SIR_FRACTIONAL_C}"
                    COMMAND "${SIR_WAYLAND_SCANNER}" client-header "${SIR_VIEWPORTER_PROTOCOL}" "${SIR_VIEWPORTER_H}"
                    COMMAND "${SIR_WAYLAND_SCANNER}" private-code "${SIR_VIEWPORTER_PROTOCOL}" "${SIR_VIEWPORTER_C}"
                    DEPENDS "${SIR_FRACTIONAL_SCALE_PROTOCOL}" "${SIR_VIEWPORTER_PROTOCOL}"
                    VERBATIM)
                set(SIR_WAYLAND_FRACTIONAL_GENERATED "${SIR_FRACTIONAL_H}" "${SIR_FRACTIONAL_C}"
                    "${SIR_VIEWPORTER_H}" "${SIR_VIEWPORTER_C}")
                target_compile_definitions(SIRCore PRIVATE SIR_WAYLAND_FRACTIONAL_SCALE_AVAILABLE=1)
            endif()
            add_custom_target(SIRWindowWaylandProtocol DEPENDS "${SIR_WAYLAND_PROTOCOL_H}" "${SIR_WAYLAND_PROTOCOL_C}"
                ${SIR_WAYLAND_POINTER_GENERATED} ${SIR_WAYLAND_FRACTIONAL_GENERATED})
            add_dependencies(SIRCore SIRWindowWaylandProtocol)
            list(APPEND SIR_CORE_PLATFORM_OS
                ${_sir_wayland_window_sources}
                "${SIR_WAYLAND_PROTOCOL_C}"
                ${SIR_WAYLAND_POINTER_GENERATED}
                ${SIR_WAYLAND_FRACTIONAL_GENERATED})
            target_include_directories(SIRCore PRIVATE "${SIR_WAYLAND_GENERATED}")
            target_link_libraries(SIRCore PRIVATE PkgConfig::SIR_WAYLAND_CLIENT)
            target_compile_definitions(SIRCore PUBLIC SIR_WINDOW_WAYLAND_AVAILABLE=1)
            if(SIR_WITH_WAYLAND_INPUT)
                pkg_check_modules(SIR_WAYLAND_XKB QUIET IMPORTED_TARGET xkbcommon)
                if(SIR_WAYLAND_XKB_FOUND)
                    sir_discover_cpp(_sir_wayland_input_sources
                        ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Linux/Window"
                        INCLUDE_REGEX "/[^/]*(Input.*Wayland|Wayland.*Input)[^/]*\\.cpp$")
                    list(APPEND SIR_CORE_PLATFORM_OS ${_sir_wayland_input_sources})
                    target_link_libraries(SIRCore PRIVATE PkgConfig::SIR_WAYLAND_XKB)
                    target_compile_definitions(SIRCore PUBLIC SIR_INPUT_WAYLAND_AVAILABLE=1)
                    target_compile_definitions(SIRCore PRIVATE SIR_WAYLAND_XKB_AVAILABLE=1)
                elseif(SIR_REQUIRE_WAYLAND_INPUT)
                    message(FATAL_ERROR "Native Wayland input requires xkbcommon and Wayland client development packages")
                else()
                    message(STATUS "Wayland seat input unavailable: missing xkbcommon development package")
                endif()
            elseif(SIR_REQUIRE_WAYLAND_INPUT)
                message(FATAL_ERROR "SIR_REQUIRE_WAYLAND_INPUT requires SIR_WITH_WAYLAND_INPUT=ON")
            endif()
        elseif(SIR_REQUIRE_WAYLAND_WINDOW OR SIR_REQUIRE_WAYLAND_INPUT)
            message(FATAL_ERROR "Native Wayland input/window requires wayland-client, wayland-scanner and wayland-protocols xdg-shell")
        else()
            message(STATUS "Native Wayland window backend unavailable; X11/headless remain separately selectable")
        endif()
    elseif(SIR_REQUIRE_WAYLAND_WINDOW)
        message(FATAL_ERROR "SIR_REQUIRE_WAYLAND_WINDOW requires SIR_WITH_WAYLAND_WINDOW=ON")
    elseif(SIR_REQUIRE_WAYLAND_INPUT)
        message(FATAL_ERROR "SIR_REQUIRE_WAYLAND_INPUT requires SIR_WITH_WAYLAND_WINDOW=ON")
    endif()
    if(SIR_WITH_X11_INPUT AND NOT SIR_WITH_X11_WINDOW)
        message(FATAL_ERROR "SIR_WITH_X11_INPUT requires SIR_WITH_X11_WINDOW=ON")
    endif()
    if(SIR_WITH_X11_WINDOW OR SIR_WITH_X11_INPUT)
        find_package(X11 REQUIRED)
        if(X11_FOUND)
            if(SIR_WITH_X11_WINDOW)
                sir_discover_cpp(_sir_x11_window_sources
                    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Linux/Window"
                    INCLUDE_REGEX "/[^/]*Window[^/]*X11[^/]*\\.cpp$")
                list(APPEND SIR_CORE_PLATFORM_OS ${_sir_x11_window_sources})
                target_compile_definitions(SIRCore PUBLIC SIR_WINDOW_X11_AVAILABLE=1)
                if(X11_Xrandr_FOUND AND TARGET X11::Xrandr)
                    target_link_libraries(SIRCore PRIVATE X11::Xrandr)
                    target_compile_definitions(SIRCore PRIVATE SIR_WINDOW_XRANDR_AVAILABLE=1)
                endif()
            endif()
            if(SIR_WITH_X11_INPUT)
                sir_discover_cpp(_sir_x11_input_sources
                    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Linux/Window"
                    INCLUDE_REGEX "/[^/]*Input[^/]*X11[^/]*\\.cpp$")
                list(APPEND SIR_CORE_PLATFORM_OS ${_sir_x11_input_sources})
                target_compile_definitions(SIRCore PUBLIC SIR_INPUT_X11_AVAILABLE=1)
                if(X11_Xi_FOUND AND TARGET X11::Xi)
                    target_link_libraries(SIRCore PRIVATE X11::Xi)
                    target_compile_definitions(SIRCore PUBLIC SIR_INPUT_XINPUT2_AVAILABLE=1)
                endif()
            endif()
            target_link_libraries(SIRCore PRIVATE X11::X11)
            if(SIR_WITH_OPENGL AND SIR_WITH_X11_WINDOW)
                find_package(OpenGL REQUIRED)
                sir_discover_cpp(_sir_glx_sources
                    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Linux/Window"
                    INCLUDE_REGEX "/[^/]*GLX[^/]*\\.cpp$")
                target_sources(SIRCore PRIVATE ${_sir_glx_sources})
                target_link_libraries(SIRCore PRIVATE OpenGL::GL)
            endif()
        endif()
    endif()
else()
    message(FATAL_ERROR "SIRCore platform services currently support Windows and Linux")
endif()

target_sources(SIRCore PRIVATE ${SIR_CORE_PLATFORM_COMMON} ${SIR_CORE_PLATFORM_OS})
include("${CMAKE_CURRENT_SOURCE_DIR}/Platform/SDL/SIRSDL3.cmake")
if(CMAKE_DL_LIBS)
    target_link_libraries(SIRCore PRIVATE "${CMAKE_DL_LIBS}")
endif()
find_package(Threads REQUIRED)
target_link_libraries(SIRCore PRIVATE Threads::Threads)
endblock()
block(SCOPE_FOR VARIABLES)
# -- Core/Memory --
# Framework allocator implementations are subordinate to the SIR memory page authority.
# Core memory translation units are collected from the owner directories.
endblock()
block(SCOPE_FOR VARIABLES)
# -- Core/Events --
endblock()
block(SCOPE_FOR VARIABLES)
# -- Core/Config --
endblock()
block(SCOPE_FOR VARIABLES)
# -- Core/Strings --
endblock()
block(SCOPE_FOR VARIABLES)
# -- Core/Console --
endblock()
block(SCOPE_FOR VARIABLES)
# -- Core/Jobs --
# Core-owned, bounded CPU task execution foundation.
endblock()
block(SCOPE_FOR VARIABLES)
# -- Core/VFS --
endblock()
sir_configure_owned_target(SIRCore)

# Versioned scheduling -- retains the canonical application and window pump.

# Keep the Win32 and Linux platform implementation in the same Core target.
set_target_properties(SIRCore PROPERTIES FOLDER "SIREngine/Core")
