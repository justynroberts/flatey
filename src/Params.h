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
    const char* group;                 // the menu section it sits in
    std::vector<PresetValue> values;   // anything not listed returns to its default
};

// Projects store a preset by number, so add new ones to the end only. The menu and arrows go by group.

inline const std::vector<Preset>& getFactoryPresets()
{
    static const std::vector<Preset> presets
    {
        { "Struay", "Piano", {} },

        { "Felt", "Piano", {
            { id::felt, 0.85f }, { id::noise, 0.85f }, { id::dynamics, 0.55f }, { id::release, 0.45f },
            { id::tapeWarmth, 0.35f }, { id::revSize, 0.35f }, { id::revDecay, 2.8f }, { id::revMix, 0.22f } } },

        { "Tape Nocturne", "Tape", {
            { id::felt, 0.55f }, { id::noise, 0.65f }, { id::tapeWow, 0.45f }, { id::tapeWarmth, 0.5f },
            { id::delayTime, 520.0f }, { id::delayFb, 0.45f }, { id::delayMix, 0.18f },
            { id::revDecay, 6.0f }, { id::revMix, 0.35f } } },

        { "Island Mist", "Clouds", {
            { id::felt, 0.3f }, { id::grainLevel, 0.45f }, { id::gSize, 420.0f }, { id::gDensity, 18.0f },
            { id::gShimmer, 0.15f }, { id::gSpray, 0.35f }, { id::gAttack, 1.2f }, { id::gRelease, 5.0f },
            { id::revSize, 0.8f }, { id::revDecay, 9.0f }, { id::revMix, 0.45f } } },

        { "Glass Drift", "Clouds", {
            { id::pianoLevel, 0.4f }, { id::felt, 0.4f }, { id::grainLevel, 0.6f }, { id::gSize, 160.0f },
            { id::gDensity, 30.0f }, { id::gShimmer, 0.6f }, { id::gDetune, 0.25f }, { id::gSpread, 1.0f },
            { id::gReverse, 0.3f }, { id::gAttack, 0.3f }, { id::gRelease, 4.0f }, { id::gTone, 0.9f },
            { id::revShimmer, 0.35f }, { id::revDecay, 12.0f }, { id::revSize, 0.85f }, { id::revMix, 0.5f } } },

        { "Frozen Fjord", "Frozen", {
            { id::pianoLevel, 0.0f }, { id::grainLevel, 0.8f }, { id::gPosition, 0.25f }, { id::gScan, 0.0f },
            { id::gSpray, 0.15f }, { id::gSize, 900.0f }, { id::gDensity, 10.0f }, { id::gSub, 0.4f },
            { id::gAttack, 3.0f }, { id::gRelease, 10.0f }, { id::gTone, 0.45f },
            { id::revSize, 1.0f }, { id::revDecay, 25.0f }, { id::revDamp, 0.6f }, { id::revMix, 0.6f } } },

        { "Aurora", "Frozen", {
            { id::pianoLevel, 0.3f }, { id::felt, 0.5f }, { id::grainLevel, 0.7f }, { id::gReverse, 0.7f },
            { id::gScan, -0.2f }, { id::gShimmer, 0.35f }, { id::gSub, 0.2f }, { id::gSize, 600.0f },
            { id::gDensity, 16.0f }, { id::gAttack, 1.5f }, { id::gRelease, 7.0f }, { id::tapeWow, 0.3f },
            { id::delayTime, 700.0f }, { id::delayFb, 0.6f }, { id::delayMix, 0.3f },
            { id::revShimmer, 0.55f }, { id::revDecay, 18.0f }, { id::revSize, 0.9f }, { id::revMix, 0.55f } } },

        { "Undertow", "Deep", {
            { id::pianoLevel, 0.6f }, { id::felt, 0.7f }, { id::noise, 0.7f }, { id::grainLevel, 0.4f },
            { id::gSub, 0.8f }, { id::gSize, 1200.0f }, { id::gDensity, 6.0f }, { id::gTone, 0.3f },
            { id::gAttack, 2.0f }, { id::gRelease, 8.0f }, { id::tapeWarmth, 0.6f },
            { id::revDecay, 10.0f }, { id::revDamp, 0.65f }, { id::revMix, 0.4f } } },

        { "Salon", "Piano", {
            { id::dynamics, 0.6f }, { id::release, 0.4f }, { id::resonance, 0.55f }, { id::revSize, 0.3f },
            { id::revDecay, 1.8f }, { id::revDamp, 0.55f }, { id::revMix, 0.18f } } },

        { "Concert Hall", "Piano", {
            { id::dynamics, 0.85f }, { id::resonance, 0.65f }, { id::noise, 0.3f }, { id::revSize, 0.85f },
            { id::revDecay, 3.8f }, { id::revDamp, 0.35f }, { id::revMix, 0.32f }, { id::width, 1.2f } } },

        { "Close Mic", "Piano", {
            { id::felt, 0.15f }, { id::noise, 0.9f }, { id::resonance, 0.4f }, { id::release, 0.25f },
            { id::tapeWarmth, 0.25f }, { id::revSize, 0.2f }, { id::revDecay, 0.9f }, { id::revMix, 0.08f },
            { id::width, 0.8f } } },

        { "Pop Bright", "Piano", {
            { id::dynamics, 0.4f }, { id::felt, 0.0f }, { id::noise, 0.15f }, { id::resonance, 0.35f },
            { id::release, 0.2f }, { id::tapeWarmth, 0.1f }, { id::revSize, 0.4f }, { id::revDecay, 1.6f },
            { id::revDamp, 0.2f }, { id::revMix, 0.14f }, { id::width, 1.3f }, { id::outGain, -2.0f } } },

        { "Una Corda", "Piano", {
            { id::felt, 0.65f }, { id::dynamics, 0.5f }, { id::noise, 0.5f }, { id::resonance, 0.7f },
            { id::release, 0.6f }, { id::tapeWarmth, 0.25f }, { id::revSize, 0.5f }, { id::revDecay, 3.2f },
            { id::revMix, 0.24f }, { id::outGain, -3.0f } } },

        { "Practice Room", "Piano", {
            { id::noise, 0.8f }, { id::dynamics, 0.8f }, { id::resonance, 0.3f }, { id::tune, -6.0f },
            { id::tapeWarmth, 0.2f }, { id::revSize, 0.15f }, { id::revDecay, 0.7f }, { id::revDamp, 0.3f },
            { id::revMix, 0.2f }, { id::width, 0.6f } } },

        { "Whispered", "Piano", {
            { id::felt, 1.0f }, { id::dynamics, 0.35f }, { id::noise, 1.0f }, { id::release, 0.7f },
            { id::tapeWarmth, 0.45f }, { id::resonance, 0.6f }, { id::revSize, 0.45f }, { id::revDecay, 4.0f },
            { id::revDamp, 0.65f }, { id::revMix, 0.26f }, { id::outGain, -2.0f } } },

        { "Worn Cassette", "Tape", {
            { id::felt, 0.4f }, { id::tapeWow, 0.75f }, { id::tapeWarmth, 0.75f }, { id::noise, 0.6f },
            { id::tune, -12.0f }, { id::revSize, 0.35f }, { id::revDecay, 2.2f }, { id::revDamp, 0.7f },
            { id::revMix, 0.2f }, { id::width, 0.7f }, { id::outGain, -3.0f } } },

        { "Slow Reel", "Tape", {
            { id::felt, 0.5f }, { id::tapeWow, 0.55f }, { id::tapeWarmth, 0.55f }, { id::delayTime, 780.0f },
            { id::delayFb, 0.55f }, { id::delayMix, 0.28f }, { id::revDecay, 5.0f }, { id::revMix, 0.3f }, { id::outGain, -3.5f } } },

        { "Attic Recording", "Tape", {
            { id::felt, 0.7f }, { id::tapeWow, 0.6f }, { id::tapeWarmth, 0.85f }, { id::noise, 0.95f },
            { id::dynamics, 0.4f }, { id::revSize, 0.25f }, { id::revDecay, 1.5f }, { id::revDamp, 0.8f },
            { id::revMix, 0.22f }, { id::width, 0.45f }, { id::outGain, -4.0f } } },

        { "Echo Chamber", "Tape", {
            { id::felt, 0.2f }, { id::tapeWarmth, 0.35f }, { id::delayTime, 360.0f }, { id::delayFb, 0.62f },
            { id::delayMix, 0.34f }, { id::revSize, 0.6f }, { id::revDecay, 4.0f }, { id::revMix, 0.28f },
            { id::width, 1.3f }, { id::outGain, -3.0f } } },

        { "Dotted Echo", "Tape", {
            { id::felt, 0.25f }, { id::dynamics, 0.6f }, { id::delayTime, 562.0f }, { id::delayFb, 0.5f },
            { id::delayMix, 0.3f }, { id::tapeWarmth, 0.2f }, { id::revSize, 0.55f }, { id::revDecay, 3.4f },
            { id::revMix, 0.24f }, { id::outGain, -2.0f } } },

        { "Letters From Harris", "Tape", {
            { id::felt, 0.75f }, { id::tapeWow, 0.4f }, { id::tapeWarmth, 0.5f }, { id::noise, 0.7f },
            { id::grainLevel, 0.2f }, { id::gSize, 350.0f }, { id::gDensity, 12.0f }, { id::gAttack, 0.8f },
            { id::gRelease, 4.0f }, { id::gTone, 0.45f }, { id::delayTime, 640.0f }, { id::delayFb, 0.4f },
            { id::delayMix, 0.16f }, { id::revDecay, 7.0f }, { id::revMix, 0.36f }, { id::outGain, -3.5f } } },

        { "Morning Haar", "Clouds", {
            { id::pianoLevel, 0.5f }, { id::felt, 0.5f }, { id::grainLevel, 0.5f }, { id::gSize, 500.0f },
            { id::gDensity, 20.0f }, { id::gSpray, 0.45f }, { id::gShimmer, 0.1f }, { id::gAttack, 1.8f },
            { id::gRelease, 6.0f }, { id::gTone, 0.5f }, { id::revSize, 0.85f }, { id::revDecay, 10.0f },
            { id::revDamp, 0.6f }, { id::revMix, 0.5f } } },

        { "Snow Globe", "Clouds", {
            { id::pianoLevel, 0.35f }, { id::felt, 0.3f }, { id::grainLevel, 0.6f }, { id::gSize, 90.0f },
            { id::gDensity, 38.0f }, { id::gSpray, 0.6f }, { id::gShimmer, 0.75f }, { id::gDetune, 0.1f },
            { id::gSpread, 1.0f }, { id::gAttack, 0.1f }, { id::gRelease, 3.0f }, { id::gTone, 1.0f },
            { id::revSize, 0.7f }, { id::revDecay, 8.0f }, { id::revDamp, 0.2f }, { id::revShimmer, 0.25f },
            { id::revMix, 0.42f }, { id::outGain, 5.0f } } },

        { "Halo", "Clouds", {
            { id::pianoLevel, 0.55f }, { id::felt, 0.45f }, { id::grainLevel, 0.45f }, { id::gShimmer, 0.45f },
            { id::gSize, 380.0f }, { id::gDensity, 18.0f }, { id::gAttack, 0.9f }, { id::gRelease, 5.0f },
            { id::gTone, 0.75f }, { id::revSize, 0.9f }, { id::revDecay, 14.0f }, { id::revShimmer, 0.6f },
            { id::revMix, 0.5f } } },

        { "Murmuration", "Clouds", {
            { id::pianoLevel, 0.25f }, { id::grainLevel, 0.7f }, { id::gSize, 70.0f }, { id::gDensity, 48.0f },
            { id::gSpray, 0.8f }, { id::gDetune, 0.45f }, { id::gSpread, 1.0f }, { id::gScan, 0.4f },
            { id::gAttack, 0.2f }, { id::gRelease, 2.5f }, { id::gTone, 0.65f }, { id::revSize, 0.6f },
            { id::revDecay, 6.0f }, { id::revMix, 0.36f }, { id::outGain, 4.0f } } },

        { "Drifting Pages", "Clouds", {
            { id::pianoLevel, 0.55f }, { id::felt, 0.4f }, { id::grainLevel, 0.45f }, { id::gSize, 240.0f },
            { id::gDensity, 9.0f }, { id::gSpray, 0.7f }, { id::gReverse, 0.4f }, { id::gSpread, 0.9f },
            { id::gAttack, 0.3f }, { id::gRelease, 3.5f }, { id::delayTime, 480.0f }, { id::delayFb, 0.5f },
            { id::delayMix, 0.25f }, { id::revDecay, 7.0f }, { id::revMix, 0.38f } } },

        { "Rain on Glass", "Clouds", {
            { id::pianoLevel, 0.45f }, { id::felt, 0.55f }, { id::grainLevel, 0.55f }, { id::gSize, 45.0f },
            { id::gDensity, 22.0f }, { id::gSpray, 0.9f }, { id::gShimmer, 0.3f }, { id::gAttack, 0.05f },
            { id::gRelease, 4.0f }, { id::gTone, 0.9f }, { id::delayTime, 290.0f }, { id::delayFb, 0.55f },
            { id::delayMix, 0.3f }, { id::revSize, 0.75f }, { id::revDecay, 6.5f }, { id::revMix, 0.38f }, { id::outGain, 3.5f } } },

        { "Machair", "Clouds", {
            { id::pianoLevel, 0.6f }, { id::felt, 0.35f }, { id::grainLevel, 0.35f }, { id::gSize, 620.0f },
            { id::gDensity, 12.0f }, { id::gDetune, 0.3f }, { id::gAttack, 1.4f }, { id::gRelease, 6.0f },
            { id::tapeWarmth, 0.3f }, { id::tapeWow, 0.2f }, { id::revSize, 0.8f }, { id::revDecay, 9.0f },
            { id::revMix, 0.42f } } },

        { "Black Ice", "Frozen", {
            { id::pianoLevel, 0.0f }, { id::grainLevel, 0.8f }, { id::gPosition, 0.5f }, { id::gScan, 0.0f },
            { id::gSpray, 0.08f }, { id::gSize, 1200.0f }, { id::gDensity, 8.0f }, { id::gDetune, 0.08f },
            { id::gAttack, 2.5f }, { id::gRelease, 9.0f }, { id::gTone, 0.6f }, { id::revSize, 1.0f },
            { id::revDecay, 30.0f }, { id::revDamp, 0.4f }, { id::revMix, 0.55f }, { id::outGain, 3.5f } } },

        { "Northern Lights", "Frozen", {
            { id::pianoLevel, 0.15f }, { id::grainLevel, 0.7f }, { id::gPosition, 0.3f }, { id::gScan, 0.0f },
            { id::gSpray, 0.25f }, { id::gSize, 700.0f }, { id::gDensity, 14.0f }, { id::gShimmer, 0.6f },
            { id::gDetune, 0.25f }, { id::gSpread, 1.0f }, { id::gAttack, 2.0f }, { id::gRelease, 10.0f },
            { id::gTone, 0.85f }, { id::revShimmer, 0.8f }, { id::revSize, 1.0f }, { id::revDecay, 28.0f },
            { id::revDamp, 0.25f }, { id::revMix, 0.6f }, { id::outGain, 2.5f } } },

        { "Bowed Strings", "Frozen", {
            { id::pianoLevel, 0.0f }, { id::grainLevel, 0.85f }, { id::gPosition, 0.4f }, { id::gScan, 0.05f },
            { id::gSpray, 0.2f }, { id::gSize, 320.0f }, { id::gDensity, 34.0f }, { id::gDetune, 0.3f },
            { id::gAttack, 0.7f }, { id::gRelease, 1.8f }, { id::gTone, 0.6f }, { id::tapeWarmth, 0.35f },
            { id::revSize, 0.7f }, { id::revDecay, 5.0f }, { id::revMix, 0.35f }, { id::outGain, 2.0f } } },

        { "Glass Harmonica", "Frozen", {
            { id::pianoLevel, 0.0f }, { id::grainLevel, 0.8f }, { id::gPosition, 0.6f }, { id::gScan, 0.0f },
            { id::gSpray, 0.12f }, { id::gSize, 420.0f }, { id::gDensity, 26.0f }, { id::gShimmer, 0.5f },
            { id::gDetune, 0.12f }, { id::gAttack, 0.45f }, { id::gRelease, 2.5f }, { id::gTone, 0.95f },
            { id::revSize, 0.75f }, { id::revDecay, 8.0f }, { id::revDamp, 0.2f }, { id::revMix, 0.42f }, { id::outGain, 5.5f } } },

        { "Permafrost", "Frozen", {
            { id::pianoLevel, 0.0f }, { id::grainLevel, 0.75f }, { id::gPosition, 0.7f }, { id::gScan, -0.05f },
            { id::gSize, 1500.0f }, { id::gDensity, 5.0f }, { id::gSub, 0.55f }, { id::gAttack, 5.0f },
            { id::gRelease, 14.0f }, { id::gTone, 0.35f }, { id::tapeWarmth, 0.5f }, { id::revSize, 1.0f },
            { id::revDecay, 45.0f }, { id::revDamp, 0.7f }, { id::revMix, 0.62f }, { id::outGain, 6.0f } } },

        { "Kelp Forest", "Deep", {
            { id::pianoLevel, 0.4f }, { id::felt, 0.8f }, { id::grainLevel, 0.55f }, { id::gSub, 0.6f },
            { id::gSize, 800.0f }, { id::gDensity, 11.0f }, { id::gDetune, 0.35f }, { id::tapeWow, 0.35f },
            { id::gAttack, 1.6f }, { id::gRelease, 7.0f }, { id::gTone, 0.35f }, { id::revSize, 0.9f },
            { id::revDecay, 12.0f }, { id::revDamp, 0.7f }, { id::revMix, 0.46f }, { id::outGain, 4.5f } } },

        { "Submerged", "Deep", {
            { id::pianoLevel, 0.35f }, { id::felt, 1.0f }, { id::tapeWarmth, 0.8f }, { id::tapeWow, 0.5f },
            { id::grainLevel, 0.45f }, { id::gSub, 0.5f }, { id::gSize, 600.0f }, { id::gDensity, 9.0f },
            { id::gTone, 0.2f }, { id::gAttack, 1.0f }, { id::gRelease, 5.0f }, { id::revSize, 0.8f },
            { id::revDecay, 8.0f }, { id::revDamp, 0.9f }, { id::revMix, 0.5f }, { id::outGain, 5.0f } } },

        { "Ship's Hull", "Deep", {
            { id::pianoLevel, 0.3f }, { id::felt, 0.6f }, { id::resonance, 1.0f }, { id::noise, 1.0f },
            { id::grainLevel, 0.5f }, { id::gSub, 1.0f }, { id::gSize, 1000.0f }, { id::gDensity, 5.0f },
            { id::gSpray, 0.5f }, { id::gTone, 0.4f }, { id::gAttack, 0.6f }, { id::gRelease, 6.0f },
            { id::delayTime, 1100.0f }, { id::delayFb, 0.6f }, { id::delayMix, 0.25f }, { id::revSize, 1.0f },
            { id::revDecay, 16.0f }, { id::revDamp, 0.55f }, { id::revMix, 0.48f }, { id::outGain, 6.0f } } },

        { "Standing Water", "Deep", {
            { id::pianoLevel, 0.65f }, { id::felt, 0.55f }, { id::grainLevel, 0.3f }, { id::gSub, 0.45f },
            { id::gScan, 0.02f }, { id::gPosition, 0.35f }, { id::gSize, 1100.0f }, { id::gDensity, 7.0f },
            { id::gAttack, 3.0f }, { id::gRelease, 9.0f }, { id::gTone, 0.4f }, { id::revSize, 0.75f },
            { id::revDecay, 11.0f }, { id::revMix, 0.4f } } },

        { "Backwards Waltz", "Strange", {
            { id::pianoLevel, 0.35f }, { id::felt, 0.3f }, { id::grainLevel, 0.75f }, { id::gReverse, 1.0f },
            { id::gScan, -0.6f }, { id::gPosition, 0.45f }, { id::gSize, 550.0f }, { id::gDensity, 12.0f },
            { id::gSpray, 0.1f }, { id::gAttack, 0.05f }, { id::gRelease, 2.0f }, { id::gTone, 0.75f },
            { id::delayTime, 500.0f }, { id::delayFb, 0.45f }, { id::delayMix, 0.25f }, { id::revDecay, 5.0f },
            { id::revMix, 0.34f }, { id::outGain, 2.0f } } },

        { "Clockwork", "Strange", {
            { id::pianoLevel, 0.5f }, { id::grainLevel, 0.6f }, { id::gSize, 30.0f }, { id::gDensity, 8.0f },
            { id::gSpray, 0.02f }, { id::gPosition, 0.02f }, { id::gDetune, 0.0f }, { id::gAttack, 0.02f },
            { id::gRelease, 1.5f }, { id::gTone, 1.0f }, { id::delayTime, 250.0f }, { id::delayFb, 0.6f },
            { id::delayMix, 0.3f }, { id::revSize, 0.4f }, { id::revDecay, 2.5f }, { id::revMix, 0.22f }, { id::outGain, 4.0f } } },

        { "Broken Music Box", "Strange", {
            { id::pianoLevel, 0.2f }, { id::grainLevel, 0.75f }, { id::gShimmer, 1.0f }, { id::gSize, 140.0f },
            { id::gDensity, 7.0f }, { id::gSpray, 0.35f }, { id::gDetune, 0.6f }, { id::gPosition, 0.02f },
            { id::gAttack, 0.02f }, { id::gRelease, 2.5f }, { id::gTone, 1.0f }, { id::tapeWow, 0.8f },
            { id::revSize, 0.5f }, { id::revDecay, 4.0f }, { id::revMix, 0.32f }, { id::outGain, 3.0f } } },

        { "Swarm", "Strange", {
            { id::pianoLevel, 0.0f }, { id::grainLevel, 0.8f }, { id::gSize, 25.0f }, { id::gDensity, 60.0f },
            { id::gSpray, 1.0f }, { id::gDetune, 0.9f }, { id::gShimmer, 0.3f }, { id::gSub, 0.3f },
            { id::gSpread, 1.0f }, { id::gScan, 0.8f }, { id::gAttack, 0.4f }, { id::gRelease, 3.0f },
            { id::gTone, 0.7f }, { id::revSize, 0.8f }, { id::revDecay, 9.0f }, { id::revMix, 0.42f }, { id::outGain, 4.0f } } },

        { "Two Pianos Dreaming", "Strange", {
            { id::pianoLevel, 0.65f }, { id::felt, 0.2f }, { id::tune, 0.0f }, { id::grainLevel, 0.5f },
            { id::gPosition, 0.1f }, { id::gScan, 1.0f }, { id::gSpray, 0.05f }, { id::gSize, 260.0f },
            { id::gDensity, 24.0f }, { id::gDetune, 0.7f }, { id::gAttack, 0.15f }, { id::gRelease, 1.5f },
            { id::gTone, 0.8f }, { id::delayTime, 920.0f }, { id::delayFb, 0.35f }, { id::delayMix, 0.22f },
            { id::revDecay, 6.0f }, { id::revMix, 0.36f }, { id::width, 1.5f }, { id::outGain, -2.0f } } },
    };

    return presets;
}

// Preset numbers in menu order: grouped, and within a group as listed above.
inline const std::vector<int>& getPresetOrder()
{
    static const std::vector<int> order = []
    {
        const auto& all = getFactoryPresets();
        std::vector<int> v;
        for (size_t first = 0; first < all.size(); ++first)
        {
            if (std::find (v.begin(), v.end(), (int) first) != v.end()) continue;
            for (size_t i = first; i < all.size(); ++i)
                if (juce::String (all[i].group) == all[first].group) v.push_back ((int) i);
        }
        return v;
    }();
    return order;
}

} // namespace struay
