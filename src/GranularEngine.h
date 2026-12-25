// Struay - granular clouds drawn from the same piano recordings.
// Each held key owns a cloud that scatters grains around a slowly moving
// read position in that note's sample.
#pragma once

#include "Effects.h"
#include "SampleLibrary.h"
#include "VisualBus.h"

namespace struay
{

struct GrainSettings
{
    float level = 0.0f;      // 0..1
    float position = 0.15f;  // 0..1 through the note
    float scan = 0.1f;       // -1..1, how fast the read position travels (0 = frozen)
    float spray = 0.3f;      // 0..1 position scatter
    float sizeMs = 280.0f;
    float density = 14.0f;   // grains per second, per key
    float detune = 0.15f;    // 0..1
    float shimmer = 0.0f;    // 0..1 chance of an octave up
    float sub = 0.0f;        // 0..1 chance of an octave down
    float reverse = 0.0f;    // 0..1 chance of playing backwards
    float spread = 0.7f;     // 0..1 stereo scatter
    float attack = 0.6f;     // seconds
    float release = 2.5f;    // seconds
    float tone = 0.7f;       // 0..1
    float tuneCents = 0.0f;
};

class GranularEngine
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        for (auto& f : toneFilter) f.reset();
        for (auto& f : lowCut)
        {
            f.reset();
            f.setCutoff (45.0f, (float) sr);
        }
        reset();
    }

    void reset()
    {
        for (auto& c : clouds) c.active = false;
        for (auto& g : grains) g.sample = nullptr;
        pedal = 0.0f;
    }

    void setSampleSet (const SampleSet* newSet)
    {
        reset();
        set = newSet;
    }

    void setPedal (float value) noexcept    { pedal = value; }

    //==============================================================================
    void noteOn (int note, float velocity, const GrainSettings& s)
    {
        if (set == nullptr || s.level <= 0.0005f)
            return;

        Cloud* target = nullptr;

        for (auto& c : clouds)       // a repeated key re-excites its own cloud
            if (c.active && c.note == note)
                target = &c;

        if (target == nullptr)
            for (auto& c : clouds)
                if (! c.active) { target = &c; break; }

        if (target == nullptr)
        {
            for (auto& c : clouds)   // steal: prefer released, then the oldest
                if (target == nullptr || (! c.keyDown && target->keyDown)
                     || (c.keyDown == target->keyDown && c.age < target->age))
                    target = &c;
        }

        const bool retrigger = target->active && target->note == note;
        auto& c = *target;

        c.sample = set->noteSample (note, juce::roundToInt (juce::jlimit (0.25f, 0.8f, velocity) * 127.0f));
        if (c.sample == nullptr)
        {
            c.active = false;
            return;
        }

        c.active = true;
        c.note = note;
        c.velocity = velocity;
        c.keyDown = true;
        c.age = ++ageCounter;

        if (! retrigger)
        {
            c.envelope = 0.0f;
            c.scanPosition = s.position;
            c.scanDirection = 1.0f;
            c.untilNextGrain = 0.0f;
        }
    }

    void noteOff (int note)
    {
        for (auto& c : clouds)
            if (c.active && c.note == note)
                c.keyDown = false;
    }

    //==============================================================================
    /** Adds the clouds to left/right. numSamples must not exceed maxBlock. */
    void render (float* left, float* right, int numSamples, const GrainSettings& s, VisualBus* bus) noexcept
    {
        jassert (numSamples <= maxBlock);

        bool anything = false;
        for (auto& c : clouds) anything |= c.active;
        for (auto& g : grains) anything |= g.sample != nullptr;

        if (! anything)
        {
            lastPeak = 0.0f;
            activeGrains = 0;
            return;
        }

        std::fill (busL, busL + numSamples, 0.0f);
        std::fill (busR, busR + numSamples, 0.0f);

        const float blockSeconds = (float) numSamples / (float) sampleRate;
        const float attackStep = blockSeconds / juce::jmax (0.005f, s.attack);
        const float releaseCoef = std::exp (-blockSeconds / juce::jmax (0.02f, s.release * 0.3f));
        const float scanRate = s.scan * std::abs (s.scan) * 2.0f;   // seconds of sample per second

        for (auto& c : clouds)
        {
            if (! c.active)
                continue;

            const bool sustained = c.keyDown || pedal >= 0.5f;
            if (sustained)
                c.envelope = juce::jmin (1.0f, c.envelope + attackStep);
            else
                c.envelope *= releaseCoef;

            if (! sustained && c.envelope < 1.0e-3f)
            {
                c.active = false;
                continue;
            }

            // Travel through the note, turning round at either end.
            const float usableSeconds = usableLength (c.sample) / (float) c.sample->sampleRate;
            c.scanPosition += c.scanDirection * scanRate * blockSeconds / juce::jmax (0.2f, usableSeconds);
            if (c.scanPosition > 1.0f) { c.scanPosition = 2.0f - c.scanPosition; c.scanDirection = -c.scanDirection; }
            if (c.scanPosition < 0.0f) { c.scanPosition = -c.scanPosition;       c.scanDirection = -c.scanDirection; }
            c.scanPosition = juce::jlimit (0.0f, 1.0f, c.scanPosition);

            // When frozen, the position control stays live under the fingers.
            if (std::abs (scanRate) < 1.0e-4f)
                c.scanPosition = s.position;

            c.untilNextGrain -= blockSeconds;
            int spawned = 0;
            while (c.untilNextGrain <= 0.0f && spawned < 8)
            {
                spawnGrain (c, s, bus);
                c.untilNextGrain += (0.5f + random.nextFloat()) / juce::jmax (0.5f, s.density);
                ++spawned;
            }
        }

        int live = 0;
        for (auto& g : grains)
        {
            if (g.sample == nullptr)
                continue;
            renderGrain (g, numSamples);
            ++live;
        }
        activeGrains = live;

        const float cutoff = 500.0f * std::pow (36.0f, s.tone);    // 500 Hz .. 18 kHz
        for (auto& f : toneFilter)
            f.setCutoff (cutoff, (float) sampleRate);

        const float gain = s.level * s.level * 1.6f;
        float peak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            levelSmooth += 0.002f * (gain - levelSmooth);
            const float l = lowCut[0].hp (toneFilter[1].lp (toneFilter[0].lp (busL[i]))) * levelSmooth;
            const float r = lowCut[1].hp (toneFilter[3].lp (toneFilter[2].lp (busR[i]))) * levelSmooth;
            left[i] += l;
            right[i] += r;
            peak = juce::jmax (peak, std::abs (l), std::abs (r));
        }

        lastPeak = peak;
    }

    float getLastPeak() const noexcept       { return lastPeak; }
    int getNumActiveGrains() const noexcept  { return activeGrains; }

    static constexpr int maxBlock = 256;

