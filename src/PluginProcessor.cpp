// Struay - audio processor.
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace struay;

StruayProcessor::StruayProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STRUAY", createParameterLayout())
{
    params.pianoLevel = raw (id::pianoLevel);  params.felt = raw (id::felt);
    params.dynamics = raw (id::dynamics);      params.release = raw (id::release);
    params.resonance = raw (id::resonance);    params.noise = raw (id::noise);
    params.tune = raw (id::tune);              params.quality = raw (id::quality);

    params.grainLevel = raw (id::grainLevel);  params.gPosition = raw (id::gPosition);
    params.gScan = raw (id::gScan);            params.gSpray = raw (id::gSpray);
    params.gSize = raw (id::gSize);            params.gDensity = raw (id::gDensity);
    params.gDetune = raw (id::gDetune);        params.gShimmer = raw (id::gShimmer);
    params.gSub = raw (id::gSub);              params.gReverse = raw (id::gReverse);
    params.gSpread = raw (id::gSpread);        params.gAttack = raw (id::gAttack);
    params.gRelease = raw (id::gRelease);      params.gTone = raw (id::gTone);

    params.tapeWow = raw (id::tapeWow);        params.tapeWarmth = raw (id::tapeWarmth);
    params.delayTime = raw (id::delayTime);    params.delayFb = raw (id::delayFb);
    params.delayMix = raw (id::delayMix);      params.revSize = raw (id::revSize);
    params.revDecay = raw (id::revDecay);      params.revDamp = raw (id::revDamp);
    params.revShimmer = raw (id::revShimmer);  params.revMix = raw (id::revMix);
    params.width = raw (id::width);            params.outGain = raw (id::outGain);

    apvts.addParameterListener (id::quality, this);

    sampleFolder = SampleLibrary::findDefaultFolder();
    reloadSamples();
}

StruayProcessor::~StruayProcessor()
{
    apvts.removeParameterListener (id::quality, this);
    cancelPendingUpdate();
}

//==============================================================================
bool StruayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet().isDisabled();
}

void StruayProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    piano.prepare (sampleRate);
    grains.prepare (sampleRate);
    tape.prepare (sampleRate);
    delay.prepare (sampleRate);
    reverb.prepare (sampleRate);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (16, samplesPerBlock), 2 };
    limiter.prepare (spec);
    limiter.setThreshold (-0.5f);
    limiter.setRelease (140.0f);

    // The engines hold pointers into the sample set, so hand it back to them.
    piano.setSampleSet (activeSet.get());
    grains.setSampleSet (activeSet.get());

    reverbMixSmooth = params.revMix->load();
    widthSmooth = params.width->load();
    gainSmooth = juce::Decibels::decibelsToGain (params.outGain->load());

    for (auto& k : visuals.heldKeys)
        k = 0.0f;
}

void StruayProcessor::readSettings()
{
    pianoSettings.level = params.pianoLevel->load();
    pianoSettings.felt = params.felt->load();
    pianoSettings.dynamics = params.dynamics->load();
    pianoSettings.release = params.release->load();
    pianoSettings.resonance = params.resonance->load();
    pianoSettings.noise = params.noise->load();
    pianoSettings.tuneCents = params.tune->load();

    grainSettings.level = params.grainLevel->load();
    grainSettings.position = params.gPosition->load();
    grainSettings.scan = params.gScan->load();
    grainSettings.spray = params.gSpray->load();
    grainSettings.sizeMs = params.gSize->load();
    grainSettings.density = params.gDensity->load();
    grainSettings.detune = params.gDetune->load();
    grainSettings.shimmer = params.gShimmer->load();
    grainSettings.sub = params.gSub->load();
    grainSettings.reverse = params.gReverse->load();
    grainSettings.spread = params.gSpread->load();
    grainSettings.attack = params.gAttack->load();
    grainSettings.release = params.gRelease->load();
    grainSettings.tone = params.gTone->load();
    grainSettings.tuneCents = pianoSettings.tuneCents;

    reverbSettings.size = 0.4f + 1.7f * params.revSize->load();
    reverbSettings.decay = params.revDecay->load();
    reverbSettings.damping = params.revDamp->load();
    reverbSettings.shimmer = params.revShimmer->load();
    reverbSettings.modulation = 0.5f;
}

void StruayProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        const int note = m.getNoteNumber();
        const float velocity = m.getFloatVelocity();

        piano.noteOn (note, velocity, pianoSettings);
        grains.noteOn (note, velocity, grainSettings);
        visuals.heldKeys[(size_t) (note & 127)] = velocity;

        VisualEvent e;
        e.type = VisualEvent::noteOn;
        e.pitch = juce::jlimit (0.0f, 1.0f, ((float) note - 21.0f) / 87.0f);
        e.amount = velocity;
        visuals.push (e);
    }
    else if (m.isNoteOff())
    {
        const int note = m.getNoteNumber();
        piano.noteOff (note, pianoSettings);
        grains.noteOff (note);
        visuals.heldKeys[(size_t) (note & 127)] = 0.0f;
    }
    else if (m.isController() && m.getControllerNumber() == 64)
    {
        const float value = (float) m.getControllerValue() / 127.0f;
        piano.setPedal (value, pianoSettings);
        grains.setPedal (value);
        visuals.pedal = value;
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        for (int note = 0; note < 128; ++note)
        {
            piano.noteOff (note, pianoSettings);
            grains.noteOff (note);
            visuals.heldKeys[(size_t) note] = 0.0f;
        }

        if (m.isAllSoundOff())
        {
            piano.reset();
            grains.reset();
        }
    }
}

