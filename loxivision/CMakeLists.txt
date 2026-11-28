# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 Loxive
cmake_minimum_required(VERSION 3.22)
project(vst1 VERSION 0.16.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(vst1
    COMPANY_NAME "Loxi"
    PLUGIN_MANUFACTURER_CODE Lxio
    PLUGIN_CODE Lxvn
    FORMATS VST3 Standalone
    PRODUCT_NAME "loxivision"
    NEEDS_MIDI_INPUT TRUE
    IS_SYNTH FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(vst1 PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/HostFrame.cpp)

target_compile_definitions(vst1 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(vst1 PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_opengl
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)