private:
    struct Cloud
    {
        bool active = false, keyDown = false;
        int note = 60;
        float velocity = 0.5f, envelope = 0.0f;
        float scanPosition = 0.0f, scanDirection = 1.0f;
        float untilNextGrain = 0.0f;     // seconds
        const Sample* sample = nullptr;
        uint32_t age = 0;
    };

    struct Grain
    {
        const Sample* sample = nullptr;
        double position = 0.0, increment = 1.0;
        int remaining = 0;
        float phase = 0.0f, phaseInc = 0.0f;
        float gainL = 0.0f, gainR = 0.0f;
    };

    static constexpr int numClouds = 16;
    static constexpr int numGrains = 320;

    static float usableLength (const Sample* sample) noexcept
    {
        return juce::jmax (2048.0f, (float) sample->audibleFrames * 0.85f);
    }

    void spawnGrain (Cloud& c, const GrainSettings& s, VisualBus* bus) noexcept
    {
        Grain* slot = nullptr;
        for (auto& g : grains)
            if (g.sample == nullptr) { slot = &g; break; }

        if (slot == nullptr)
            return;

        const auto* sample = c.sample;

        // Pitch: the key itself, sometimes an octave away, slightly out of tune.
        float octave = 0.0f;
        const float r = random.nextFloat();
        if (r < s.shimmer * 0.65f)
            octave = (random.nextFloat() < 0.18f * s.shimmer) ? 2.0f : 1.0f;
        else if (r > 1.0f - s.sub * 0.65f)
            octave = -1.0f;

        const int root = SampleSet::rootNote (SampleSet::rootIndexForNote (c.note));
        const float cents = (float) (c.note - root) * 100.0f + sample->tuneCents + s.tuneCents
                              + octave * 1200.0f
                              + (random.nextFloat() * 2.0f - 1.0f) * s.detune * 35.0f;

        double increment = std::pow (2.0, (double) cents / 1200.0) * sample->sampleRate / sampleRate;

        // Short grains for very high transpositions keep the read inside the note.
        float lengthSeconds = s.sizeMs * 0.001f * (0.75f + 0.5f * random.nextFloat());
        int length = juce::jmax (64, (int) (lengthSeconds * (float) sampleRate));

        const float usable = usableLength (sample);
        const double span = increment * (double) length;
        const double lastFrame = (double) (sample->numFrames - 3);

        if (span > lastFrame * 0.9)
        {
            length = juce::jmax (64, (int) (lastFrame * 0.9 / increment));
            lengthSeconds = (float) length / (float) sampleRate;
        }

        const double grainSpan = increment * (double) length;
        float where = c.scanPosition + (random.nextFloat() * 2.0f - 1.0f) * s.spray * 0.25f;
        where = where < 0.0f ? -where : where;
        where = where > 1.0f ? 2.0f - where : where;

        double startFrame = juce::jlimit (0.0, juce::jmax (0.0, lastFrame - grainSpan), (double) (where * usable));

        const bool backwards = random.nextFloat() < s.reverse;
        if (backwards)
        {
            startFrame += grainSpan;
            increment = -increment;
        }

        // Level: a piano note dies away, so lift the quiet tail towards an even level.
        const float middle = (float) (startFrame + 0.5 * increment * (double) length);
        const float local = juce::jmax (1.0e-4f, sample->envAt (middle));
        const float lift = juce::jmin (40.0f, std::pow (0.07f / local, 0.85f));
        const float overlap = juce::jmax (1.0f, s.density * lengthSeconds);
        const float amplitude = lift * sample->scale * c.envelope * (0.35f + 0.65f * c.velocity)
                                  / std::sqrt (overlap) * (octave > 0.0f ? 0.7f : 1.0f);

        const float pan = juce::jlimit (0.0f, 1.0f, 0.5f + (random.nextFloat() - 0.5f) * s.spread);

        auto& g = *slot;
        g.sample = sample;
        g.position = startFrame;
        g.increment = increment;
        g.remaining = length;
        g.phase = 0.0f;
        g.phaseInc = 1.0f / (float) length;
        g.gainL = amplitude * std::cos (pan * 0.5f * kPi) * 1.41421356f;
        g.gainR = amplitude * std::sin (pan * 0.5f * kPi) * 1.41421356f;

        if (bus != nullptr && s.level > 0.001f)
        {
            VisualEvent e;
            e.type = VisualEvent::grain;
            e.pitch = juce::jlimit (0.0f, 1.0f, ((float) c.note - 21.0f) / 87.0f);
            e.amount = c.envelope * (0.35f + 0.65f * c.velocity);
            e.pan = pan;
            e.size = lengthSeconds;
            e.octave = juce::jlimit (-1.0f, 1.0f, octave);
            bus->push (e);
        }
    }

    void renderGrain (Grain& g, int numSamples) noexcept
    {
        const int16_t* data = g.sample->frames();
        const int n = juce::jmin (numSamples, g.remaining);
        const int lastFrame = g.sample->numFrames - 2;
        double pos = g.position;
        float phase = g.phase;

        for (int i = 0; i < n; ++i)
        {
            const int ip = juce::jlimit (0, lastFrame, (int) pos);
            const float f = (float) (pos - (double) (int) pos);
            const int16_t* p = data + 2 * ip;

            // Smooth bell-shaped window: smoothstep up, smoothstep down.
            const float x = 1.0f - std::abs (2.0f * phase - 1.0f);
            const float w = x * x * (3.0f - 2.0f * x);

            busL[i] += g.gainL * w * ((float) p[0] + f * (float) (p[2] - p[0]));
            busR[i] += g.gainR * w * ((float) p[1] + f * (float) (p[3] - p[1]));

            pos += g.increment;
            phase += g.phaseInc;
        }

        g.position = pos;
        g.phase = phase;
        g.remaining -= n;

        if (g.remaining <= 0)
            g.sample = nullptr;
    }

    double sampleRate = 48000.0;
    const SampleSet* set = nullptr;
    std::array<Cloud, numClouds> clouds;
    std::array<Grain, numGrains> grains;
    uint32_t ageCounter = 0;

    float pedal = 0.0f, levelSmooth = 0.0f, lastPeak = 0.0f;
    int activeGrains = 0;

    std::array<OnePole, 4> toneFilter;
    std::array<OnePole, 2> lowCut;
    juce::Random random { 0x1f1a7e };

    float busL[maxBlock] {}, busR[maxBlock] {};
};

} // namespace struay
