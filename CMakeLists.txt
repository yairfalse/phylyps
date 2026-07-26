cmake_minimum_required(VERSION 3.25)
project(Phylyps VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PHYLYPS_BUILD_PLUGIN "Build the JUCE effect plugin" ON)
set(ENFORCEMENT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../enforcement" CACHE PATH
    "Path to the sibling enforcement checkout (owns the shared DSP primitives)")

if(NOT EXISTS "${ENFORCEMENT_DIR}/src/core/Dsp.h")
    message(FATAL_ERROR
        "Phylyps needs the Enforcement project for its shared DSP primitives.\n"
        "Expected it at: ${ENFORCEMENT_DIR}\n"
        "Clone enforcement next to phylyps, or pass -DENFORCEMENT_DIR=<path>.")
endif()

add_subdirectory("${ENFORCEMENT_DIR}/src/core" enforcement_core_build)

add_library(phylyps_core
    src/core/Destructor.cpp
)
target_include_directories(phylyps_core PUBLIC src)
target_link_libraries(phylyps_core PUBLIC enforcement_core)
target_compile_options(phylyps_core PRIVATE
    $<$<CXX_COMPILER_ID:AppleClang,Clang,GNU>:-Wall;-Wextra;-Wpedantic;-Werror>
)

enable_testing()
add_executable(phylyps_tests tests/core_tests.cpp)
target_link_libraries(phylyps_tests PRIVATE phylyps_core)
target_compile_options(phylyps_tests PRIVATE
    -UNDEBUG # tests keep their asserts even in Release builds
    $<$<CXX_COMPILER_ID:AppleClang,Clang,GNU>:-Wall;-Wextra;-Wpedantic;-Werror>
)
add_test(NAME phylyps_core COMMAND phylyps_tests)

if(PHYLYPS_BUILD_PLUGIN)
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.0
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(JUCE)

    juce_add_plugin(Phylyps
        COMPANY_NAME Vartio
        BUNDLE_ID io.vartio.phylyps
        PLUGIN_MANUFACTURER_CODE Vart
        PLUGIN_CODE Phyl
        FORMATS AU VST3
        PRODUCT_NAME "Phylyps"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
    )

    target_sources(Phylyps PRIVATE
        src/plugin/PhylypsProcessor.cpp
        src/plugin/PhylypsEditor.cpp
    )
    target_include_directories(Phylyps PRIVATE src)
    target_link_libraries(Phylyps PRIVATE
        phylyps_core
        juce::juce_audio_utils
        juce::juce_gui_extra
        PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
    )
    target_compile_definitions(Phylyps PRIVATE
        JUCE_REPORT_APP_USAGE=0
        JUCE_VST3_CAN_REPLACE_VST2=0
    )
endif()
