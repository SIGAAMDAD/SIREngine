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
sir_discover_cpp(_sir_world_hlod ROOT "${CMAKE_CURRENT_SOURCE_DIR}/HLOD" ALLOW_EMPTY)
sir_discover_cpp(_sir_world_root ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
sir_discover_cpp(_sir_world_partition ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Partition" ALLOW_EMPTY)
sir_discover_cpp(_sir_world_queries ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Queries" ALLOW_EMPTY)
set(_sir_world_sources ${_sir_world_root} ${_sir_world_partition})
sir_add_discovered_library(SIRWorldHLOD SIR::WorldHLOD _sir_world_hlod)
sir_target_usage_scope(_sir_world_hlod_scope SIRWorldHLOD)
target_include_directories(SIRWorldHLOD ${_sir_world_hlod_scope} "${PROJECT_SOURCE_DIR}/Source" "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRWorldHLOD ${_sir_world_hlod_scope} cxx_std_17)
target_link_libraries(SIRWorldHLOD ${_sir_world_hlod_scope} SIR::Resources)
sir_configure_owned_target(SIRWorldHLOD)

# Spatial demand generation, independent of resource payload ownership.
sir_add_discovered_library(SIRWorld SIR::World _sir_world_sources)
sir_target_usage_scope(_sir_world_scope SIRWorld)
target_include_directories(SIRWorld ${_sir_world_scope}
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRWorld ${_sir_world_scope} cxx_std_17)
target_link_libraries(SIRWorld ${_sir_world_scope} SIR::Streaming)
sir_configure_owned_target(SIRWorld)

# Independent world-space query consumer. Each instance owns one existing
# collision-source lease; BVH nodes remain a derived CPU cache, not GRDG data.
sir_add_discovered_library(SIRWorldMeshQuery SIR::WorldMeshQuery _sir_world_queries)
sir_target_usage_scope(_sir_world_queries_scope SIRWorldMeshQuery)
target_include_directories(SIRWorldMeshQuery ${_sir_world_queries_scope}
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRWorldMeshQuery ${_sir_world_queries_scope} cxx_std_17)
target_link_libraries(SIRWorldMeshQuery ${_sir_world_queries_scope} SIR::MeshCollisionBVH)
sir_configure_owned_target(SIRWorldMeshQuery)

set_target_properties(SIRWorld SIRWorldHLOD SIRWorldMeshQuery PROPERTIES FOLDER "SIREngine/World")
