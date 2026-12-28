cmake_minimum_required(VERSION 3.22)
project(CalleAfroGuitar VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(CalleAfroGuitar
    PRODUCT_NAME "CALLE AFRO GUITAR"
    COMPANY_NAME "Dimelo Leal"
    BUNDLE_ID com.dimeloleal.calleafroguitar
    PLUGIN_MANUFACTURER_CODE Dlea
    PLUGIN_CODE Cagt
    FORMATS VST3 AU
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE)

# Samples embebidos (el .txt evita que la lista quede vacia)
file(GLOB SAMPLE_FILES CONFIGURE_DEPENDS Samples/*.wav Samples/*.txt)
juce_add_binary_data(CalleSamples SOURCES ${SAMPLE_FILES} Resources/fondo.jpg)
set_target_properties(CalleSamples PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_sources(CalleAfroGuitar PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)

target_compile_definitions(CalleAfroGuitar PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(CalleAfroGuitar
    PRIVATE CalleSamples juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
