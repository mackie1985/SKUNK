cmake_minimum_required(VERSION 3.22)

# Must be set before project(): otherwise macOS builds only run on the
# macOS version of the build machine (e.g. "requires macOS 26.0").
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
project(Skunk VERSION 2.2.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SKUNK_TESTS_ONLY "Only build the JUCE-free offline tests" OFF)
set(JUCE_PATH    "" CACHE PATH "Local JUCE checkout (otherwise JUCE is downloaded)")
set(AAX_SDK_PATH "" CACHE PATH "Avid AAX SDK folder (enables the AAX format)")

# ---- DSP core (no JUCE). Add new amp .cpp files here. ----
set(AMP_SOURCES
    Source/amps/AmpRegistry.cpp
    Source/amps/JubileeModel.cpp
    Source/amps/Lead2203Model.cpp
    Source/amps/Super59Model.cpp
    Source/amps/SuperBass70Model.cpp
    Source/amps/SuperBass80Model.cpp
    Source/amps/Black65Model.cpp
    Source/amps/Chime30Model.cpp
    Source/amps/Hot100Model.cpp
    Source/amps/Dual100Model.cpp
    Source/amps/Block120Model.cpp
    Source/amps/Bass300Model.cpp
    Source/amps/Bass800Model.cpp
    Source/amps/RackDiModel.cpp
    Source/amps/Crystal120Model.cpp
    Source/amps/Tweed57Model.cpp
    Source/amps/CaliCPlusModel.cpp
    Source/amps/RackMPModel.cpp
    Source/amps/Citrus50Model.cpp
    Source/amps/Brown100Model.cpp
)

add_executable(amp_render_test tests/render_test.cpp ${AMP_SOURCES})
# The cabinet in a room (RoomModel.h): checks, and writes room IRs for listening tests
add_executable(room_test tests/room_test.cpp)

