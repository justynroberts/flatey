// Flatey - loads the built .vst3 the way a DAW would, plays a note through it
// and checks that sound comes out.
#include <juce_audio_processors/juce_audio_processors.h>

#include <cstdio>

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;

    if (argc < 2)
    {
        std::printf ("usage: FlateyHostTest <path to Flatey.vst3>\n");
        return 2;
    }

    const auto path = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName();

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, path);

    if (found.isEmpty())
    {
        std::printf ("FAIL: no plugin found in %s\n", path.toRawUTF8());
        return 1;
    }

    const auto& description = *found[0];
    std::printf ("Found: %s by %s, %s, instrument=%d, outputs=%d\n",
                 description.name.toRawUTF8(), description.manufacturerName.toRawUTF8(),
                 description.pluginFormatName.toRawUTF8(), (int) description.isInstrument, description.numOutputChannels);

    juce::String error;
    auto instance = format.createInstanceFromDescription (description, 48000.0, 512, error);

    if (instance == nullptr)
    {
        std::printf ("FAIL: could not create an instance: %s\n", error.toRawUTF8());
        return 1;
    }

    std::printf ("Parameters: %d\n", instance->getParameters().size());

    instance->setRateAndBufferSizeDetails (48000.0, 512);
    instance->prepareToPlay (48000.0, 512);

    // Give the plugin's background loader time to bring the samples in.
    const auto deadline = juce::Time::getMillisecondCounter() + 20000;
    juce::AudioBuffer<float> buffer (juce::jmax (2, instance->getTotalNumOutputChannels()), 512);
    float peak = 0.0f;
    bool finite = true;
    int attempts = 0;

    while (peak < 1.0e-3f && juce::Time::getMillisecondCounter() < deadline)
    {
        ++attempts;
        peak = 0.0f;

        for (int block = 0; block < 190; ++block)     // about two seconds
        {
            juce::MidiBuffer midi;
            if (block == 2)
            {
                midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                midi.addEvent (juce::MidiMessage::noteOn (1, 67, 0.7f), 40);
            }
            if (block == 150)
            {
                midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
                midi.addEvent (juce::MidiMessage::noteOff (1, 67), 0);
            }

            buffer.clear();
            instance->processBlock (buffer, midi);
            peak = juce::jmax (peak, buffer.getMagnitude (0, 512));

            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 512; ++i)
                    finite = finite && std::isfinite (buffer.getSample (ch, i));
        }

        if (peak < 1.0e-3f)
            juce::Thread::sleep (500);
    }

    juce::MemoryBlock state;
    instance->getStateInformation (state);
    instance->setStateInformation (state.getData(), (int) state.getSize());

    const bool hasEditor = instance->hasEditor();
    std::unique_ptr<juce::AudioProcessorEditor> editor (hasEditor ? instance->createEditorIfNeeded() : nullptr);
    const bool editorOk = editor != nullptr && editor->getWidth() > 0;
    if (editorOk)
        std::printf ("Editor: %d x %d\n", editor->getWidth(), editor->getHeight());

    editor.reset();
    instance->releaseResources();
    instance.reset();

    const bool good = finite && peak >= 1.0e-3f && editorOk;
    std::printf ("%s: peak %.2f dB after %d pass(es), state %d bytes\n", good ? "ok" : "FAIL",
                 juce::Decibels::gainToDecibels (peak), attempts, (int) state.getSize());
    return good ? 0 : 1;
}
