cmake_minimum_required(VERSION 3.22)
project(Tame VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
set(TAME_JUCE_TAG "8.0.4" CACHE STRING "JUCE version")
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG ${TAME_JUCE_TAG}
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(FORMATS VST3)
if(APPLE)
    list(APPEND FORMATS AU)
endif()

juce_add_plugin(Tame
    COMPANY_NAME "Dietcoke audio"
    BUNDLE_ID "com.dietcokeaudio.tame"
    PRODUCT_NAME "Tame"
    PLUGIN_MANUFACTURER_CODE Dcka
    PLUGIN_CODE Tame
    FORMATS ${FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx|Dynamics|Mastering")

juce_add_binary_data(TameFonts SOURCES
    Resources/fonts/Inter-Light.otf
    Resources/fonts/Inter-Regular.otf
    Resources/fonts/Inter-Medium.otf
    Resources/fonts/Inter-SemiBold.otf)

target_sources(Tame PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Tame PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

if(MSVC)
    target_compile_options(Tame PRIVATE /utf-8)
endif()

target_link_libraries(Tame
    PRIVATE TameFonts juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(TAME_TESTS "Build offline test tools" OFF)
if(TAME_TESTS)
    juce_add_console_app(TameSnapshot PRODUCT_NAME "TameSnapshot")
    target_sources(TameSnapshot PRIVATE tests/snapshot.cpp)
    target_compile_definitions(TameSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(TameSnapshot PRIVATE Tame TameFonts juce::juce_audio_utils)
endif()
