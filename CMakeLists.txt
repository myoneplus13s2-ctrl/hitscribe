cmake_minimum_required(VERSION 3.22)
project(HitScribe VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(HITSCRIBE_BUILD_TESTS "Build the offline test harness" OFF)

# Use a local JUCE checkout if present, otherwise download it.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(HITSCRIBE_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/dsp/Inserts.cpp
    Source/dsp/SampleLoader.cpp
    Source/dsp/LinkBus.cpp
    Source/dsp/Focus.cpp
    Source/dsp/MidiFileExport.cpp
    Source/ui/LookAndFeel.cpp
    Source/ui/Panels.cpp
    Source/ui/MixerPanel.cpp
)

juce_add_plugin(HitScribe
    COMPANY_NAME "HitScribe Audio"
    PLUGIN_MANUFACTURER_CODE Htsc
    PLUGIN_CODE Hsc1
    FORMATS VST3 Standalone
    PRODUCT_NAME "HitScribe"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Analyzer
    VERSION 1.0.0)

target_sources(HitScribe PRIVATE ${HITSCRIBE_SOURCES})

set(HITSCRIBE_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_compile_definitions(HitScribe PUBLIC ${HITSCRIBE_DEFS})

target_link_libraries(HitScribe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(HITSCRIBE_BUILD_TESTS)
    juce_add_console_app(HitScribeTest PRODUCT_NAME "HitScribeTest")
    target_sources(HitScribeTest PRIVATE tests/TestMain.cpp ${HITSCRIBE_SOURCES})
    target_compile_definitions(HitScribeTest PRIVATE ${HITSCRIBE_DEFS} HITSCRIBE_TEST=1
        JucePlugin_Build_Standalone=0)
    target_link_libraries(HitScribeTest PRIVATE
        juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
