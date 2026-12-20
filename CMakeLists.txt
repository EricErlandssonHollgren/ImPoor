cmake_minimum_required(VERSION 3.22)

project(ImPoor VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE is pulled in as a git submodule pinned to a reviewed release.
# Run `git submodule update --init` after cloning.
add_subdirectory(external/JUCE)

juce_add_plugin(ImPoor
    COMPANY_NAME                "ImPoor Audio"
    PRODUCT_NAME                "ImPoor"
    BUNDLE_ID                   "com.impoor.synth"
    PLUGIN_MANUFACTURER_CODE    ImPr
    PLUGIN_CODE                 ImP1
    FORMATS                     VST3 Standalone
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Instrument Synth
    # Copying into C:\Program Files\Common Files\VST3 needs admin rights,
    # so it is left to the user (see README).
    COPY_PLUGIN_AFTER_BUILD     FALSE)

target_sources(ImPoor PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/Presets.cpp
    Source/dsp/Wavetables.cpp
    Source/dsp/Voice.cpp
    Source/dsp/SynthEngine.cpp
    Source/dsp/Effects.cpp
    Source/gui/ImPoorLookAndFeel.cpp
    Source/gui/Panels.cpp
    Source/gui/ModLinks.cpp)

target_include_directories(ImPoor PRIVATE Source)

target_compile_definitions(ImPoor PUBLIC
    # Keep the plugin offline: no web views, no curl, no splash/analytics.
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

# Offline test: renders every factory preset and checks the output.
option(IMPOOR_BUILD_TESTS "Build the offline render test" ON)
if(IMPOOR_BUILD_TESTS)
    juce_add_console_app(ImPoorRenderTest PRODUCT_NAME "ImPoorRenderTest")
    target_sources(ImPoorRenderTest PRIVATE tests/RenderTest.cpp)
    target_include_directories(ImPoorRenderTest PRIVATE Source)
    target_link_libraries(ImPoorRenderTest PRIVATE ImPoor juce::juce_audio_formats juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    target_compile_definitions(ImPoorRenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
endif()

# Only the modules the synth actually needs.
target_link_libraries(ImPoor
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
