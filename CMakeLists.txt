cmake_minimum_required(VERSION 3.16)
project(YetAnotherAudioEditor VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(YAEE_BUILD_GUI "Build the Qt desktop interface" ON)
option(YAEE_ENABLE_MP3 "Enable MP3 import and export" ON)
option(YAEE_ENABLE_AUDIO_DEVICES "Enable audio device enumeration" ON)
option(YAEE_ENABLE_VST3 "Enable VST3 plugin hosting" OFF)
set(VST3_SDK_PATH "" CACHE PATH "Path to the Steinberg VST3 SDK")

add_library(yaee_core
    src/audio/AudioBuffer.cpp
    src/audio/AudioBuffer.h
    src/audio/AudioDevices.h
    src/audio/RecordEngine.h
    src/audio/PlaybackEngine.h
    src/audio/EditorEngine.cpp
    src/audio/EditorEngine.h
    src/audio/Compressor.cpp
    src/audio/Compressor.h
    src/audio/GraphicEq.cpp
    src/audio/GraphicEq.h
    src/audio/HardLimiter.cpp
    src/audio/HardLimiter.h
    src/audio/Limiter.cpp
    src/audio/Limiter.h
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

if(YAEE_ENABLE_VST3)
    if(NOT VST3_SDK_PATH)
        message(WARNING "VST3 support is disabled because VST3_SDK_PATH was not provided.")
    elseif(NOT EXISTS "${VST3_SDK_PATH}/pluginterfaces/base/funknown.h"
            OR NOT EXISTS "${VST3_SDK_PATH}/public.sdk/source/vst/hosting/module.h")
        message(WARNING "VST3 support is disabled because VST3_SDK_PATH does not contain the VST3 SDK.")
    else()
        set(VST3_SDK_ROOT "${VST3_SDK_PATH}")
        set(YAEE_VST3_SOURCES
            src/vst/Vst3Host.cpp
            src/vst/Vst3EditorView.cpp
            src/vst/Vst3EditorView.h
            ${VST3_SDK_ROOT}/base/source/baseiids.cpp
            ${VST3_SDK_ROOT}/base/source/fbuffer.cpp
            ${VST3_SDK_ROOT}/base/source/fdebug.cpp
            ${VST3_SDK_ROOT}/base/source/fdynlib.cpp
            ${VST3_SDK_ROOT}/base/source/fobject.cpp
            ${VST3_SDK_ROOT}/base/source/fstreamer.cpp
            ${VST3_SDK_ROOT}/base/source/fstring.cpp
            ${VST3_SDK_ROOT}/base/source/timer.cpp
            ${VST3_SDK_ROOT}/base/source/updatehandler.cpp
            ${VST3_SDK_ROOT}/base/thread/source/fcondition.cpp
            ${VST3_SDK_ROOT}/base/thread/source/flock.cpp
            ${VST3_SDK_ROOT}/pluginterfaces/base/conststringtable.cpp
            ${VST3_SDK_ROOT}/pluginterfaces/base/coreiids.cpp
            ${VST3_SDK_ROOT}/pluginterfaces/base/funknown.cpp
            ${VST3_SDK_ROOT}/pluginterfaces/base/ustring.cpp
            ${VST3_SDK_ROOT}/public.sdk/source/common/commoniids.cpp
            ${VST3_SDK_ROOT}/public.sdk/source/common/commonstringconvert.cpp
            ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/connectionproxy.cpp
            ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/eventlist.cpp
            ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/hostclasses.cpp
            ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/module.cpp
            ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/parameterchanges.cpp
            ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/pluginterfacesupport.cpp
            ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/processdata.cpp
            ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/plugprovider.cpp
            ${VST3_SDK_ROOT}/public.sdk/source/vst/utility/stringconvert.cpp
            ${VST3_SDK_ROOT}/public.sdk/source/vst/vstinitiids.cpp
        )
        if(WIN32)
            list(APPEND YAEE_VST3_SOURCES
                ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/module_win32.cpp
                ${VST3_SDK_ROOT}/public.sdk/source/common/threadchecker_win32.cpp
            )
        elseif(APPLE)
            enable_language(OBJCXX)
            list(APPEND YAEE_VST3_SOURCES
                ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/module_mac.mm
                ${VST3_SDK_ROOT}/public.sdk/source/common/threadchecker_mac.mm
            )
        else()
            list(APPEND YAEE_VST3_SOURCES
                ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/module_linux.cpp
                ${VST3_SDK_ROOT}/public.sdk/source/common/threadchecker_linux.cpp
            )
        endif()

        add_library(yaee_vst3 STATIC ${YAEE_VST3_SOURCES})
        target_include_directories(yaee_vst3 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${VST3_SDK_ROOT})
        target_compile_features(yaee_vst3 PUBLIC cxx_std_17)
        target_compile_definitions(yaee_vst3 PUBLIC YAEE_HAS_VST3=1)
        target_compile_definitions(yaee_vst3 PRIVATE
            $<$<CONFIG:Debug>:DEVELOPMENT=1>
            $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
        )
        target_link_libraries(yaee_vst3 PUBLIC yaee_core ${CMAKE_DL_LIBS})
        if(WIN32)
            target_link_libraries(yaee_vst3 PUBLIC shell32 ole32)
        elseif(APPLE)
            target_link_libraries(yaee_vst3 PUBLIC "-framework CoreFoundation")
        else()
            find_package(Threads REQUIRED)
            target_link_libraries(yaee_vst3 PUBLIC Threads::Threads)
        endif()
        set(YAEE_HAS_VST3 ON)
    endif()
endif()

if(YAEE_BUILD_GUI)
    set(YAEE_QT_COMPONENTS Widgets Concurrent)
    find_package(Qt6 COMPONENTS ${YAEE_QT_COMPONENTS} QUIET)
    if(NOT Qt6_FOUND)
        find_package(Qt5 COMPONENTS ${YAEE_QT_COMPONENTS} QUIET)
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
            src/AppSettingsDialog.cpp
            src/AppSettingsDialog.h
            src/DawWindow.cpp
            src/DawWindow.h
            src/EffectDialogs.cpp
            src/EffectDialogs.h
            src/FileListWidget.cpp
            src/FileListWidget.h
            src/HoverPopupButton.cpp
            src/HoverPopupButton.h
            src/LimiterDialog.cpp
            src/LimiterDialog.h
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
        target_link_libraries(yet-another-audio-editor PRIVATE yaee_core Qt${YAEE_QT_VERSION}::Widgets Qt${YAEE_QT_VERSION}::Concurrent)
        if(YAEE_HAS_VST3)
            target_sources(yet-another-audio-editor PRIVATE
                src/Vst3PluginDialog.cpp
                src/Vst3PluginDialog.h
            )
            target_link_libraries(yet-another-audio-editor PRIVATE yaee_vst3)
        endif()
    else()
        message(WARNING "Qt Widgets and the required Qt components were not found; the GUI target will not be built.")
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
    if(YAEE_HAS_VST3)
        add_executable(yaee_vst3_tests tests/Vst3HostTests.cpp)
        target_link_libraries(yaee_vst3_tests PRIVATE yaee_vst3)
        add_test(NAME yaee_vst3_tests COMMAND yaee_vst3_tests)
    endif()
endif()
