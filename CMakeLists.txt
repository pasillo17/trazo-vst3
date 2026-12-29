cmake_minimum_required(VERSION 3.22)
project(TRAZO VERSION 0.3.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE se baja solo en la primera compilacion (necesita internet esa vez).
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.12
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(TRAZO
    COMPANY_NAME "TRAZO"
    PLUGIN_MANUFACTURER_CODE Trzo
    PLUGIN_CODE Trz1
    FORMATS VST3 Standalone
    PRODUCT_NAME "TRAZO"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(TRAZO PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(TRAZO PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(TRAZO
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Prueba del motor DSP sin JUCE (opcional): cmake --build build --target trazo_dsp_test
add_executable(trazo_dsp_test Tests/dsp_test.cpp)
target_include_directories(trazo_dsp_test PRIVATE Source)
