// Struay - effects: tape wobble/warmth, ping-pong delay, shimmer reverb.
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <vector>

namespace struay
{

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

//==============================================================================
struct OnePole
{
    float z = 0.0f, a = 1.0f;

    void setCutoff (float hz, float sampleRate) noexcept
    {
        a = 1.0f - std::exp (-kTwoPi * juce::jlimit (5.0f, sampleRate * 0.45f, hz) / sampleRate);
    }

    float lp (float x) noexcept   { z += a * (x - z); return z; }
    float hp (float x) noexcept   { z += a * (x - z); return x - z; }
    void reset() noexcept         { z = 0.0f; }
};

//==============================================================================
/** Power-of-two circular buffer. Convention: read first, then write, so that
    read(d) returns the sample written d calls ago (d >= 1). */
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        int size = 16;
        while (size < maxDelaySamples + 8)
            size <<= 1;
        buffer.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
    }

    void clear() noexcept                     { std::fill (buffer.begin(), buffer.end(), 0.0f); }
    void write (float x) noexcept             { buffer[(size_t) writePos] = x; writePos = (writePos + 1) & mask; }
    float readInt (int d) const noexcept      { return buffer[(size_t) ((writePos - d) & mask)]; }

    float readLinear (float d) const noexcept
    {
        const int   di = (int) d;
        const float f  = d - (float) di;
        const float a  = buffer[(size_t) ((writePos - di) & mask)];
        const float b  = buffer[(size_t) ((writePos - di - 1) & mask)];
        return a + f * (b - a);
    }

    float readHermite (float d) const noexcept
    {
        const int   di = (int) d;
        const float f  = d - (float) di;
        const float xm1 = buffer[(size_t) ((writePos - di + 1) & mask)];
        const float x0  = buffer[(size_t) ((writePos - di) & mask)];
        const float x1  = buffer[(size_t) ((writePos - di - 1) & mask)];
        const float x2  = buffer[(size_t) ((writePos - di - 2) & mask)];
        const float c = (x1 - xm1) * 0.5f;
        const float v = x0 - x1;
        const float w = c + v;
        const float a = w + v + (x2 - x0) * 0.5f;
        const float b = w + a;
        return ((((a * f) - b) * f + c) * f + x0);
    }

    int capacity() const noexcept             { return mask - 4; }

private:
    std::vector<float> buffer;
    int mask = 0, writePos = 0;
};

//==============================================================================
/** Slow pitch wobble (wow + flutter + drift) and soft saturation with a
    high roll-off. With both controls at zero it is transparent. */
class Tape
{
public:
    void prepare (double sr)
    {
        sampleRate = (float) sr;
        for (auto& d : lines)
            d.prepare ((int) (sr * 0.02));
        reset();
    }

    void reset()
    {
        for (auto& d : lines) d.clear();
        for (auto& f : tone)  f.reset();
        wowPhase = flutterPhase = 0.0f;
        drift = driftTarget = 0.0f;
        driftCounter = 0;
        depthSmooth = 0.0f;
    }

    void process (float* left, float* right, int numSamples, float wow, float warmth) noexcept
    {
        const float depthTarget = wow * wow * 0.0024f * sampleRate;    // up to 2.4 ms
        const float drive       = 1.0f + 3.5f * warmth;
        const float makeup      = 1.0f / std::pow (drive, 0.55f);
        const float cutoff      = 19000.0f * std::pow (0.21f, warmth);  // 19 kHz -> 4 kHz
        const bool  saturate    = warmth > 0.0005f;

        for (auto& f : tone)
            f.setCutoff (cutoff, sampleRate);

        const float wowInc     = 0.53f / sampleRate;
        const float flutterInc = 6.1f / sampleRate;
        float* chans[2] = { left, right };

        for (int i = 0; i < numSamples; ++i)
        {
            depthSmooth += 0.0005f * (depthTarget - depthSmooth);

            if (--driftCounter <= 0)
            {
                driftCounter = (int) (sampleRate * 0.31f);
                driftTarget = random.nextFloat() * 2.0f - 1.0f;
            }
            drift += (driftTarget - drift) * (3.0f / sampleRate);

            wowPhase += wowInc;         if (wowPhase >= 1.0f)     wowPhase -= 1.0f;
            flutterPhase += flutterInc; if (flutterPhase >= 1.0f) flutterPhase -= 1.0f;

            const float mod = 0.62f * std::sin (kTwoPi * wowPhase)
                            + 0.05f * std::sin (kTwoPi * flutterPhase)
                            + 0.33f * drift;

            for (int ch = 0; ch < 2; ++ch)
            {
                // The right channel wobbles very slightly differently for width.
                const float m = ch == 0 ? mod : mod * 0.93f + 0.02f * std::sin (kTwoPi * flutterPhase + 1.3f);
                const float delay = 2.0f + depthSmooth * (1.0f + m);

                auto& line = lines[(size_t) ch];
                line.write (chans[ch][i]);
                float x = depthSmooth > 0.01f ? line.readHermite (delay + 1.0f) : chans[ch][i];

                if (saturate)
                {
                    x = std::tanh (x * drive) * makeup;
                    x = tone[(size_t) ch].lp (x);
                }

                chans[ch][i] = x;
            }
        }
    }

private:
    float sampleRate = 48000.0f;
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> tone;
    float wowPhase = 0.0f, flutterPhase = 0.0f;
    float drift = 0.0f, driftTarget = 0.0f, depthSmooth = 0.0f;
    int driftCounter = 0;
    juce::Random random { 0x51a7e };
};

