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
#sir_discover_cpp(_sir_terrain_data ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Data")
#sir_discover_cpp(_sir_terrain_integration ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Integration")
sir_discover_cpp(_sir_terrain_src ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
add_library(SIRTerrain STATIC ${_sir_terrain_src})
add_library(SIR::Terrain ALIAS SIRTerrain)
target_link_libraries(SIRTerrain PUBLIC SIR::Resources)
target_include_directories(SIRTerrain PUBLIC "${PROJECT_SOURCE_DIR}/Source" "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRTerrain PUBLIC cxx_std_17)
sir_configure_owned_target(SIRTerrain)

set_target_properties(SIRTerrain PROPERTIES FOLDER "SIREngine/Terrain")
