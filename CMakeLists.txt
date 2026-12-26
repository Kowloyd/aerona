cmake_minimum_required(VERSION 3.22)

# Universal macOS binary by default; override with -DCMAKE_OSX_ARCHITECTURES=arm64 for faster local builds.
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
endif()
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS")

project(AERONA VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(AERONA_BUILD_PLUGIN "Build the JUCE plugin and standalone" ON)
option(AERONA_COPY         "Copy finished plugins to the user's plugin folders" OFF)
option(AERONA_BUILD_TESTS  "Build the automated tests" ON)
option(AERONA_MINIMAL_X11  "Linux: build without ALSA, XRandR, Xinerama and Xcursor headers" OFF)
set(AERONA_JUCE_PATH "" CACHE PATH "Existing JUCE 8 checkout (empty: download)")

# ---------------------------------------------------------------- framework-free instrument core
add_library(aerona_core STATIC
    Source/Core/AudioEngine.cpp
    Source/Core/ParameterManager.cpp
    Source/Engines/Air/AirEngine.cpp
    Source/Engines/Morph/MorphEngine.cpp
    Source/Engines/Reed/ReedEngine.cpp
    Source/Presets/FactoryPresets.cpp
    Source/Presets/Randomizer.cpp
    ThirdParty/Monolith/src/SuperSawEngine.cpp)
target_include_directories(aerona_core PUBLIC Source ThirdParty/Monolith/include)
set_target_properties(aerona_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(aerona_core PRIVATE /W4 /wd4244 /wd4305 /wd4456 /wd4457 /O2 /utf-8 /bigobj)
    target_compile_definitions(aerona_core PUBLIC NOMINMAX _USE_MATH_DEFINES)
else()
    target_compile_options(aerona_core PRIVATE -Wall -Wextra -O3 -fno-math-errno -fno-trapping-math)
endif()

# ---------------------------------------------------------------- plugin
if(AERONA_BUILD_PLUGIN)
    if(AERONA_JUCE_PATH)
        add_subdirectory("${AERONA_JUCE_PATH}" JUCE EXCLUDE_FROM_ALL)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW ON)
        FetchContent_MakeAvailable(JUCE)
    endif()

    set(AERONA_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND AERONA_FORMATS AU)
    endif()

    juce_add_plugin(AERONA
        COMPANY_NAME "AERONA"
        BUNDLE_ID com.aerona.instrument
        PLUGIN_MANUFACTURER_CODE Aern
        PLUGIN_CODE Aer1
        FORMATS ${AERONA_FORMATS}
        PRODUCT_NAME "AERONA"
        DESCRIPTION "Hybrid accordion-inspired synthesizer"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES Instrument Synth
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "AERONA can process a mono input in its MORPH engine."
        COPY_PLUGIN_AFTER_BUILD ${AERONA_COPY})

    juce_add_binary_data(aerona_assets NAMESPACE Assets SOURCES
        Resources/GrenzeGotisch-Medium.ttf Resources/Grenze-Medium.ttf Resources/Grenze-Bold.ttf)
    set_target_properties(aerona_assets PROPERTIES POSITION_INDEPENDENT_CODE ON)

    target_sources(AERONA PRIVATE
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/PluginEditor.cpp
        Source/Presets/PresetManager.cpp)

    target_compile_definitions(AERONA PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_MODAL_LOOPS_PERMITTED=$<BOOL:${AERONA_BUILD_TESTS}> JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0 JUCE_STRICT_REFCOUNTEDPOINTER=1)
    if(AERONA_MINIMAL_X11)
        target_compile_definitions(AERONA PUBLIC JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
    endif()

    target_link_libraries(AERONA
        PRIVATE aerona_core aerona_assets juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------- tests
if(AERONA_BUILD_TESTS)
    enable_testing()
    foreach(name DSPTests VoiceTests ParameterTests)
        add_executable(${name} Tests/${name}.cpp)
        target_link_libraries(${name} PRIVATE aerona_core)
        add_test(NAME ${name} COMMAND ${name})
        set_tests_properties(${name} PROPERTIES TIMEOUT 900)
    endforeach()
    if(AERONA_BUILD_PLUGIN)
        # Loads the finished VST3 binary the way a DAW does.
        juce_add_console_app(HostTests PRODUCT_NAME "HostTests")
        target_sources(HostTests PRIVATE Tests/HostTests.cpp)
        target_compile_definitions(HostTests PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
            $<$<BOOL:${AERONA_MINIMAL_X11}>:JUCE_ALSA=0;JUCE_USE_XRANDR=0;JUCE_USE_XINERAMA=0;JUCE_USE_XCURSOR=0>)
        target_link_libraries(HostTests PRIVATE juce::juce_audio_processors juce::juce_audio_utils juce::juce_recommended_config_flags)
        add_dependencies(HostTests AERONA_VST3)
        add_test(NAME HostTests COMMAND HostTests "$<TARGET_FILE_DIR:AERONA_VST3>/../..")

        foreach(name PresetTests GuiSnapshots)
            juce_add_console_app(${name} PRODUCT_NAME "${name}")
            target_sources(${name} PRIVATE Tests/${name}.cpp)
            target_include_directories(${name} PRIVATE $<TARGET_PROPERTY:AERONA,INCLUDE_DIRECTORIES>)
            target_compile_definitions(${name} PRIVATE $<TARGET_PROPERTY:AERONA,COMPILE_DEFINITIONS>)
            target_link_libraries(${name} PRIVATE AERONA aerona_core aerona_assets)
            add_test(NAME ${name} COMMAND ${name})
        endforeach()
    endif()
endif()
