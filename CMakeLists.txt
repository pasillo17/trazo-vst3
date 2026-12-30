cmake_minimum_required(VERSION 3.22)
project(FACON VERSION 0.23.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE se baja solo en la primera compilacion (necesita internet esa vez).
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.12
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# GAUCHO PLUGINS - FACON, HECHO EN ARGENTINA. Sin acento en
# ninguna parte (el acento se veia corrupto en Ableton). Manufacturer/plugin code
# estables desde V1: el UID VST3 sale de esos codigos, no del
# nombre, asi los proyectos de Ableton siguen abriendo el plugin.
juce_add_plugin(FACON
    COMPANY_NAME "GAUCHO PLUGINS"
    PLUGIN_MANUFACTURER_CODE Trzo
    PLUGIN_CODE Trz1
    FORMATS VST3 Standalone
    PRODUCT_NAME "FACON"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Serif display V18 embebida: Playfair Display (SIL OFL 1.1,
# licencia en Assets/PlayfairDisplay-OFL.txt). Solo logo/titulos.
juce_add_binary_data(FaconAssets SOURCES Assets/PlayfairDisplay.ttf)

target_sources(FACON PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/GauchoLookAndFeel.h)

target_compile_definitions(FACON PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(FACON
    PRIVATE
        FaconAssets
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Prueba del motor DSP sin JUCE (opcional): cmake --build build --target trazo_dsp_test
add_executable(trazo_dsp_test Tests/dsp_test.cpp)
target_include_directories(trazo_dsp_test PRIVATE Source)