//==============================================================================
/** Cross-fed stereo delay with filtered feedback and tape-style time glide. */
class PingPongDelay
{
public:
    void prepare (double sr)
    {
        sampleRate = (float) sr;
        for (auto& d : lines)
            d.prepare ((int) (sr * 2.6));
        for (auto& f : damp) f.setCutoff (4200.0f, sampleRate);
        for (auto& f : low)  f.setCutoff (140.0f, sampleRate);
        reset();
    }

    void reset()
    {
        for (auto& d : lines) d.clear();
        for (auto& f : damp)  f.reset();
        for (auto& f : low)   f.reset();
        timeSmooth = -1.0f;
        mixSmooth = 0.0f;
    }

    void process (float* left, float* right, int numSamples, float timeMs, float feedback, float mix) noexcept
    {
        const float target = juce::jlimit (8.0f, (float) lines[0].capacity() - 8.0f, timeMs * 0.001f * sampleRate);
        if (timeSmooth < 0.0f)
            timeSmooth = target;

        const float glide = 1.0f - std::exp (-1.0f / (0.25f * sampleRate));

        for (int i = 0; i < numSamples; ++i)
        {
            timeSmooth += glide * (target - timeSmooth);
            mixSmooth  += 0.001f * (mix - mixSmooth);

            const float outL = lines[0].readLinear (timeSmooth);
            const float outR = lines[1].readLinear (timeSmooth * 1.006f);   // tiny offset for width

            const float fbL = low[0].hp (damp[0].lp (outR)) * feedback;
            const float fbR = low[1].hp (damp[1].lp (outL)) * feedback;

            const float in = 0.5f * (left[i] + right[i]);
            lines[0].write (in + 0.35f * (left[i] - right[i]) + std::tanh (fbL));
            lines[1].write (0.35f * (right[i] - left[i]) + std::tanh (fbR));

            left[i]  += mixSmooth * outL;
            right[i] += mixSmooth * outR;
        }
    }

private:
    float sampleRate = 48000.0f;
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> damp, low;
    float timeSmooth = -1.0f, mixSmooth = 0.0f;
};

//==============================================================================
/** Two-tap crossfading delay-line pitch shifter (used for the octave shimmer). */
class OctaveShifter
{
public:
    void prepare (double sr)
    {
        window = (float) (sr * 0.085);
        line.prepare ((int) window + 16);
        phase = 0.0f;
        inc = 1.0f / window;      // ratio 2.0: the read tap closes in at one sample per sample
    }

    void reset() noexcept   { line.clear(); phase = 0.0f; }

    float process (float x) noexcept
    {
        line.write (x);
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;

        float p2 = phase + 0.5f;
        if (p2 >= 1.0f) p2 -= 1.0f;

        const float s1 = std::sin (kPi * phase);
        const float s2 = std::sin (kPi * p2);
        return s1 * s1 * line.readLinear (2.0f + window * (1.0f - phase))
             + s2 * s2 * line.readLinear (2.0f + window * (1.0f - p2));
    }

private:
    DelayLine line;
    float window = 4096.0f, phase = 0.0f, inc = 0.0f;
};

//==============================================================================
/** Eight-line modulated feedback delay network with input diffusion and an
    optional octave-up path in the feedback loop ("shimmer"). */
class ShimmerReverb
{
public:
    struct Settings
    {
        float size = 1.0f;       // 0.4 .. 2.2
        float decay = 4.0f;      // seconds (T60)
        float damping = 0.4f;    // 0 .. 1
        float shimmer = 0.0f;    // 0 .. 1
        float modulation = 0.5f; // 0 .. 1
    };

    void prepare (double sr)
    {
        sampleRate = (float) sr;
        const float scale = sampleRate / 48000.0f;

        for (size_t i = 0; i < numLines; ++i)
        {
            lines[i].prepare ((int) ((float) baseLengths[i] * scale * 2.3f) + 64);
            lfoPhase[i] = (float) i / (float) numLines;
            lfoInc[i] = (0.11f + 0.047f * (float) i) / sampleRate;
        }

        for (size_t ch = 0; ch < 2; ++ch)
            for (size_t i = 0; i < numDiffusers; ++i)
                diffusers[ch][i].prepare ((int) ((float) diffuserLengths[ch][i] * scale) + 8);

        for (auto& s : shifters)
            s.prepare (sr);

        for (auto& f : shimmerTone) f.setCutoff (5200.0f, sampleRate);
        for (auto& f : shimmerLow)  f.setCutoff (220.0f, sampleRate);

        reset();
    }

