cmake_minimum_required(VERSION 3.22)

project(Loom VERSION 1.0.3 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)

# sources carry Chinese UI strings, so force UTF-8 for both source and execution charset
if(MSVC)
    add_compile_options(/utf-8)
endif()

# Direct2D cannot map the bundled custom CJK typeface, which makes Chinese text
# fall back to a Latin-only font (tofu boxes). Software renderer renders it correctly.
add_compile_definitions(JUCE_USE_DIRECT2D=0)

# ---------------------------------------------------------------------------
# JUCE: prefer a local checkout, otherwise fetch it.
# ---------------------------------------------------------------------------
set(JUCE_LOCAL "${CMAKE_CURRENT_SOURCE_DIR}/JUCE" CACHE PATH "Local JUCE checkout")
if(NOT EXISTS "${JUCE_LOCAL}/CMakeLists.txt")
    set(JUCE_LOCAL "${CMAKE_CURRENT_SOURCE_DIR}/../_deps/juce")
endif()

if(EXISTS "${JUCE_LOCAL}/CMakeLists.txt")
    message(STATUS "Using local JUCE at ${JUCE_LOCAL}")
    add_subdirectory("${JUCE_LOCAL}" JUCE)
else()
    message(STATUS "JUCE not found locally - fetching from GitHub")
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.10
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# Shared DSP core (engine + modules + registry)
# ---------------------------------------------------------------------------
add_library(LoomCore STATIC
    Source/Engine.cpp
    Source/Modules.cpp
    Source/Patch.cpp
)

target_include_directories(LoomCore PUBLIC Source)

target_compile_definitions(LoomCore PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(LoomCore PUBLIC
    juce::juce_audio_basics
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_basics
)

# ---------------------------------------------------------------------------
# The plugin
# ---------------------------------------------------------------------------
juce_add_plugin(Loom
    COMPANY_NAME              "Seater Saturn"
    COMPANY_WEBSITE           "https://github.com/SeatrrrSaturn"
    BUNDLE_ID                 "com.seatersaturn.loom"
    PLUGIN_MANUFACTURER_CODE  "SSat"
    PLUGIN_CODE               "Loom"
    VERSION                   1.0.3
    PRODUCT_NAME              "Loom Modular"
    PLUGIN_NAME               "Loom Modular"
    FORMATS                   VST3 Standalone
    IS_SYNTH                  TRUE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD   FALSE
    VST3_CATEGORIES           "Instrument,Synth"
    DESCRIPTION               "Modular synthesiser with a free patch bay"
)

target_sources(Loom PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ui/PatchCanvas.cpp
    Source/ui/Theme.cpp
)

target_compile_definitions(Loom PUBLIC
    JUCE_USE_WINRT_MIDI=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
)

target_link_libraries(Loom PRIVATE
    LoomCore
    juce::juce_audio_utils
    juce::juce_dsp
PUBLIC
    juce::juce_recommended_config_flags
)

# ---------------------------------------------------------------------------
# Small console helper that prints the module inventory (used for docs).
# ---------------------------------------------------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Source/InfoMain.cpp")
    juce_add_console_app(LoomInfo PRODUCT_NAME "LoomInfo")
    target_sources(LoomInfo PRIVATE
        Source/InfoMain.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/ui/PatchCanvas.cpp
        Source/ui/Theme.cpp
    )
    target_link_libraries(LoomInfo PRIVATE LoomCore juce::juce_recommended_config_flags)
endif()
