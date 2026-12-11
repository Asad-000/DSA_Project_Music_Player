cmake_minimum_required(VERSION 3.16)

project(MusicPlayer VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

file(GLOB ALGORITHM_HEADERS CONFIGURE_DEPENDS src/algorithms/*.h)
file(GLOB STRUCTURE_HEADERS CONFIGURE_DEPENDS src/structures/*.h)

add_library(musiccore STATIC
    src/core/MusicCore.cpp
    src/core/MusicCore.h
    src/core/Song.h
    ${ALGORITHM_HEADERS}
    ${STRUCTURE_HEADERS}
)

target_include_directories(musiccore PUBLIC
    src/core
    src/structures
    src/algorithms
)

# Core tests
option(BUILD_TESTS "Build the core tests" ON)

if(BUILD_TESTS)
    enable_testing()

    add_executable(core_tests
        tests/test_core.cpp
    )

    target_link_libraries(core_tests PRIVATE musiccore)

    add_test(NAME core_tests COMMAND core_tests)
endif()

# Qt application
find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia)

qt_add_executable(SpotifyLikePlayer
    src/gui/main.cpp
    src/gui/MainWindow.h
    src/gui/MainWindow.cpp
    src/gui/MetadataScanner.h
    src/gui/MetadataScanner.cpp
)

target_link_libraries(SpotifyLikePlayer PRIVATE
    musiccore
    Qt6::Widgets
    Qt6::Multimedia
)

set_target_properties(SpotifyLikePlayer PROPERTIES
    WIN32_EXECUTABLE ON
)