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

include("${PROJECT_SOURCE_DIR}/Build/CMake/SIRSourceDiscovery.cmake")

# Offline scene animation cooker.
sir_discover_cpp(_sir_animation_cook_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}/SceneCooker/Animation")
add_library(SIRAnimationCook STATIC ${_sir_animation_cook_sources})
add_library(SIR::AnimationCook ALIAS SIRAnimationCook)
target_link_libraries(SIRAnimationCook PUBLIC SIR::Animation)
target_include_directories(SIRAnimationCook PUBLIC
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Tools"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRAnimationCook PUBLIC cxx_std_17)
sir_configure_owned_target(SIRAnimationCook)

# Offline SIRPack writer.
sir_discover_cpp(_sir_pack_cooker_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}/SIRPackCooker")
add_library(SIRPackCooker STATIC ${_sir_pack_cooker_sources})
add_library(SIR::PackCooker ALIAS SIRPackCooker)
target_include_directories(SIRPackCooker PUBLIC "${PROJECT_SOURCE_DIR}")
target_compile_features(SIRPackCooker PUBLIC cxx_std_17)
target_link_libraries(SIRPackCooker PUBLIC SIR::Pack SIR::Resources)
sir_configure_owned_target(SIRPackCooker)

# Geometry cookers share an ownership directory while retaining separate
# dependency boundaries. CMake discovers each role from source filenames.
sir_discover_cpp(_sir_displacement_cooker_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}/GeometryCooker"
    INCLUDE_REGEX "/[^/]*DisplacementCooker[^/]*\\.cpp$")
add_library(SIRDisplacementCooker STATIC ${_sir_displacement_cooker_sources})
add_library(SIR::DisplacementCooker ALIAS SIRDisplacementCooker)
target_include_directories(SIRDisplacementCooker PUBLIC "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/Source")
target_compile_features(SIRDisplacementCooker PUBLIC cxx_std_17)
target_link_libraries(SIRDisplacementCooker PUBLIC SIR::Resources)
sir_configure_owned_target(SIRDisplacementCooker)

if(SIR_WITH_MESHOPTIMIZER)
    sir_discover_cpp(_sir_geometry_cooker_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}/GeometryCooker"
        INCLUDE_REGEX "/SIRGeometryCooker\\.cpp$")
    add_library(SIRGeometryCooker STATIC ${_sir_geometry_cooker_sources})
    add_library(SIR::GeometryCooker ALIAS SIRGeometryCooker)
    target_include_directories(SIRGeometryCooker PUBLIC "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/Source")
    target_compile_features(SIRGeometryCooker PUBLIC cxx_std_17)
    target_link_libraries(SIRGeometryCooker PUBLIC SIR::MeshPackSchema SIR::PackCooker SIR::MeshOptimizer SIR::DisplacementCooker)
    sir_configure_owned_target(SIRGeometryCooker)

    sir_discover_cpp(_sir_geometry_cooker_cli_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}/GeometryCooker"
        INCLUDE_REGEX "/[^/]*CLI\\.cpp$")
    add_executable(sir-geometry-cooker ${_sir_geometry_cooker_cli_sources})
    target_compile_features(sir-geometry-cooker PRIVATE cxx_std_17)
    target_link_libraries(sir-geometry-cooker PRIVATE SIR::GeometryCooker)
    sir_configure_owned_target(sir-geometry-cooker)
else()
    message(STATUS "SIRGeometryCooker disabled: enable SIR_WITH_MESHOPTIMIZER with pinned submodule")
endif()

# String catalog cooking primitives are available to offline tools.
sir_discover_cpp(_sir_string_catalog_cooker_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}/StringCatalogCooker")
add_library(SIRStringCatalogCooker STATIC ${_sir_string_catalog_cooker_sources})
add_library(SIR::StringCatalogCooker ALIAS SIRStringCatalogCooker)
target_include_directories(SIRStringCatalogCooker PUBLIC "${PROJECT_SOURCE_DIR}")
target_compile_features(SIRStringCatalogCooker PUBLIC cxx_std_17)
sir_configure_owned_target(SIRStringCatalogCooker)

# The offline shader frontend automatically includes all implementation units
# below its owned source tree except its separate CLI and QA fixtures.
sir_discover_cpp(_sir_shader_frontend_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}/ShaderCooker"
    RECURSE EXCLUDE_REGEX "/(CLI|Tests)/")
add_library(SIRShaderCookFrontend STATIC ${_sir_shader_frontend_sources})
add_library(SIR::ShaderCookFrontend ALIAS SIRShaderCookFrontend)
target_compile_features(SIRShaderCookFrontend PUBLIC cxx_std_17)
target_include_directories(SIRShaderCookFrontend PUBLIC
    "${PROJECT_SOURCE_DIR}"
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
sir_configure_owned_target(SIRShaderCookFrontend)

sir_discover_cpp(_sir_shader_cooker_cli_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}/ShaderCooker/CLI")
add_executable(SIRShaderCooker ${_sir_shader_cooker_cli_sources})
target_link_libraries(SIRShaderCooker PRIVATE SIR::ShaderCookFrontend)
target_compile_features(SIRShaderCooker PRIVATE cxx_std_17)
sir_configure_owned_target(SIRShaderCooker)
