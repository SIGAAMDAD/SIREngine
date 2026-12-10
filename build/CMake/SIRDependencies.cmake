# Every third-party dependency is opt-in. Core and Launcher do not
# inherit vendor libraries until the owning engine system needs them.
if(SIR_WITH_EASTL)
    foreach(sirDependency IN ITEMS EASTL EABase EAAssert)
        if(NOT EXISTS "${PROJECT_SOURCE_DIR}/ThirdParty/${sirDependency}/CMakeLists.txt")
            message(FATAL_ERROR
                "Missing ThirdParty/${sirDependency}; run git submodule update --init ThirdParty/${sirDependency}")
        endif()
    endforeach()

    set(CMAKE_POLICY_VERSION_MINIMUM "3.5" CACHE STRING "EA dependency compatibility" FORCE)
    set(FETCHCONTENT_SOURCE_DIR_EABASE "${PROJECT_SOURCE_DIR}/ThirdParty/EABase"
        CACHE PATH "Pinned EABase" FORCE)
    set(EASTL_BUILD_TESTS OFF CACHE BOOL "EASTL upstream tests" FORCE)
    set(EASTL_BUILD_BENCHMARK OFF CACHE BOOL "EASTL upstream benchmarks" FORCE)
    add_subdirectory(ThirdParty/EASTL "${PROJECT_BINARY_DIR}/eastl")
endif()

if(SIR_WITH_MESHOPTIMIZER)
    if(NOT EXISTS "${PROJECT_SOURCE_DIR}/ThirdParty/meshoptimizer/CMakeLists.txt")
        message(FATAL_ERROR
            "Missing meshoptimizer source; run git submodule update --init ThirdParty/meshoptimizer")
    endif()
    set(MESHOPT_BUILD_DEMO OFF CACHE BOOL "meshoptimizer demo" FORCE)
    set(MESHOPT_BUILD_GLTFPACK OFF CACHE BOOL "meshoptimizer gltfpack" FORCE)
    set(MESHOPT_BUILD_SHARED_LIBS OFF CACHE BOOL "Static meshoptimizer" FORCE)
    set(MESHOPT_INSTALL OFF CACHE BOOL "Do not install vendored meshoptimizer" FORCE)
    add_subdirectory(ThirdParty/meshoptimizer "${PROJECT_BINARY_DIR}/meshoptimizer")
    add_library(SIRMeshOptimizer INTERFACE)
    add_library(SIR::MeshOptimizer ALIAS SIRMeshOptimizer)
    target_link_libraries(SIRMeshOptimizer INTERFACE meshoptimizer)
endif()

# Asset system dependencies
if(SIR_WITH_TINYOBJLOADER)
    if(NOT EXISTS "${PROJECT_SOURCE_DIR}/ThirdParty/tinyobjloader/CMakeLists.txt")
        message(FATAL_ERROR
            "Missing tinyobjloader source; run git submodule update --init ThirdParty/tinyobjloader")
    endif()
    add_subdirectory(ThirdParty/tinyobjloader "${PROJECT_BINARY_DIR}/tinyobjloader")
    add_library(SIRTinyObjLoader INTERFACE)
    add_library(SIR::TinyObjLoader ALIAS SIRTinyObjLoader)
    target_link_libraries(SIRTinyObjLoader INTERFACE tinyobjloader)
endif()

if(SIR_WITH_FASTGLTF)
    if(NOT EXISTS "${PROJECT_SOURCE_DIR}/ThirdParty/fastgltf/CMakeLists.txt")
        message(FATAL_ERROR
            "Missing fastgltf source; run git submodule update --init ThirdParty/fastgltf")
    endif()
    set(FASTGLTF_ENABLE_TESTS OFF CACHE BOOL "fastgltf tests" FORCE)
    set(FASTGLTF_ENABLE_EXAMPLES OFF CACHE BOOL "fastgltf examples" FORCE)
    set(FASTGLTF_ENABLE_DOCS OFF CACHE BOOL "fastgltf docs" FORCE)
    set(FASTGLTF_COMPILE_AS_CPP20 OFF CACHE BOOL "fastgltf C++20" FORCE)
    add_subdirectory(ThirdParty/fastgltf "${PROJECT_BINARY_DIR}/fastgltf")
    add_library(SIRFastGLTF INTERFACE)
    add_library(SIR::FastGLTF ALIAS SIRFastGLTF)
    target_link_libraries(SIRFastGLTF INTERFACE fastgltf)
endif()

