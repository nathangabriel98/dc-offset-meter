cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal Binary")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(DCOffsetMeter VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: use a local checkout if JUCE_DIR is given, otherwise download it.
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(DCOffsetMeter
    PRODUCT_NAME "DC Offset Meter"
    COMPANY_NAME "NG Tools"
    BUNDLE_ID "com.ngtools.dcoffsetmeter"
    PLUGIN_MANUFACTURER_CODE Ngtl
    PLUGIN_CODE Dcom
    FORMATS VST3
    VST3_CATEGORIES Fx Analyzer
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION})

target_sources(DCOffsetMeter PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(DCOffsetMeter PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(DCOffsetMeter
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Unit test of the DSP (no JUCE dependency)
option(DCOM_BUILD_TESTS "Build DSP unit test" ON)
if(DCOM_BUILD_TESTS)
    add_executable(dcmeter_test tests/test_dcmeter.cpp)
    target_include_directories(dcmeter_test PRIVATE Source)
endif()

# Offline GUI render for screenshots (development only)
option(DCOM_BUILD_GUI_RENDER "Build offline GUI render tool" OFF)
if(DCOM_BUILD_GUI_RENDER)
    juce_add_console_app(render_gui PRODUCT_NAME "render_gui")
    target_sources(render_gui PRIVATE tests/render_gui.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(render_gui PRIVATE Source)
    target_compile_definitions(render_gui PRIVATE JucePlugin_Name="DC Offset Meter" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(render_gui PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
