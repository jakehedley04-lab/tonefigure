# ToneFigure - reference matching audio plugin (VST3, Windows x64)
cmake_minimum_required(VERSION 3.22)

# Static MSVC runtime (/MT) so the plugin needs no Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(ToneFigure VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(TONEFIGURE_BUILD_TESTS "Build the offline analysis test program" OFF)

# ---------------------------------------------------------------------------
# JUCE - fetched automatically. To use a local copy instead, configure with
#   -DFETCHCONTENT_SOURCE_DIR_JUCE=C:/path/to/JUCE
# ---------------------------------------------------------------------------
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ToneFigure
    PRODUCT_NAME              "ToneFigure"
    COMPANY_NAME              "ToneFigure"
    BUNDLE_ID                 "com.tonefigure.tonefigure"
    PLUGIN_MANUFACTURER_CODE  Tnfg
    PLUGIN_CODE               Tfg1
    FORMATS                   VST3
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD   FALSE
    VST3_CATEGORIES           Fx Analyzer EQ
    DESCRIPTION               "Reference track tone matcher")

file(GLOB_RECURSE TONEFIGURE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h)
target_sources(ToneFigure PRIVATE ${TONEFIGURE_SOURCES})
target_include_directories(ToneFigure PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)

target_compile_definitions(ToneFigure PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1      # MP3 decoding on every platform
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=1
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(ToneFigure
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(ToneFigure PRIVATE /bigobj /MP)
endif()

# ---------------------------------------------------------------------------
# Optional: console test program that runs the analysis on synthetic audio.
# ---------------------------------------------------------------------------
if(TONEFIGURE_BUILD_TESTS)
    juce_add_console_app(ToneFigureTests PRODUCT_NAME "ToneFigureTests")
    file(GLOB TONEFIGURE_TEST_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/Tests/AnalysisTests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/Analysis/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/Common/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/DSP/*.cpp)
    target_sources(ToneFigureTests PRIVATE ${TONEFIGURE_TEST_SOURCES})
    target_include_directories(ToneFigureTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
    target_compile_definitions(ToneFigureTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1)
    target_link_libraries(ToneFigureTests PRIVATE
        juce::juce_audio_formats juce::juce_dsp juce::juce_audio_basics juce::juce_data_structures
        juce::juce_recommended_config_flags)

    # Host-style harness that links the real plugin code (processor + editor)
    juce_add_console_app(ToneFigureHarness PRODUCT_NAME "ToneFigureHarness")
    target_sources(ToneFigureHarness PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Tests/PluginHarness.cpp)
    target_include_directories(ToneFigureHarness PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source
        $<TARGET_PROPERTY:ToneFigure,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ToneFigureHarness PRIVATE $<TARGET_PROPERTY:ToneFigure,COMPILE_DEFINITIONS> JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(ToneFigureHarness PRIVATE ToneFigure juce::juce_recommended_config_flags)
endif()
