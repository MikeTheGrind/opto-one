cmake_minimum_required(VERSION 3.22)
project(OPTO_ONE VERSION 0.1.0 LANGUAGES CXX)

include(CTest)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(OPTO_FORMATS VST3 AU Standalone)
else()
    set(OPTO_FORMATS VST3 Standalone)
endif()

juce_add_plugin(OPTO_ONE
    COMPANY_NAME "OPTO ONE Audio"
    BUNDLE_ID "audio.optoone.compressor"
    PLUGIN_MANUFACTURER_CODE OpOn
    PLUGIN_CODE Op01
    FORMATS ${OPTO_FORMATS}
    PRODUCT_NAME "OPTO ONE"
    DESCRIPTION "Optical leveling amplifier"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

juce_generate_juce_header(OPTO_ONE)

target_sources(OPTO_ONE PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/DSP/OptoEnvelope.h
    Source/DSP/StereoOptoEngine.h
    Source/DSP/AnalogOutputStage.h
    Source/DSP/RecordingAnalysis.h
)

target_compile_features(OPTO_ONE PRIVATE cxx_std_20)
target_compile_definitions(OPTO_ONE PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(OPTO_ONE PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

if(BUILD_TESTING)
    add_executable(opto_dsp_tests Tests/OptoEnvelopeTests.cpp)
    target_compile_features(opto_dsp_tests PRIVATE cxx_std_20)
    add_test(NAME opto_dsp_tests COMMAND opto_dsp_tests)

    add_executable(opto_audio_quality_tests Tests/AudioQualityTests.cpp)
    target_compile_features(opto_audio_quality_tests PRIVATE cxx_std_20)
    add_test(NAME opto_audio_quality_tests COMMAND opto_audio_quality_tests)

    add_executable(opto_oversampling_tests Tests/OversamplingQualityTests.cpp)
    target_compile_features(opto_oversampling_tests PRIVATE cxx_std_20)
    target_link_libraries(opto_oversampling_tests PRIVATE juce::juce_dsp)
    add_test(NAME opto_oversampling_tests COMMAND opto_oversampling_tests)
endif()
