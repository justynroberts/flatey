// Flatey - lock-free bridge carrying what the audio thread is doing to the UI.
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>

namespace flatey
{

struct VisualEvent
{
    enum Type : int { noteOn = 0, grain = 1, pedal = 2 };

    int   type = noteOn;
    float pitch = 0.5f;    // 0..1 across the keyboard
    float amount = 0.0f;   // velocity or grain loudness, 0..1
    float pan = 0.5f;      // 0..1
    float size = 0.0f;     // grain length in seconds
    float octave = 0.0f;   // -1, 0 or +1 for grains
};

class VisualBus
{
public:
    /** Audio thread. Drops the event if the UI is not keeping up. */
    void push (const VisualEvent& e) noexcept
    {
        const auto scope = fifo.write (1);
        if (scope.blockSize1 > 0)
            events[(size_t) scope.startIndex1] = e;
    }

    /** UI thread. */
    template <typename Fn>
    void drain (Fn&& fn)
    {
        const auto scope = fifo.read (fifo.getNumReady());
        for (int i = 0; i < scope.blockSize1; ++i) fn (events[(size_t) (scope.startIndex1 + i)]);
        for (int i = 0; i < scope.blockSize2; ++i) fn (events[(size_t) (scope.startIndex2 + i)]);
    }

    std::atomic<float> outputLevel { 0.0f };   // smoothed peak, 0..1
    std::atomic<float> pianoLevel  { 0.0f };
    std::atomic<float> grainLevel  { 0.0f };
    std::atomic<float> pedal       { 0.0f };
    std::atomic<int>   activeGrains { 0 };
    std::array<std::atomic<float>, 128> heldKeys {};   // velocity of held keys, 0 when up

private:
    static constexpr int capacity = 2048;
    juce::AbstractFifo fifo { capacity };
    std::array<VisualEvent, capacity> events;
};

} // namespace flatey