void StruayProcessor::renderChunk (float* left, float* right, int numSamples)
{
    piano.render (left, right, numSamples, pianoSettings);
    grains.render (left, right, numSamples, grainSettings, &visuals);

    pianoPeak = juce::jmax (pianoPeak, piano.getLastPeak());
    grainPeak = juce::jmax (grainPeak, grains.getLastPeak());

    tape.process (left, right, numSamples, params.tapeWow->load(), params.tapeWarmth->load());
    delay.process (left, right, numSamples, params.delayTime->load(), params.delayFb->load(), params.delayMix->load());

    reverb.process (left, right, wetL, wetR, numSamples, reverbSettings);

    const float mixTarget = params.revMix->load();
    const float widthTarget = params.width->load();
    const float gainTarget = juce::Decibels::decibelsToGain (params.outGain->load());

    for (int i = 0; i < numSamples; ++i)
    {
        reverbMixSmooth += 0.002f * (mixTarget - reverbMixSmooth);
        widthSmooth += 0.002f * (widthTarget - widthSmooth);
        gainSmooth += 0.002f * (gainTarget - gainSmooth);

        const float dry = 1.0f - 0.45f * reverbMixSmooth;
        const float wet = 1.25f * reverbMixSmooth;
        const float l = left[i] * dry + wetL[i] * wet;
        const float r = right[i] * dry + wetR[i] * wet;

        const float mid = 0.5f * (l + r);
        const float side = 0.5f * (l - r) * widthSmooth;
        left[i] = (mid + side) * gainSmooth;
        right[i] = (mid - side) * gainSmooth;
    }
}

void StruayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    if (library.fetchLatest (activeSet))
    {
        piano.setSampleSet (activeSet.get());
        grains.setSampleSet (activeSet.get());
    }

    buffer.clear();
    if (buffer.getNumChannels() < 2)
        return;

    readSettings();

    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    pianoPeak = grainPeak = 0.0f;

    auto event = midi.begin();
    const auto end = midi.end();
    int position = 0;

    while (position < numSamples)
    {
        while (event != end && (*event).samplePosition <= position)
        {
            handleMidi ((*event).getMessage());
            ++event;
        }

        const int next = event != end ? juce::jmin (numSamples, (*event).samplePosition) : numSamples;
        const int length = juce::jmin (juce::jmax (1, next - position), PianoEngine::maxBlock, numSamples - position);

        renderChunk (left + position, right + position, length);
        position += length;
    }

    for (; event != end; ++event)
        handleMidi ((*event).getMessage());

    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), 2, (size_t) numSamples);
    limiter.process (juce::dsp::ProcessContextReplacing<float> (block));

    // Meters for the interface: fast up, slow down.
    const float peak = juce::jmax (buffer.getMagnitude (0, 0, numSamples), buffer.getMagnitude (1, 0, numSamples));
    const float fall = std::exp (-(float) numSamples / (0.35f * (float) getSampleRate()));

    outputPeak = juce::jmax (peak, outputPeak * fall);
    visuals.outputLevel = juce::jmin (1.0f, outputPeak);
    visuals.pianoLevel = juce::jmax (pianoPeak, visuals.pianoLevel.load() * fall);
    visuals.grainLevel = juce::jmax (grainPeak, visuals.grainLevel.load() * fall);
    visuals.activeGrains = grains.getNumActiveGrains();
}

//==============================================================================
void StruayProcessor::parameterChanged (const juce::String& parameterID, float)
{
    if (parameterID == id::quality)
        triggerAsyncUpdate();
}

void StruayProcessor::handleAsyncUpdate()
{
    reloadSamples();
}

void StruayProcessor::reloadSamples()
{
    if (sampleFolder.isDirectory())
        library.load (sampleFolder, juce::roundToInt (params.quality->load()));
    else
        library.load (juce::File(), 1);   // reports "not found"
}

bool StruayProcessor::setSampleFolder (const juce::File& folder)
{
    const auto resolved = SampleLibrary::resolveSampleFolder (folder);
    if (! resolved.isDirectory())
        return false;

    sampleFolder = resolved;
    SampleLibrary::saveFolder (resolved);
    reloadSamples();
    return true;
}

void StruayProcessor::applyPreset (int index)
{
    const auto& presets = getFactoryPresets();
    if (index < 0 || index >= (int) presets.size())
        return;

    for (auto* p : getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (ranged == nullptr || ranged->getParameterID() == id::quality)
            continue;

        float target = ranged->getDefaultValue();
        for (const auto& v : presets[(size_t) index].values)
            if (ranged->getParameterID() == v.paramId)
                target = ranged->convertTo0to1 (v.value);

        if (std::abs (ranged->getValue() - target) > 1.0e-6f)
        {
            ranged->beginChangeGesture();
            ranged->setValueNotifyingHost (target);
            ranged->endChangeGesture();
        }
    }

    presetIndex = index;
}

//==============================================================================
void StruayProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", presetIndex.load(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void StruayProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        const auto state = juce::ValueTree::fromXml (*xml);
        if (state.isValid() && state.hasType (apvts.state.getType()))
        {
            presetIndex = (int) state.getProperty ("preset", 0);
            apvts.replaceState (state);
        }
    }
}

juce::AudioProcessorEditor* StruayProcessor::createEditor()
{
    return new StruayEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StruayProcessor();
}
