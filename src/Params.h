// Struay - parameter ids, layout and factory presets.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace struay
{

namespace id
{
    // Piano
    inline constexpr const char* pianoLevel = "pianoLevel";
    inline constexpr const char* felt       = "felt";
    inline constexpr const char* dynamics   = "dynamics";
    inline constexpr const char* release    = "release";
    inline constexpr const char* resonance  = "resonance";
    inline constexpr const char* noise      = "noise";
    inline constexpr const char* tune       = "tune";
    inline constexpr const char* quality    = "quality";

    // Grains
    inline constexpr const char* grainLevel = "grainLevel";
    inline constexpr const char* gPosition  = "gPosition";
    inline constexpr const char* gScan      = "gScan";
    inline constexpr const char* gSpray     = "gSpray";
    inline constexpr const char* gSize      = "gSize";
    inline constexpr const char* gDensity   = "gDensity";
    inline constexpr const char* gDetune    = "gDetune";
    inline constexpr const char* gShimmer   = "gShimmer";
    inline constexpr const char* gSub       = "gSub";
    inline constexpr const char* gReverse   = "gReverse";
    inline constexpr const char* gSpread    = "gSpread";
    inline constexpr const char* gAttack    = "gAttack";
    inline constexpr const char* gRelease   = "gRelease";
    inline constexpr const char* gTone      = "gTone";

    // Space
    inline constexpr const char* tapeWow    = "tapeWow";
    inline constexpr const char* tapeWarmth = "tapeWarmth";
    inline constexpr const char* delayTime  = "delayTime";
    inline constexpr const char* delayFb    = "delayFeedback";
    inline constexpr const char* delayMix   = "delayMix";
    inline constexpr const char* revSize    = "revSize";
    inline constexpr const char* revDecay   = "revDecay";
    inline constexpr const char* revDamp    = "revDamp";
    inline constexpr const char* revShimmer = "revShimmer";
    inline constexpr const char* revMix     = "revMix";
    inline constexpr const char* width      = "width";
    inline constexpr const char* outGain    = "outGain";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto percent = [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; };

    auto addUnit = [&] (const char* pid, const String& name, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { pid, 1 }, name, NormalisableRange<float> (0.0f, 1.0f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    };

    auto addRange = [&] (const char* pid, const String& name, float lo, float hi, float centre, float def,
                         const String& unit, int decimals)
    {
        NormalisableRange<float> range (lo, hi);
        if (centre > lo && centre < hi)
            range.setSkewForCentre (centre);

        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { pid, 1 }, name, range, def,
            AudioParameterFloatAttributes().withStringFromValueFunction (
                [unit, decimals] (float v, int) { return String (v, decimals) + " " + unit; })));
    };

    // Piano
    addUnit  (id::pianoLevel, "Piano Level", 0.7f);
    addUnit  (id::felt,       "Felt", 0.0f);
    addUnit  (id::dynamics,   "Dynamics", 0.73f);
    addRange (id::release,    "Release", 0.05f, 3.0f, 0.5f, 0.35f, "s", 2);
    addUnit  (id::resonance,  "Resonance", 0.5f);
    addUnit  (id::noise,      "Mechanics", 0.5f);
    addRange (id::tune,       "Tune", -50.0f, 50.0f, 0.0f, 0.0f, "ct", 1);
    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { id::quality, 1 }, "Sample Detail",
        StringArray { "Light (4 layers)", "Standard (8 layers)", "Full (16 layers)" }, 1));

    // Grains
    addUnit  (id::grainLevel, "Grain Level", 0.0f);
    addUnit  (id::gPosition,  "Grain Position", 0.15f);
    addRange (id::gScan,      "Grain Scan", -1.0f, 1.0f, 0.0f, 0.1f, "x", 2);
    addUnit  (id::gSpray,     "Grain Spray", 0.3f);
    addRange (id::gSize,      "Grain Size", 20.0f, 1500.0f, 250.0f, 280.0f, "ms", 0);
    addRange (id::gDensity,   "Grain Density", 1.0f, 60.0f, 12.0f, 14.0f, "/s", 1);
    addUnit  (id::gDetune,    "Grain Detune", 0.15f);
    addUnit  (id::gShimmer,   "Grain Octave Up", 0.0f);
    addUnit  (id::gSub,       "Grain Octave Down", 0.0f);
    addUnit  (id::gReverse,   "Grain Reverse", 0.0f);
    addUnit  (id::gSpread,    "Grain Spread", 0.7f);
    addRange (id::gAttack,    "Grain Attack", 0.01f, 8.0f, 1.0f, 0.6f, "s", 2);
    addRange (id::gRelease,   "Grain Release", 0.05f, 15.0f, 2.5f, 2.5f, "s", 2);
    addUnit  (id::gTone,      "Grain Tone", 0.7f);

    // Space
    addUnit  (id::tapeWow,    "Tape Wow", 0.0f);
    addUnit  (id::tapeWarmth, "Tape Warmth", 0.15f);
    addRange (id::delayTime,  "Delay Time", 40.0f, 2000.0f, 450.0f, 430.0f, "ms", 0);
    addRange (id::delayFb,    "Delay Feedback", 0.0f, 0.92f, 0.0f, 0.4f, "", 2);
    addUnit  (id::delayMix,   "Delay Mix", 0.0f);
    addUnit  (id::revSize,    "Reverb Size", 0.6f);
    addRange (id::revDecay,   "Reverb Decay", 0.4f, 60.0f, 6.0f, 4.5f, "s", 1);
    addUnit  (id::revDamp,    "Reverb Damping", 0.45f);
    addUnit  (id::revShimmer, "Reverb Shimmer", 0.0f);
    addUnit  (id::revMix,     "Reverb Mix", 0.25f);
    addRange (id::width,      "Width", 0.0f, 2.0f, 0.0f, 1.0f, "x", 2);
    addRange (id::outGain,    "Output", -24.0f, 12.0f, 0.0f, 0.0f, "dB", 1);

    return layout;
}

