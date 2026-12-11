cmake_minimum_required(VERSION 3.25)

project(earth_siege_2
    VERSION 0.1.0
    DESCRIPTION "Clean-room EarthSiege 2 engine rebuild"
    LANGUAGES CXX
)

include(CTest)

option(ES2_BUILD_APP "Build the SDL3 application" ON)
if(ES2_BUILD_APP)
    find_package(SDL3 REQUIRED CONFIG)
endif()

add_library(es2_core
    src/core/AssetPaths.cpp
    src/core/BinaryReader.cpp
    src/core/Config.cpp
    src/core/GameStateManager.cpp
    src/core/RuntimeAssetSetup.cpp
    src/core/VfsLegalGate.cpp
    src/core/VolArchive.cpp
    src/core/VolFileSystem.cpp
    src/parser/DbmBitmap.cpp
    src/parser/DplPalette.cpp
    src/parser/DtsAnimation.cpp
    src/parser/DtsShape.cpp
    src/parser/DtsObjectStream.cpp
    src/parser/MformsTable.cpp
    src/render/DtsWireframePreview.cpp
    src/render/PalettedBitmap.cpp
    src/sim/ArenaSimulation.cpp
)
target_include_directories(es2_core PUBLIC src)
target_compile_features(es2_core PUBLIC cxx_std_20)

if(ES2_BUILD_APP)
    add_executable(earth_siege_2
        src/main.cpp
        src/ui/PrototypeAssets.cpp
        src/ui/PrototypeRuntime.cpp
        src/ui/PrototypeViews.cpp
    )
    target_link_libraries(earth_siege_2 PRIVATE es2_core SDL3::SDL3)
endif()

if(MSVC)
    target_compile_options(es2_core PRIVATE /W4 /permissive-)
    if(ES2_BUILD_APP)
        target_compile_options(earth_siege_2 PRIVATE /W4 /permissive-)
    endif()
else()
    target_compile_options(es2_core PRIVATE -Wall -Wextra -Wpedantic)
    if(ES2_BUILD_APP)
        target_compile_options(earth_siege_2 PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

if(BUILD_TESTING)
    add_executable(es2_core_tests tests/CoreTests.cpp)
    target_link_libraries(es2_core_tests PRIVATE es2_core)
    if(MSVC)
        target_compile_options(es2_core_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(es2_core_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME es2_core_tests COMMAND es2_core_tests)
endif()
