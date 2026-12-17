# =============================================================================
#  OSHTRO — CS-80 Reincarnation
#  Universal, platform-independent build script (Windows / macOS / Linux).
#
#  Targets
#    oshtro_core   : framework-free DSP engine, parameters, MIDI map, presets
#    oshtro_tests  : unit + integration tests (needs only a C++17 compiler)
#    oshtro_layout : tool that dumps the GUI layout (used for previews/docs)
#    OSHTRO        : JUCE plugin (VST3 / AU / Standalone) — needs JUCE
#
#  JUCE is located in this order:
#    -DOSHTRO_JUCE_DIR=/path/to/JUCE   (local checkout, recommended for offline builds)
#    otherwise FetchContent downloads JUCE ${OSHTRO_JUCE_TAG} from GitHub
# =============================================================================
cmake_minimum_required(VERSION 3.22)

project(OSHTRO VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
    # Universal binary (Intel + Apple Silicon) is selected at configure time:
    #   -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
endif()

option(OSHTRO_BUILD_PLUGIN "Build the JUCE plugin (VST3/AU/Standalone)" ON)
option(OSHTRO_BUILD_TESTS  "Build the unit/integration tests"        ON)
option(OSHTRO_SANITIZERS   "Build tests with ASan/UBSan (GCC/Clang)"  OFF)
set(OSHTRO_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout")
set(OSHTRO_JUCE_TAG "8.0.4" CACHE STRING "JUCE git tag used by FetchContent")

# -----------------------------------------------------------------------------
#  Core library (no JUCE)
# -----------------------------------------------------------------------------
add_library(oshtro_core STATIC
    Source/Parameters/ParameterDefs.cpp
    Source/DSP/Voices/Voice.cpp
    Source/Core/SynthEngine.cpp
    Source/MIDI/MidiCCMap.cpp
    Source/Presets/PresetManager.cpp
    Source/Presets/FactoryPresets.cpp
    Source/GUI/LayoutSpec.cpp
)
target_include_directories(oshtro_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Source)

if(MSVC)
    target_compile_options(oshtro_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(oshtro_core PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
endif()

# -----------------------------------------------------------------------------
#  Tests
# -----------------------------------------------------------------------------
if(OSHTRO_BUILD_TESTS)
    enable_testing()
    add_executable(oshtro_tests
        Tests/TestMain.cpp
        Tests/TestUtilities.cpp
        Tests/ParameterTests.cpp
        Tests/DspModuleTests.cpp
        Tests/EngineTests.cpp
        Tests/ParameterCoverageTests.cpp
        Tests/MidiAndPresetTests.cpp
        Tests/RealtimeTests.cpp
    )
    target_link_libraries(oshtro_tests PRIVATE oshtro_core)
    target_include_directories(oshtro_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Tests)
    add_test(NAME oshtro_tests COMMAND oshtro_tests)

    add_executable(oshtro_layout Tools/DumpLayout.cpp)
    target_link_libraries(oshtro_layout PRIVATE oshtro_core)

    if(OSHTRO_SANITIZERS AND NOT MSVC)
        foreach(t oshtro_core oshtro_tests oshtro_layout)
            target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${t} PRIVATE -fsanitize=address,undefined)
        endforeach()
    endif()
endif()

# -----------------------------------------------------------------------------
#  JUCE plugin
# -----------------------------------------------------------------------------
if(OSHTRO_BUILD_PLUGIN)
    if(OSHTRO_JUCE_DIR)
        add_subdirectory(${OSHTRO_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG        ${OSHTRO_JUCE_TAG}
            GIT_SHALLOW    ON)
        FetchContent_MakeAvailable(JUCE)
    endif()

    juce_add_plugin(OSHTRO
        COMPANY_NAME                "OSHTRO Audio"
        COMPANY_WEBSITE             "https://example.invalid"
        PLUGIN_MANUFACTURER_CODE    Oshr
        PLUGIN_CODE                 Os80
        PRODUCT_NAME                "OSHTRO"
        DESCRIPTION                 "Dual-layer polyphonic analog-modelling synthesizer"
        FORMATS                     VST3 AU Standalone
        IS_SYNTH                    TRUE
        NEEDS_MIDI_INPUT            TRUE
        NEEDS_MIDI_OUTPUT           FALSE
        IS_MIDI_EFFECT              FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COPY_PLUGIN_AFTER_BUILD     FALSE
        VST3_CATEGORIES             Instrument Synth
        AU_MAIN_TYPE                kAudioUnitType_MusicDevice)

    target_sources(OSHTRO PRIVATE
        Source/Plugin/PluginProcessor.cpp
        Source/GUI/PluginEditor.cpp
        Source/GUI/OshtroLookAndFeel.cpp
        Source/GUI/Components/VintageKnob.cpp
        Source/GUI/Components/BacklitButton.cpp
        Source/GUI/Components/PresetBar.cpp
        Source/GUI/Components/PanelComponents.cpp
    )

    target_compile_definitions(OSHTRO PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(OSHTRO
        PRIVATE
            oshtro_core
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_gui_extra
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()
