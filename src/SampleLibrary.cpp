// Struay - sample loading.
#include "SampleLibrary.h"

#include <thread>

namespace struay
{

namespace
{
    const char* const rootNames[SampleSet::numRoots] =
    {
        "A0", "C1", "D#1", "F#1", "A1", "C2", "D#2", "F#2", "A2", "C3",
        "D#3", "F#3", "A3", "C4", "D#4", "F#4", "A4", "C5", "D#5", "F#5",
        "A5", "C6", "D#6", "F#6", "A6", "C7", "D#7", "F#7", "A7", "C8"
    };

    // Per-root corrections in cents, from the library's own "retuned" table.
    const int retuneCents[SampleSet::numRoots] =
    {
        10, 13, 11, -3, -9, -9, -11, -7, -4, 0,
        -6, -3, -3, -6, -3, 0, -4, -8, -8, -5,
        -7, -8, -12, -13, -12, -17, -17, -27, -38, -38
    };

    // Lowest MIDI velocity of each of the sixteen recorded layers.
    const int layerLowVelocity[SampleSet::maxLayers] =
    {
        1, 27, 35, 37, 44, 47, 51, 57, 65, 73, 81, 89, 97, 105, 113, 121
    };

    std::vector<int> layersForQuality (int quality)
    {
        if (quality <= 0) return { 1, 5, 10, 15 };
        if (quality == 1) return { 1, 2, 4, 6, 8, 10, 13, 16 };

        std::vector<int> all;
        for (int i = 1; i <= SampleSet::maxLayers; ++i)
            all.push_back (i);
        return all;
    }

    // Shared with the Audio by Fintonlabs installer, which puts the samples here.
    juce::File dataFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                #if JUCE_MAC
                 .getChildFile ("Application Support")
                #endif
                 .getChildFile ("Struay");
    }

    juce::File settingsFile()     { return dataFolder().getChildFile ("samples-folder.txt"); }

    // Where versions before 0.2.0 kept it on a Mac.
    juce::File oldSettingsFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("Struay").getChildFile ("samples-folder.txt");
    }

    std::unique_ptr<Sample> loadSample (juce::AudioFormatManager& formats, const juce::File& file,
                                        bool trimOnset, float tuneCents)
    {
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples <= 0)
            return {};

        const int total = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 90.0));
        juce::AudioBuffer<float> buffer (2, total);
        if (! reader->read (&buffer, 0, total, 0, true, true))
            return {};

        if (reader->numChannels == 1)
            buffer.copyFrom (1, 0, buffer, 0, 0, total);

        float peak = buffer.getMagnitude (0, total);
        if (peak < 1.0e-9f)
            peak = 1.0f;

        const float* left = buffer.getReadPointer (0);
        const float* right = buffer.getReadPointer (1);

        int start = 0;
        if (trimOnset)
        {
            const float threshold = peak * 0.004f;
            int onset = 0;
            while (onset < total && std::abs (left[onset]) < threshold && std::abs (right[onset]) < threshold)
                ++onset;
            start = juce::jmax (0, onset - 48);
            if (start >= total - 16)
                start = 0;
        }

        auto sample = std::make_unique<Sample>();
        sample->numFrames = total - start;
        sample->sampleRate = reader->sampleRate;
        sample->scale = peak / 32767.0f;
        sample->tuneCents = tuneCents;
        sample->data.assign ((size_t) (sample->numFrames + 4) * 2, 0);

        auto* dest = sample->data.data() + 2;
        const float toInt = 32767.0f / peak;
        for (int i = 0; i < sample->numFrames; ++i)
        {
            dest[2 * i]     = (int16_t) juce::roundToInt (left[start + i] * toInt);
            dest[2 * i + 1] = (int16_t) juce::roundToInt (right[start + i] * toInt);
        }

        const int hops = sample->numFrames / Sample::envHop + 1;
        sample->env.assign ((size_t) hops, 0.0f);
        float envPeak = 0.0f;

        for (int h = 0; h < hops; ++h)
        {
            const int from = h * Sample::envHop;
            const int to = juce::jmin (sample->numFrames, from + Sample::envHop);
            double sum = 0.0;
            for (int i = from; i < to; ++i)
                sum += (double) left[start + i] * left[start + i] + (double) right[start + i] * right[start + i];

            const float rms = to > from ? (float) std::sqrt (sum / (2.0 * (to - from))) : 0.0f;
            sample->env[(size_t) h] = rms;
            envPeak = juce::jmax (envPeak, rms);
        }

        int lastAudible = 0;
        for (int h = 0; h < hops; ++h)
            if (sample->env[(size_t) h] > envPeak * 0.01f)
                lastAudible = h;

        sample->audibleFrames = juce::jmin (sample->numFrames, (lastAudible + 1) * Sample::envHop);
        return sample;
    }

    struct Job
    {
        juce::File file;
        const Sample** slot = nullptr;
        bool trimOnset = false;
        float tuneCents = 0.0f;
    };
}

