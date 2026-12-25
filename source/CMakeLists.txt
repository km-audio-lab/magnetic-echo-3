# SPDX-License-Identifier: AGPL-3.0-only
cmake_minimum_required(VERSION 3.22)
# Must be set before project(). Only affects Apple builds.
set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0" CACHE STRING "Minimum macOS version")
project(MagneticEcho3 VERSION 1.0.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MAG_BUILD_PLUGIN "Build the JUCE plug-in formats" ON)
option(MAG_LINUX_PROBE "Build the Linux VST3 editor/host probe" OFF)
set(MAG_JUCE_DIR "" CACHE PATH "Optional JUCE 9.0.1 source")
include(CTest)

add_library(magnetic_dsp STATIC src/TapeEngine.cpp)
set_target_properties(magnetic_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(magnetic_dsp PUBLIC src PRIVATE third_party/null-jsfx/native/plugins)
if(MSVC)
    target_compile_definitions(magnetic_dsp PRIVATE _USE_MATH_DEFINES)
    target_compile_options(magnetic_dsp PRIVATE /fp:precise)
else()
    target_compile_options(magnetic_dsp PRIVATE -ffp-contract=off -Wall -Wextra -Wpedantic)
endif()

if(BUILD_TESTING)
    add_executable(magnetic_qualify tests/Qualify.cpp)
    target_link_libraries(magnetic_qualify PRIVATE magnetic_dsp)
    add_test(NAME magnetic_dsp_and_acoustics COMMAND magnetic_qualify "${CMAKE_CURRENT_BINARY_DIR}/evidence")
endif()

if(MAG_BUILD_PLUGIN)
    if(NOT MAG_JUCE_DIR)
        set(archive "${CMAKE_CURRENT_SOURCE_DIR}/framework/JUCE-9.0.1.tar.gz")
        file(SHA256 "${archive}" sum)
        if(NOT sum STREQUAL "3d8561ee685592513eb546b10d10dc078ae857644e18aeb1e1b4c1f1758492eb")
            message(FATAL_ERROR "Bundled JUCE archive failed its SHA-256 check")
        endif()
        set(MAG_JUCE_DIR "${CMAKE_CURRENT_BINARY_DIR}/framework/JUCE-9.0.1")
        if(NOT EXISTS "${MAG_JUCE_DIR}/CMakeLists.txt")
            file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/framework")
            file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/framework")
        endif()
    endif()
    file(STRINGS "${MAG_JUCE_DIR}/CMakeLists.txt" juce_version REGEX "^project\\(JUCE VERSION ")
    if(NOT juce_version MATCHES "^project\\(JUCE VERSION 9\\.0\\.1 ")
        message(FATAL_ERROR "Use the supplied JUCE 9.0.1 source")
    endif()
    add_subdirectory("${MAG_JUCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/juce" EXCLUDE_FROM_ALL)
    set(formats VST3)
    if(APPLE)
        list(APPEND formats AU)
    endif()
    juce_add_plugin(MagneticEcho3
        PRODUCT_NAME "Magnetic Echo 3"
        VERSION 1.0.1 BUILD_VERSION 1005
        COMPANY_NAME "KM Audio Lab"
        BUNDLE_ID "com.kmaudiolab.magneticecho3.au"
        PLUGIN_MANUFACTURER_CODE Kmal PLUGIN_CODE MEa3
        AU_MAIN_TYPE kAudioUnitType_Effect
        VST3_CATEGORIES Fx Delay
        FORMATS ${formats}
        IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE COPY_PLUGIN_AFTER_BUILD FALSE
        NEEDS_WEB_BROWSER FALSE NEEDS_CURL FALSE)
    target_sources(MagneticEcho3 PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp)
    target_compile_definitions(MagneticEcho3 PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=1)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_compile_definitions(MagneticEcho3 PUBLIC JUCE_USE_XINPUT=0)
    endif()
    target_link_libraries(MagneticEcho3 PRIVATE magnetic_dsp juce::juce_audio_processors)
    if(MAG_LINUX_PROBE AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(XLIB REQUIRED IMPORTED_TARGET x11)
        add_executable(magnetic_vst3_probe tests/Vst3Probe.cpp tests/X11Editor.cpp tests/AllocationProbe.cpp)
        target_compile_features(magnetic_vst3_probe PRIVATE cxx_std_20)
        target_compile_definitions(magnetic_vst3_probe PRIVATE MAG_TEST_ALLOC=1)
        target_include_directories(magnetic_vst3_probe PRIVATE
            "${MAG_JUCE_DIR}/modules/juce_audio_processors_headless/format_types/VST3_SDK")
        target_link_libraries(magnetic_vst3_probe PRIVATE magnetic_dsp PkgConfig::XLIB ${CMAKE_DL_LIBS})
        set_target_properties(magnetic_vst3_probe PROPERTIES ENABLE_EXPORTS TRUE)
    endif()
endif()

# Set per-format bundle metadata. The JUCE framework is not modified.
if(MAG_BUILD_PLUGIN AND APPLE)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    foreach(format AU VST3)
        add_custom_command(TARGET MagneticEcho3_${format} POST_BUILD
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/finalize_bundle_metadata.py"
                    "$<TARGET_BUNDLE_DIR:MagneticEcho3_${format}>" "${format}" "${CMAKE_OSX_DEPLOYMENT_TARGET}"
            VERBATIM)
    endforeach()
endif()
