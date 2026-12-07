cmake_minimum_required(VERSION 3.22)
project(Maple VERSION 1.2.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_COLOR_DIAGNOSTICS ON)

include(FetchContent)

# Optional local dependency cache root (override via -DHPA_LOCAL_DEPS_DIR=... or env var)
if(NOT DEFINED HPA_LOCAL_DEPS_DIR AND DEFINED ENV{HPA_LOCAL_DEPS_DIR})
    set(HPA_LOCAL_DEPS_DIR "$ENV{HPA_LOCAL_DEPS_DIR}")
endif()

# Map FetchContent target names -> local folder names if present on disk
set(MAPLE_DEPS
    "JUCE:JUCE"
    "clap_juce_extensions:clap-juce-extensions"
    "highway:highway"
    "zldsp_fft:zldsp_fft"
)

if(DEFINED HPA_LOCAL_DEPS_DIR AND EXISTS "${HPA_LOCAL_DEPS_DIR}")
    foreach(DEP_PAIR IN LISTS MAPLE_DEPS)
        string(REPLACE ":" ";" DEP_PARTS "${DEP_PAIR}")
        list(GET DEP_PARTS 0 DEP_NAME)
        list(GET DEP_PARTS 1 DEP_DIR)
        string(TOUPPER "${DEP_NAME}" DEP_UPPER)

        set(CANDIDATE_PATH "${HPA_LOCAL_DEPS_DIR}/${DEP_DIR}")
        if(EXISTS "${CANDIDATE_PATH}/CMakeLists.txt")
            set(FETCHCONTENT_SOURCE_DIR_${DEP_UPPER} "${CANDIDATE_PATH}" CACHE PATH "" FORCE)
            message(STATUS "Using local dependency for ${DEP_NAME}: ${CANDIDATE_PATH}")
        endif()
    endforeach()
endif()

# Disable Google Highway tests/examples/contrib before FetchContent_MakeAvailable
set(HWY_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(HWY_ENABLE_EXAMPLES OFF CACHE BOOL "" FORCE)
set(HWY_ENABLE_CONTRIB OFF CACHE BOOL "" FORCE)
set(HWY_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.6
    GIT_SHALLOW    TRUE
)

FetchContent_Declare(
    clap_juce_extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG        main
    GIT_SHALLOW    TRUE
)

FetchContent_Declare(
    highway
    GIT_REPOSITORY https://github.com/google/highway.git
    GIT_TAG        1.2.0
    GIT_SHALLOW    TRUE
)

FetchContent_Declare(
    zldsp_fft
    GIT_REPOSITORY https://github.com/ZL-Audio/zldsp_fft.git
    GIT_TAG        main
    GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(JUCE clap_juce_extensions highway zldsp_fft)

if(WIN32)
    set(MAPLE_JUCE_FORMATS VST3)
    set(MAPLE_BUILD_CLAP TRUE)
elseif(APPLE)
    set(MAPLE_JUCE_FORMATS VST3 AU)
    set(MAPLE_BUILD_CLAP TRUE)
else() # Linux
    set(MAPLE_JUCE_FORMATS "")
    set(MAPLE_BUILD_CLAP TRUE)
endif()

juce_add_plugin(Maple
    COMPANY_NAME "Hanging Puppet Audio"
    VST3_CATEGORIES Fx Distortion
    BUNDLE_ID "com.hangingpuppetaudio.maple"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE HpAu
    PLUGIN_CODE Mple
    FORMATS ${MAPLE_JUCE_FORMATS}
    PRODUCT_NAME "Maple"
)

juce_add_binary_data(PluginAssets
    SOURCES
        Resources/EBGaramond.ttf
        Resources/Inter.ttf
)

target_sources(Maple PRIVATE
    PresetManager.h
    PluginProcessor.h
    PluginProcessor.cpp
    PluginEditor.h
    PluginEditor.cpp
    SpectrumAnalyzer.h
)

target_include_directories(Maple PRIVATE
    "${zldsp_fft_SOURCE_DIR}/src"
)

target_compile_definitions(Maple PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    HWY_COMPILE_ONLY_STATIC
)

target_link_libraries(Maple PRIVATE
    PluginAssets
    hwy
    juce::juce_audio_utils
    juce::juce_dsp
PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

clap_juce_extensions_plugin(
    TARGET Maple
    CLAP_ID "com.hangingpuppetaudio.maple"
    CLAP_FEATURES audio-effect distortion
)

if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    if(MSVC)
        # AVX2 is standard on almost all modern Windows 10/11 x64 CPUs,
        # or omit /arch:AVX2 to fall back cleanly to SSE2
        target_compile_options(Maple PRIVATE /arch:AVX2)
    else()
        # Baseline x86-64 with SSE4.2 (safe across Intel/AMD Linux machines without AVX2)
        target_compile_options(Maple PRIVATE -march=x86-64 -msse4.2)
    endif()
elseif(APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "arm64")
    # Apple Silicon (M1/M2/M3) natively provides 128-bit NEON, which satisfies zldsp_fft's static_assert
    target_compile_options(Maple PRIVATE -mcpu=apple-m1)
endif()