cmake_minimum_required(VERSION 3.16)
project(MagicTilesDSA LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use an installed SFML if there is one; otherwise download and build
# SFML 2.6.1 automatically (needs internet the first time).
find_package(SFML 2.6 COMPONENTS graphics window system audio QUIET)
if(NOT SFML_FOUND)
    include(FetchContent)
    # Build SFML statically so the .exe runs without extra DLL files.
    set(BUILD_SHARED_LIBS OFF)
    # Download the release ZIP directly, so Git does not need to be
    # installed or on the PATH for the first build to work.
    FetchContent_Declare(SFML
        URL https://github.com/SFML/SFML/archive/refs/tags/2.6.1.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(SFML)
endif()

add_executable(MagicTiles src/main.cpp)
target_link_libraries(MagicTiles PRIVATE sfml-graphics sfml-window sfml-system sfml-audio)
if(NOT SFML_FOUND)
    target_compile_definitions(MagicTiles PRIVATE SFML_STATIC)
endif()

# SFML's audio module needs openal32.dll next to the .exe on Windows,
# even when SFML itself is built statically. Copy it from the SFML
# download if it is there (no-op on Linux/macOS or installed SFML).
if(WIN32 AND NOT SFML_FOUND AND EXISTS "${sfml_SOURCE_DIR}/extlibs/bin/x64/openal32.dll")
    add_custom_command(TARGET MagicTiles POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${sfml_SOURCE_DIR}/extlibs/bin/x64/openal32.dll"
                $<TARGET_FILE_DIR:MagicTiles>)
endif()

# Keep the font next to the executable so the game finds it.
add_custom_command(TARGET MagicTiles POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:MagicTiles>/assets)

# Data-structure unit tests and CEP benchmark (no SFML needed).
add_executable(dsa_tests tests/test_dsa.cpp)
target_include_directories(dsa_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)

add_executable(dsa_benchmark benchmarks/benchmark.cpp)
target_include_directories(dsa_benchmark PRIVATE ${CMAKE_SOURCE_DIR}/src)

