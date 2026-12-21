# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2023-2027 Noah Van Til
option(SIR_WITH_SDL3 "Build the SDL3 window/input backend" ON)
option(SIR_PREFER_NATIVE_WINDOW "Prefer native windowing over SDL3 in Auto mode" OFF)
set(SIR_SDL3_SOURCE_DIR "${PROJECT_SOURCE_DIR}/ThirdParty/SDL3" CACHE PATH "Path to unmodified SDL3 3.4.22 source")
if(SIR_WITH_SDL3)
    if(NOT TARGET SDL3::SDL3-static)
        if(NOT EXISTS "${SIR_SDL3_SOURCE_DIR}/CMakeLists.txt")
            message(FATAL_ERROR "SDL3 enabled but its source is absent. Set SIR_SDL3_SOURCE_DIR or disable SIR_WITH_SDL3.")
        endif()
        block(SCOPE_FOR VARIABLES)
            set(SDL_SHARED OFF)
            set(SDL_STATIC ON)
            set(SDL_TESTS OFF)
            set(SDL_TEST_LIBRARY OFF)
            set(SDL_EXAMPLES OFF)
            add_subdirectory("${SIR_SDL3_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/ThirdParty/SDL3" EXCLUDE_FROM_ALL)
        endblock()
    endif()
    if(NOT TARGET SDL3::SDL3-static)
        message(FATAL_ERROR "SDL3 enabled but SDL3::SDL3-static is unavailable")
    endif()
    target_sources(SIRCore PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/Window/SIRNativeWindowDriverSDL.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/Input/SIRNativeInputDriverSDL.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/Shared/SIRSDLEventTranslator.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/Rendering/SIRNativeRenderingContextSDL.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/Rendering/SIRNativeRenderingContextGLSDL.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/Rendering/SIRNativeRenderingContextVKSDL.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/Rendering/SIRNativeRenderingContextD3DSDL.cpp")
    target_link_libraries(SIRCore PRIVATE SDL3::SDL3-static)
    target_compile_definitions(SIRCore PUBLIC SIR_PLATFORM_SDL_AVAILABLE=1)
endif()
if(SIR_PREFER_NATIVE_WINDOW)
    target_compile_definitions(SIRCore PUBLIC SIR_PREFER_NATIVE_WINDOW=1)
endif()
