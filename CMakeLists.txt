cmake_minimum_required(VERSION 3.22)

project(Flatey VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

add_subdirectory(JUCE)

set(FLATEY_SOURCES
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/SampleLibrary.cpp)

set(FLATEY_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=0
    JUCE_USE_MP3AUDIOFORMAT=0
    # During development the samples are picked up straight from this checkout.
    FLATEY_DEV_SAMPLE_DIR="${CMAKE_SOURCE_DIR}/samples/SalamanderGrandPiano")

juce_add_plugin(Flatey
    COMPANY_NAME "Flatey"
    PLUGIN_MANUFACTURER_CODE Flty
    PLUGIN_CODE Flt1
    FORMATS VST3 Standalone
    PRODUCT_NAME "Flatey"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Piano Sampler
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

target_sources(Flatey PRIVATE ${FLATEY_SOURCES})
target_compile_definitions(Flatey PUBLIC ${FLATEY_DEFINITIONS})

target_link_libraries(Flatey
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

if(MSVC)
    target_compile_options(Flatey PRIVATE /W4 /fp:fast)
endif()

# Offline check: plays every preset through the processor and writes WAV files.
juce_add_console_app(FlateyRenderTest PRODUCT_NAME "FlateyRenderTest")
target_sources(FlateyRenderTest PRIVATE tests/RenderTest.cpp ${FLATEY_SOURCES})
target_include_directories(FlateyRenderTest PRIVATE src)
target_compile_definitions(FlateyRenderTest PRIVATE ${FLATEY_DEFINITIONS} JucePlugin_Name="Flatey")
target_link_libraries(FlateyRenderTest
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags)

# Host check: loads the built VST3 through JUCE's own VST3 host, as a DAW would.
juce_add_console_app(FlateyHostTest PRODUCT_NAME "FlateyHostTest")
target_sources(FlateyHostTest PRIVATE tests/HostTest.cpp)
target_compile_definitions(FlateyHostTest PRIVATE
    JUCE_PLUGINHOST_VST3=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)
target_link_libraries(FlateyHostTest
    PRIVATE
        juce::juce_audio_processors
        juce::juce_recommended_config_flags)
add_dependencies(FlateyHostTest Flatey_VST3)
