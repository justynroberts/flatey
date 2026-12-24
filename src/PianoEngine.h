// Flatey - the playable piano: velocity layers, continuous pedalling,
// release resonances and mechanical noises.
#pragma once

#include "Effects.h"
#include "SampleLibrary.h"

namespace flatey
{

struct PianoSettings
{
    float level = 0.7f;       // 0..1
    float felt = 0.0f;        // 0..1
    float dynamics = 0.73f;   // 0..1, how much velocity changes loudness
    float release = 0.35f;    // seconds
    float resonance = 0.5f;   // 0..1
    float noise = 0.5f;       // 0..1
    float tuneCents = 0.0f;
};

class PianoEngine
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        wash.prepare (sr);
        for (auto& f : feltFilter)
            f.reset();
        reset();
    }

    void reset()
    {
        for (auto& v : voices)
            v.sample = nullptr;
        wash.reset();
        pedal = pedalSmooth = 0.0f;
        pedalIsDown = false;
        std::fill (std::begin (heldVelocity), std::end (heldVelocity), 0.0f);
    }

    /** Must be called (with every voice already stopped by reset) when the sample set changes. */
    void setSampleSet (const SampleSet* newSet)
    {
        for (auto& v : voices)
            v.sample = nullptr;
        set = newSet;
    }

    //==============================================================================
    void noteOn (int note, float velocity, const PianoSettings& s)
    {
        if (set == nullptr)
            return;

        // The string is struck again: whatever it was doing is replaced.
        for (auto& v : voices)
            if (v.sample != nullptr && v.note == note && v.kind == Kind::note)
                v.dying = 0.05f;

        // Felt between hammer and string: softer layers, less loudness range.
        const float layerVelocity = velocity * (1.0f - 0.55f * s.felt);
        const auto* sample = set->noteSample (note, juce::roundToInt (layerVelocity * 127.0f));
        if (sample == nullptr)
            return;

        const float track = s.dynamics * (1.0f - 0.35f * s.felt);
        const float gain = (1.0f - track + track * velocity * velocity) * (1.0f + 1.4f * s.felt);

        const int root = SampleSet::rootNote (SampleSet::rootIndexForNote (note));
        start (Kind::note, sample, note, gain, pitchRatio (sample, (float) (note - root) * 100.0f + s.tuneCents));

        heldVelocity[note & 127] = velocity;
        heldTime[note & 127] = 0.0f;
    }

    void noteOff (int note, const PianoSettings& s)
    {
        const float velocity = heldVelocity[note & 127];
        heldVelocity[note & 127] = 0.0f;

        bool wasSounding = false;
        for (auto& v : voices)
        {
            if (v.sample != nullptr && v.note == note && v.kind == Kind::note && v.keyDown)
            {
                v.keyDown = false;
                wasSounding = true;
            }
        }

        if (set == nullptr || ! wasSounding)
            return;

        const float held = heldTime[note & 127];

        // Key and damper mechanism noise.
        if (const auto* rel = set->keyRelease[(size_t) (note & 127)])
        {
            const float track = 0.82f;
            const float gain = juce::Decibels::decibelsToGain (-37.0f - 2.0f * juce::jmin (held, 12.0f))
                                 * (1.0f - track + track * velocity * velocity)
                                 * 2.0f * s.noise * (1.0f + 2.5f * s.felt);
            if (gain > 1.0e-5f)
                start (Kind::oneShot, rel, note, gain, rel->sampleRate / sampleRate);
        }

        // The resonance the strings leave behind as the damper lands.
        if (note < firstUndampedNote && pedal < 0.5f && s.resonance > 0.001f)
        {
            const int rootIndex = SampleSet::rootIndexForNote (note);
            const bool loud = velocity >= 45.0f / 127.0f;
            if (const auto* harm = loud ? set->harmLoud[(size_t) rootIndex] : set->harmSoft[(size_t) rootIndex])
            {
                const float track = 0.92f;
                const float decayPerSecond = 6.0f + 3.0f * (float) rootIndex / (float) SampleSet::numRoots;
                const float gain = juce::Decibels::decibelsToGain ((loud ? -4.0f : 0.0f) - decayPerSecond * juce::jmin (held, 10.0f))
                                     * (1.0f - track + track * velocity * velocity)
                                     * 2.0f * s.resonance;
                const int root = SampleSet::rootNote (rootIndex);
                if (gain > 1.0e-5f)
                    start (Kind::oneShot, harm, note, gain, pitchRatio (harm, (float) (note - root) * 100.0f + s.tuneCents));
            }
        }
    }

    /** 0 = dampers down, 1 = fully lifted. Half-pedalling is continuous. */
    void setPedal (float value, const PianoSettings& s)
    {
        pedal = juce::jlimit (0.0f, 1.0f, value);

        const bool down = pedal >= 0.5f;
        if (down == pedalIsDown || set == nullptr)
        {
            pedalIsDown = down;
            return;
        }

        pedalIsDown = down;
        const auto index = (size_t) random.nextInt (2);
        const auto* sample = down ? set->pedalDown[index] : set->pedalUp[index];
        if (sample != nullptr && s.noise > 0.001f)
            start (Kind::oneShot, sample, -1,
                   juce::Decibels::decibelsToGain (down ? -20.0f : -19.0f) * 2.0f * s.noise,
                   sample->sampleRate / sampleRate);
    }

    float getPedal() const noexcept     { return pedal; }

    //==============================================================================
    /** Adds the piano to left/right. numSamples must not exceed maxBlock. */
    void render (float* left, float* right, int numSamples, const PianoSettings& s) noexcept
    {
        jassert (numSamples <= maxBlock);
        std::fill (dryL, dryL + numSamples, 0.0f);
        std::fill (dryR, dryR + numSamples, 0.0f);

        const float blockSeconds = (float) numSamples / (float) sampleRate;
        for (auto& t : heldTime)
            t += blockSeconds;

        // Damper time constant: the release setting with the pedal up, stretching
        // smoothly to an undamped string as the pedal lifts the dampers.
        const float tauUp = juce::jmax (0.01f, s.release * 0.28f);
        const float tauDamped = tauUp * std::pow (7.0f / tauUp, juce::jmin (1.0f, pedal / 0.9f));
        const float dampCoef = pedal >= 0.9f ? 1.0f : std::exp (-1.0f / (tauDamped * (float) sampleRate));

        for (auto& v : voices)
        {
            if (v.sample == nullptr)
                continue;

            float coef = 1.0f;
            if (v.dying > 0.0f)
                coef = std::exp (-1.0f / (v.dying * (float) sampleRate));
            else if (v.kind == Kind::note && ! v.keyDown && v.note < firstUndampedNote)
                coef = dampCoef;

            renderVoice (v, numSamples, coef);
        }

        // Felt: a gentle two-pole roll-off that closes as the felt comes in.
        if (s.felt > 0.002f)
        {
            const float cutoff = 16000.0f * std::pow (0.14f, s.felt);
            for (auto& f : feltFilter)
                f.setCutoff (cutoff, (float) sampleRate);

            for (int i = 0; i < numSamples; ++i)
            {
                dryL[i] = feltFilter[1].lp (feltFilter[0].lp (dryL[i]));
                dryR[i] = feltFilter[3].lp (feltFilter[2].lp (dryR[i]));
            }
        }

        // Sympathetic wash: with the dampers lifted, every string answers what is played.
        const float washTarget = pedal * s.resonance;
        const bool washActive = washTarget > 0.001f || pedalSmooth > 0.001f || washTail > 0;

        if (washActive)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                pedalSmooth += 0.0015f * (washTarget - pedalSmooth);
                washInL[i] = dryL[i] * pedalSmooth;
                washInR[i] = dryR[i] * pedalSmooth;
            }

            ShimmerReverb::Settings ws;
            ws.size = 0.55f;
            ws.decay = 5.5f;
            ws.damping = 0.72f;
            ws.modulation = 0.15f;
            wash.process (washInL, washInR, washOutL, washOutR, numSamples, ws);

            for (int i = 0; i < numSamples; ++i)
            {
                dryL[i] += 0.32f * washOutL[i];
                dryR[i] += 0.32f * washOutR[i];
            }

            washTail = washTarget > 0.001f ? (int) (sampleRate * 8.0) : juce::jmax (0, washTail - numSamples);
        }

        const float gain = s.level * s.level * 2.0f;
        float peak = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            levelSmooth += 0.002f * (gain - levelSmooth);
            const float l = dryL[i] * levelSmooth;
            const float r = dryR[i] * levelSmooth;
            left[i] += l;
            right[i] += r;
            peak = juce::jmax (peak, std::abs (l), std::abs (r));
        }

        lastPeak = peak;
    }

    float getLastPeak() const noexcept      { return lastPeak; }

    int getNumActiveVoices() const noexcept
    {
        int n = 0;
        for (auto& v : voices)
            if (v.sample != nullptr)
                ++n;
        return n;
    }

    static constexpr int maxBlock = 256;