    void reset()
    {
        for (auto& l : lines) l.clear();
        for (auto& ch : diffusers) for (auto& d : ch) d.clear();
        for (auto& s : shifters) s.reset();
        for (auto& f : dampers) f.reset();
        for (auto& f : dcBlock) f.reset();
        for (auto& f : shimmerTone) f.reset();
        for (auto& f : shimmerLow) f.reset();
        sizeSmooth = -1.0f;
        shimmerFeed = { 0.0f, 0.0f };
    }

    /** Renders the fully wet signal into wetL/wetR (overwriting them). */
    void process (const float* inL, const float* inR, float* wetL, float* wetR,
                  int numSamples, const Settings& s) noexcept
    {
        const float scale = sampleRate / 48000.0f;
        const float sizeTarget = juce::jlimit (0.3f, 2.25f, s.size);
        if (sizeSmooth < 0.0f)
            sizeSmooth = sizeTarget;

        const float dampHz = 15000.0f * std::pow (0.1f, s.damping);
        for (size_t i = 0; i < numLines; ++i)
        {
            dampers[i].setCutoff (dampHz, sampleRate);
            dcBlock[i].setCutoff (22.0f, sampleRate);
        }

        const float t60 = juce::jmax (0.2f, s.decay);
        const float modDepth = s.modulation * 9.0f * scale;
        const float shimmerGain = s.shimmer * 0.62f;
        const float sizeGlide = 1.0f - std::exp (-1.0f / (0.4f * sampleRate));

        for (int n = 0; n < numSamples; ++n)
        {
            sizeSmooth += sizeGlide * (sizeTarget - sizeSmooth);

            // Input diffusion
            float in[2] = { inL[n], inR[n] };
            for (size_t ch = 0; ch < 2; ++ch)
            {
                for (size_t i = 0; i < numDiffusers; ++i)
                {
                    auto& d = diffusers[ch][i];
                    const int len = juce::jmax (1, (int) ((float) diffuserLengths[ch][i] * scale));
                    const float delayed = d.readInt (len);
                    const float v = in[ch] - 0.62f * delayed;
                    d.write (v);
                    in[ch] = delayed + 0.62f * v;
                }
            }

            // Read the lines
            float out[numLines];
            for (size_t i = 0; i < numLines; ++i)
            {
                lfoPhase[i] += lfoInc[i];
                if (lfoPhase[i] >= 1.0f) lfoPhase[i] -= 1.0f;

                const float len = (float) baseLengths[i] * scale * sizeSmooth;
                const float d = len + modDepth * (1.0f + std::sin (kTwoPi * lfoPhase[i]));
                lineLength[i] = len;
                out[i] = lines[i].readLinear (d + 1.0f);
            }

            wetL[n] = 0.42f * (out[0] - out[2] + out[4] - out[6]);
            wetR[n] = 0.42f * (out[1] - out[3] + out[5] - out[7]);

            // Octave-up path, fed from the wet output of the previous sample.
            if (shimmerGain > 0.0005f)
            {
                shimmerFeed[0] = shimmerLow[0].hp (shimmerTone[0].lp (shifters[0].process (wetL[n])));
                shimmerFeed[1] = shimmerLow[1].hp (shimmerTone[1].lp (shifters[1].process (wetR[n])));
            }
            else
            {
                shimmerFeed = { 0.0f, 0.0f };
            }

            // Hadamard mix (fast Walsh-Hadamard, normalised)
            for (size_t h = 1; h < numLines; h <<= 1)
                for (size_t i = 0; i < numLines; i += h << 1)
                    for (size_t j = i; j < i + h; ++j)
                    {
                        const float a = out[j], b = out[j + h];
                        out[j] = a + b;
                        out[j + h] = a - b;
                    }

            for (size_t i = 0; i < numLines; ++i)
            {
                const float g = std::pow (10.0f, -3.0f * lineLength[i] / (t60 * sampleRate));
                float v = out[i] * 0.35355339f * g;
                v = dcBlock[i].hp (dampers[i].lp (v));

                const size_t ch = i & 1;
                v += in[ch] * 0.5f + std::tanh (shimmerFeed[ch] * shimmerGain) * 0.5f;
                lines[i].write (v);
            }
        }
    }

private:
    static constexpr size_t numLines = 8;
    static constexpr size_t numDiffusers = 4;

    static constexpr std::array<int, numLines> baseLengths { 1553, 1877, 2251, 2671, 3119, 3559, 4049, 4621 };
    static constexpr std::array<std::array<int, numDiffusers>, 2> diffuserLengths
    {{
        { 211, 347, 547, 743 },
        { 229, 373, 521, 787 }
    }};

    float sampleRate = 48000.0f;
    std::array<DelayLine, numLines> lines;
    std::array<std::array<DelayLine, numDiffusers>, 2> diffusers;
    std::array<OnePole, numLines> dampers, dcBlock;
    std::array<float, numLines> lfoPhase {}, lfoInc {}, lineLength {};
    std::array<OctaveShifter, 2> shifters;
    std::array<OnePole, 2> shimmerTone, shimmerLow;
    std::array<float, 2> shimmerFeed { 0.0f, 0.0f };
    float sizeSmooth = -1.0f;
};

} // namespace struay
