# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 Loxive
cmake_minimum_required(VERSION 3.22)
project(loxisatu VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
# JUCE is downloaded automatically. To reuse a local JUCE 8.0.6 checkout instead, configure with
# -DFETCHCONTENT_SOURCE_DIR_JUCE=<path to JUCE>
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(loxisatu
    COMPANY_NAME "Loxi"
    PLUGIN_MANUFACTURER_CODE Lxio
    PLUGIN_CODE Lxst
    FORMATS VST3 Standalone
    PRODUCT_NAME "loxisatu"
    NEEDS_MIDI_INPUT TRUE
    IS_SYNTH FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(loxisatu PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_compile_definitions(loxisatu PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(loxisatu PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)




