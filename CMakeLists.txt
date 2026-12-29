cmake_minimum_required(VERSION 3.16)
project(YetAnotherAudioEditor VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(YAEE_BUILD_GUI "Build the Qt desktop interface" ON)
option(YAEE_ENABLE_MP3 "Enable MP3 import and export" ON)
option(YAEE_ENABLE_AUDIO_DEVICES "Enable audio device enumeration" ON)

add_library(yaee_core
    src/audio/AudioBuffer.cpp
    src/audio/AudioBuffer.h
    src/audio/AudioDevices.h
    src/audio/RecordEngine.h
    src/audio/PlaybackEngine.h
    src/audio/EditorEngine.cpp
    src/audio/EditorEngine.h
    src/audio/Mp3File.h
    src/audio/WavFile.cpp
    src/audio/WavFile.h
    src/daw/Session.cpp
    src/daw/Session.h
)
target_include_directories(yaee_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

if(YAEE_ENABLE_MP3)
    find_path(MPG123_INCLUDE_DIR NAMES mpg123.h)
    find_library(MPG123_LIBRARY NAMES mpg123)
    find_path(LAME_INCLUDE_DIR NAMES lame/lame.h)
    find_library(LAME_LIBRARY NAMES mp3lame)

    if(MPG123_INCLUDE_DIR AND MPG123_LIBRARY AND LAME_INCLUDE_DIR AND LAME_LIBRARY)
        target_sources(yaee_core PRIVATE src/audio/Mp3File.cpp)
        target_include_directories(yaee_core PRIVATE ${MPG123_INCLUDE_DIR} ${LAME_INCLUDE_DIR})
        target_link_libraries(yaee_core PUBLIC ${MPG123_LIBRARY} ${LAME_LIBRARY})
        target_compile_definitions(yaee_core PUBLIC YAEE_HAS_MP3=1)
    else()
        message(WARNING "MP3 support is disabled because mpg123 or LAME was not found. Install libmpg123-dev and libmp3lame-dev to enable it.")
    endif()
endif()

if(YAEE_ENABLE_AUDIO_DEVICES)
    find_path(PORTAUDIO_INCLUDE_DIR NAMES portaudio.h)
    find_library(PORTAUDIO_LIBRARY NAMES portaudio)

    if(PORTAUDIO_INCLUDE_DIR AND PORTAUDIO_LIBRARY)
        target_sources(yaee_core PRIVATE src/audio/AudioDevices.cpp src/audio/RecordEngine.cpp src/audio/PlaybackEngine.cpp)
        target_include_directories(yaee_core PRIVATE ${PORTAUDIO_INCLUDE_DIR})
        target_link_libraries(yaee_core PUBLIC ${PORTAUDIO_LIBRARY})
        target_compile_definitions(yaee_core PUBLIC YAEE_HAS_PORTAUDIO=1)
    else()
        message(WARNING "Audio device enumeration is disabled because PortAudio was not found.")
    endif()
endif()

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
            src/DawWindow.cpp
            src/DawWindow.h
            src/ClipLane.cpp
            src/ClipLane.h
            src/MainWindow.cpp
            src/MainWindow.h
            src/TimelineRuler.cpp
            src/TimelineRuler.h
            src/VuMeterWidget.cpp
            src/VuMeterWidget.h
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
    add_executable(yaee_session_tests tests/SessionTests.cpp)
    target_link_libraries(yaee_session_tests PRIVATE yaee_core)
    add_test(NAME yaee_session_tests COMMAND yaee_session_tests)
endif()
