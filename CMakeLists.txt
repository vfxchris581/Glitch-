cmake_minimum_required (VERSION 3.22)

# 10.13 is the oldest macOS current Xcode can target. Every Intel Mac from 2015 on can run it or later.
set (CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set (CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

project (PLLGlitch VERSION 0.10.0 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_CXX_EXTENSIONS OFF)
set_property (GLOBAL PROPERTY USE_FOLDERS ON)

option (PLLGLITCH_BUILD_PLUGIN "Build the VST3 (needs JUCE)" ON)
option (PLLGLITCH_BUILD_TESTS "Build the tests and command-line tools" ON)
option (PLLGLITCH_BUILD_STANDALONE "Also build a standalone app, handy for trying the plugin without a DAW" OFF)
set (PLLGLITCH_JUCE_PATH "" CACHE PATH "Existing JUCE checkout to use instead of downloading one")

# --- DSP: plain C++, no JUCE -------------------------------------------------
add_library (pllglitch_dsp STATIC
    src/dsp/Chop.cpp src/dsp/Chop.h
    src/dsp/CircuitModel.cpp src/dsp/CircuitModel.h
    src/dsp/CircuitValues.h
    src/dsp/Curve.cpp src/dsp/Curve.h
    src/dsp/CurvePlayer.cpp src/dsp/CurvePlayer.h
    src/dsp/Denormals.h
    src/dsp/EffectChain.cpp src/dsp/EffectChain.h
    src/dsp/GlitchBehaviour.cpp src/dsp/GlitchBehaviour.h
    src/dsp/GlitchEngine.cpp src/dsp/GlitchEngine.h
    src/dsp/Halfband.cpp src/dsp/Halfband.h
    src/dsp/InputStage.cpp src/dsp/InputStage.h
    src/dsp/Parameters.h
    src/dsp/PhaseLockedLoop.cpp src/dsp/PhaseLockedLoop.h
    src/dsp/PlateReverb.cpp src/dsp/PlateReverb.h
    src/dsp/Transport.h)
target_include_directories (pllglitch_dsp PUBLIC src/dsp)
set_target_properties (pllglitch_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)
if (MSVC)
    target_compile_options (pllglitch_dsp PRIVATE /W4)
    target_compile_definitions (pllglitch_dsp PRIVATE NOMINMAX)
else()
    target_compile_options (pllglitch_dsp PRIVATE -Wall -Wextra -Wshadow)
endif()

if (PLLGLITCH_BUILD_TESTS)
    enable_testing()
    foreach (tool IN ITEMS "pllglitch-dsp-tests:tests/DspTests.cpp" "pllglitch-chain-tests:tests/ChainTests.cpp"
             "pllglitch-di-report:tests/DiReport.cpp" "pllglitch-render:tools/render.cpp")
        string (REPLACE ":" ";" pair ${tool})
        list (GET pair 0 name)
        list (GET pair 1 source)
        add_executable (${name} ${source})
        target_link_libraries (${name} PRIVATE pllglitch_dsp)
        if (MSVC)
            target_compile_definitions (${name} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
        endif()
    endforeach()
    add_test (NAME dsp COMMAND pllglitch-dsp-tests)
    add_test (NAME chain COMMAND pllglitch-chain-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/data)
endif()

if (NOT PLLGLITCH_BUILD_PLUGIN)
    return()
endif()

# --- JUCE, pinned ------------------------------------------------------------
if (PLLGLITCH_JUCE_PATH)
    add_subdirectory (${PLLGLITCH_JUCE_PATH} JUCE EXCLUDE_FROM_ALL)
else()
    include (FetchContent)
    FetchContent_Declare (JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a)   # 9.0.7
    FetchContent_MakeAvailable (JUCE)
endif()

set (formats VST3)
if (PLLGLITCH_BUILD_STANDALONE)
    list (APPEND formats Standalone)
endif()

juce_add_plugin (PLLGlitch
    PRODUCT_NAME "PLL Glitch"
    COMPANY_NAME "vfxchris581"
    BUNDLE_ID com.vfxchris581.pllglitch
    PLUGIN_MANUFACTURER_CODE Vfxc
    PLUGIN_CODE Pgl1
    FORMATS ${formats}
    VST3_CATEGORIES Fx Distortion "Pitch Shift"
    NEEDS_MIDI_INPUT TRUE
    IS_SYNTH FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources (PLLGlitch PRIVATE
    src/plugin/Controls.cpp src/plugin/Controls.h
    src/plugin/CurveEditor.cpp src/plugin/CurveEditor.h
    src/plugin/CurveStore.cpp src/plugin/CurveStore.h
    src/plugin/DesignerPage.cpp src/plugin/DesignerPage.h
    src/plugin/Displays.cpp src/plugin/Displays.h
    src/plugin/LookAndFeel.cpp src/plugin/LookAndFeel.h
    src/plugin/MidiLearn.cpp src/plugin/MidiLearn.h
    src/plugin/PluginEditor.cpp src/plugin/PluginEditor.h
    src/plugin/PluginParameters.cpp src/plugin/PluginParameters.h
    src/plugin/PluginProcessor.cpp src/plugin/PluginProcessor.h
    src/plugin/PresetManager.cpp src/plugin/PresetManager.h
    src/plugin/RhythmPage.cpp src/plugin/RhythmPage.h
    src/plugin/UndoHistory.h)

target_compile_definitions (PLLGlitch PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries (PLLGlitch
    PRIVATE pllglitch_dsp juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if (PLLGLITCH_BUILD_TESTS)
    juce_add_console_app (pllglitch-plugin-tests PRODUCT_NAME "pllglitch-plugin-tests")
    target_sources (pllglitch-plugin-tests PRIVATE tests/PluginTests.cpp)
    target_link_libraries (pllglitch-plugin-tests PRIVATE PLLGlitch pllglitch_dsp juce::juce_audio_utils)
    if (MSVC)
        target_compile_definitions (pllglitch-plugin-tests PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test (NAME plugin COMMAND pllglitch-plugin-tests)

    # Loads the built bundle from outside, like a DAW.
    juce_add_console_app (pllglitch-host-tests PRODUCT_NAME "pllglitch-host-tests")
    target_sources (pllglitch-host-tests PRIVATE tests/HostTests.cpp)
    target_compile_definitions (pllglitch-host-tests PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries (pllglitch-host-tests PRIVATE pllglitch_dsp juce::juce_audio_processors juce::juce_recommended_config_flags)
    add_dependencies (pllglitch-host-tests PLLGlitch_VST3)
    add_test (NAME host COMMAND pllglitch-host-tests "$<TARGET_GENEX_EVAL:PLLGlitch_VST3,$<TARGET_PROPERTY:PLLGlitch_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
endif()
