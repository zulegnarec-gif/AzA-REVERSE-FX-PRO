cmake_minimum_required(VERSION 3.22)
project(AzAReversaFXPro VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE: usa -DJUCE_DIR=<ruta> si ya lo tienes; si no, se descarga.
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.8 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(AzAReversa
  PRODUCT_NAME "AzA-REVERSA FX PRO"
  COMPANY_NAME "AzA Audio"
  PLUGIN_MANUFACTURER_CODE AzAu
  PLUGIN_CODE Arvs
  FORMATS VST3 Standalone
  VST3_CATEGORIES Fx Reverb
  IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(AzAReversa PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(AzAReversa PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
if(MSVC)
  target_compile_options(AzAReversa PUBLIC /utf-8)
endif()
target_link_libraries(AzAReversa
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

option(AZA_TESTS "Compilar pruebas" OFF)
if(AZA_TESTS)
  add_executable(aza_test Tests/test.cpp)
  target_link_libraries(aza_test PRIVATE AzAReversa)
  target_include_directories(aza_test PRIVATE Source $<TARGET_PROPERTY:AzAReversa,INCLUDE_DIRECTORIES>)
  target_compile_definitions(aza_test PRIVATE $<TARGET_PROPERTY:AzAReversa,COMPILE_DEFINITIONS>)
endif()
