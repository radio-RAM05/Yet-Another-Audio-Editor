cmake_minimum_required(VERSION 3.16)
project(YetAnotherAudioEditor VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(YAEE_BUILD_GUI "Build the Qt desktop interface" ON)

add_library(yaee_core
    src/audio/AudioBuffer.cpp
    src/audio/AudioBuffer.h
    src/audio/EditorEngine.cpp
    src/audio/EditorEngine.h
    src/audio/WavFile.cpp
    src/audio/WavFile.h
)
target_include_directories(yaee_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

if(YAEE_BUILD_GUI)
    find_package(Qt6 COMPONENTS Widgets QUIET)
    if(NOT Qt6_FOUND)
        find_package(Qt5 COMPONENTS Widgets QUIET)
    endif()

    if(Qt6_FOUND)
        set(YAEE_QT_VERSION 6)
    elseif(Qt5_FOUND)
        set(YAEE_QT_VERSION 5)
    endif()

    if(YAEE_QT_VERSION)
        set(CMAKE_AUTOMOC ON)
        add_executable(yet-another-audio-editor
            src/main.cpp
            src/MainWindow.cpp
            src/MainWindow.h
            src/WaveformWidget.cpp
            src/WaveformWidget.h
        )
        target_link_libraries(yet-another-audio-editor PRIVATE yaee_core Qt${YAEE_QT_VERSION}::Widgets)
    else()
        message(WARNING "Qt Widgets was not found; the GUI target will not be built.")
    endif()
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(yaee_tests tests/AudioTests.cpp)
    target_link_libraries(yaee_tests PRIVATE yaee_core)
    add_test(NAME yaee_tests COMMAND yaee_tests)
endif()
