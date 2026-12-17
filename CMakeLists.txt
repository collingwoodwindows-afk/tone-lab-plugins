cmake_minimum_required(VERSION 3.22)
project(MKGEE VERSION 0.3.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE 8.0.4: use the local copy if present, otherwise fetch it (fresh clones / CI)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt)
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Windows: VST3. Mac: VST3 + AU (Logic / GarageBand / Ableton)
set(MKG_FORMATS VST3)
if(APPLE)
    list(APPEND MKG_FORMATS AU)
endif()

set(MKGEE_SOURCES Source/MkgeeProcessor.cpp Source/MkgeeEditor.cpp)
set(MKGEE_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

juce_add_plugin(ToneLab
 COMPANY_NAME "Tone Lab" PLUGIN_MANUFACTURER_CODE Tnlb PLUGIN_CODE Tlo1
 FORMATS ${MKG_FORMATS} PRODUCT_NAME "Tone Lab One"
 BUNDLE_ID com.tonelab.one IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE
 COPY_PLUGIN_AFTER_BUILD FALSE VST3_CATEGORIES Fx)
target_sources(ToneLab PRIVATE Source/One.cpp Source/MkgeeEditor.cpp)
foreach(bank Mkgee Khruangbin OceanAlley Whitehorse Mood Synth Vox Olivia Box)
 set(src Source/${bank}Processor.cpp)
 target_sources(ToneLab PRIVATE ${src})
 set_source_files_properties(${src} PROPERTIES COMPILE_DEFINITIONS "createPluginFilter=make${bank}")
endforeach()
target_compile_definitions(ToneLab PUBLIC ${MKGEE_DEFS} MKGEE_MODULE=0)
target_link_libraries(ToneLab PRIVATE juce::juce_audio_utils juce::juce_dsp)
if(MSVC)
    target_compile_options(ToneLab PRIVATE /utf-8 /bigobj)
endif()