//==============================================================================
SampleLibrary::SampleLibrary() : juce::Thread ("Struay sample loader") {}

SampleLibrary::~SampleLibrary()
{
    signalThreadShouldExit();
    notify();
    stopThread (15000);
}

juce::File SampleLibrary::resolveSampleFolder (const juce::File& chosen)
{
    if (! chosen.isDirectory())
        return {};

    for (const auto& candidate : { chosen,
                                   chosen.getChildFile ("Samples"),
                                   chosen.getChildFile ("SalamanderGrandPiano").getChildFile ("Samples") })
        if (candidate.getChildFile ("A0v1.flac").existsAsFile())
            return candidate;

    return {};
}

juce::File SampleLibrary::findDefaultFolder()
{
    juce::Array<juce::File> candidates;

    for (const auto& saved : { settingsFile(), oldSettingsFile() })
        if (const auto path = saved.loadFileAsString().trim(); juce::File::isAbsolutePath (path))
            candidates.add (juce::File (path));

    candidates.add (dataFolder().getChildFile ("SalamanderGrandPiano"));

   #ifdef STRUAY_DEV_SAMPLE_DIR
    candidates.add (juce::File (STRUAY_DEV_SAMPLE_DIR));
   #endif

    const auto documents = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Struay");
    candidates.add (documents);
    candidates.add (documents.getChildFile ("Samples"));

    for (const auto& c : candidates)
    {
        const auto resolved = resolveSampleFolder (c);
        if (resolved.isDirectory())
            return resolved;
    }

    return {};
}

void SampleLibrary::saveFolder (const juce::File& folderToSave)
{
    const auto file = settingsFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText (folderToSave.getFullPathName());
}

juce::String SampleLibrary::getStatusText() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return statusText;
}

juce::File SampleLibrary::getFolder() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return folder;
}

void SampleLibrary::load (const juce::File& directory, int quality)
{
    {
        const juce::ScopedLock sl (requestLock);
        requestedFolder = directory;
        requestedQuality = quality;
        hasRequest = true;
    }

    state = State::loading;
    progress = 0.0f;

    if (! isThreadRunning())
        startThread();

    notify();
}

bool SampleLibrary::fetchLatest (std::shared_ptr<const SampleSet>& active) noexcept
{
    const auto gen = generation.load (std::memory_order_acquire);
    if (gen == seenGeneration)
        return false;

    const juce::SpinLock::ScopedTryLockType sl (lock);
    if (! sl.isLocked())
        return false;

    seenGeneration = gen;
    if (current == active)
        return false;

    active = current;   // the loader thread still holds the old set, so nothing is freed here
    return true;
}

void SampleLibrary::run()
{
    while (! threadShouldExit())
    {
        juce::File requested;
        int quality = 1;
        bool go = false;

        {
            const juce::ScopedLock sl (requestLock);
            if (hasRequest)
            {
                requested = requestedFolder;
                quality = requestedQuality;
                hasRequest = false;
                go = true;
            }
        }

        if (! go)
        {
            wait (-1);
            continue;
        }

        const auto resolved = resolveSampleFolder (requested);
        std::shared_ptr<SampleSet> set;

        if (resolved.isDirectory())
            set = buildSet (resolved, quality);

        if (threadShouldExit())
            return;

        {
            const juce::ScopedLock sl (requestLock);
            if (hasRequest)
                continue;   // superseded while loading
        }

        if (set == nullptr)
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            statusText = resolved.isDirectory() ? "Could not read the piano samples"
                                                : "Piano samples not found";
            state = resolved.isDirectory() ? State::failed : State::missing;
            continue;
        }

        std::shared_ptr<const SampleSet> old;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            old = std::move (current);
            current = set;
            folder = resolved;
            statusText = "Salamander Grand  /  " + juce::String (set->numLayers) + " layers  /  "
                           + juce::String ((int) (set->bytes / (1024 * 1024))) + " MB";
        }

        generation.fetch_add (1, std::memory_order_release);
        progress = 1.0f;
        state = State::ready;

        // Keep the previous set alive until the audio thread has let go of it,
        // so that its memory is never freed from the audio callback.
        for (int i = 0; i < 200 && old != nullptr && old.use_count() > 1 && ! threadShouldExit(); ++i)
            wait (50);
    }
}

