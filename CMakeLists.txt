cmake_minimum_required(VERSION 3.22)
project(PROTEON VERSION 0.2.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
    add_compile_options(/Zc:__cplusplus /utf-8 /bigobj)
    add_link_options(/STACK:8388608)
endif()
option(PROTEON_TESTS "Construire les tests" ON)

if(DEFINED PROTEON_JUCE_DIR AND EXISTS "${PROTEON_JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${PROTEON_JUCE_DIR}" "${CMAKE_BINARY_DIR}/_juce")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.17-security GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Premier banc : programme autonome. VST3 pourra s'ajouter a FORMATS plus tard.
juce_add_plugin(PROTEON
    COMPANY_NAME "ANKS Labs"
    BUNDLE_ID "com.ankslabs.proteon"
    PLUGIN_MANUFACTURER_CODE Anks
    PLUGIN_CODE Prt1
    PRODUCT_NAME "PROTEON"
    DESCRIPTION "Laboratoire generatif modulaire"
    FORMATS Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

# ------------------------------------------------------------------ RANDOMIZER X (copie epinglee)
# Il embarque d'anciennes copies de MODULAR et RMC7 : leurs espaces de noms sont renommes ici pour que
# les deux versions cohabitent dans le programme sans se melanger.
set(RX "${CMAKE_CURRENT_SOURCE_DIR}/third_party/randomizer-x")
file(GLOB RX_STYLES "${RX}/Styles/*.json" "${RX}/Styles/Fragments/*.json")
file(GLOB RX_EXCITATIONS "${RX}/External/modular/Excitations/*.wav")
juce_add_binary_data(ProteonStyles NAMESPACE StylesData HEADER_NAME StylesData.h SOURCES ${RX_STYLES})
juce_add_binary_data(ANKSFactory NAMESPACE ANKSFactory HEADER_NAME FactoryBinary.h SOURCES ${RX_EXCITATIONS})
juce_add_binary_data(ProteonFonts NAMESPACE FontData HEADER_NAME FontData.h SOURCES
    ${RX}/Assets/Fonts/Inter-Regular.ttf ${RX}/Assets/Fonts/Inter-SemiBold.ttf ${RX}/Assets/Fonts/SpaceGrotesk-Bold.ttf)

file(GLOB RX_MS1 "${RX}/External/ms1/*.cpp")
set(RX_RMC7 ${RX}/External/rmc7/Core/Params.cpp ${RX}/External/rmc7/Core/Project.cpp ${RX}/External/rmc7/Core/Presets.cpp
    ${RX}/External/rmc7/Engine/ToneEngine.cpp ${RX}/External/rmc7/Engine/DrumEngine.cpp
    ${RX}/External/rmc7/Engine/Mfx.cpp ${RX}/External/rmc7/Engine/Scatter.cpp)
file(GLOB_RECURSE RX_PLAITS "${RX}/External/plaits/plaits/dsp/*.cc")
list(APPEND RX_PLAITS ${RX}/External/plaits/plaits/resources.cc ${RX}/External/plaits/stmlib/dsp/units.cc
    ${RX}/External/plaits/stmlib/dsp/atan.cc ${RX}/External/plaits/stmlib/utils/random.cc)
set(RX_ENGINES ${RX}/Source/Engines/Engines.cpp ${RX}/Source/Engines/SurgeModules.cpp
    ${RX}/Source/Engines/ModularModules.cpp ${RX}/External/modular/src/FactorySources.cpp)
set(RX_RENAMES "anks=anks_rx;mcr7=mcr7_rx;sst=sst_rx;ANKS_MAX_VOICES=4")
set(RX_INCLUDES "${RX}/External/rmc7;${RX}/External/surge/include")
set_source_files_properties(${RX_RMC7} ${RX_ENGINES} PROPERTIES
    COMPILE_DEFINITIONS "${RX_RENAMES}" INCLUDE_DIRECTORIES "${RX_INCLUDES}")
set_source_files_properties(${RX_MS1} PROPERTIES COMPILE_DEFINITIONS
    "${RX_RENAMES};MS1_VERSION_TEXT=\"MS1 (RANDOMIZER)\";createPluginFilter=ms1_createPluginFilter")
set_source_files_properties(${RX_PLAITS} ${RX}/Source/Engines/PlaitsModule.cpp PROPERTIES
    COMPILE_DEFINITIONS "TEST=1" INCLUDE_DIRECTORIES "${RX}/External/plaits")
if(NOT MSVC)
    set_source_files_properties(${RX}/Source/Engines/SurgeModules.cpp PROPERTIES COMPILE_OPTIONS "-msse4.1")
endif()

# ------------------------------------------------------------------ MODULAR 1.16.8 (copie epinglee)
set(MD "${CMAKE_CURRENT_SOURCE_DIR}/third_party/modular")
set(MD_SOURCES
    ${MD}/third_party/kinetakt/sequence_helpers.cpp ${MD}/third_party/kinetakt/sequence_facade.cpp
    ${MD}/third_party/rmc/Core/Params.cpp ${MD}/third_party/rmc/Engine/ToneEngine.cpp
    ${MD}/third_party/rmc/DSP/Wavetables.cpp ${MD}/third_party/rmc/TonePresets.cpp ${MD}/third_party/rmc/ZcrPresets.cpp)
set(MD_INCLUDES "${MD}/src;${MD}/third_party/rmc;${MD}/third_party/surge/include")
set_source_files_properties(${MD_SOURCES} src/engines/ModularBridge.cpp src/engines/KinetaktBridge.cpp PROPERTIES INCLUDE_DIRECTORIES "${MD_INCLUDES}")

# ------------------------------------------------------------------ PROTEON
file(GLOB_RECURSE PROTEON_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
target_sources(PROTEON PRIVATE ${PROTEON_SOURCES} ${RX_MS1} ${RX_RMC7} ${RX_ENGINES} ${RX_PLAITS}
    ${RX}/Source/Engines/PlaitsModule.cpp ${MD_SOURCES})
target_compile_definitions(PROTEON PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=1 FMT_HEADER_ONLY=1 SIMDE_UNAVAILABLE=1 _USE_MATH_DEFINES=1
    PROTEON_VERSION="${PROJECT_VERSION}")
target_link_libraries(PROTEON PRIVATE ProteonStyles ProteonFonts ANKSFactory
    juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
    PUBLIC juce::juce_recommended_config_flags)

if(PROTEON_TESTS)
    enable_testing()
    file(GLOB PROTEON_TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp tests/*.h)
    add_executable(proteon_tests ${PROTEON_TEST_SOURCES})
    target_include_directories(proteon_tests PRIVATE src)
    target_compile_definitions(proteon_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="PROTEON")
    target_link_libraries(proteon_tests PRIVATE PROTEON juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp juce::juce_recommended_config_flags)
    add_test(NAME proteon COMMAND proteon_tests)
endif()
