cmake_minimum_required(VERSION 3.22)

project(ACNA_WVNDER VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(WVNDER
    COMPANY_NAME "ACNA Audio"
    BUNDLE_ID "audio.acna.wvnder"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Acna
    PLUGIN_CODE AcWv
    FORMATS VST3 Standalone
    PRODUCT_NAME "ACNA WVNDER"
    DESCRIPTION "Simulation-driven poly synth"
    PLUGIN_CATEGORY "Instrument"
    VST3_CATEGORIES "Instrument"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    )
juce_generate_juce_header(WVNDER)

target_sources(WVNDER PRIVATE
    Source/PluginProcessor.cpp
    Source/Engine/Model.cpp
    Source/Engine/Motion.cpp
    Source/Dsp/Synth.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/Widgets.cpp
    Source/UI/VisualTools.cpp
    Source/UI/ImmanenceEditor.cpp)

target_include_directories(WVNDER PRIVATE Source)

target_compile_definitions(WVNDER PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

target_link_libraries(WVNDER PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

if (MSVC)
    target_compile_options(WVNDER PRIVATE /MP /bigobj /utf-8)
endif()
