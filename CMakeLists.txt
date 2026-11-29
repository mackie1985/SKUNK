cmake_minimum_required(VERSION 3.22)

# Must be set before project(): otherwise macOS builds only run on the
# macOS version of the build machine (e.g. "requires macOS 26.0").
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
project(Skunk VERSION 1.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SKUNK_TESTS_ONLY "Only build the JUCE-free offline render test" OFF)
set(JUCE_PATH    "" CACHE PATH "Local JUCE checkout (otherwise JUCE is downloaded)")
set(AAX_SDK_PATH "" CACHE PATH "Avid AAX SDK folder (enables the AAX format)")

# ---- DSP core (no JUCE). Add new amp .cpp files here. ----
set(AMP_SOURCES
    Source/amps/AmpRegistry.cpp
    Source/amps/JubileeModel.cpp
    Source/amps/Lead2203Model.cpp
    Source/amps/Super59Model.cpp
    Source/amps/Black65Model.cpp
    Source/amps/Chime30Model.cpp
    Source/amps/Hot100Model.cpp
    Source/amps/Dual100Model.cpp
    Source/amps/Bass300Model.cpp
    Source/amps/RackDiModel.cpp
    Source/amps/Crystal120Model.cpp
)

add_executable(amp_render_test tests/render_test.cpp ${AMP_SOURCES})
if(SKUNK_TESTS_ONLY)
    return()
endif()

# ---- JUCE ----
if(JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        9.0.6
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(SKUNK_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND SKUNK_FORMATS AU)
endif()
# AAX (Pro Tools): macOS and Windows only. Uses the AAX SDK bundled with JUCE (GPLv3 option),
# or the SDK at AAX_SDK_PATH. Unsigned AAX builds load only in Pro Tools Developer; see README.
option(SKUNK_AAX "Build the AAX plug-in (macOS/Windows)" ON)
if(AAX_SDK_PATH)
    juce_set_aax_sdk_path(${AAX_SDK_PATH})
endif()
if((SKUNK_AAX OR AAX_SDK_PATH) AND (APPLE OR WIN32))
    list(APPEND SKUNK_FORMATS AAX)
endif()

juce_add_plugin(Skunk
    COMPANY_NAME                  "Skunk Audio"
    COMPANY_COPYRIGHT             "Copyright (C) 2026 mackie1985. AGPLv3."
    COMPANY_WEBSITE               "https://github.com/mackie1985/SKUNK"
    BUNDLE_ID                     "com.skunkaudio.skunk"
    PLUGIN_MANUFACTURER_CODE      Sknk
    PLUGIN_CODE                   Sk25
    FORMATS                       ${SKUNK_FORMATS}
    PRODUCT_NAME                  "SKUNK"
    ICON_BIG                      "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    ICON_SMALL                    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    IS_SYNTH                      FALSE
    NEEDS_MIDI_INPUT              FALSE
    NEEDS_MIDI_OUTPUT             FALSE
    IS_MIDI_EFFECT                FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS   FALSE
    COPY_PLUGIN_AFTER_BUILD       FALSE
    VST3_CATEGORIES               Fx Distortion
    AU_MAIN_TYPE                  kAudioUnitType_Effect
    AAX_CATEGORY                  AAX_ePlugInCategory_Harmonic
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT    "Skunk needs audio input to process your guitar.")

juce_add_binary_data(SkunkAssets SOURCES Resources/logo.png)

target_sources(Skunk PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    ${AMP_SOURCES})

target_compile_definitions(Skunk PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

# ASIO for the Windows standalone app, using the ASIO SDK headers bundled with JUCE (GPLv3 option).
if(WIN32)
    target_compile_definitions(Skunk PUBLIC JUCE_ASIO=1)
endif()

option(SKUNK_HOST_TEST "Build the headless plugin test (renders presets + editor screenshot)" OFF)
if(SKUNK_HOST_TEST)
    add_executable(skunk_host_test tests/plugin_host_test.cpp)
    target_link_libraries(skunk_host_test PRIVATE Skunk)
    target_include_directories(skunk_host_test PRIVATE $<TARGET_PROPERTY:Skunk,INCLUDE_DIRECTORIES>)
    target_compile_definitions(skunk_host_test PRIVATE $<TARGET_PROPERTY:Skunk,COMPILE_DEFINITIONS>)

    # Demo renderer: settings from a text file -> L/R audio + screenshot (used for promo audio/video)
    add_executable(skunk_demo_render tests/demo_render.cpp)
    target_link_libraries(skunk_demo_render PRIVATE Skunk)
    target_include_directories(skunk_demo_render PRIVATE $<TARGET_PROPERTY:Skunk,INCLUDE_DIRECTORIES>)
    target_compile_definitions(skunk_demo_render PRIVATE $<TARGET_PROPERTY:Skunk,COMPILE_DEFINITIONS>)
endif()

target_link_libraries(Skunk
    PRIVATE
        SkunkAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
