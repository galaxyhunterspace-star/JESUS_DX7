cmake_minimum_required(VERSION 3.22)
project(FM6 VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(FM6
    COMPANY_NAME "GH7"
    PLUGIN_MANUFACTURER_CODE Fm6m
    PLUGIN_CODE Fm6a
    FORMATS VST3 Standalone
    PRODUCT_NAME "GH7"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth)

file(GLOB MSFA_SRC CONFIGURE_DEPENDS Source/msfa/*.cc)
target_sources(FM6 PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Fm6Engine.cpp Source/AnalogEngine.cpp ${MSFA_SRC})
target_include_directories(FM6 PRIVATE Source Source/msfa)
target_compile_definitions(FM6 PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0 _USE_MATH_DEFINES)
target_link_libraries(FM6 PRIVATE
    juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Optional developer test (cmake -DFM6_BUILD_TESTS=ON): audio smoke test + editor snapshot
option(FM6_BUILD_TESTS "Build the snapshot/smoke test" OFF)
if(FM6_BUILD_TESTS)
    juce_add_console_app(FM6SnapshotTest PRODUCT_NAME "FM6SnapshotTest")
    target_sources(FM6SnapshotTest PRIVATE Tests/SnapshotTest.cpp
        Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Fm6Engine.cpp Source/AnalogEngine.cpp ${MSFA_SRC})
    target_include_directories(FM6SnapshotTest PRIVATE Source Source/msfa)
    target_compile_definitions(FM6SnapshotTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1 _USE_MATH_DEFINES)
    target_link_libraries(FM6SnapshotTest PRIVATE
        juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
