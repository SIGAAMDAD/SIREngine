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
sir_discover_cpp(_sir_script_core ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Core")
sir_discover_cpp(_sir_script_language ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Language")
add_library(SIRScripting STATIC ${_sir_script_core} ${_sir_script_language})
# Validate canonical translation-unit identities before generating build rules.
include("${CMAKE_CURRENT_LIST_DIR}/SIRCheckUniqueSources.cmake")
sir_check_unique_scripting_sources(SIRScripting)
find_package(Threads REQUIRED)
add_library(SIR::Scripting ALIAS SIRScripting)
target_link_libraries(SIRScripting PUBLIC SIR::Core Threads::Threads)
target_include_directories(SIRScripting PUBLIC
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRScripting PUBLIC cxx_std_17)
sir_configure_owned_target(SIRScripting)

# Native worker process. Compiler backends are loaded dynamically; no LLVM
# or game scripting language dependency is linked into the engine runtime.
sir_discover_cpp(_sir_script_worker ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Worker")
add_executable(SIRScriptOptimizerWorker ${_sir_script_worker})
target_link_libraries(SIRScriptOptimizerWorker PRIVATE SIR::Scripting)
if(CMAKE_DL_LIBS)
    target_link_libraries(SIRScriptOptimizerWorker PRIVATE ${CMAKE_DL_LIBS})
endif()
sir_configure_owned_target(SIRScriptOptimizerWorker)

# The host-side cooker is independent of any optional LLVM or VM vendor SDK.
sir_discover_cpp(_sir_lang_cooker ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Tools"
    INCLUDE_REGEX "/[^/]*Cooker[^/]*\\.cpp$")
add_executable(SIRLangCooker ${_sir_lang_cooker})
target_link_libraries(SIRLangCooker PRIVATE SIR::Scripting)
sir_configure_owned_target(SIRLangCooker)

sir_discover_cpp(_sir_lang_runner ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Tools"
    INCLUDE_REGEX "/[^/]*Runner[^/]*\\.cpp$")
add_executable(SIRLangRunner ${_sir_lang_runner})
target_link_libraries(SIRLangRunner PRIVATE SIR::Scripting)
sir_configure_owned_target(SIRLangRunner)

set_target_properties(SIRScripting PROPERTIES FOLDER "SIREngine/Scripting")
set_target_properties(SIRScriptOptimizerWorker SIRLangCooker SIRLangRunner
    PROPERTIES FOLDER "SIREngine/Tools")
