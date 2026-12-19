cmake_minimum_required(VERSION 3.28)

project(Clepsy
    VERSION 0.1.0
    DESCRIPTION "Native Windows alarms, countdowns and stopwatches with media-control integration"
    LANGUAGES CXX)

# CMake builds the timer engine and its tests. The WinUI 3 app (src/app) is an MSBuild
# project, Clepsy.sln, since the XAML compiler and C++/WinRT tooling are MSBuild-only;
# it compiles src/core directly. scripts/build.ps1 builds both.

if(NOT MSVC)
    message(FATAL_ERROR "Clepsy targets MSVC (cl.exe). Run from a VS developer shell: scripts/dev-shell.ps1")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(clepsy_warnings INTERFACE)
target_compile_options(clepsy_warnings INTERFACE /W4 /permissive- /utf-8 /Zc:__cplusplus /EHsc /bigobj)
target_compile_definitions(clepsy_warnings INTERFACE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)

# ---- core: platform-independent timer engine (unit-tested) -----------------
add_library(clepsy_core STATIC
    src/core/Format.cpp
    src/core/Timer.cpp
    src/core/TimerEngine.cpp)
target_include_directories(clepsy_core PUBLIC src)
target_link_libraries(clepsy_core PUBLIC clepsy_warnings)

# ---- tests -----------------------------------------------------------------
include(CTest)
if(BUILD_TESTING)
    add_executable(clepsy_core_tests tests/core_tests.cpp)
    target_link_libraries(clepsy_core_tests PRIVATE clepsy_core)
    add_test(NAME core COMMAND clepsy_core_tests)
endif()