std::shared_ptr<SampleSet> SampleLibrary::buildSet (const juce::File& sampleFolder, int quality)
{
    auto set = std::make_shared<SampleSet>();
    const auto layers = layersForQuality (quality);
    set->numLayers = (int) layers.size();

    for (int v = 0; v < 128; ++v)
    {
        int original = 1;
        for (int l = 0; l < SampleSet::maxLayers; ++l)
            if (v >= layerLowVelocity[l])
                original = l + 1;

        int best = 0;
        for (int i = 1; i < set->numLayers; ++i)
            if (std::abs (layers[(size_t) i] - original) < std::abs (layers[(size_t) best] - original))
                best = i;

        set->velocityToLayer[(size_t) v] = best;
    }

    std::vector<Job> jobs;
    auto addJob = [&] (const juce::String& name, const Sample** slot, bool trim, float cents)
    {
        const auto file = sampleFolder.getChildFile (name + ".flac");
        if (file.existsAsFile())
            jobs.push_back ({ file, slot, trim, cents });
    };

    for (int r = 0; r < SampleSet::numRoots; ++r)
    {
        const juce::String root (rootNames[r]);
        const auto cents = (float) retuneCents[r];

        for (int i = 0; i < set->numLayers; ++i)
            addJob (root + "v" + juce::String (layers[(size_t) i]), &set->notes[(size_t) r][(size_t) i], true, cents);

        addJob ("harmL" + root, &set->harmLoud[(size_t) r], false, cents);
        addJob ("harmS" + root, &set->harmSoft[(size_t) r], false, cents);
    }

    for (int key = 1; key <= 88; ++key)
        addJob ("rel" + juce::String (key), &set->keyRelease[(size_t) (20 + key)], false, 0.0f);

    for (int i = 0; i < 2; ++i)
    {
        addJob ("pedalD" + juce::String (i + 1), &set->pedalDown[(size_t) i], false, 0.0f);
        addJob ("pedalU" + juce::String (i + 1), &set->pedalUp[(size_t) i], false, 0.0f);
    }

    if (jobs.empty())
        return {};

    std::vector<std::unique_ptr<Sample>> results (jobs.size());
    std::atomic<size_t> next { 0 };
    std::atomic<size_t> done { 0 };
    std::atomic<bool> cancelled { false };

    auto worker = [&]
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();

        for (;;)
        {
            const auto index = next.fetch_add (1);
            if (index >= jobs.size() || cancelled.load())
                return;

            results[index] = loadSample (formats, jobs[index].file, jobs[index].trimOnset, jobs[index].tuneCents);
            done.fetch_add (1);
        }
    };

    const auto numWorkers = (size_t) juce::jlimit (1, 8, (int) std::thread::hardware_concurrency() - 1);
    std::vector<std::thread> workers;
    for (size_t i = 0; i < numWorkers; ++i)
        workers.emplace_back (worker);

    while (done.load() < jobs.size())
    {
        bool superseded = false;
        {
            const juce::ScopedLock sl (requestLock);
            superseded = hasRequest;
        }

        if (threadShouldExit() || superseded)
        {
            cancelled = true;
            break;
        }

        progress = (float) done.load() / (float) jobs.size();
        juce::Thread::sleep (30);
    }

    for (auto& w : workers)
        w.join();

    if (cancelled.load())
        return {};

    for (size_t i = 0; i < jobs.size(); ++i)
    {
        if (results[i] == nullptr)
            continue;

        set->bytes += results[i]->data.size() * sizeof (int16_t);
        *jobs[i].slot = results[i].get();
        set->storage.push_back (std::move (results[i]));
    }

    // Every key needs something to play: borrow from a neighbouring layer or root if a file was missing.
    for (int r = 0; r < SampleSet::numRoots; ++r)
    {
        auto& row = set->notes[(size_t) r];
        for (int i = 0; i < set->numLayers; ++i)
        {
            if (row[(size_t) i] != nullptr)
                continue;

            for (int d = 1; d < SampleSet::maxLayers && row[(size_t) i] == nullptr; ++d)
            {
                if (i - d >= 0 && row[(size_t) (i - d)] != nullptr)                    row[(size_t) i] = row[(size_t) (i - d)];
                else if (i + d < set->numLayers && row[(size_t) (i + d)] != nullptr)   row[(size_t) i] = row[(size_t) (i + d)];
            }
        }
    }

    for (int r = 0; r < SampleSet::numRoots; ++r)
        if (set->notes[(size_t) r][0] == nullptr)
            return {};

    return set;
}

} // namespace struay
