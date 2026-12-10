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
# Shared, platform-independent rendering ABI. Always compiled, even when no
# native driver is enabled, so backends cannot silently fork its contracts.
# The shared renderer owns its platform-neutral directories. Source names are
# discovered at configure time; driver directories remain explicitly opt-in.
sir_discover_cpp(_sir_graphics_root ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
sir_discover_cpp(_sir_graphics_graph ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Graph" ALLOW_EMPTY)
sir_discover_cpp(_sir_graphics_shaders ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Shaders")
sir_discover_cpp(_sir_graphics_visibility ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Visibility")
add_library(SIRGraphics STATIC
    ${_sir_graphics_root} ${_sir_graphics_graph}
    ${_sir_graphics_shaders} ${_sir_graphics_visibility})
add_library(SIR::Graphics ALIAS SIRGraphics)
target_include_directories(SIRGraphics PUBLIC
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRGraphics PUBLIC cxx_std_17)
target_link_libraries(SIRGraphics PUBLIC SIR::Core SIR::Resources)
sir_configure_owned_target(SIRGraphics)


# -- VirtualTexturing --
# Native Terrain3D Sparse VT V1 port. No prototype VT source is compiled.
sir_discover_cpp(_sir_vt ROOT "${CMAKE_CURRENT_SOURCE_DIR}/VirtualTexturing")
sir_discover_cpp(_sir_vt_streaming ROOT "${CMAKE_CURRENT_SOURCE_DIR}/VirtualTexturing/Terrain3D/src/rendering/rd/vt/streaming"
    INCLUDE_REGEX "/[^/]*spatial_demand\\.cpp$")
sir_discover_cpp(_sir_vt_visibility ROOT "${CMAKE_CURRENT_SOURCE_DIR}/VirtualTexturing/Terrain3D/src/authoring/vt/visibility"
    INCLUDE_REGEX "/[^/]*visibility_aggregator\\.cpp$")
target_sources(SIRGraphics PRIVATE ${_sir_vt} ${_sir_vt_streaming} ${_sir_vt_visibility})
target_include_directories(SIRGraphics PRIVATE "${PROJECT_SOURCE_DIR}/Source/Renderer/VirtualTexturing/Terrain3D/src")


# Each native driver implements the same SIRRenderingDevice contract.
# Their opt-in flags and targets are owned by the driver branches.
if(SIR_WITH_D3D12)
    if(NOT WIN32)
    message(FATAL_ERROR "SIR_WITH_D3D12 requires Windows")
endif()

set(SIR_D3D12MA_ROOT "${PROJECT_SOURCE_DIR}/ThirdParty/D3D12MemoryAllocator")
if(NOT EXISTS "${SIR_D3D12MA_ROOT}/include/D3D12MemAlloc.h")
    message(FATAL_ERROR "SIR_WITH_D3D12 requires the pinned ThirdParty/D3D12MemoryAllocator submodule")
endif()

sir_discover_cpp(_sir_d3d12_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/D3D12")
sir_discover_cpp(_sir_d3d12ma_sources ROOT "${SIR_D3D12MA_ROOT}/src")
add_library(SIRD3D12 STATIC ${_sir_d3d12_sources} ${_sir_d3d12ma_sources})
add_library(SIR::D3D12 ALIAS SIRD3D12)
target_include_directories(SIRD3D12 PUBLIC
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_include_directories(SIRD3D12 PUBLIC "${SIR_D3D12MA_ROOT}/include")
target_link_libraries(SIRD3D12 PUBLIC SIR::Graphics SIR::Core d3d12 dxgi d3dcompiler)
target_compile_features(SIRD3D12 PUBLIC cxx_std_17)
sir_configure_owned_target(SIRD3D12)
endif()
if(SIR_WITH_VULKAN)
    message(FATAL_ERROR "The native Vulkan target is disabled during the RHI refactor; the Vulkan and VulkanV1 implementations must be reconciled first")
endif()

# Opt-in graphics drivers consume the same shared renderer contract.

# -- Drivers/D3D9 --
# Test-only portable code is collected by role, not by an exact source manifest.
# In production, the driver owns every translation unit in its own directory.
set(_sir_d3d9_root "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/D3D9")
if(SIR_BUILD_TESTS)
    sir_discover_cpp(_sir_d3d9_portable ROOT "${_sir_d3d9_root}"
        INCLUDE_REGEX "/[^/]*(UploadRing|Validation|Resources|FixedPipelines|Mapping|Barriers|Attachments)\\.cpp$")
    add_library(SIRD3D9Portable STATIC ${_sir_d3d9_portable})
    target_include_directories(SIRD3D9Portable PUBLIC
        "${PROJECT_SOURCE_DIR}/Source" "${PROJECT_SOURCE_DIR}/Build/CMake")
    target_compile_features(SIRD3D9Portable PUBLIC cxx_std_17)
    target_link_libraries(SIRD3D9Portable PUBLIC SIR::Graphics)
    sir_configure_owned_target(SIRD3D9Portable)
    set_target_properties(SIRD3D9Portable PROPERTIES FOLDER "SIREngine/Renderer/Contracts")
endif()

if(SIR_WITH_D3D9)
    if(NOT WIN32)
        message(FATAL_ERROR "SIR_WITH_D3D9 requires Windows and the Windows SDK")
    endif()
    include(CheckIncludeFileCXX)
    check_include_file_cxx("d3d9.h" SIR_D3D9_HEADER_FOUND)
    if(NOT SIR_D3D9_HEADER_FOUND)
        message(FATAL_ERROR "SIR_WITH_D3D9 requires Windows SDK d3d9.h")
    endif()
    sir_discover_cpp(_sir_d3d9_sources ROOT "${_sir_d3d9_root}")
    if(TARGET SIRD3D9Portable)
        list(REMOVE_ITEM _sir_d3d9_sources ${_sir_d3d9_portable})
    endif()
    if(NOT _sir_d3d9_sources)
        message(FATAL_ERROR "D3D9 has no production translation units in ${_sir_d3d9_root}")
    endif()
    add_library(SIRD3D9 MODULE ${_sir_d3d9_sources})
    add_library(SIR::D3D9 ALIAS SIRD3D9)
    target_compile_definitions(SIRD3D9 PRIVATE SIR_D3D9_EXPORTS=1)
    target_include_directories(SIRD3D9 PRIVATE "${PROJECT_SOURCE_DIR}/Source" "${PROJECT_SOURCE_DIR}/Build/CMake")
    target_link_libraries(SIRD3D9 PRIVATE SIR::Graphics d3d9 dxguid user32)
    if(TARGET SIRD3D9Portable)
        target_link_libraries(SIRD3D9 PRIVATE SIRD3D9Portable)
    endif()
    target_compile_features(SIRD3D9 PRIVATE cxx_std_17)
    sir_configure_owned_target(SIRD3D9)
endif()

# -- Drivers/D3D10 --
# The backend is explicit opt-in; any implementation filename is accepted.
if(SIR_WITH_D3D10)
    if(NOT WIN32)
        message(FATAL_ERROR "SIR_WITH_D3D10 requires Windows and the Windows SDK")
    endif()
    include(CheckIncludeFileCXX)
    check_include_file_cxx("d3d10.h" SIR_D3D10_HEADER_FOUND)
    check_include_file_cxx("d3d10_1.h" SIR_D3D10_1_HEADER_FOUND)
    check_include_file_cxx("dxgi.h" SIR_D3D10_DXGI_HEADER_FOUND)
    if(NOT SIR_D3D10_HEADER_FOUND OR NOT SIR_D3D10_1_HEADER_FOUND OR NOT SIR_D3D10_DXGI_HEADER_FOUND)
        message(FATAL_ERROR "SIR_WITH_D3D10 requires Windows SDK d3d10.h, d3d10_1.h and dxgi.h")
    endif()
    sir_discover_cpp(_sir_d3d10_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/D3D10")
    add_library(SIRD3D10 MODULE ${_sir_d3d10_sources})
    add_library(SIR::D3D10 ALIAS SIRD3D10)
    target_compile_definitions(SIRD3D10 PRIVATE SIR_D3D10_EXPORTS=1)
    target_include_directories(SIRD3D10 PRIVATE "${PROJECT_SOURCE_DIR}/Source" "${PROJECT_SOURCE_DIR}/ThirdParty/slang/include" "${PROJECT_SOURCE_DIR}/Build/CMake")
    target_compile_features(SIRD3D10 PRIVATE cxx_std_17)
    target_link_libraries(SIRD3D10 PRIVATE SIR::Graphics d3d10 d3d10_1 dxgi)
    sir_configure_owned_target(SIRD3D10)
endif()

# -- Drivers/D3D11 --
# There is no feature-profile target during ordinary builds. Only explicit
# test configurations need the CPU-only split; shipping builds collect the
# implementation by ownership directory, regardless of source basenames.
set(_sir_d3d11_root "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/D3D11")
if(SIR_BUILD_TESTS)
    sir_discover_cpp(_sir_d3d11_portable ROOT "${_sir_d3d11_root}"
        INCLUDE_REGEX "/[^/]*(Feature|Validation|Handles)[^/]*\\.cpp$")
    add_library(SIRD3D11FeatureProfile STATIC ${_sir_d3d11_portable})
    add_library(SIR::D3D11FeatureProfile ALIAS SIRD3D11FeatureProfile)
    target_include_directories(SIRD3D11FeatureProfile PUBLIC
        "${PROJECT_SOURCE_DIR}/Source" "${PROJECT_SOURCE_DIR}/Build/CMake")
    target_compile_features(SIRD3D11FeatureProfile PUBLIC cxx_std_17)
    sir_configure_owned_target(SIRD3D11FeatureProfile)
    set_target_properties(SIRD3D11FeatureProfile PROPERTIES FOLDER "SIREngine/Renderer/Contracts")
endif()

if(SIR_WITH_D3D11)
    if(NOT WIN32)
        message(FATAL_ERROR "SIR_WITH_D3D11 requires Windows and the Windows SDK")
    endif()
    include(CheckIncludeFileCXX)
    check_include_file_cxx("d3d11.h" SIR_D3D11_SDK_HEADER_FOUND)
    check_include_file_cxx("dxgi.h" SIR_D3D11_DXGI_HEADER_FOUND)
    if(NOT SIR_D3D11_SDK_HEADER_FOUND OR NOT SIR_D3D11_DXGI_HEADER_FOUND)
        message(FATAL_ERROR "SIR_WITH_D3D11 requires Windows SDK d3d11.h and dxgi.h")
    endif()

    sir_discover_cpp(_sir_d3d11_sources ROOT "${_sir_d3d11_root}")
    if(TARGET SIRD3D11FeatureProfile)
        list(REMOVE_ITEM _sir_d3d11_sources ${_sir_d3d11_portable})
    endif()
    if(NOT _sir_d3d11_sources)
        message(FATAL_ERROR "D3D11 has no native implementation sources in ${_sir_d3d11_root}")
    endif()
    add_library(SIRD3D11 STATIC ${_sir_d3d11_sources})
    add_library(SIR::D3D11 ALIAS SIRD3D11)
    target_include_directories(SIRD3D11 PUBLIC
        "${PROJECT_SOURCE_DIR}/Source" "${PROJECT_SOURCE_DIR}/Build/CMake")
    target_compile_features(SIRD3D11 PUBLIC cxx_std_17)
    target_link_libraries(SIRD3D11 PUBLIC SIR::Graphics PRIVATE d3d11 dxgi)
    if(TARGET SIRD3D11FeatureProfile)
        target_link_libraries(SIRD3D11 PUBLIC SIR::D3D11FeatureProfile)
    endif()
    sir_configure_owned_target(SIRD3D11)
endif()

if(SIR_WITH_OPENGL)
    if(NOT SIR_SELECTED_CXX_STANDARD EQUAL 23)
        message(FATAL_ERROR "The OpenGL RHI currently requires C++23")
    endif()
    find_package(OpenGL REQUIRED)
    sir_discover_cpp(_sir_gl_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/OpenGL")
    add_library(SIRGLProgrammableRHI STATIC ${_sir_gl_sources})
    add_library(SIR::GLProgrammableRHI ALIAS SIRGLProgrammableRHI)
    target_include_directories(SIRGLProgrammableRHI PUBLIC
        "${PROJECT_SOURCE_DIR}/Source"
        "${PROJECT_SOURCE_DIR}/Build/CMake")
    target_compile_features(SIRGLProgrammableRHI PUBLIC cxx_std_23)
    target_link_libraries(SIRGLProgrammableRHI PUBLIC SIR::Core OpenGL::GL)
    if(WIN32)
        target_link_libraries(SIRGLProgrammableRHI PRIVATE gdi32 user32)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_DL_LIBS)
        target_link_libraries(SIRGLProgrammableRHI PRIVATE ${CMAKE_DL_LIBS})
    endif()
    sir_configure_owned_target(SIRGLProgrammableRHI)
endif()

# Keep backend-specific targets separate from the shared graphics ABI in IDEs.
set_target_properties(SIRGraphics PROPERTIES FOLDER "SIREngine/Renderer")
foreach(sirDriverTarget IN ITEMS SIRD3D9 SIRD3D10 SIRD3D11 SIRD3D12 SIRGLProgrammableRHI)
    if(TARGET ${sirDriverTarget})
        set_target_properties(${sirDriverTarget} PROPERTIES FOLDER "SIREngine/Renderer/Drivers")
    endif()
endforeach()