if(SIR_WITH_UFBX)
    if(NOT EXISTS "${PROJECT_SOURCE_DIR}/ThirdParty/ufbx")
        message(FATAL_ERROR
            "Missing ufbx source; run git submodule update --init ThirdParty/ufbx")
    endif()
    # ufbx is single-header, no CMakeLists - just add include directory
    add_library(SIRUfbx INTERFACE)
    add_library(SIR::Ufbx ALIAS SIRUfbx)
    target_include_directories(SIRUfbx INTERFACE "${PROJECT_SOURCE_DIR}/ThirdParty/ufbx")
endif()

if(SIR_WITH_FREETYPE)
    if(NOT EXISTS "${PROJECT_SOURCE_DIR}/ThirdParty/FreeType/CMakeLists.txt")
        message(FATAL_ERROR
            "Missing FreeType source; run git submodule update --init ThirdParty/FreeType")
    endif()
    add_subdirectory(ThirdParty/FreeType "${PROJECT_BINARY_DIR}/freetype")
    add_library(SIRFreeType INTERFACE)
    add_library(SIR::FreeType ALIAS SIRFreeType)
    target_link_libraries(SIRFreeType INTERFACE freetype)
endif()

if(SIR_WITH_HARFBUZZ)
    if(NOT EXISTS "${PROJECT_SOURCE_DIR}/ThirdParty/HarfBuzz/CMakeLists.txt")
        message(FATAL_ERROR
            "Missing HarfBuzz source; run git submodule update --init ThirdParty/HarfBuzz")
    endif()
    add_subdirectory(ThirdParty/HarfBuzz "${PROJECT_BINARY_DIR}/harfbuzz")
    add_library(SIRHarfBuzz INTERFACE)
    add_library(SIR::HarfBuzz ALIAS SIRHarfBuzz)
    target_link_libraries(SIRHarfBuzz INTERFACE harfbuzz)
endif()

if(SIR_WITH_MSDFGEN)
    if(NOT EXISTS "${PROJECT_SOURCE_DIR}/ThirdParty/msdfgen")
        message(FATAL_ERROR
            "Missing msdfgen source; run git submodule update --init ThirdParty/msdfgen")
    endif()
    # msdfgen is header-only with FreeType dependency
    add_library(SIRMSDFGen INTERFACE)
    add_library(SIR::MSDFGen ALIAS SIRMSDFGen)
    target_include_directories(SIRMSDFGen INTERFACE "${PROJECT_SOURCE_DIR}/ThirdParty/msdfgen")
    target_link_libraries(SIRMSDFGen INTERFACE SIR::FreeType)
endif()

# Google testing and profiling are opt-in host tooling. They must not
# become transitive requirements of the shipping Core or Launcher.
if(SIR_WITH_GOOGLETEST)
    if(NOT SIR_BUILD_TESTS)
        message(FATAL_ERROR "SIR_WITH_GOOGLETEST requires SIR_BUILD_TESTS=ON")
    endif()
    if(NOT EXISTS "${PROJECT_SOURCE_DIR}/ThirdParty/GoogleTest/CMakeLists.txt")
        message(FATAL_ERROR
            "Missing GoogleTest; run git submodule update --init ThirdParty/GoogleTest")
    endif()
    set(BUILD_GMOCK OFF CACHE BOOL "Do not build GoogleMock" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "Do not install vendor test library" FORCE)
    set(gtest_build_tests OFF CACHE BOOL "Do not build vendor GoogleTest tests" FORCE)
    set(gtest_build_samples OFF CACHE BOOL "Do not build vendor GoogleTest samples" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL "Match host MSVC runtime" FORCE)
    add_subdirectory(ThirdParty/GoogleTest "${PROJECT_BINARY_DIR}/googletest" EXCLUDE_FROM_ALL)
endif()

if(SIR_WITH_GOOGLE_BENCHMARK)
    if(NOT EXISTS "${PROJECT_SOURCE_DIR}/ThirdParty/GoogleBenchmark/CMakeLists.txt")
        message(FATAL_ERROR
            "Missing Google Benchmark; run git submodule update --init ThirdParty/GoogleBenchmark")
    endif()
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "Disable vendor benchmark tests" FORCE)
    set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "Disable vendor GoogleTest dependency" FORCE)
    set(BENCHMARK_ENABLE_WERROR OFF CACHE BOOL "Disable vendor warning-as-error" FORCE)
    set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "Disable vendor installation" FORCE)
    set(BENCHMARK_ENABLE_DOXYGEN OFF CACHE BOOL "Disable vendor docs" FORCE)
    set(BENCHMARK_DOWNLOAD_DEPENDENCIES OFF CACHE BOOL "Use pinned local sources only" FORCE)
    add_subdirectory(ThirdParty/GoogleBenchmark "${PROJECT_BINARY_DIR}/googlebenchmark" EXCLUDE_FROM_ALL)
endif()
