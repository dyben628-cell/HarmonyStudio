cmake_minimum_required(VERSION 3.22)
project(HarmonyStudio VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(HarmonyStudio
    PRODUCT_NAME "Harmony Studio"
    COMPANY_NAME "Joseph Tineo"
    PLUGIN_MANUFACTURER_CODE Jtin
    PLUGIN_CODE Hrst
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx "Pitch Shift")

juce_add_binary_data(HarmonyAssets SOURCES Resources/singer.jpg)
target_sources(HarmonyStudio PRIVATE Source/PluginProcessor.cpp Source/GUI/PluginEditor.cpp)
target_compile_definitions(HarmonyStudio PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(HarmonyStudio PRIVATE HarmonyAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)

enable_testing()
add_executable(engine_test Tests/engine_test.cpp)
add_test(NAME engine COMMAND engine_test)
