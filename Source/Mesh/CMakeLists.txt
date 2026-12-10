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
# The flat Mesh owner directory is one CPU-only target. Every translation
# unit is discovered automatically; platform backends remain in their owners.
sir_discover_cpp(_sir_mesh_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
add_library(SIRMesh STATIC ${_sir_mesh_sources})
add_library(SIR::Mesh ALIAS SIRMesh)
add_library(SIR::MeshCache ALIAS SIRMesh)
target_include_directories(SIRMesh PUBLIC
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRMesh PUBLIC cxx_std_17)
target_link_libraries(SIRMesh PUBLIC SIR::Core SIR::Resources)
sir_configure_owned_target(SIRMesh)

# CPU-only, backend-neutral virtual-geometry frame-plan contract and validator.
sir_discover_cpp(_sir_sirvgframeplan_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
    INCLUDE_REGEX "/SIRVGFramePlan[^/]*\\.cpp$" ALLOW_EMPTY)
sir_add_discovered_library(SIRVGFramePlan SIR::VGFramePlan _sir_sirvgframeplan_sources)
sir_target_usage_scope(_sir_vgframeplan_scope SIRVGFramePlan)
target_include_directories(SIRVGFramePlan ${_sir_vgframeplan_scope}
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRVGFramePlan ${_sir_vgframeplan_scope} cxx_std_17)
sir_configure_owned_target(SIRVGFramePlan)

# Connect the existing zero-copy CPU mesh cache to the authoritative GRDG
# canonical chunk and provider-pin lifecycle (no geometry payload allocation).
sir_discover_cpp(_sir_sirgrdggeometrybridge_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
    INCLUDE_REGEX "/SIRGRDGGeometryBridge[^/]*\\.cpp$" ALLOW_EMPTY)
sir_add_discovered_library(SIRGRDGGeometryBridge SIR::GRDGGeometryBridge _sir_sirgrdggeometrybridge_sources)
sir_target_usage_scope(_sir_grdgbridge_scope SIRGRDGGeometryBridge)
target_include_directories(SIRGRDGGeometryBridge ${_sir_grdgbridge_scope}
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_link_libraries(SIRGRDGGeometryBridge ${_sir_grdgbridge_scope} SIR::MeshCache SIR::Resources)
target_compile_features(SIRGRDGGeometryBridge ${_sir_grdgbridge_scope} cxx_std_17)
sir_configure_owned_target(SIRGRDGGeometryBridge)

# Shared traversal of the one canonical source BVH/material arrays for
# renderer, physics, acoustic and navigation queries. No derived payload.
sir_discover_cpp(_sir_sircommongeometryqueries_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
    INCLUDE_REGEX "/SIRCommonGeometryQueries[^/]*\\.cpp$" ALLOW_EMPTY)
sir_add_discovered_library(SIRCommonGeometryQueries SIR::CommonGeometryQueries _sir_sircommongeometryqueries_sources)
sir_target_usage_scope(_sir_commonqueries_scope SIRCommonGeometryQueries)
target_include_directories(SIRCommonGeometryQueries ${_sir_commonqueries_scope}
    "${PROJECT_SOURCE_DIR}/Source" "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRCommonGeometryQueries ${_sir_commonqueries_scope} cxx_std_17)
sir_configure_owned_target(SIRCommonGeometryQueries)
# Versioned mesh-owned GRDG/provider/graphics boundary checks; no native device ownership.
sir_discover_cpp(_sir_sirvgcontracts_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
    INCLUDE_REGEX "/SIRVGContracts[^/]*\\.cpp$" ALLOW_EMPTY)
sir_add_discovered_library(SIRVGContracts SIR::VGContracts _sir_sirvgcontracts_sources)
sir_target_usage_scope(_sir_vgcontracts_scope SIRVGContracts)
target_include_directories(SIRVGContracts ${_sir_vgcontracts_scope}
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRVGContracts ${_sir_vgcontracts_scope} cxx_std_17)
sir_configure_owned_target(SIRVGContracts)

# Immutable, versioned SIRG geometry manifest. Runtime-only reader/validator.
sir_discover_cpp(_sir_sirmeshpackschema_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
    INCLUDE_REGEX "/SIRMeshPackSchema[^/]*\\.cpp$" ALLOW_EMPTY)
sir_add_discovered_library(SIRMeshPackSchema SIR::MeshPackSchema _sir_sirmeshpackschema_sources)
sir_target_usage_scope(_sir_meshpackschema_scope SIRMeshPackSchema)
target_include_directories(SIRMeshPackSchema ${_sir_meshpackschema_scope}
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRMeshPackSchema ${_sir_meshpackschema_scope} cxx_std_17)
target_link_libraries(SIRMeshPackSchema ${_sir_meshpackschema_scope} SIR::Pack SIR::Resources)
sir_configure_owned_target(SIRMeshPackSchema)

# Bind immutable MeshCache leases directly to GRDG source epochs and provider pins.
# GRDG owns every physical payload allocation; this consumer owns no backing.
sir_discover_cpp(_sir_sirmeshgrdgsource_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
    INCLUDE_REGEX "/SIRMeshGRDGSource[^/]*\\.cpp$" ALLOW_EMPTY)
sir_add_discovered_library(SIRMeshGRDGSource SIR::MeshGRDGSource _sir_sirmeshgrdgsource_sources)
sir_target_usage_scope(_sir_meshgrdgsource_scope SIRMeshGRDGSource)
target_include_directories(SIRMeshGRDGSource ${_sir_meshgrdgsource_scope}
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRMeshGRDGSource ${_sir_meshgrdgsource_scope} cxx_std_17)
target_link_libraries(SIRMeshGRDGSource ${_sir_meshgrdgsource_scope} SIR::MeshCache SIR::Resources)
sir_configure_owned_target(SIRMeshGRDGSource)

# Immutable shared CPU collision source: backend-owned bodies reuse one pinned
# canonical MeshCache triangle allocation; physics retains acceleration ownership.
sir_discover_cpp(_sir_sirmeshcollisionsource_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
    INCLUDE_REGEX "/SIRMeshCollisionSource[^/]*\\.cpp$" ALLOW_EMPTY)
sir_add_discovered_library(SIRMeshCollisionSource SIR::MeshCollisionSource _sir_sirmeshcollisionsource_sources)
sir_target_usage_scope(_sir_meshcollisionsource_scope SIRMeshCollisionSource)
target_include_directories(SIRMeshCollisionSource ${_sir_meshcollisionsource_scope}
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRMeshCollisionSource ${_sir_meshcollisionsource_scope} cxx_std_17)
target_link_libraries(SIRMeshCollisionSource ${_sir_meshcollisionsource_scope} SIR::MeshCache)
sir_configure_owned_target(SIRMeshCollisionSource)

# Caller-owned BVH metadata is a derived CPU query structure over shared pinned
# source triangle geometry; no duplicate vertex or index allocation.
sir_discover_cpp(_sir_sirmeshcollisionbvh_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
    INCLUDE_REGEX "/SIRMeshCollisionBVH[^/]*\\.cpp$" ALLOW_EMPTY)
sir_add_discovered_library(SIRMeshCollisionBVH SIR::MeshCollisionBVH _sir_sirmeshcollisionbvh_sources)
sir_target_usage_scope(_sir_meshcollisionbvh_scope SIRMeshCollisionBVH)
target_include_directories(SIRMeshCollisionBVH ${_sir_meshcollisionbvh_scope}
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRMeshCollisionBVH ${_sir_meshcollisionbvh_scope} cxx_std_17)
target_link_libraries(SIRMeshCollisionBVH ${_sir_meshcollisionbvh_scope} SIR::MeshCollisionSource)
sir_configure_owned_target(SIRMeshCollisionBVH)

set_target_properties(
    SIRMesh SIRVGFramePlan SIRGRDGGeometryBridge SIRCommonGeometryQueries
    SIRVGContracts SIRMeshPackSchema SIRMeshGRDGSource SIRMeshCollisionSource
    SIRMeshCollisionBVH PROPERTIES FOLDER "SIREngine/Mesh")
