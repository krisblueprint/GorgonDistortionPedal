cmake_minimum_required(VERSION 3.22)
project(Gorgon VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Runtime meelinken, zodat er geen losse Visual C++-installatie nodig is.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
option(GORGON_TESTS "Bouw het testprogramma" OFF)

include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
# Eigen JUCE-map gebruiken: cmake -DFETCHCONTENT_SOURCE_DIR_JUCE=C:/pad/naar/JUCE
FetchContent_Declare(JUCE URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.15.zip)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Gorgon
  COMPANY_NAME "Thuisbouw"
  BUNDLE_ID com.thuisbouw.gorgon
  PLUGIN_MANUFACTURER_CODE Thbw
  PLUGIN_CODE Gorg
  FORMATS VST3 Standalone
  PRODUCT_NAME "Gorgon"
  VST3_CATEGORIES Fx Distortion
  COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(Gorgon PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(Gorgon PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Gorgon
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(NOT MSVC)
  target_link_libraries(Gorgon PUBLIC juce::juce_recommended_lto_flags)
endif()

# Startproject in Visual Studio: de losse versie, want een VST3 kan niet op zichzelf starten.
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT Gorgon_Standalone)

if(GORGON_TESTS)
  add_executable(GorgonTest Tests/Test.cpp)
  target_include_directories(GorgonTest PRIVATE Source $<TARGET_PROPERTY:Gorgon,INCLUDE_DIRECTORIES>)
  target_compile_definitions(GorgonTest PRIVATE $<TARGET_PROPERTY:Gorgon,COMPILE_DEFINITIONS>)
  target_link_libraries(GorgonTest PRIVATE Gorgon)
endif()
