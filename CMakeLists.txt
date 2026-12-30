cmake_minimum_required(VERSION 3.22)
project(Fk2 VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# macOS deployment target
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")

# Fetch JUCE from GitHub
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# Add the application
juce_add_gui_app(Fk2
    PRODUCT_NAME "Fk2"
    COMPANY_NAME "Fk2"
    BUNDLE_ID "com.fk2.app"
)

# Source files
target_sources(Fk2
    PRIVATE
        src/Main.cpp
        src/MainComponent.h
        src/MainComponent.cpp
        src/audio/DeckAudioSource.h
        src/audio/DeckAudioSource.cpp
        src/audio/AudioEngine.h
        src/audio/AudioEngine.cpp
        src/audio/MixerParameters.h
        src/audio/morph/MorphEffect.h
        src/audio/morph/MorphEffects.h
        src/audio/morph/MorphEffects.cpp
        src/audio/morph/MorphRack.h
        src/audio/morph/MorphRack.cpp
        src/audio/morph/SpectralEffect.h
        src/audio/morph/SpectralEffect.cpp
        src/audio/morph/BlendEffects.cpp
        src/audio/morph/ChopEffects.cpp
        src/audio/morph/GrainEffects.cpp
        src/audio/morph/SpectralEffects.cpp
        src/audio/morph/ModEffects.cpp
        src/audio/MeterLevels.h
        src/ui/TransportControls.h
        src/ui/TransportControls.cpp
        src/ui/PitchFader.h
        src/ui/PitchFader.cpp
        src/ui/DeckComponent.h
        src/ui/DeckComponent.cpp
        src/ui/AudioSettingsComponent.h
        src/ui/AudioSettingsComponent.cpp
        src/ui/ErrorDialog.h
        src/ui/ErrorDialog.cpp
        src/ui/VolumeFader.h
        src/ui/VolumeFader.cpp
        src/ui/MixerComponent.h
        src/ui/MixerComponent.cpp
        # Phase 3: Waveform visualization components
        src/ui/OverviewWaveform.h
        src/ui/OverviewWaveform.cpp
        src/ui/ScrollingWaveform.h
        src/ui/ScrollingWaveform.cpp
        src/ui/WaveformView.h
        src/ui/WaveformView.cpp
        src/ui/LevelMeter.h
        src/ui/LevelMeter.cpp
        src/ui/TimeDisplay.h
        src/ui/TimeDisplay.cpp
        src/ui/BPMDisplay.h
        src/ui/BPMDisplay.cpp
        # Phase 4: Beat detection and grid
        src/audio/BackgroundAnalyzer.h
        src/audio/BackgroundAnalyzer.cpp
        src/audio/BpmDetector.h
        src/audio/BpmDetector.cpp
        src/audio/TrackMetadata.h
        src/audio/TrackMetadata.cpp
        src/audio/BeatGrid.h
        src/audio/BeatGrid.cpp
        # Phase 5: Sync engine
        src/audio/SyncManager.h
        src/audio/SyncManager.cpp
        src/ui/SyncButton.h
        src/ui/SyncButton.cpp
        # Phase 6: Session management
        src/audio/Session.h
        src/audio/Session.cpp
        src/ui/TrackListModel.h
        src/ui/TrackListModel.cpp
        src/ui/TrackListComponent.h
        src/ui/TrackListComponent.cpp
)

# Compile definitions
target_compile_definitions(Fk2
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_USE_FLAC=1
        JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Fk2,JUCE_PRODUCT_NAME>"
        JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Fk2,JUCE_VERSION>"
)

# Link JUCE modules
target_link_libraries(Fk2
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
        juce::juce_recommended_warning_flags
)

# Generate JuceHeader.h for convenience includes
juce_generate_juce_header(Fk2)

# Headless tests (off by default so the app build stays quick)
option(FK2_BUILD_TESTS "Build the Fk2 test runner" OFF)
if(FK2_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
