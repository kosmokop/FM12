cmake_minimum_required(VERSION 3.22)

project(FM12Drums VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Formats to build. JUCE skips formats the platform can't build (e.g. AU on Windows).
set(FM12_FORMATS "VST3;Standalone" CACHE STRING "Plugin formats: VST3, AU, Standalone")
set(FM12_JUCE_DIR "" CACHE PATH "Local JUCE checkout (empty = ./JUCE if present, else download JUCE 8.0.9)")
option(FM12_BUILD_RENDER_TOOL "Build the offline demo renderer (no JUCE needed)" ON)

#-------------------------------------------------------------------------------
# JUCE
if(FM12_JUCE_DIR)
    add_subdirectory("${FM12_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

#-------------------------------------------------------------------------------
# The plugin
juce_add_plugin(FM12Drums
    COMPANY_NAME "Alien Enterprise"
    PLUGIN_MANUFACTURER_CODE Alen        # match your other Alien Enterprise plugins
    PLUGIN_CODE Fm12
    FORMATS ${FM12_FORMATS}
    PRODUCT_NAME "FM12 Drums"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum)

target_sources(FM12Drums
    PRIVATE
        Source/PluginProcessor.cpp
        Source/dsp/FMDrumEngine.cpp)

target_include_directories(FM12Drums PRIVATE Source)

target_compile_definitions(FM12Drums
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

if("Standalone" IN_LIST FM12_FORMATS)
    set(FM12_JUCE_MODULES juce::juce_audio_utils)
else()
    set(FM12_JUCE_MODULES juce::juce_audio_processors)
endif()

target_link_libraries(FM12Drums
    PRIVATE
        ${FM12_JUCE_MODULES}
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

#-------------------------------------------------------------------------------
# Offline renderer: plays the factory kits through the engine into WAV files
if(FM12_BUILD_RENDER_TOOL)
    add_executable(fm12_render tools/render_demo.cpp Source/dsp/FMDrumEngine.cpp)
    target_include_directories(fm12_render PRIVATE Source)
endif()

#-------------------------------------------------------------------------------
# Headless processor tests (off by default): cmake -DFM12_BUILD_TESTS=ON
option(FM12_BUILD_TESTS "Build headless processor tests" OFF)

if(FM12_BUILD_TESTS)
    juce_add_console_app(fm12_tests PRODUCT_NAME "fm12_tests")
    target_sources(fm12_tests
        PRIVATE
            tests/ProcessorTest.cpp
            Source/PluginProcessor.cpp
            Source/dsp/FMDrumEngine.cpp)
    target_include_directories(fm12_tests PRIVATE Source)
    target_compile_definitions(fm12_tests
        PRIVATE
            "JucePlugin_Name=\"FM12 Drums\""
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0)
    target_link_libraries(fm12_tests
        PRIVATE
            juce::juce_audio_processors
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