private:
    enum class Kind { note, oneShot };

    struct Voice
    {
        const Sample* sample = nullptr;
        Kind kind = Kind::note;
        double position = 0.0, increment = 1.0;
        float gain = 1.0f, envelope = 1.0f;
        float dying = 0.0f;       // > 0: fading out with this time constant (seconds)
        int note = 0;
        bool keyDown = true;
        uint32_t age = 0;
    };

    static constexpr int numVoices = 96;
    static constexpr int softVoiceLimit = 72;
    static constexpr int firstUndampedNote = 90;    // the top strings have no dampers

    double pitchRatio (const Sample* sample, float cents) const noexcept
    {
        return std::pow (2.0, (double) (cents + sample->tuneCents) / 1200.0) * sample->sampleRate / sampleRate;
    }

    void start (Kind kind, const Sample* sample, int note, float gain, double increment)
    {
        Voice* freeVoice = nullptr;
        Voice* oldest = nullptr;
        int active = 0;

        for (auto& v : voices)
        {
            if (v.sample == nullptr)
            {
                if (freeVoice == nullptr)
                    freeVoice = &v;
                continue;
            }

            ++active;
            if (v.dying <= 0.0f)
            {
                // Prefer to steal something already released, then the oldest.
                const bool better = oldest == nullptr
                                 || (! v.keyDown && oldest->keyDown)
                                 || (v.keyDown == oldest->keyDown && v.age < oldest->age);
                if (better)
                    oldest = &v;
            }
        }

        if (active >= softVoiceLimit && oldest != nullptr)
            oldest->dying = 0.004f;

        if (freeVoice == nullptr)
            return;

        auto& v = *freeVoice;
        v.sample = sample;
        v.kind = kind;
        v.position = 0.0;
        v.increment = increment;
        v.gain = gain * sample->scale;
        v.envelope = 1.0f;
        v.dying = 0.0f;
        v.note = note;
        v.keyDown = kind == Kind::note;
        v.age = ++ageCounter;
    }

    void renderVoice (Voice& v, int numSamples, float coef) noexcept
    {
        const int16_t* data = v.sample->frames();
        const double end = (double) (v.sample->numFrames - 2);
        double pos = v.position;
        const double inc = v.increment;
        float env = v.envelope;
        const float gain = v.gain;

        for (int i = 0; i < numSamples; ++i)
        {
            if (pos >= end)
            {
                v.sample = nullptr;
                return;
            }

            const int ip = (int) pos;
            const float f = (float) (pos - (double) ip);
            const int16_t* p = data + 2 * ip;

            // 4-point Hermite, both channels
            const float lm = (float) p[-2], l0 = (float) p[0], l1 = (float) p[2], l2 = (float) p[4];
            const float rm = (float) p[-1], r0 = (float) p[1], r1 = (float) p[3], r2 = (float) p[5];

            const float lc = (l1 - lm) * 0.5f, lv = l0 - l1, lw = lc + lv;
            const float la = lw + lv + (l2 - l0) * 0.5f;
            const float rc = (r1 - rm) * 0.5f, rv = r0 - r1, rw = rc + rv;
            const float ra = rw + rv + (r2 - r0) * 0.5f;

            const float g = gain * env;
            dryL[i] += g * ((((la * f) - (lw + la)) * f + lc) * f + l0);
            dryR[i] += g * ((((ra * f) - (rw + ra)) * f + rc) * f + r0);

            env *= coef;
            pos += inc;
        }

        v.position = pos;
        v.envelope = env;

        if (env < 2.0e-5f)
            v.sample = nullptr;
    }

    double sampleRate = 48000.0;
    const SampleSet* set = nullptr;
    std::array<Voice, numVoices> voices;
    uint32_t ageCounter = 0;

    float pedal = 0.0f, pedalSmooth = 0.0f, levelSmooth = 0.0f, lastPeak = 0.0f;
    bool pedalIsDown = false;
    int washTail = 0;
    float heldVelocity[128] {};
    float heldTime[128] {};

    ShimmerReverb wash;
    std::array<OnePole, 4> feltFilter;
    juce::Random random;

    float dryL[maxBlock] {}, dryR[maxBlock] {};
    float washInL[maxBlock] {}, washInR[maxBlock] {}, washOutL[maxBlock] {}, washOutR[maxBlock] {};
};

} // namespace flatey
