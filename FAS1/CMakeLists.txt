cmake_minimum_required(VERSION 3.24)
project(FAS1 VERSION 0.1.0 LANGUAGES CXX)

option(FAS1_BUILD_TESTS "Build portable core tests" ON)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_library(fas1_core STATIC
    src/core/ScalingMath.cpp
)
target_include_directories(fas1_core PUBLIC include)
target_compile_features(fas1_core PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(fas1_core PRIVATE /W4 /permissive- /EHsc /utf-8)
else()
    target_compile_options(fas1_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endif()

if(WIN32)
    add_executable(FAS1 WIN32
        src/app/FAS1App.cpp
        src/platform/WindowList.cpp
        src/platform/OutputWindow.cpp
        src/platform/Win32Util.cpp
        src/capture/DxgiDesktopCapture.cpp
        src/render/D3D11Upscaler.cpp
    )
    target_include_directories(FAS1 PRIVATE include src)
    target_compile_features(FAS1 PRIVATE cxx_std_20)
    target_compile_definitions(FAS1 PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
    target_link_libraries(FAS1 PRIVATE fas1_core d3d11 dxgi d3dcompiler dwmapi comctl32 psapi user32 gdi32)
    if(MSVC)
        target_compile_options(FAS1 PRIVATE /W4 /permissive- /EHsc /utf-8 /Zc:__cplusplus)
        target_link_options(FAS1 PRIVATE /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA)
    endif()
    add_custom_command(TARGET FAS1 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:FAS1>/assets/shaders"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/assets/shaders/upscale.hlsl"
            "$<TARGET_FILE_DIR:FAS1>/assets/shaders/upscale.hlsl"
        VERBATIM
    )
else()
    message(STATUS "FAS1 Windows GUI is only built on Windows. Building portable core and tests.")
endif()

if(FAS1_BUILD_TESTS)
    enable_testing()
    add_executable(FAS1CoreTests tests/CoreTests.cpp)
    target_link_libraries(FAS1CoreTests PRIVATE fas1_core)
    target_compile_features(FAS1CoreTests PRIVATE cxx_std_20)
    add_test(NAME FAS1CoreTests COMMAND FAS1CoreTests)
endif()