//==============================================================================
struct PresetValue { const char* paramId; float value; };

struct Preset
{
    const char* name;
    std::vector<PresetValue> values;   // anything not listed returns to its default
};

inline const std::vector<Preset>& getFactoryPresets()
{
    static const std::vector<Preset> presets
    {
        { "Struay", {} },

        { "Felt", {
            { id::felt, 0.85f }, { id::noise, 0.85f }, { id::dynamics, 0.55f }, { id::release, 0.45f },
            { id::tapeWarmth, 0.35f }, { id::revSize, 0.35f }, { id::revDecay, 2.8f }, { id::revMix, 0.22f } } },

        { "Tape Nocturne", {
            { id::felt, 0.55f }, { id::noise, 0.65f }, { id::tapeWow, 0.45f }, { id::tapeWarmth, 0.5f },
            { id::delayTime, 520.0f }, { id::delayFb, 0.45f }, { id::delayMix, 0.18f },
            { id::revDecay, 6.0f }, { id::revMix, 0.35f } } },

        { "Island Mist", {
            { id::felt, 0.3f }, { id::grainLevel, 0.45f }, { id::gSize, 420.0f }, { id::gDensity, 18.0f },
            { id::gShimmer, 0.15f }, { id::gSpray, 0.35f }, { id::gAttack, 1.2f }, { id::gRelease, 5.0f },
            { id::revSize, 0.8f }, { id::revDecay, 9.0f }, { id::revMix, 0.45f } } },

        { "Glass Drift", {
            { id::pianoLevel, 0.4f }, { id::felt, 0.4f }, { id::grainLevel, 0.6f }, { id::gSize, 160.0f },
            { id::gDensity, 30.0f }, { id::gShimmer, 0.6f }, { id::gDetune, 0.25f }, { id::gSpread, 1.0f },
            { id::gReverse, 0.3f }, { id::gAttack, 0.3f }, { id::gRelease, 4.0f }, { id::gTone, 0.9f },
            { id::revShimmer, 0.35f }, { id::revDecay, 12.0f }, { id::revSize, 0.85f }, { id::revMix, 0.5f } } },

        { "Frozen Fjord", {
            { id::pianoLevel, 0.0f }, { id::grainLevel, 0.8f }, { id::gPosition, 0.25f }, { id::gScan, 0.0f },
            { id::gSpray, 0.15f }, { id::gSize, 900.0f }, { id::gDensity, 10.0f }, { id::gSub, 0.4f },
            { id::gAttack, 3.0f }, { id::gRelease, 10.0f }, { id::gTone, 0.45f },
            { id::revSize, 1.0f }, { id::revDecay, 25.0f }, { id::revDamp, 0.6f }, { id::revMix, 0.6f } } },

        { "Aurora", {
            { id::pianoLevel, 0.3f }, { id::felt, 0.5f }, { id::grainLevel, 0.7f }, { id::gReverse, 0.7f },
            { id::gScan, -0.2f }, { id::gShimmer, 0.35f }, { id::gSub, 0.2f }, { id::gSize, 600.0f },
            { id::gDensity, 16.0f }, { id::gAttack, 1.5f }, { id::gRelease, 7.0f }, { id::tapeWow, 0.3f },
            { id::delayTime, 700.0f }, { id::delayFb, 0.6f }, { id::delayMix, 0.3f },
            { id::revShimmer, 0.55f }, { id::revDecay, 18.0f }, { id::revSize, 0.9f }, { id::revMix, 0.55f } } },

        { "Undertow", {
            { id::pianoLevel, 0.6f }, { id::felt, 0.7f }, { id::noise, 0.7f }, { id::grainLevel, 0.4f },
            { id::gSub, 0.8f }, { id::gSize, 1200.0f }, { id::gDensity, 6.0f }, { id::gTone, 0.3f },
            { id::gAttack, 2.0f }, { id::gRelease, 8.0f }, { id::tapeWarmth, 0.6f },
            { id::revDecay, 10.0f }, { id::revDamp, 0.65f }, { id::revMix, 0.4f } } },
    };

    return presets;
}

} // namespace struay
