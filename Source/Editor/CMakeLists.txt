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
# Editor widgets are a separate reusable authoring library; root sources own
# the editor application entry point.
sir_discover_cpp(_sir_editor_widgets ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Widgets" RECURSE ALLOW_EMPTY)
sir_add_discovered_library(SIREditorAuthoring SIR::EditorAuthoring _sir_editor_widgets)
sir_target_usage_scope(_sir_editor_authoring_scope SIREditorAuthoring)
target_compile_features(SIREditorAuthoring ${_sir_editor_authoring_scope} cxx_std_17)
target_include_directories(SIREditorAuthoring ${_sir_editor_authoring_scope} "${PROJECT_SOURCE_DIR}/Source" "${PROJECT_SOURCE_DIR}/Build/CMake")
target_link_libraries(SIREditorAuthoring ${_sir_editor_authoring_scope} SIR::Core SIR::Resources SIR::Assets)
sir_configure_owned_target(SIREditorAuthoring)

# Editor asset system integration
sir_discover_cpp(_sir_editor_assets ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
    EXCLUDE_REGEX "/Main\\.cpp$"
    EXCLUDE_REGEX "/Widgets/.*"
    EXCLUDE_REGEX "/Project/.*"
    EXCLUDE_REGEX "/OpenGL.*\\.cpp$")
target_sources(SIREditorAuthoring PRIVATE ${_sir_editor_assets})

# Native SIREditor process; the graphical UI subsystem will be linked here.
sir_discover_cpp(_sir_editor_entry ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
    EXCLUDE_REGEX "/[^/]*OpenGL[^/]*\\.cpp$")
add_executable(SIREditor ${_sir_editor_entry})
target_link_libraries(SIREditor PRIVATE SIR::EditorAuthoring SIR::UI SIR::Assets)

if(SIR_WITH_FREETYPE)
    target_link_libraries(SIREditor PRIVATE SIR::FreeType)
endif()
if(SIR_WITH_HARFBUZZ)
    target_link_libraries(SIREditor PRIVATE SIR::HarfBuzz)
endif()
if(SIR_WITH_MSDFGEN)
    target_link_libraries(SIREditor PRIVATE SIR::MSDFGen)
endif()
if(SIR_WITH_IMGUI_OPENGL)
    sir_discover_cpp(_sir_editor_opengl ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
        INCLUDE_REGEX "/[^/]*OpenGL[^/]*\\.cpp$")
    target_sources(SIREditor PRIVATE ${_sir_editor_opengl})
    target_link_libraries(SIREditor PRIVATE SIR::ImGuiOpenGL)
    target_compile_definitions(SIREditor PRIVATE SIR_WITH_IMGUI_OPENGL=1)
endif()
target_compile_definitions(SIREditor PRIVATE SIR_VERSION="${PROJECT_VERSION}" SIR_EDITOR=1 SIR_BUILD_EDITOR=1)
sir_configure_owned_target(SIREditor)

set_target_properties(SIREditorAuthoring PROPERTIES FOLDER "SIREngine/Editor")
set_target_properties(SIREditor PROPERTIES FOLDER "SIREngine/Applications")
