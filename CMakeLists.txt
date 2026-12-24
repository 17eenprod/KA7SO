cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(WavyLab VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(WavyLab
  COMPANY_NAME "17een Productions"
  PLUGIN_MANUFACTURER_CODE Svnt
  PLUGIN_CODE Wvlb
  FORMATS VST3 AU
  NEEDS_MIDI_INPUT TRUE
  PRODUCT_NAME "KAISO")
target_sources(WavyLab PRIVATE Source/Plugin.cpp)
juce_add_binary_data(KaisoArt SOURCES Assets/skin.jpg)
target_compile_definitions(WavyLab PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(WavyLab PRIVATE KaisoArt juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
