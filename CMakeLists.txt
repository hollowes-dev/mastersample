cmake_minimum_required(VERSION 3.22)

# Vale para Intel e Apple Silicon, do macOS Monterey (e anteriores) em diante
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
project(MasterSample VERSION 1.0.0 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJC OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(JUCE_DIR "${CMAKE_SOURCE_DIR}/JUCE" CACHE PATH "Pasta do JUCE 8")
add_subdirectory("${JUCE_DIR}" juce-build)

set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

juce_add_plugin(MasterSample
  PRODUCT_NAME "Master Sample"
  COMPANY_NAME "Master"
  BUNDLE_ID "br.com.hollowes.mastersample"
  PLUGIN_MANUFACTURER_CODE Hlws
  PLUGIN_CODE Msmp
  FORMATS ${FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  VST3_CATEGORIES Instrument Sampler
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  ICON_BIG "${CMAKE_SOURCE_DIR}/assets/icon.png"
  COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(MasterSampleAssets SOURCES
  assets/ChakraBold.ttf assets/InterRegular.ttf assets/InterSemi.ttf)

set(CORE Source/Dsp.cpp Source/Prompt.cpp Source/Provider.cpp Source/Library.cpp Source/PluginProcessor.cpp)
set(DEFS
  JUCE_WEB_BROWSER=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_USE_MP3AUDIOFORMAT=1
  JUCE_DISPLAY_SPLASH_SCREEN=0)
if(NOT APPLE AND NOT WIN32)
  list(APPEND DEFS JUCE_USE_CURL=0)
endif()
set(LIBS MasterSampleAssets
  juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp juce::juce_gui_extra)

target_sources(MasterSample PRIVATE ${CORE} Source/PluginEditor.cpp)
target_include_directories(MasterSample PRIVATE Source libs)
target_compile_definitions(MasterSample PUBLIC ${DEFS})
target_link_libraries(MasterSample PRIVATE ${LIBS}
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

option(MS_TESTS "Compila os testes" OFF)
if(MS_TESTS)
  juce_add_console_app(MsTests PRODUCT_NAME "MsTests")
  target_sources(MsTests PRIVATE ${CORE} Source/PluginEditor.cpp tests/Tests.cpp)
  target_include_directories(MsTests PRIVATE Source libs)
  target_compile_definitions(MsTests PRIVATE ${DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="Master Sample")
  target_link_libraries(MsTests PRIVATE ${LIBS} juce::juce_audio_processors juce::juce_recommended_config_flags)
endif()
