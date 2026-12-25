// Struay - offline render check. Plays a short phrase through every factory
// preset, writes each to a WAV file, and fails if the result is silent,
// clipped beyond the limiter, or contains a non-finite sample.
#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <chrono>
#include <cstdio>

namespace
{
    struct Stats { float peak = 0.0f; double rms = 0.0; bool finite = true; double seconds = 0.0; };

    Stats render (StruayProcessor& processor, const juce::File& wavFile, double sampleRate, int blockSize)
    {
        const double lengthSeconds = 14.0;
        const int totalSamples = (int) (lengthSeconds * sampleRate);
        juce::AudioBuffer<float> output (2, totalSamples);
        output.clear();

        struct Event { double time; juce::MidiMessage message; };
        std::vector<Event> events;

        auto note = [&] (double on, double off, int number, float velocity)
        {
            events.push_back ({ on,  juce::MidiMessage::noteOn (1, number, velocity) });
            events.push_back ({ off, juce::MidiMessage::noteOff (1, number) });
        };

        // A slow phrase in D minor: soft, then louder, pedal down for the second half.
        note (0.10, 1.60, 50, 0.35f);
        note (0.60, 1.70, 57, 0.30f);
        note (1.10, 2.40, 65, 0.42f);
        note (1.70, 3.20, 69, 0.55f);
        events.push_back ({ 3.00, juce::MidiMessage::controllerEvent (1, 64, 127) });
        note (3.20, 3.90, 38, 0.60f);
        note (3.25, 3.90, 62, 0.72f);
        note (3.80, 4.40, 74, 0.85f);
        note (4.40, 5.00, 77, 0.95f);
        note (5.00, 6.50, 81, 0.50f);
        note (5.60, 6.60, 26, 0.80f);
        events.push_back ({ 7.50, juce::MidiMessage::controllerEvent (1, 64, 0) });
        note (8.00, 8.20, 96, 0.60f);
        note (8.40, 9.00, 60, 0.15f);

        std::sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.time < b.time; });

        processor.setRateAndBufferSizeDetails (sampleRate, blockSize);
        processor.prepareToPlay (sampleRate, blockSize);

        juce::AudioBuffer<float> block (2, blockSize);
        size_t nextEvent = 0;
        const auto started = std::chrono::steady_clock::now();

        for (int position = 0; position < totalSamples; position += blockSize)
        {
            const int length = juce::jmin (blockSize, totalSamples - position);
            juce::MidiBuffer midi;

            while (nextEvent < events.size() && events[nextEvent].time * sampleRate < (double) (position + length))
            {
                midi.addEvent (events[nextEvent].message,
                               juce::jmax (0, (int) (events[nextEvent].time * sampleRate) - position));
                ++nextEvent;
            }

            juce::AudioBuffer<float> view (block.getArrayOfWritePointers(), 2, length);
            processor.processBlock (view, midi);

            for (int ch = 0; ch < 2; ++ch)
                output.copyFrom (ch, position, view, ch, 0, length);
        }

        Stats stats;
        stats.seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - started).count();
        stats.peak = output.getMagnitude (0, totalSamples);
        stats.rms = 0.5 * (output.getRMSLevel (0, 0, totalSamples) + output.getRMSLevel (1, 0, totalSamples));

        for (int ch = 0; ch < 2 && stats.finite; ++ch)
        {
            const float* data = output.getReadPointer (ch);
            for (int i = 0; i < totalSamples; ++i)
                if (! std::isfinite (data[i])) { stats.finite = false; break; }
        }

        wavFile.deleteFile();
        if (auto stream = wavFile.createOutputStream())
        {
            juce::WavAudioFormat wav;
            if (auto* writer = wav.createWriterFor (stream.release(), sampleRate, 2, 24, {}, 0))
            {
                std::unique_ptr<juce::AudioFormatWriter> owned (writer);
                owned->writeFromAudioSampleBuffer (output, 0, totalSamples);
            }
        }

        return stats;
    }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;

    const juce::File outputFolder = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                             : juce::File::getCurrentWorkingDirectory().getChildFile ("renders");
    outputFolder.createDirectory();

    StruayProcessor processor;

    const auto loadStarted = std::chrono::steady_clock::now();
    while (processor.library.getState() == struay::SampleLibrary::State::loading)
        juce::Thread::sleep (50);

    const double loadSeconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - loadStarted).count();

    if (processor.library.getState() != struay::SampleLibrary::State::ready)
    {
        std::printf ("FAIL: samples did not load (%s)\n", processor.library.getStatusText().toRawUTF8());
        return 2;
    }

    std::printf ("Samples: %s, loaded in %.1f s\n", processor.library.getStatusText().toRawUTF8(), loadSeconds);

    // Interface snapshot: step the animation with some invented activity and save a PNG.
    {
        processor.applyPreset (3);
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        auto* struayEditor = dynamic_cast<StruayEditor*> (editor.get());
        juce::Random r (7);
        const int chord[] { 38, 50, 57, 62, 65, 69, 74, 81 };

        struayEditor->advance (0.016);
        for (int f = 0; f < 240; ++f)
        {
            processor.visuals.outputLevel = 0.32f + 0.2f * std::sin ((float) f * 0.05f);
            processor.visuals.grainLevel = 0.25f;
            processor.visuals.activeGrains = 86;
            processor.visuals.pedal = 1.0f;

            if (f % 40 == 0)
            {
                const int n = chord[(f / 40) % 8];
                processor.visuals.heldKeys[(size_t) n] = 0.7f;
                processor.visuals.push ({ struay::VisualEvent::noteOn, ((float) n - 21.0f) / 87.0f, 0.7f, 0.5f, 0.0f, 0.0f });
            }

            for (int k = 0; k < 2; ++k)
            {
                const int n = chord[r.nextInt (8)];
                const float oct = r.nextFloat() < 0.2f ? 1.0f : (r.nextFloat() < 0.15f ? -1.0f : 0.0f);
                processor.visuals.push ({ struay::VisualEvent::grain, ((float) n - 21.0f) / 87.0f, 0.4f + 0.5f * r.nextFloat(),
                                          r.nextFloat(), 0.2f + 0.6f * r.nextFloat(), oct });
            }

            struayEditor->advance (1.0 / 60.0);
        }

        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        const auto png = outputFolder.getChildFile ("interface.png");
        png.deleteFile();
        if (auto stream = png.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (image, *stream);

        for (auto& k : processor.visuals.heldKeys) k = 0.0f;
        processor.visuals.pedal = 0.0f;
    }

    const double sampleRate = 48000.0;
    bool allGood = true;
    const auto& presets = struay::getFactoryPresets();

    for (size_t i = 0; i < presets.size(); ++i)
    {
        processor.applyPreset ((int) i);

        const auto file = outputFolder.getChildFile (juce::String (presets[i].name).replaceCharacter (' ', '-') + ".wav");
        const auto stats = render (processor, file, sampleRate, i % 2 == 0 ? 512 : 173);

        const bool good = stats.finite && stats.rms > 1.0e-4 && stats.peak <= 1.0f;
        allGood = allGood && good;

        std::printf ("%-4s %-14s peak %6.2f dB  rms %6.2f dB  render %.2f s for 14 s (%.0fx realtime)\n",
                     good ? "ok" : "FAIL", presets[i].name,
                     juce::Decibels::gainToDecibels (stats.peak), juce::Decibels::gainToDecibels ((float) stats.rms),
                     stats.seconds, 14.0 / juce::jmax (1.0e-6, stats.seconds));
    }

    return allGood ? 0 : 1;
}
