cmake_minimum_required(VERSION 3.22)

project(CrayLdrMixBlueprint VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /MP /permissive- /Zc:__cplusplus)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

option(CRAY_BUILD_TESTS "Build CRAY LDR Mix Blueprint unit test suite" ON)
option(CRAY_BUILD_STANDALONE "Build Standalone application alongside VST3" ON)

# JUCE 8.0.6 resolution: use local JUCE_DIR if supplied, otherwise FetchContent
set(JUCE_DIR "" CACHE PATH "Optional path to local JUCE 8.0.6 checkout")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(STATUS "Using local JUCE from: ${JUCE_DIR}")
    add_subdirectory("${JUCE_DIR}" "${CMAKE_BINARY_DIR}/juce_build")
else()
    include(FetchContent)
    message(STATUS "Fetching JUCE 8.0.6 via FetchContent...")
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.6
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

set(CRAY_PLUGIN_FORMATS VST3)
if(CRAY_BUILD_STANDALONE)
    list(APPEND CRAY_PLUGIN_FORMATS Standalone)
endif()

juce_add_plugin(CrayLdrMixBlueprint
    COMPANY_NAME "CRAY LDR"
    COMPANY_WEBSITE "https://crayldr.audio"
    COMPANY_EMAIL "support@crayldr.audio"
    BUNDLE_ID "com.crayldr.mixblueprint"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE CrLd
    PLUGIN_CODE CrMb
    FORMATS ${CRAY_PLUGIN_FORMATS}
    PRODUCT_NAME "CRAY LDR MIX BLUEPRINT"
    VST3_CATEGORIES "Analyzer|Tools"
)

juce_generate_juce_header(CrayLdrMixBlueprint)

set(CRAY_CORE_SOURCES
    Source/Common/MusicalRole.cpp
    Source/Common/GenreProfile.cpp
    Source/DSP/KWeightingFilter.cpp
    Source/DSP/SpectralBandAnalyzer.cpp
    Source/DSP/ChannelDspAnalyzer.cpp
    Source/Engine/AnalysisEngine.cpp
    Source/Balance/GenreProfileDatabase.cpp
    Source/Balance/ProfileManager.cpp
    Source/Balance/BalanceEngine.cpp
)

set(CRAY_PLUGIN_SOURCES
    Source/Plugin/PluginProcessor.cpp
    Source/Plugin/PluginEditor.cpp
    Source/UI/AdvancedPanel.cpp
)

add_library(CrayLdrMixBlueprintCore STATIC ${CRAY_CORE_SOURCES})
target_include_directories(CrayLdrMixBlueprintCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)
target_link_libraries(CrayLdrMixBlueprintCore PUBLIC
    juce::juce_audio_basics
    juce::juce_audio_processors
    juce::juce_core
    juce::juce_dsp
)
target_compile_definitions(CrayLdrMixBlueprintCore PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_sources(CrayLdrMixBlueprint PRIVATE ${CRAY_PLUGIN_SOURCES})
target_include_directories(CrayLdrMixBlueprint PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)
target_link_libraries(CrayLdrMixBlueprint PRIVATE
    CrayLdrMixBlueprintCore
    juce::juce_audio_utils
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

if(CRAY_BUILD_TESTS)
    enable_testing()
    add_executable(CrayLdrMixBlueprintTests
        Tests/ArchitectureTests.cpp
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/PluginEditor.cpp
        Source/UI/AdvancedPanel.cpp
    )
    target_include_directories(CrayLdrMixBlueprintTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
    )
    target_link_libraries(CrayLdrMixBlueprintTests PRIVATE
        CrayLdrMixBlueprintCore
        juce::juce_audio_utils
        juce::juce_gui_basics
        juce::juce_gui_extra
    )
    target_compile_definitions(CrayLdrMixBlueprintTests PRIVATE
        JucePlugin_Name="CRAY LDR MIX BLUEPRINT"
        JucePlugin_Manufacturer="CRAY LDR"
        JucePlugin_VersionString="0.1.0"
        JucePlugin_IsSynth=0
        JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0
        JucePlugin_IsMidiEffect=0
    )
    add_test(NAME ArchitectureTests COMMAND CrayLdrMixBlueprintTests)

    add_executable(CrayLdrDspTests
        Tests/DspAnalyzerTests.cpp
    )
    target_include_directories(CrayLdrDspTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
    )
    target_link_libraries(CrayLdrDspTests PRIVATE
        CrayLdrMixBlueprintCore
    )
    add_test(NAME DspAnalyzerTests COMMAND CrayLdrDspTests)

    add_executable(CrayLdrBalanceTests
        Tests/BalanceEngineTests.cpp
    )
    target_include_directories(CrayLdrBalanceTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
    )
    target_link_libraries(CrayLdrBalanceTests PRIVATE
        CrayLdrMixBlueprintCore
    )
    add_test(NAME BalanceEngineTests COMMAND CrayLdrBalanceTests)
endif()
