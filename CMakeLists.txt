cmake_minimum_required(VERSION 3.22)

# No Mac: binários universais (Apple silicon + Intel) a partir do macOS 11.
# Precisa vir antes do project(); depois dele o valor é ignorado e os plugins só
# abrem na versão do macOS da máquina que compilou.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS mínimo")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Arquiteturas no Mac")

project(GuitarPlugins VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(GUITAR_PLUGINS_BUILD_PLUGINS "Compila os plugins (precisa do JUCE)" ON)

# Testes dos motores de áudio: não dependem do JUCE.
enable_testing()
add_executable(dobra_engine_test tests/engine_test.cpp)
target_include_directories(dobra_engine_test PRIVATE plugins/Dobra)
add_test(NAME dobra COMMAND dobra_engine_test)

add_executable(drive_engines_test tests/drive_test.cpp)
add_test(NAME brasa_faisca_valvula COMMAND drive_engines_test)

add_executable(fx_engines_test tests/fx_test.cpp)
add_test(NAME eco_mola_variacoes COMMAND fx_engines_test)

add_executable(rig_engine_test tests/rig_test.cpp)
add_test(NAME rig COMMAND rig_engine_test)

add_executable(bypass_test tests/bypass_test.cpp)
add_test(NAME bypass COMMAND bypass_test)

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

# Pro Tools (AAX): o SDK vem da conta de desenvolvedor da Avid e não pode ser
# redistribuído. Para gerar AAX:
#   cmake -B build -DAAX_SDK_PATH=/caminho/para/aax-sdk
set(AAX_SDK_PATH "" CACHE PATH "Pasta do AAX SDK da Avid (opcional)")
if(AAX_SDK_PATH)
    juce_set_aax_sdk_path("${AAX_SDK_PATH}")
    list(APPEND GUITAR_FORMATS AAX)
endif()

# add_guitar_plugin(<alvo> <nome> <código de 4 letras> <categoria VST3> <categoria AAX> <fontes...>)
function(add_guitar_plugin target product code category aax_category)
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
        AAX_CATEGORY ${aax_category}
        # Sem isto o macOS não deixa o app avulso receber o som da interface.
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "${product} needs the audio input to process your guitar."
        COPY_PLUGIN_AFTER_BUILD FALSE
        FORMATS ${GUITAR_FORMATS})

    target_sources(${target} PRIVATE ${ARGN}
        common/ui/PedalEditor.cpp common/ui/PedalView.cpp common/ui/Skin.cpp)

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

add_guitar_plugin(Dobra   "Dobra"   Dob1 Spatial    AAX_ePlugInCategory_Modulation plugins/Dobra/DobraPlugin.cpp)
add_guitar_plugin(Brasa   "Brasa"   Bra1 Distortion AAX_ePlugInCategory_Harmonic   plugins/Brasa/BrasaPlugin.cpp)
add_guitar_plugin(Faisca  "Faisca"  Fai1 Distortion AAX_ePlugInCategory_Harmonic   plugins/Faisca/FaiscaPlugin.cpp)
add_guitar_plugin(Valvula "Valvula" Val1 Distortion AAX_ePlugInCategory_Harmonic   plugins/Valvula/ValvulaPlugin.cpp)
add_guitar_plugin(Eco     "Eco"     Eco1 Delay      AAX_ePlugInCategory_Delay      plugins/Eco/EcoPlugin.cpp)
add_guitar_plugin(Mola    "Mola"    Mol1 Reverb     AAX_ePlugInCategory_Reverb     plugins/Mola/MolaPlugin.cpp)
add_guitar_plugin(Rig     "Rig"     Rig1 Distortion AAX_ePlugInCategory_Harmonic   plugins/Rig/RigProcessor.cpp plugins/Rig/RigEditor.cpp)

# Ferramenta para gerar as imagens dos layouts (docs/). Desligada por padrão.
option(GUITAR_PLUGINS_SNAPSHOT "Compila a ferramenta de imagens do Rig" OFF)
if(GUITAR_PLUGINS_SNAPSHOT)
    # Usa o código já compilado do Rig (com os módulos do JUCE dentro dele).
    add_executable(layout_snapshot tools/layout_snapshot.cpp)
    target_include_directories(layout_snapshot PRIVATE $<TARGET_PROPERTY:Rig,INCLUDE_DIRECTORIES>)
    target_compile_definitions(layout_snapshot PRIVATE $<TARGET_PROPERTY:Rig,COMPILE_DEFINITIONS>)
    target_link_libraries(layout_snapshot PRIVATE Rig)
    # A ferramenta espera a janela reagir entre um passo e outro.
    target_compile_definitions(Rig PUBLIC JUCE_MODAL_LOOPS_PERMITTED=1)
endif()
