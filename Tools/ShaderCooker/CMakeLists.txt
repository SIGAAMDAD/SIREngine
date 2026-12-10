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
# ShaderCooker is an offline host tool. No native renderer/device linkage.
sir_discover_cpp(_sir_shader_frontend_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
    RECURSE EXCLUDE_REGEX "/(CLI|Tests)/")
add_library(SIRShaderCookFrontend STATIC ${_sir_shader_frontend_sources})
add_library(SIR::ShaderCookFrontend ALIAS SIRShaderCookFrontend)
target_compile_features(SIRShaderCookFrontend PUBLIC cxx_std_17)
target_include_directories(SIRShaderCookFrontend PUBLIC
    "${PROJECT_SOURCE_DIR}"
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
if(COMMAND sir_configure_owned_target)
    sir_configure_owned_target(SIRShaderCookFrontend)
endif()

if(SIR_BUILD_TESTS)
    add_executable(SIRShaderFrontendTests Tests/SIRShaderFrontendTests.cpp)
    target_link_libraries(SIRShaderFrontendTests PRIVATE SIR::ShaderCookFrontend)
    add_test(NAME shader.cooker.frontend COMMAND SIRShaderFrontendTests)
    if(COMMAND sir_configure_owned_target)
        sir_configure_owned_target(SIRShaderFrontendTests)
    endif()
endif()

if(SIR_BUILD_TESTS)
    add_executable(SIRMaterialIRTests Tests/SIRMaterialIRTests.cpp)
    target_link_libraries(SIRMaterialIRTests PRIVATE SIR::ShaderCookFrontend)
    add_test(NAME shader.cooker.material-ir COMMAND SIRMaterialIRTests)
    sir_configure_owned_target(SIRMaterialIRTests)
endif()

if(SIR_BUILD_TESTS)
    add_executable(SIRMaterialIREmitterTests Tests/SIRMaterialIREmitterTests.cpp)
    target_link_libraries(SIRMaterialIREmitterTests PRIVATE SIR::ShaderCookFrontend)
    add_test(NAME shader.cooker.material-ir-emitter COMMAND SIRMaterialIREmitterTests)
    sir_configure_owned_target(SIRMaterialIREmitterTests)
endif()

if(SIR_BUILD_TESTS)
    add_executable(SIRGraphicsCookIntegrationTests Tests/SIRGraphicsCookIntegrationTests.cpp)
    target_link_libraries(SIRGraphicsCookIntegrationTests PRIVATE SIR::ShaderCookFrontend SIR::Graphics)
    add_test(NAME shader.cooker.graphics-integration COMMAND SIRGraphicsCookIntegrationTests)
    sir_configure_owned_target(SIRGraphicsCookIntegrationTests)
endif()

if(SIR_BUILD_TESTS)
    add_executable(SIRFixedRecipeCookerTests Tests/SIRFixedRecipeCookerTests.cpp)
    target_link_libraries(SIRFixedRecipeCookerTests PRIVATE SIR::ShaderCookFrontend)
    add_test(NAME shader.cooker.fixed-recipe COMMAND SIRFixedRecipeCookerTests)
    sir_configure_owned_target(SIRFixedRecipeCookerTests)
endif()

if(SIR_BUILD_TESTS)
    add_executable(SIRShaderArchiveTests Tests/SIRShaderArchiveTests.cpp)
    target_link_libraries(SIRShaderArchiveTests PRIVATE SIR::ShaderCookFrontend)
    add_test(NAME shader.cooker.archive COMMAND SIRShaderArchiveTests)
    sir_configure_owned_target(SIRShaderArchiveTests)
endif()

if(SIR_BUILD_TESTS)
    add_executable(SIRMaterialDerivativesTests Tests/Derivatives/SIRMaterialDerivativesTests.cpp)
    target_link_libraries(SIRMaterialDerivativesTests PRIVATE SIR::ShaderCookFrontend)
    add_test(NAME shader.cooker.derivatives COMMAND SIRMaterialDerivativesTests)
    sir_configure_owned_target(SIRMaterialDerivativesTests)
endif()

sir_discover_cpp(_sir_shader_cooker_cli_sources ROOT "${CMAKE_CURRENT_SOURCE_DIR}/CLI")
add_executable(SIRShaderCooker ${_sir_shader_cooker_cli_sources})
target_link_libraries(SIRShaderCooker PRIVATE SIR::ShaderCookFrontend)
if(COMMAND sir_configure_owned_target)
    sir_configure_owned_target(SIRShaderCooker)
endif()

if(SIR_BUILD_TESTS)
    add_executable(SIRMockDxc Tests/SIRMockDxc.cpp)
    add_test(NAME shader.cooker.cli
        COMMAND "${CMAKE_COMMAND}"
            "-DSIR_COOKER=$<TARGET_FILE:SIRShaderCooker>"
            "-DSIR_MOCK_COMPILER=$<TARGET_FILE:SIRMockDxc>"
            "-DSIR_FIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures"
            "-DSIR_OUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/CLITest"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/Tests/SIRShaderCookerCLITests.cmake")
    if(COMMAND sir_configure_owned_target)
        sir_configure_owned_target(SIRMockDxc)
    endif()
endif()

# Supply an explicit host DXC binary to activate genuine offline compiler tests.
# No DXC binary is bundled and no runtime compiler is added to the engine.
set(SIR_SHADER_DXC_EXECUTABLE "" CACHE FILEPATH "Pinned offline DXC executable for shader acceptance")
if(SIR_BUILD_TESTS AND NOT SIR_SHADER_DXC_EXECUTABLE STREQUAL "")
    find_program(SIR_SHADER_SPIRV_VAL NAMES spirv-val REQUIRED)
    find_program(SIR_SHADER_SPIRV_DIS NAMES spirv-dis REQUIRED)
    add_test(NAME shader.cooker.native-dxc
        COMMAND "${CMAKE_COMMAND}"
            "-DSIR_COOKER=$<TARGET_FILE:SIRShaderCooker>"
            "-DSIR_DXC=${SIR_SHADER_DXC_EXECUTABLE}"
            "-DSIR_FIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures"
            "-DSIR_OUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/NativeDXCTest"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/Tests/SIRShaderCookerNativeDXCTests.cmake")
    add_executable(SIRMaterialIREmitterDxcFixture Tests/SIRMaterialIREmitterDxcFixture.cpp)
    target_link_libraries(SIRMaterialIREmitterDxcFixture PRIVATE SIR::ShaderCookFrontend)
    if(COMMAND sir_configure_owned_target)
        sir_configure_owned_target(SIRMaterialIREmitterDxcFixture)
    endif()
    add_test(NAME shader.cooker.material-ir-native-dxc
        COMMAND "${CMAKE_COMMAND}"
            "-DSIR_EMITTER_FIXTURE=$<TARGET_FILE:SIRMaterialIREmitterDxcFixture>"
            "-DSIR_DXC=${SIR_SHADER_DXC_EXECUTABLE}"
            "-DSIR_SPIRV_VAL=${SIR_SHADER_SPIRV_VAL}"
            "-DSIR_SPIRV_DIS=${SIR_SHADER_SPIRV_DIS}"
            "-DSIR_OUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/MaterialIRNativeDXCTest"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/Tests/SIRMaterialIREmitterNativeDXCTests.cmake")

endif()

# An explicit host slangc binary activates genuine Vulkan acceptance tests.
set(SIR_SHADER_SLANG_EXECUTABLE "" CACHE FILEPATH "Pinned offline slangc executable for Vulkan shader acceptance")
if(SIR_BUILD_TESTS AND NOT SIR_SHADER_SLANG_EXECUTABLE STREQUAL "")
    find_program(SIR_SHADER_SPIRV_VAL NAMES spirv-val REQUIRED)
    find_program(SIR_SHADER_SPIRV_DIS NAMES spirv-dis REQUIRED)
    add_test(NAME shader.cooker.native-slang
        COMMAND "${CMAKE_COMMAND}"
            "-DSIR_COOKER=$<TARGET_FILE:SIRShaderCooker>"
            "-DSIR_SLANG=${SIR_SHADER_SLANG_EXECUTABLE}"
            "-DSIR_SPIRV_VAL=${SIR_SHADER_SPIRV_VAL}"
            "-DSIR_SPIRV_DIS=${SIR_SHADER_SPIRV_DIS}"
            "-DSIR_FIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/Tests/Fixtures"
            "-DSIR_OUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/NativeSlangTest"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/Tests/SIRShaderCookerNativeSlangTests.cmake")
endif()
