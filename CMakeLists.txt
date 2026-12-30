cmake_minimum_required(VERSION 3.24)
project(VoxaChain VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(VOXACHAIN_BUILD_SUITE "Build the 6 standalone module plugins in addition to VoxaChain" ON)
option(VOXACHAIN_BUILD_TESTS "Build automated DSP unit tests" ON)
option(VOXACHAIN_BUILD_STANDALONE "Build Standalone app targets alongside VST3" ON)

# Cross-platform formats: VST3 (+ Standalone if enabled, + AU on macOS)
set(VOXA_FORMATS VST3)
if(VOXACHAIN_BUILD_STANDALONE)
    list(APPEND VOXA_FORMATS Standalone)
endif()
if(APPLE)
    list(APPEND VOXA_FORMATS AU)
endif()

include(FetchContent)

# Fetch JUCE 8
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE
)

# Fetch Signalsmith Linear & Stretch (MIT licensed vocal pitch/formant shifter)
FetchContent_Declare(
    signalsmith-linear
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/linear.git
    GIT_TAG 0.6.4
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    signalsmith-stretch
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/signalsmith-stretch.git
    GIT_TAG 1.4.0
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR _none_skip_cmake_
)

FetchContent_MakeAvailable(JUCE signalsmith-linear)
FetchContent_Populate(signalsmith-stretch)

# Create clean header-only target matching root or include layout
add_library(voxachain_signalsmith INTERFACE)
target_include_directories(voxachain_signalsmith SYSTEM INTERFACE
    "${signalsmith-stretch_SOURCE_DIR}"
    "${signalsmith-stretch_SOURCE_DIR}/include"
    "${signalsmith-linear_SOURCE_DIR}"
    "${signalsmith-linear_SOURCE_DIR}/include"
)
if(TARGET signalsmith-linear)
    target_link_libraries(voxachain_signalsmith INTERFACE signalsmith-linear)
endif()

# Shared DSP & Core library (header-mostly + clean compile definitions)
add_library(VoxaChainCore STATIC
    Source/Core/FactoryPresets.cpp
    Source/Core/PresetManager.cpp
)
target_include_directories(VoxaChainCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)
target_link_libraries(VoxaChainCore PUBLIC
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    voxachain_signalsmith
)
target_compile_definitions(VoxaChainCore PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    DONT_SET_USING_JUCE_NAMESPACE=1
)

if(MSVC)
    target_compile_options(VoxaChainCore PUBLIC /W4 /permissive- /utf-8)
    # Apply optimisation only to non-Debug configurations (a Debug build must not force /O2)
    target_compile_options(VoxaChainCore PUBLIC $<$<NOT:$<CONFIG:Debug>>:/O2>)
else()
    target_compile_options(VoxaChainCore PUBLIC -Wall -Wextra -Wno-unused-parameter -fPIC)
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        target_compile_options(VoxaChainCore PUBLIC -O3)
    endif()
endif()

# Helper macro to configure JUCE plugins consistently
function(add_voxa_plugin target_name product_name plugin_code module_macro)
    juce_add_plugin(${target_name}
        COMPANY_NAME "VoxaChain Audio"
        COMPANY_WEBSITE "https://github.com/voxachain/voxachain"
        BUNDLE_ID "audio.voxachain.${target_name}"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE
        PLUGIN_MANUFACTURER_CODE VxCh
        PLUGIN_CODE ${plugin_code}
        FORMATS ${VOXA_FORMATS}
        PRODUCT_NAME "${product_name}"
    )

    if(module_macro STREQUAL "FULL_CHAIN")
        target_sources(${target_name} PRIVATE
            Source/Plugins/VoxaChainProcessor.cpp
            Source/Plugins/VoxaChainEditor.cpp
        )
    else()
        target_sources(${target_name} PRIVATE
            Source/Plugins/StandaloneModulePlugin.cpp
        )
        target_compile_definitions(${target_name} PRIVATE
            VOXA_MODULE_KIND=${module_macro}
            VOXA_PRODUCT_NAME="${product_name}"
        )
    endif()

    target_link_libraries(${target_name}
        PRIVATE
            VoxaChainCore
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
        PUBLIC
            juce::juce_recommended_lto_flags
    )
endfunction()

# 1) Main Full Vocal Chain Plugin
add_voxa_plugin(VoxaChain "VoxaChain" VxC0 FULL_CHAIN)

# 2) Optional 6 Standalone Suite Plugins sharing the exact same DSP engine
if(VOXACHAIN_BUILD_SUITE)
    add_voxa_plugin(VoxaTune    "VoxaTune"    VxT1 1)
    add_voxa_plugin(VoxaHarmony "VoxaHarmony" VxH2 2)
    add_voxa_plugin(VoxaEq      "VoxaEq"      VxE3 3)
    add_voxa_plugin(VoxaDyn     "VoxaDyn"     VxD4 4)
    add_voxa_plugin(VoxaSpace   "VoxaSpace"   VxS5 5)
    add_voxa_plugin(VoxaFlavor  "VoxaFlavor"  VxF6 6)
endif()

# 3) Automated DSP Tests
if(VOXACHAIN_BUILD_TESTS)
    enable_testing()
    add_executable(VoxaChainTests Tests/DspTests.cpp)
    target_link_libraries(VoxaChainTests PRIVATE VoxaChainCore)
    add_test(NAME VoxaChainDspTests COMMAND VoxaChainTests)
endif()
