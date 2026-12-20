cmake_minimum_required(VERSION 3.22)

project(GuitarPlugins VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# No Mac, gera binários universais (Apple silicon + Intel).
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

option(GUITAR_PLUGINS_BUILD_PLUGINS "Compila os plugins (precisa do JUCE)" ON)

# Testes dos motores de áudio: não dependem do JUCE.
enable_testing()
add_executable(dobra_engine_test tests/engine_test.cpp)
target_include_directories(dobra_engine_test PRIVATE plugins/Dobra)
add_test(NAME dobra COMMAND dobra_engine_test)

add_executable(drive_engines_test tests/drive_test.cpp)
add_test(NAME brasa_faisca_valvula COMMAND drive_engines_test)

if(NOT GUITAR_PLUGINS_BUILD_PLUGINS)
    return()
endif()

# JUCE é baixado automaticamente. Para usar uma cópia local:
#   cmake -B build -DFETCHCONTENT_SOURCE_DIR_JUCE=/caminho/para/JUCE
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(GUITAR_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND GUITAR_FORMATS AU)
endif()

# add_guitar_plugin(<alvo> <nome> <código de 4 letras> <categoria VST3> <fontes...>)
function(add_guitar_plugin target product code category)
    juce_add_plugin(${target}
        COMPANY_NAME "Guitar Plugins"
        PRODUCT_NAME "${product}"
        PLUGIN_MANUFACTURER_CODE Gtpl
        PLUGIN_CODE ${code}
        BUNDLE_ID "com.guitarplugins.${target}"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES Fx ${category}
        AU_MAIN_TYPE kAudioUnitType_Effect
        COPY_PLUGIN_AFTER_BUILD FALSE
        FORMATS ${GUITAR_FORMATS})

    target_sources(${target} PRIVATE ${ARGN} common/ui/KnobEditor.cpp)

    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(${target}
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

add_guitar_plugin(Dobra   "Dobra"   Dob1 Spatial    plugins/Dobra/DobraPlugin.cpp)
add_guitar_plugin(Brasa   "Brasa"   Bra1 Distortion plugins/Brasa/BrasaPlugin.cpp)
add_guitar_plugin(Faisca  "Faisca"  Fai1 Distortion plugins/Faisca/FaiscaPlugin.cpp)
add_guitar_plugin(Valvula "Valvula" Val1 Distortion plugins/Valvula/ValvulaPlugin.cpp)
