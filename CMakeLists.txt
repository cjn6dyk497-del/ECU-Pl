cmake_minimum_required(VERSION 3.22)

# No Mac: binários universais (Apple silicon + Intel) a partir do macOS 11.
# Precisa vir antes do project(); depois dele o valor é ignorado e os plugins só
# abrem na versão do macOS da máquina que compilou.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS mínimo")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Arquiteturas no Mac")

project(GuitarPlugins VERSION 1.0.0 LANGUAGES C CXX)

# Sem tipo escolhido, compila otimizado (os testes de áudio ficam bem mais rápidos).
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de build" FORCE)
endif()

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

add_executable(coro_pitch_test tests/coro_pitch_test.cpp)
add_test(NAME coro_afinacao COMMAND coro_pitch_test)

add_executable(coro_fx_test tests/coro_fx_test.cpp)
add_test(NAME coro_efeitos COMMAND coro_fx_test)

add_executable(sala_test tests/sala_test.cpp)
add_test(NAME sala COMMAND sala_test)
add_executable(rig2_test tests/rig2_test.cpp)
add_test(NAME rig2 COMMAND rig2_test)

# Memória não inicializada vira lixo de propósito: um erro desses falha sempre, não só às vezes.
include(CheckCXXCompilerFlag)
check_cxx_compiler_flag(-ftrivial-auto-var-init=pattern GTPL_AUTO_VAR_INIT)
if(GTPL_AUTO_VAR_INIT)
    foreach(test sala_test rig2_test)
        target_compile_options(${test} PRIVATE -ftrivial-auto-var-init=pattern)
    endforeach()
endif()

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

# Pro Tools (AAX): o JUCE já traz o SDK em modules/juce_audio_plugin_client/AAX/SDK.
# O Pro Tools comum só abre o resultado com assinatura da PACE. Para gerar AAX:
#   cmake -B build -DAAX_SDK_PATH=/caminho/para/o/SDK
set(AAX_SDK_PATH "" CACHE PATH "Pasta do AAX SDK (opcional)")
if(AAX_SDK_PATH)
    juce_set_aax_sdk_path("${AAX_SDK_PATH}")
    list(APPEND GUITAR_FORMATS AAX)
endif()

# Os nomes que aparecem no DAW são em inglês; o código de 4 letras é a identidade e nunca muda: os projetos salvos dependem dele.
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
        MICROPHONE_PERMISSION_TEXT "${product} needs the audio input to process your sound."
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

add_guitar_plugin(Dobra   "Shadow"  Dob1 Spatial       AAX_ePlugInCategory_Modulation  plugins/Dobra/DobraPlugin.cpp)
add_guitar_plugin(Brasa   "Ember"   Bra1 Distortion    AAX_ePlugInCategory_Harmonic    plugins/Brasa/BrasaPlugin.cpp)
add_guitar_plugin(Faisca  "Crackle" Fai1 Distortion    AAX_ePlugInCategory_Harmonic    plugins/Faisca/FaiscaPlugin.cpp)
add_guitar_plugin(Valvula "Valve"   Val1 Distortion    AAX_ePlugInCategory_Harmonic    plugins/Valvula/ValvulaPlugin.cpp)
add_guitar_plugin(Eco     "Echo"    Eco1 Delay         AAX_ePlugInCategory_Delay       plugins/Eco/EcoPlugin.cpp)
add_guitar_plugin(Mola    "Coil"    Mol1 Reverb        AAX_ePlugInCategory_Reverb      plugins/Mola/MolaPlugin.cpp)
add_guitar_plugin(Rig     "Rig"     Rig1 Distortion    AAX_ePlugInCategory_Harmonic    plugins/Rig/RigProcessor.cpp plugins/Rig/RigEditor.cpp)
add_guitar_plugin(Coro    "Choir"   Cor1 "Pitch Shift" AAX_ePlugInCategory_PitchShift  plugins/Coro/CoroPlugin.cpp plugins/Coro/CoroEditor.cpp)
add_guitar_plugin(Sala    "Room"    Sal1 Reverb        AAX_ePlugInCategory_Reverb      plugins/Sala/SalaPlugin.cpp plugins/Sala/SalaEditor.cpp)
add_guitar_plugin(Rig2    "Rig 2"   Rig2 Distortion    AAX_ePlugInCategory_Harmonic    plugins/Rig2/Rig2Processor.cpp plugins/Rig2/Rig2Editor.cpp)

# Imagens dos cenários e dos objetos da Sala (feitas por tools/cenarios).
file(GLOB SALA_PHOTO_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/plugins/Sala/assets/*.jpg" "${CMAKE_CURRENT_SOURCE_DIR}/plugins/Sala/assets/*.png"
     "${CMAKE_CURRENT_SOURCE_DIR}/plugins/Sala/assets/objetos/*.jpg" "${CMAKE_CURRENT_SOURCE_DIR}/plugins/Sala/assets/objetos/*.png")
if(SALA_PHOTO_FILES)
    juce_add_binary_data(SalaPhotos HEADER_NAME SalaPhotos.h NAMESPACE SalaPhotos SOURCES ${SALA_PHOTO_FILES})
    target_link_libraries(Sala PRIVATE SalaPhotos)
    # O mesmo leitor de imagens em todos os sistemas: as máscaras não podem passar por conversão de cor.
    target_compile_definitions(Sala PUBLIC SALA_PHOTOS=1 JUCE_USE_COREIMAGE_LOADER=0)
endif()

# Imagens do Rig 2 (feitas por tools/cenarios/rig2.py).
file(GLOB RIG2_PHOTO_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/plugins/Rig2/assets/*.jpg" "${CMAKE_CURRENT_SOURCE_DIR}/plugins/Rig2/assets/*.png")
if(RIG2_PHOTO_FILES)
    juce_add_binary_data(Rig2Photos HEADER_NAME Rig2Photos.h NAMESPACE Rig2Photos SOURCES ${RIG2_PHOTO_FILES})
    target_link_libraries(Rig2 PRIVATE Rig2Photos)
    target_compile_definitions(Rig2 PUBLIC RIG2_PHOTOS=1 JUCE_USE_COREIMAGE_LOADER=0)
endif()

# Ferramenta para gerar as imagens dos layouts (docs/). Desligada por padrão.
option(GUITAR_PLUGINS_SNAPSHOT "Compila a ferramenta de imagens do Rig" OFF)
if(GUITAR_PLUGINS_SNAPSHOT)
    # Cada ferramenta usa o código já compilado do plugin (com os módulos do JUCE dentro dele).
    function(add_snapshot_tool tool plugin)
        add_executable(${tool} tools/${tool}.cpp)
        target_include_directories(${tool} PRIVATE $<TARGET_PROPERTY:${plugin},INCLUDE_DIRECTORIES>)
        target_compile_definitions(${tool} PRIVATE $<TARGET_PROPERTY:${plugin},COMPILE_DEFINITIONS>)
        target_link_libraries(${tool} PRIVATE ${plugin})
        # A ferramenta espera a janela reagir entre um passo e outro.
        target_compile_definitions(${plugin} PUBLIC JUCE_MODAL_LOOPS_PERMITTED=1)
    endfunction()
    add_snapshot_tool(layout_snapshot Rig)
    add_snapshot_tool(coro_snapshot Coro)
    add_snapshot_tool(sala_snapshot Sala)
    add_snapshot_tool(rig2_snapshot Rig2)
endif()