# ---- Neural Amp Modeler (NAM Capture amp) ----
# NeuralAmpModelerCore (MIT) and nlohmann/json (MIT) are in ThirdParty/. Eigen 3.4 (MPL2) is
# downloaded at configure time, or taken from SKUNK_EIGEN_DIR. Built as an object library so
# NAM's self-registering model types are always linked in.
option(SKUNK_NAM "Build the NAM Capture amp (Neural Amp Modeler)" ON)
option(SKUNK_NAM_TEST "Build nam_test, the check of the NAM Capture player (JUCE-free, downloads Eigen)" OFF)
set(SKUNK_EIGEN_DIR "" CACHE PATH "Local Eigen 3.4 source (otherwise downloaded)")
if(SKUNK_NAM AND (SKUNK_NAM_TEST OR NOT SKUNK_TESTS_ONLY))
    if(SKUNK_EIGEN_DIR)
        set(SKUNK_EIGEN_INCLUDE "${SKUNK_EIGEN_DIR}")
    else()
        include(FetchContent)
        FetchContent_Declare(eigen
            URL https://gitlab.com/libeigen/eigen/-/archive/3.4.0/eigen-3.4.0.tar.gz
            SOURCE_SUBDIR do-not-build)   # headers only: don't add Eigen's own CMake project
        FetchContent_MakeAvailable(eigen)
        set(SKUNK_EIGEN_INCLUDE "${eigen_SOURCE_DIR}")
    endif()
    file(GLOB SKUNK_NAM_SOURCES CONFIGURE_DEPENDS
        ThirdParty/NeuralAmpModelerCore/NAM/*.cpp
        ThirdParty/NeuralAmpModelerCore/NAM/wavenet/*.cpp)
    add_library(skunk_nam OBJECT ${SKUNK_NAM_SOURCES})
    set_target_properties(skunk_nam PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(skunk_nam PUBLIC
        ThirdParty/NeuralAmpModelerCore/NAM
        ThirdParty/nlohmann)
    target_include_directories(skunk_nam SYSTEM PUBLIC "${SKUNK_EIGEN_INCLUDE}")
    target_compile_definitions(skunk_nam PUBLIC NAM_SAMPLE_FLOAT EIGEN_MPL2_ONLY NAM_ENABLE_A2_FAST)
    if(WIN32)
        target_compile_definitions(skunk_nam PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
        target_compile_options(skunk_nam PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/bigobj>)
    endif()

    # Checks and speed measurement of the capture player (JUCE-free)
    if(SKUNK_NAM_TEST)
        add_executable(nam_test tests/nam_test.cpp Source/amps/NamModel.cpp $<TARGET_OBJECTS:skunk_nam>)
        target_include_directories(nam_test PRIVATE $<TARGET_PROPERTY:skunk_nam,INTERFACE_INCLUDE_DIRECTORIES>)
        target_compile_definitions(nam_test PRIVATE $<TARGET_PROPERTY:skunk_nam,INTERFACE_COMPILE_DEFINITIONS>)
    endif()
endif()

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
    # macOS: JUCE 9.0.6's CoreAudio code can restart the device over and over right after it
    # opens while another app is playing (the other app's sound stops, CPU climbs, and only
    # picking the interface again recovers). JUCE fixed this on its develop branch on
    # 2026-12-11, after 9.0.7. Use that fixed file until a JUCE release includes it.
    if(APPLE)
        configure_file(${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/juce-patches/juce_CoreAudio_mac.cpp
                       ${juce_SOURCE_DIR}/modules/juce_audio_devices/native/juce_CoreAudio_mac.cpp COPYONLY)
    endif()
    # Standalone app: JUCE's Audio/MIDI Settings window always lists input channels in
    # stereo pairs ("Input 1 + 2"), so input 1 or 2 can't be picked on its own. List the
    # channels one by one, and allow up to two of them (SKUNK takes a mono or a stereo input):
    # tick one input for a guitar on that jack (mono), or two for a stereo input (Dual Mono).
    # The app still opens with one input (the first) until two are ticked.
    set(SKUNK_SFW ${juce_SOURCE_DIR}/modules/juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h)
    file(READ ${SKUNK_SFW} SKUNK_SFW_TEXT)
    # deviceSelector (..., showMidiInputOptions, producesMidi, showChannelsAsStereoPairs, hideAdvanced)
    set(SKUNK_SFW_PAIRS "(producesMidi\\(\\)\\),[ \t\r\n]+)true, false\\),")
    string(REGEX MATCH "${SKUNK_SFW_PAIRS}" SKUNK_SFW_FOUND "${SKUNK_SFW_TEXT}")
    set(SKUNK_SFW_MAXIN "(deviceSelector \\(deviceManagerToUse,[ \t\r\n]+0, )maxAudioInputChannels,")
    string(REGEX MATCH "${SKUNK_SFW_MAXIN}" SKUNK_SFW_FOUND_MAX "${SKUNK_SFW_TEXT}")
    if(SKUNK_SFW_FOUND OR SKUNK_SFW_FOUND_MAX)
        string(REGEX REPLACE "${SKUNK_SFW_PAIRS}" "\\1false, false)," SKUNK_SFW_TEXT "${SKUNK_SFW_TEXT}")
        string(REGEX REPLACE "${SKUNK_SFW_MAXIN}" "\\1jmax (2, maxAudioInputChannels)," SKUNK_SFW_TEXT "${SKUNK_SFW_TEXT}")
        file(WRITE ${SKUNK_SFW} "${SKUNK_SFW_TEXT}")
    endif()
    if(NOT SKUNK_SFW_TEXT MATCHES "producesMidi\\(\\)\\),[ \t\r\n]+false, false\\),")
        message(WARNING "Could not list single input channels in JUCE's standalone settings window: inputs stay in stereo pairs")
    endif()
    if(NOT SKUNK_SFW_TEXT MATCHES "jmax \\(2, maxAudioInputChannels\\),")
        message(WARNING "Could not allow two inputs in JUCE's standalone settings window: only one input can be ticked")
    endif()
endif()
if(JUCE_PATH AND APPLE)
    message(STATUS "Using JUCE from JUCE_PATH: ThirdParty/juce-patches/juce_CoreAudio_mac.cpp is not applied")
endif()
if(JUCE_PATH)
    message(STATUS "Using JUCE from JUCE_PATH: the standalone settings window lists inputs in stereo pairs")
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
    COMPANY_NAME                  "Studio Doreddo"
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
    Source/MidiControl.cpp
    Source/Lang.cpp
    Source/StandaloneAudioLaunch.cpp
    Source/MacAudioDevices.cpp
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

# ---- NAM Capture amp: into each final binary ----
if(SKUNK_NAM)
    # NAM's objects go straight into each final binary (not the shared-code static library),
    # so the linker keeps their self-registration code.
    target_sources(Skunk PRIVATE Source/amps/NamModel.cpp)
    foreach(fmt ${SKUNK_FORMATS})
        if(TARGET Skunk_${fmt})
            target_sources(Skunk_${fmt} PRIVATE $<TARGET_OBJECTS:skunk_nam>)
        endif()
    endforeach()
    foreach(t skunk_host_test skunk_demo_render)
        if(TARGET ${t})
            target_sources(${t} PRIVATE $<TARGET_OBJECTS:skunk_nam>)
        endif()
    endforeach()
    target_include_directories(Skunk PRIVATE $<TARGET_PROPERTY:skunk_nam,INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_definitions(Skunk PUBLIC SKUNK_WITH_NAM=1 NAM_SAMPLE_FLOAT EIGEN_MPL2_ONLY NAM_ENABLE_A2_FAST)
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

# PACE (wraptool) signing needs room in the Mach-O header for its signature.
if(APPLE AND TARGET Skunk_AAX)
    target_link_options(Skunk_AAX PRIVATE "-Wl,-headerpad_max_install_names")
endif()
