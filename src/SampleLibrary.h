// Flatey - loads the Salamander Grand Piano V3 samples into memory.
#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace flatey
{

/** One recording, held as peak-normalised 16-bit stereo with a scale factor
    that restores its original level. Frame k lives at data[2 * (k + 1)]: there
    is one silent guard frame in front and three behind, for interpolation. */
struct Sample
{
    static constexpr int envHop = 1024;

    std::vector<int16_t> data;
    int    numFrames = 0;
    int    audibleFrames = 0;     // up to where the tail drops 40 dB below its peak
    float  scale = 1.0f;          // int16 -> original float amplitude
    double sampleRate = 48000.0;
    float  tuneCents = 0.0f;
    std::vector<float> env;       // RMS per envHop frames, original amplitude

    const int16_t* frames() const noexcept     { return data.data() + 2; }

    float envAt (double frame) const noexcept
    {
        if (env.empty()) return 0.0f;
        const auto i = (size_t) juce::jlimit (0, (int) env.size() - 1, (int) (frame / envHop));
        return env[i];
    }
};

/** An immutable, fully loaded set of samples. */
struct SampleSet
{
    static constexpr int numRoots = 30;      // A0 to C8 in minor thirds
    static constexpr int maxLayers = 16;

    int numLayers = 0;
    std::array<int, 128> velocityToLayer {};
    std::array<std::array<const Sample*, maxLayers>, numRoots> notes {};
    std::array<const Sample*, numRoots> harmLoud {}, harmSoft {};
    std::array<const Sample*, 128> keyRelease {};
    std::array<const Sample*, 2> pedalDown {}, pedalUp {};

    std::vector<std::unique_ptr<Sample>> storage;
    size_t bytes = 0;

    static int rootIndexForNote (int note) noexcept
    {
        return (juce::jlimit (21, 108, note) - 20) / 3;
    }

    static int rootNote (int rootIndex) noexcept    { return 21 + 3 * rootIndex; }

    const Sample* noteSample (int note, int velocity) const noexcept
    {
        const int layer = velocityToLayer[(size_t) juce::jlimit (1, 127, velocity)];
        return notes[(size_t) rootIndexForNote (note)][(size_t) layer];
    }
};

//==============================================================================
class SampleLibrary : private juce::Thread
{
public:
    enum class State { idle, loading, ready, missing, failed };

    SampleLibrary();
    ~SampleLibrary() override;

    /** Starts loading in the background. quality: 0 = 4 layers, 1 = 8, 2 = 16. */
    void load (const juce::File& directory, int quality);

    /** Returns the folder holding the .flac files, or an invalid File. */
    static juce::File resolveSampleFolder (const juce::File& chosen);

    /** Looks in the saved location, the development tree and the documents folder. */
    static juce::File findDefaultFolder();
    static void saveFolder (const juce::File& folder);

    State getState() const noexcept           { return state.load(); }
    float getProgress() const noexcept        { return progress.load(); }
    juce::String getStatusText() const;
    juce::File getFolder() const;

    /** Audio thread: swaps in a newly loaded set if there is one. Returns true
        when 'active' changed, in which case every voice using the old set must
        already have been stopped by the caller before it touches 'active' again. */
    bool fetchLatest (std::shared_ptr<const SampleSet>& active) noexcept;

private:
    void run() override;
    std::shared_ptr<SampleSet> buildSet (const juce::File& folder, int quality);

    mutable juce::SpinLock lock;
    std::shared_ptr<const SampleSet> current;      // guarded by lock
    juce::File folder;                             // guarded by lock
    juce::String statusText;                       // guarded by lock

    juce::CriticalSection requestLock;
    juce::File requestedFolder;
    int requestedQuality = 1;
    bool hasRequest = false;

    std::atomic<State> state { State::idle };
    std::atomic<float> progress { 0.0f };
    std::atomic<uint32_t> generation { 0 };
    uint32_t seenGeneration = 0;                   // audio thread only
};

} // namespace flatey
