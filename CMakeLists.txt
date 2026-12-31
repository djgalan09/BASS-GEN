cmake_minimum_required(VERSION 3.22)
project(BassGenDJGalan VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(FetchContent)
FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.8 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(juce)
juce_add_plugin(BassGen
    PRODUCT_NAME "BassGen DJ Galan"
    COMPANY_NAME "DJ Galan"
    PLUGIN_MANUFACTURER_CODE Djga
    PLUGIN_CODE Bsgn
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    VST3_CATEGORIES Instrument Generator)
target_sources(BassGen PRIVATE Plugin.cpp)
target_compile_definitions(BassGen PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(BassGen PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
