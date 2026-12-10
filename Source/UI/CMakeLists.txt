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
# SIREngine-owned retained UI tree; platform window and draw implementation
# are connected via the normal platform and rendering ownership contracts.
sir_discover_cpp(_sir_ui_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
    EXCLUDE_REGEX "/[^/]*ImGui[^/]*\\.cpp$")
add_library(SIRUI STATIC ${_sir_ui_sources})
add_library(SIR::UI ALIAS SIRUI)
target_include_directories(SIRUI PUBLIC
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRUI PUBLIC cxx_std_17)
target_link_libraries(SIRUI PUBLIC SIR::Core)
sir_configure_owned_target(SIRUI)

if(SIR_WITH_IMGUI_VULKAN)
    if(NOT SIR_WITH_VULKAN)
        message(FATAL_ERROR "SIR_WITH_IMGUI_VULKAN requires SIR_WITH_VULKAN=ON")
    endif()
    set(SIR_IMGUI_ROOT "${PROJECT_SOURCE_DIR}/ThirdParty/imgui")
    if(NOT EXISTS "${SIR_IMGUI_ROOT}/imgui.h")
        message(FATAL_ERROR "Missing pinned Dear ImGui; run git submodule update --init ThirdParty/imgui")
    endif()

    sir_discover_cpp(_sir_imgui_bridge ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
        INCLUDE_REGEX "/[^/]*ImGui[^/]*\\.cpp$")
    sir_discover_cpp(_sir_imgui_core ROOT "${SIR_IMGUI_ROOT}"
        INCLUDE_REGEX "/imgui[^/]*\\.cpp$"
        EXCLUDE_REGEX "/imgui_demo\\.cpp$")
    sir_discover_cpp(_sir_imgui_backend ROOT "${SIR_IMGUI_ROOT}/backends"
        INCLUDE_REGEX "/[^/]*vulkan[^/]*\\.cpp$")
    add_library(SIRImGuiVulkan STATIC
        ${_sir_imgui_core} ${_sir_imgui_backend} ${_sir_imgui_bridge})
    add_library(SIR::ImGuiVulkan ALIAS SIRImGuiVulkan)
    target_include_directories(SIRImGuiVulkan PUBLIC
        "${PROJECT_SOURCE_DIR}/Source"
        "${SIR_IMGUI_ROOT}"
        "${SIR_IMGUI_ROOT}/backends")
    target_include_directories(SIRImGuiVulkan PRIVATE
        "${PROJECT_SOURCE_DIR}/ThirdParty/VulkanHeaders/include")
    target_link_libraries(SIRImGuiVulkan PUBLIC SIR::Core SIR::Vulkan)
    target_compile_features(SIRImGuiVulkan PUBLIC cxx_std_17)
    target_compile_definitions(SIRImGuiVulkan PRIVATE IMGUI_IMPL_VULKAN_NO_PROTOTYPES)
endif()

if(SIR_WITH_IMGUI_OPENGL)
    if(NOT SIR_WITH_OPENGL)
        message(FATAL_ERROR "SIR_WITH_IMGUI_OPENGL requires SIR_WITH_OPENGL=ON")
    endif()
    set(SIR_IMGUI_ROOT "${PROJECT_SOURCE_DIR}/ThirdParty/imgui")
    if(NOT EXISTS "${SIR_IMGUI_ROOT}/imgui.h")
        message(FATAL_ERROR "Missing pinned Dear ImGui; run git submodule update --init ThirdParty/imgui")
    endif()
    sir_discover_cpp(_sir_imgui_bridge ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
        INCLUDE_REGEX "/[^/]*ImGui[^/]*\\.cpp$")
    sir_discover_cpp(_sir_imgui_core ROOT "${SIR_IMGUI_ROOT}"
        INCLUDE_REGEX "/imgui[^/]*\\.cpp$"
        EXCLUDE_REGEX "/imgui_demo\\.cpp$")
    sir_discover_cpp(_sir_imgui_backend ROOT "${SIR_IMGUI_ROOT}/backends"
        INCLUDE_REGEX "/[^/]*opengl3[^/]*\\.cpp$")
    add_library(SIRImGuiOpenGL STATIC
        ${_sir_imgui_core} ${_sir_imgui_backend} ${_sir_imgui_bridge})
    add_library(SIR::ImGuiOpenGL ALIAS SIRImGuiOpenGL)
    target_include_directories(SIRImGuiOpenGL PUBLIC
        "${PROJECT_SOURCE_DIR}/Source"
        "${SIR_IMGUI_ROOT}"
        "${SIR_IMGUI_ROOT}/backends")
    target_link_libraries(SIRImGuiOpenGL PUBLIC SIR::Core SIR::GLProgrammableRHI)
    target_compile_features(SIRImGuiOpenGL PUBLIC cxx_std_17)
endif()

if(TARGET SIRImGuiVulkan)
    sir_configure_owned_target(SIRImGuiVulkan)
    set_target_properties(SIRImGuiVulkan PROPERTIES FOLDER "SIREngine/UI")
endif()
if(TARGET SIRImGuiOpenGL)
    sir_configure_owned_target(SIRImGuiOpenGL)
    set_target_properties(SIRImGuiOpenGL PROPERTIES FOLDER "SIREngine/UI")
endif()
set_target_properties(SIRUI PROPERTIES FOLDER "SIREngine/UI")
