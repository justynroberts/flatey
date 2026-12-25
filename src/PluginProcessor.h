// Struay - audio processor.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

#include "Effects.h"
#include "GranularEngine.h"
#include "Params.h"
#include "PianoEngine.h"
#include "SampleLibrary.h"
#include "VisualBus.h"

class StruayProcessor final : public juce::AudioProcessor,
                              private juce::AudioProcessorValueTreeState::Listener,
                              private juce::AsyncUpdater
{
public:
    StruayProcessor();
    ~StruayProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                         { return true; }

    const juce::String getName() const override             { return "Struay"; }
    bool acceptsMidi() const override                       { return true; }
    bool producesMidi() const override                      { return false; }
    bool isMidiEffect() const override                      { return false; }
    double getTailLengthSeconds() const override            { return 30.0; }

    int getNumPrograms() override                           { return 1; }
    int getCurrentProgram() override                        { return 0; }
    void setCurrentProgram (int) override                   {}
    const juce::String getProgramName (int) override        { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    void applyPreset (int index);
    int getPresetIndex() const noexcept                     { return presetIndex.load(); }

    /** Points the plugin at a folder of Salamander samples and remembers it. */
    bool setSampleFolder (const juce::File& folder);
    void reloadSamples();

    juce::AudioProcessorValueTreeState apvts;
    struay::SampleLibrary library;
    struay::VisualBus visuals;
    juce::MidiKeyboardState keyboardState;

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void handleAsyncUpdate() override;
    void handleMidi (const juce::MidiMessage&);
    void renderChunk (float* left, float* right, int numSamples);
    void readSettings();

    std::atomic<float>* raw (const char* paramId) const     { return apvts.getRawParameterValue (paramId); }

    struct RawParams
    {
        std::atomic<float> *pianoLevel, *felt, *dynamics, *release, *resonance, *noise, *tune, *quality;
        std::atomic<float> *grainLevel, *gPosition, *gScan, *gSpray, *gSize, *gDensity, *gDetune, *gShimmer,
                           *gSub, *gReverse, *gSpread, *gAttack, *gRelease, *gTone;
        std::atomic<float> *tapeWow, *tapeWarmth, *delayTime, *delayFb, *delayMix, *revSize, *revDecay,
                           *revDamp, *revShimmer, *revMix, *width, *outGain;
    } params {};

    std::shared_ptr<const struay::SampleSet> activeSet;   // audio thread
    struay::PianoEngine piano;
    struay::GranularEngine grains;
    struay::Tape tape;
    struay::PingPongDelay delay;
    struay::ShimmerReverb reverb;
    juce::dsp::Limiter<float> limiter;

    struay::PianoSettings pianoSettings;
    struay::GrainSettings grainSettings;
    struay::ShimmerReverb::Settings reverbSettings;

    float reverbMixSmooth = 0.0f, widthSmooth = 1.0f, gainSmooth = 1.0f;
    float outputPeak = 0.0f, pianoPeak = 0.0f, grainPeak = 0.0f;
    float wetL[struay::PianoEngine::maxBlock] {}, wetR[struay::PianoEngine::maxBlock] {};

    juce::File sampleFolder;
    std::atomic<int> presetIndex { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StruayProcessor)
};
