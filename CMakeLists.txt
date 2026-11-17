cmake_minimum_required(VERSION 3.22)
project(MKGEE VERSION 0.1.0)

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

# target  module  plugin-code  product-name
function(mkgee_plugin target module code name)
    juce_add_plugin(${target}
        COMPANY_NAME "Tone Lab"
        PLUGIN_MANUFACTURER_CODE Tnlb
        PLUGIN_CODE ${code}
        FORMATS ${MKG_FORMATS}
        BUNDLE_ID com.tonelab.${target}
        PRODUCT_NAME "${name}"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Fx)
    target_sources(${target} PRIVATE ${MKGEE_SOURCES})
    target_compile_definitions(${target} PUBLIC ${MKGEE_DEFS} MKGEE_MODULE=${module})
    target_link_libraries(${target}
        PRIVATE juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endfunction()

mkgee_plugin(MkgeeTone     0 Mkge "MKGEE")
mkgee_plugin(MkgDrop       1 Mkdr "MKG Drop")
mkgee_plugin(Mkg424        2 Mk42 "MKG 424")
mkgee_plugin(MkgChorus     3 Mkch "MKG Chorus")
mkgee_plugin(MkgTapeEcho   4 Mkec "MKG Tape Echo")
mkgee_plugin(MkgDirtVerb   5 Mkvb "MKG Dirt Verb")
mkgee_plugin(MkgCassette   6 Mkcs "MKG Cassette")

# standalone processors: target  source  code  name  is-synth
function(mkg_extra target source code name synth)
    juce_add_plugin(${target}
        COMPANY_NAME "Tone Lab"
        PLUGIN_MANUFACTURER_CODE Tnlb
        PLUGIN_CODE ${code}
        FORMATS ${MKG_FORMATS}
        BUNDLE_ID com.tonelab.${target}
        PRODUCT_NAME "${name}"
        IS_SYNTH ${synth}
        NEEDS_MIDI_INPUT ${synth}
        NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(${target} PRIVATE ${source})
    target_compile_definitions(${target} PUBLIC ${MKGEE_DEFS})
    target_link_libraries(${target}
        PRIVATE juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endfunction()

mkg_extra(MkgMood  Source/MoodProcessor.cpp  Mkmd "MKG Mood"  FALSE)
mkg_extra(MkgSynth Source/SynthProcessor.cpp Mksy "MKG Synth" FALSE)
mkg_extra(MkgBox   Source/BoxProcessor.cpp   Mkbx "MKG Box"   TRUE)

# Offline render harness: pushes a synthetic guitar through every preset and writes WAVs + stats.
juce_add_console_app(MkgeeRender PRODUCT_NAME "MkgeeRender")
target_sources(MkgeeRender PRIVATE Tools/Render.cpp ${MKGEE_SOURCES})
target_compile_definitions(MkgeeRender PRIVATE ${MKGEE_DEFS} MKGEE_NO_PLUGIN_ENTRY=1 MKGEE_MODULE=0)
target_link_libraries(MkgeeRender
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Reference build: the all-in-one with every post-first-version addition compiled out (LOW shelf, head bump,
# X-VERB, MOOD). Used to prove the shipped plugin is sample-identical to the original tone with the buttons off.
juce_add_console_app(MkgeeRenderRef PRODUCT_NAME "MkgeeRenderRef")
target_sources(MkgeeRenderRef PRIVATE Tools/Render.cpp ${MKGEE_SOURCES})
target_compile_definitions(MkgeeRenderRef PRIVATE ${MKGEE_DEFS} MKGEE_NO_PLUGIN_ENTRY=1 MKGEE_MODULE=0 MKGEE_REFERENCE=1)
target_link_libraries(MkgeeRenderRef
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# ---- Artist all-in-ones (separate code from MKGEE: ToneBlocks.h + AllInOneBase.h)
mkg_extra(Khruangbin Source/KhruangbinProcessor.cpp Mkkb "KHRUANGBIN" FALSE)
mkg_extra(OceanAlley Source/OceanAlleyProcessor.cpp Mkoa "OCEAN ALLEY" FALSE)
mkg_extra(OldSchoolVox Source/VoxProcessor.cpp Mkos "OLD SCHOOL VOX" FALSE)
mkg_extra(OliviaDeanVox Source/OliviaProcessor.cpp Mkod "OLIVIA DEAN VOX" FALSE)
mkg_extra(Whitehorse Source/WhitehorseProcessor.cpp Mkwh "WHITEHORSE" FALSE)

juce_add_console_app(RenderTones PRODUCT_NAME "RenderTones")
target_sources(RenderTones PRIVATE Tools/RenderTones.cpp)
target_compile_definitions(RenderTones PRIVATE ${MKGEE_DEFS})
target_link_libraries(RenderTones
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

juce_add_console_app(RenderVox PRODUCT_NAME "RenderVox")
target_sources(RenderVox PRIVATE Tools/RenderVox.cpp)
target_compile_definitions(RenderVox PRIVATE ${MKGEE_DEFS})
target_link_libraries(RenderVox
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

juce_add_console_app(RenderTune PRODUCT_NAME "RenderTune")
target_sources(RenderTune PRIVATE Tools/RenderTune.cpp)
target_compile_definitions(RenderTune PRIVATE ${MKGEE_DEFS})
target_link_libraries(RenderTune
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
