cmake_minimum_required(VERSION 3.22)
project(LibertyMaestro VERSION 1.0.5 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# JUCE strings receive UTF-8 regardless of the Windows ANSI code page.
if(MSVC)
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
endif()
option(MAESTRO_BUILD_PLUGIN "Build JUCE plugin formats" ON)
add_library(MaestroCore STATIC Source/Orchestration.cpp Source/MidiAnalysis.cpp Source/ProfessionalOrchestration.cpp Source/Articulation.cpp Source/MidiEditor.cpp Source/PreviewSchedule.cpp Source/Performance.cpp Source/DawTransport.cpp Source/ScoreExport.cpp Source/PresetEngine.cpp Source/UiLayout.cpp)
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
add_executable(MaestroPreviewTests Tests/PreviewTests.cpp)
target_link_libraries(MaestroPreviewTests PRIVATE MaestroCore)
add_test(NAME MaestroPreviewTests COMMAND MaestroPreviewTests)
add_executable(MaestroPerformanceTests Tests/PerformanceTests.cpp)
target_link_libraries(MaestroPerformanceTests PRIVATE MaestroCore)
add_test(NAME MaestroPerformanceTests COMMAND MaestroPerformanceTests)
add_executable(MaestroDawTests Tests/DawTests.cpp)
target_link_libraries(MaestroDawTests PRIVATE MaestroCore)
add_test(NAME MaestroDawTests COMMAND MaestroDawTests)
add_executable(MaestroScoreTests Tests/ScoreTests.cpp)
target_link_libraries(MaestroScoreTests PRIVATE MaestroCore)
add_test(NAME MaestroScoreTests COMMAND MaestroScoreTests)
add_executable(MaestroPresetTests Tests/PresetTests.cpp)
target_link_libraries(MaestroPresetTests PRIVATE MaestroCore)
add_test(NAME MaestroPresetTests COMMAND MaestroPresetTests)
add_executable(MaestroUiLayoutTests Tests/UiLayoutTests.cpp)
target_link_libraries(MaestroUiLayoutTests PRIVATE MaestroCore)
add_test(NAME MaestroUiLayoutTests COMMAND MaestroUiLayoutTests)
add_executable(MaestroHostMatrixTests Tests/HostMatrixTests.cpp)
target_link_libraries(MaestroHostMatrixTests PRIVATE MaestroCore)
add_test(NAME MaestroHostMatrixTests COMMAND MaestroHostMatrixTests)
add_executable(MaestroEnduranceTests Tests/EnduranceTests.cpp)
target_link_libraries(MaestroEnduranceTests PRIVATE MaestroCore)
add_test(NAME MaestroEnduranceTests COMMAND MaestroEnduranceTests)
set_tests_properties(MaestroEnduranceTests PROPERTIES TIMEOUT 120)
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
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/MaestroIcon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/MaestroIconSmall.png"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    FORMATS ${MAESTRO_FORMATS}
    COPY_PLUGIN_AFTER_BUILD FALSE)
  target_sources(LibertyMaestro PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/MidiEditorPanel.cpp Source/InstrumentRack.cpp Source/PluginScanner.cpp Source/InstrumentPanel.cpp Source/PerformancePanel.cpp Source/DawPanel.cpp Source/ScorePanel.cpp Source/PresetStore.cpp Source/PresetPanel.cpp)
  target_compile_definitions(LibertyMaestro PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_PLUGINHOST_VST3=1 $<$<PLATFORM_ID:Darwin>:JUCE_PLUGINHOST_AU=1>)
  target_link_libraries(LibertyMaestro PRIVATE MaestroCore juce::juce_audio_utils juce::juce_recommended_config_flags)
  juce_add_console_app(MaestroHostTests PRODUCT_NAME "MaestroHostTests")
  target_sources(MaestroHostTests PRIVATE Tests/HostIntegrationTests.cpp)
  target_include_directories(MaestroHostTests PRIVATE Source)
  target_compile_definitions(MaestroHostTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_PLUGINHOST_VST3=1 $<$<PLATFORM_ID:Darwin>:JUCE_PLUGINHOST_AU=1>)
  target_link_libraries(MaestroHostTests PRIVATE LibertyMaestro MaestroCore juce::juce_audio_utils juce::juce_recommended_config_flags)
  add_test(NAME MaestroHostTests COMMAND MaestroHostTests)
  set_tests_properties(MaestroHostTests PROPERTIES TIMEOUT 120)
  juce_add_console_app(MaestroScanner PRODUCT_NAME "MaestroScanner")
  target_sources(MaestroScanner PRIVATE Source/ScannerMain.cpp)
  target_compile_definitions(MaestroScanner PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 $<$<PLATFORM_ID:Darwin>:JUCE_PLUGINHOST_AU=1>)
  target_link_libraries(MaestroScanner PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
  if(APPLE)
    juce_add_gui_app(MaestroLoadHost PRODUCT_NAME "MaestroLoadHost"
      COMPANY_NAME "Liberty Music Software" BUNDLE_ID "com.libertymusicsoftware.maestro.loadhost")
    target_sources(MaestroLoadHost PRIVATE Source/LoadHostMain.cpp)
    target_compile_definitions(MaestroLoadHost PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=1)
    target_link_libraries(MaestroLoadHost PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
  endif()
  foreach(format IN LISTS MAESTRO_FORMATS)
    add_dependencies(LibertyMaestro_${format} MaestroScanner)
    add_custom_command(TARGET LibertyMaestro_${format} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:MaestroScanner>" "$<TARGET_FILE_DIR:LibertyMaestro_${format}>")
    if(APPLE)
      add_dependencies(LibertyMaestro_${format} MaestroLoadHost)
      add_custom_command(TARGET LibertyMaestro_${format} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:LibertyMaestro_${format}>/../Helpers"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "$<TARGET_BUNDLE_DIR:MaestroLoadHost>" "$<TARGET_FILE_DIR:LibertyMaestro_${format}>/../Helpers/MaestroLoadHost.app")
    endif()
  endforeach()
  # Separate JUCE host: loads the produced wrapper, not the shared processor target.
  juce_add_gui_app(MaestroQualification PRODUCT_NAME "Liberty Maestro Qualification"
    COMPANY_NAME "Liberty Music Software" BUNDLE_ID "com.libertymusicsoftware.maestro.qualification")
  target_sources(MaestroQualification PRIVATE Source/QualificationMain.cpp)
  target_compile_definitions(MaestroQualification PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_PLUGINHOST_VST3=1 $<$<PLATFORM_ID:Darwin>:JUCE_PLUGINHOST_AU=1>)
  target_link_libraries(MaestroQualification PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
  add_dependencies(MaestroQualification LibertyMaestro_VST3)
  set(qualification_dir "${CMAKE_BINARY_DIR}/LibertyMaestro_artefacts/$<CONFIG>/Qualification")
  if(APPLE)
    add_custom_command(TARGET MaestroQualification POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory "${qualification_dir}"
      COMMAND ${CMAKE_COMMAND} -E copy_directory "$<TARGET_BUNDLE_DIR:MaestroQualification>" "${qualification_dir}/Liberty Maestro Qualification.app")
  else()
    add_custom_command(TARGET MaestroQualification POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory "${qualification_dir}"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:MaestroQualification>" "${qualification_dir}/Liberty Maestro Qualification.exe")
  endif()
  add_custom_command(TARGET MaestroQualification POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/docs/Qualification-FR.txt" "${qualification_dir}/Qualification-FR.txt")
  add_test(NAME MaestroWrapperQualification COMMAND MaestroQualification --ci
    "${CMAKE_BINARY_DIR}/LibertyMaestro_artefacts/$<CONFIG>/VST3/LIBERTY MAESTRO.vst3"
    "${qualification_dir}/CI-wrapper-report.json")
  set_tests_properties(MaestroWrapperQualification PROPERTIES TIMEOUT 360)
  if(MSVC)
    target_compile_options(LibertyMaestro PRIVATE /utf-8)
    target_compile_options(MaestroScanner PRIVATE /utf-8)
    target_compile_options(MaestroHostTests PRIVATE /utf-8)
    target_compile_options(MaestroQualification PRIVATE /utf-8)
  endif()
endif()

