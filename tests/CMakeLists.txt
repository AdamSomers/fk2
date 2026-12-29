# Headless tests. Builds the audio engine and deck UI without opening a window
# or an audio device. To run them:
#   cmake -B build-tests -DFK2_BUILD_TESTS=ON && cmake --build build-tests --target Fk2Tests -j 8
#   ctest --test-dir build-tests --output-on-failure
juce_add_console_app(Fk2Tests PRODUCT_NAME "Fk2Tests")

get_target_property(FK2_SOURCES Fk2 SOURCES)
set(FK2_TEST_SOURCES)
foreach(src ${FK2_SOURCES})
    if(src MATCHES "^(src|lib)/.*\\.cpp$" AND NOT src MATCHES "src/Main(Component)?\\.cpp$")
        list(APPEND FK2_TEST_SOURCES ${CMAKE_SOURCE_DIR}/${src})
    endif()
endforeach()

target_sources(Fk2Tests PRIVATE TestMain.cpp BeatTests.cpp SyncTests.cpp MorphTests.cpp TrackListTests.cpp ${FK2_TEST_SOURCES})

target_compile_definitions(Fk2Tests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_FLAC=1
    JUCE_UNIT_TESTS=0)

target_link_libraries(Fk2Tests
    PRIVATE
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_basics
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

juce_generate_juce_header(Fk2Tests)

add_test(NAME Beats COMMAND Fk2Tests Beats)
add_test(NAME TrackList COMMAND Fk2Tests TrackList)
add_test(NAME Sync COMMAND Fk2Tests Sync)
add_test(NAME Timing COMMAND Fk2Tests Timing)
add_test(NAME Morph COMMAND Fk2Tests Morph)
