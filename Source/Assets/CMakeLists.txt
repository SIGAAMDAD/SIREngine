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

# Asset system - core types, registry, manager, importers, exporters
sir_discover_cpp(_sir_assets_root ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
sir_discover_cpp(_sir_assets_importers ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Importers")
sir_discover_cpp(_sir_assets_exporters ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Exporters")
sir_discover_cpp(_sir_assets_offline ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Offline")

add_library(SIRAssetHandlerObjects OBJECT
    ${_sir_assets_importers}
    ${_sir_assets_exporters})

add_library(SIRAssets STATIC
    ${_sir_assets_root}
    ${_sir_assets_offline})

add_library(SIR::Assets ALIAS SIRAssets)
target_include_directories(SIRAssets PUBLIC
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_include_directories(SIRAssets PRIVATE "${PROJECT_SOURCE_DIR}")
target_compile_features(SIRAssets PUBLIC cxx_std_17)
target_include_directories(SIRAssetHandlerObjects PUBLIC
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_include_directories(SIRAssetHandlerObjects PRIVATE "${PROJECT_SOURCE_DIR}")
target_compile_features(SIRAssetHandlerObjects PUBLIC cxx_std_17)

set(_sir_asset_dependencies SIR::Core)
foreach(_sir_optional_asset_dependency IN ITEMS
    SIR::TinyObjLoader SIR::FastGLTF SIR::MeshOptimizer SIR::STB SIR::DrLibs
    SIR::Slang SIR::FreeType SIR::HarfBuzz SIR::MSDFGen SIR::SDL3)
    if(TARGET ${_sir_optional_asset_dependency})
        list(APPEND _sir_asset_dependencies ${_sir_optional_asset_dependency})
    endif()
endforeach()
target_link_libraries(SIRAssets PUBLIC SIRAssetHandlerObjects ${_sir_asset_dependencies})
target_link_libraries(SIRAssetHandlerObjects PUBLIC ${_sir_asset_dependencies})

sir_configure_owned_target(SIRAssets)
sir_configure_owned_target(SIRAssetHandlerObjects)

set_target_properties(SIRAssets PROPERTIES FOLDER "SIREngine/Assets")
set_target_properties(SIRAssetHandlerObjects PROPERTIES FOLDER "SIREngine/Assets")
