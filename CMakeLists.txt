cmake_minimum_required(VERSION 3.16)
project(YetAnotherAudioEditor VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(YAEE_BUILD_GUI "Build the Qt desktop interface" ON)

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
        )
        target_link_libraries(yet-another-audio-editor PRIVATE Qt${YAEE_QT_VERSION}::Widgets)
    else()
        message(WARNING "Qt Widgets was not found; the GUI target will not be built.")
    endif()
endif()
