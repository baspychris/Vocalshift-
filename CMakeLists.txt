cmake_minimum_required(VERSION 3.22)
project(VocalShift VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(VocalShift
    PLUGIN_MANUFACTURER_CODE Vshf
    PLUGIN_CODE Vs01
    FORMATS VST3
    PRODUCT_NAME "Vocal Shift")
target_sources(VocalShift PRIVATE Plugin.cpp)
target_compile_definitions(VocalShift PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(VocalShift PRIVATE juce::juce_audio_processors juce::juce_audio_utils)
