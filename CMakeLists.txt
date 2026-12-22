# H4ND LINK (SWTD AUDIO) - the plugin (VST3, AU on the Mac, LV2 on Linux) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DH4ND_JUCE_DIR=/path/to/JUCE). The version is the number in VERSION.
# The H4ND app itself (the camera, the show) is the web page in web/, published on GitHub Pages.
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project(),
# and MSVC is not known yet there, so check WIN32. Otherwise hosts with an older runtime DLL fail to scan it.
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" H4ND_VERSION LIMIT_COUNT 1)
string(STRIP "${H4ND_VERSION}" H4ND_VERSION)
project(H4ND VERSION ${H4ND_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(H4ND_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(H4ND_JUCE_DIR)
    add_subdirectory(${H4ND_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

# H4ND_LOCAL_TEST: the VST3 alone, without ALSA, JACK or the X extensions (a build machine without them)
set(H4ND_FORMATS VST3 Standalone)
if(H4ND_LOCAL_TEST)
    set(H4ND_FORMATS VST3)
endif()
if(APPLE)
    list(APPEND H4ND_FORMATS AU)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT H4ND_LOCAL_TEST)
    list(APPEND H4ND_FORMATS LV2)
endif()

# (the effect: no app of its own - it needs a track)
set(H4ND_FX_FORMATS ${H4ND_FORMATS})
list(REMOVE_ITEM H4ND_FX_FORMATS Standalone)

juce_add_plugin(H4ndLink
    PRODUCT_NAME "H4ND LINK"
    COMPANY_NAME "SWTD AUDIO"
    BUNDLE_ID "com.swtdaudio.h4ndlink"
    LV2URI "https://github.com/swtdr34mz-afk/H4ND"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE H4nd
    FORMATS ${H4ND_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Generator
    AU_MAIN_TYPE kAudioUnitType_MusicDevice)

juce_add_binary_data(H4ndData SOURCES
    fonts/FiraSans-SemiBold.ttf
    fonts/FiraSans-Bold.ttf
    fonts/BarlowCondensed-Bold.ttf)

set(H4ND_SOURCES
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/Presets.cpp
    src/LinkServer.cpp
    src/ui/Panel.cpp
    src/ui/Render.cpp)
target_sources(H4ndLink PRIVATE ${H4ND_SOURCES})
target_include_directories(H4ndLink PRIVATE core src)

set(H4ND_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
if(H4ND_LOCAL_TEST)
    list(APPEND H4ND_DEFS JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0)
endif()
target_compile_definitions(H4ndLink PUBLIC ${H4ND_DEFS})

# (the panel is GUI code: GCC needs ages to optimise it at -O3; -O2 is plenty for it, the pictures are made on all cores)
target_link_libraries(H4ndLink PRIVATE
    H4ndData
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(H4ndLink PUBLIC juce::juce_recommended_lto_flags)
endif()

# ---- H4ND FX, the effect: the hand on any track, no MIDI, no routing
juce_add_plugin(H4ndFx
    PRODUCT_NAME "H4ND FX"
    COMPANY_NAME "SWTD AUDIO"
    BUNDLE_ID "com.swtdaudio.h4ndfx"
    LV2URI "https://github.com/swtdr34mz-afk/H4ND/fx"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE H4fx
    FORMATS ${H4ND_FX_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Filter
    AU_MAIN_TYPE kAudioUnitType_Effect)
set(H4ND_FX_SOURCES src/fx/FxProcessor.cpp src/fx/FxEditor.cpp src/LinkServer.cpp)
target_sources(H4ndFx PRIVATE ${H4ND_FX_SOURCES})
target_include_directories(H4ndFx PRIVATE core src common)
target_compile_definitions(H4ndFx PUBLIC ${H4ND_DEFS})
target_link_libraries(H4ndFx PRIVATE
    H4ndData
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(H4ndFx PUBLIC juce::juce_recommended_lto_flags)
endif()

# a picture of the editor, the processor's self test and the film's frames, without a window (tools/snapshot.cpp):
#   -DH4ND_SNAPSHOT=ON
option(H4ND_SNAPSHOT "build H4ndShot, the editor's picture and the self test" OFF)
if(H4ND_SNAPSHOT)
    juce_add_console_app(H4ndShot PRODUCT_NAME "H4ndShot")
    target_sources(H4ndShot PRIVATE tools/snapshot.cpp ${H4ND_SOURCES})
    target_include_directories(H4ndShot PRIVATE core src)
    target_compile_definitions(H4ndShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0 JucePlugin_VersionString="${H4ND_VERSION}" JucePlugin_Name="H4ND LINK"
        JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
    target_link_libraries(H4ndShot PRIVATE H4ndData juce::juce_audio_utils juce::juce_recommended_config_flags)
    # H4ndFxShot: the same for H4ND FX (tools/fxshot.cpp)
    juce_add_console_app(H4ndFxShot PRODUCT_NAME "H4ndFxShot")
    target_sources(H4ndFxShot PRIVATE tools/fxshot.cpp ${H4ND_FX_SOURCES})
    target_include_directories(H4ndFxShot PRIVATE core src common)
    target_compile_definitions(H4ndFxShot PRIVATE H4ND_NO_FACTORY=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0 JucePlugin_VersionString="${H4ND_VERSION}" JucePlugin_Name="H4ND FX"
        JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
    target_link_libraries(H4ndFxShot PRIVATE H4ndData juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
