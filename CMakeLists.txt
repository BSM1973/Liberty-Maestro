cmake_minimum_required(VERSION 3.22)
project(LibertyMaestro VERSION 0.6.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(MAESTRO_BUILD_PLUGIN "Build JUCE plugin formats" ON)
add_library(MaestroCore STATIC Source/Orchestration.cpp Source/MidiAnalysis.cpp Source/ProfessionalOrchestration.cpp Source/Articulation.cpp Source/MidiEditor.cpp)
set_target_properties(MaestroCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(MaestroCore PUBLIC Source)
if(MSVC)
  target_compile_options(MaestroCore PRIVATE /utf-8)
endif()
enable_testing()
add_executable(MaestroCoreTests Tests/CoreTests.cpp)
target_link_libraries(MaestroCoreTests PRIVATE MaestroCore)
add_test(NAME MaestroCoreTests COMMAND MaestroCoreTests)
add_executable(MaestroAnalysisTests Tests/AnalysisTests.cpp)
target_link_libraries(MaestroAnalysisTests PRIVATE MaestroCore)
add_test(NAME MaestroAnalysisTests COMMAND MaestroAnalysisTests)
add_executable(MaestroProfessionalTests Tests/ProfessionalTests.cpp)
target_link_libraries(MaestroProfessionalTests PRIVATE MaestroCore)
add_test(NAME MaestroProfessionalTests COMMAND MaestroProfessionalTests)
add_executable(MaestroArticulationTests Tests/ArticulationTests.cpp)
target_link_libraries(MaestroArticulationTests PRIVATE MaestroCore)
add_test(NAME MaestroArticulationTests COMMAND MaestroArticulationTests)
add_executable(MaestroMidiEditorTests Tests/MidiEditorTests.cpp)
target_link_libraries(MaestroMidiEditorTests PRIVATE MaestroCore)
add_test(NAME MaestroMidiEditorTests COMMAND MaestroMidiEditorTests)
if(MAESTRO_BUILD_PLUGIN)
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
  set(MAESTRO_FORMATS VST3 Standalone)
  if(APPLE)
    list(APPEND MAESTRO_FORMATS AU)
  endif()
  juce_add_plugin(LibertyMaestro
    COMPANY_NAME "Liberty Music Software"
    BUNDLE_ID "com.libertymusicsoftware.maestro"
    PLUGIN_MANUFACTURER_CODE Lbms
    PLUGIN_CODE Lmst
    PRODUCT_NAME "LIBERTY MAESTRO"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    FORMATS ${MAESTRO_FORMATS}
    COPY_PLUGIN_AFTER_BUILD FALSE)
  target_sources(LibertyMaestro PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/MidiEditorPanel.cpp)
  target_compile_definitions(LibertyMaestro PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(LibertyMaestro PRIVATE MaestroCore juce::juce_audio_utils juce::juce_recommended_config_flags)
  if(MSVC)
    target_compile_options(LibertyMaestro PRIVATE /utf-8)
  endif()
endif()
