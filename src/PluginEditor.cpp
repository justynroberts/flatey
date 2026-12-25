// Struay - interface.
#include "PluginEditor.h"

using namespace struay;
using namespace struay::ui;

namespace
{
    constexpr int   designWidth = 1200;
    constexpr int   designHeight = 740;
    constexpr float canvasCentreY = 218.0f;
    constexpr int   numRibbons = 6;
    constexpr size_t maxParticles = 420;

    bool isBlackKey (int note)
    {
        switch (note % 12)
        {
            case 1: case 3: case 6: case 8: case 10: return true;
            default: return false;
        }
    }

    int whiteIndex (int note)   // number of white keys below this note, counted from A0
    {
        int count = 0;
        for (int n = 21; n < note; ++n)
            if (! isBlackKey (n))
                ++count;
        return count;
    }
}

juce::Font struay::ui::lightFont (float height, float kerning)
{
   #if JUCE_MAC
    return juce::Font (juce::FontOptions ("Helvetica Neue", "Light", height).withKerningFactor (kerning)); // Segoe UI is Windows only
   #else
    return juce::Font (juce::FontOptions ("Segoe UI", "Light", height).withKerningFactor (kerning));
   #endif
}

//==============================================================================
Dial::Dial (juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& labelText)
    : label (labelText),
      attachment (state, paramId, *this)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    setMouseDragSensitivity (240);
    setRepaintsOnMouseActivity (true);
    setBufferedToImage (true);
    bipolar = getMinimum() < 0.0;
}

void Dial::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float labelHeight = 20.0f;
    const auto knobArea = bounds.withTrimmedBottom (labelHeight).reduced (4.0f);
    const float radius = juce::jmin (knobArea.getWidth(), knobArea.getHeight()) * 0.5f - 2.0f;
    const auto centre = knobArea.getCentre();

    const float startAngle = juce::MathConstants<float>::pi * 1.25f;
    const float endAngle = juce::MathConstants<float>::pi * 2.75f;
    const float proportion = (float) valueToProportionOfLength (getValue());
    const float angle = startAngle + proportion * (endAngle - startAngle);
    const bool active = isMouseOverOrDragging();

    if (active)
    {
        g.setColour (colours::glacier.withAlpha (0.14f));
        g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre).expanded (3.0f));
    }

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    g.setColour (colours::ink.withAlpha (0.13f));
    g.strokePath (track, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float from = bipolar ? juce::MathConstants<float>::twoPi : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                             juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (colours::ink.withAlpha (active ? 0.9f : 0.68f));
        g.strokePath (value, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const auto dot = centre.getPointOnCircumference (radius, angle);
    g.setColour (colours::paper);
    g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (dot));
    g.setColour (colours::ink.withAlpha (0.88f));
    g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (dot));

    const auto textArea = bounds.withTop (bounds.getBottom() - labelHeight).expanded (6.0f, 0.0f);
    if (active)
    {
        g.setColour (colours::ink.withAlpha (0.92f));
        g.setFont (lightFont (12.5f, 0.02f));
        g.drawText (getTextFromValue (getValue()).trim(), textArea, juce::Justification::centred, false);
    }
    else
    {
        g.setColour (colours::ink.withAlpha (0.58f));
        auto labelFont = lightFont (10.5f, 0.14f);
        for (float kerning = 0.12f; kerning > 0.0f && juce::GlyphArrangement::getStringWidth (labelFont, label) > textArea.getWidth() - 9.0f; kerning -= 0.02f)
            labelFont = lightFont (10.5f, kerning); // tighten rather than clip
        g.setFont (labelFont);
        g.drawText (label, textArea, juce::Justification::centred, false);
    }
}

//==============================================================================
KeyStrip::KeyStrip (juce::MidiKeyboardState& state, VisualBus& bus)
    : keyboard (state), visuals (bus)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setBufferedToImage (true);
}

KeyStrip::~KeyStrip()
{
    if (mouseNote >= 0)
        keyboard.noteOff (1, mouseNote, 0.0f);
}

juce::Rectangle<float> KeyStrip::keyBounds (int note) const
{
    const float whiteWidth = (float) getWidth() / 52.0f;
    const float height = (float) getHeight();

    if (isBlackKey (note))
    {
        const float w = whiteWidth * 0.56f;
        return { (float) whiteIndex (note) * whiteWidth - w * 0.5f, 0.0f, w, height * 0.6f };
    }

    return { (float) whiteIndex (note) * whiteWidth, 0.0f, whiteWidth, height };
}

float KeyStrip::keyCentre (int note) const
{
    return keyBounds (juce::jlimit (21, 108, note)).getCentreX();
}

int KeyStrip::noteAt (juce::Point<float> p) const
{
    for (int note = 21; note <= 108; ++note)
        if (isBlackKey (note) && keyBounds (note).contains (p))
            return note;

    for (int note = 21; note <= 108; ++note)
        if (! isBlackKey (note) && keyBounds (note).contains (p))
            return note;

    return -1;
}

float KeyStrip::velocityAt (juce::Point<float> p) const
{
    return juce::jlimit (0.2f, 1.0f, 0.2f + 0.8f * p.y / (float) juce::jmax (1, getHeight()));
}

void KeyStrip::play (int note, float velocity)
{
    if (note == mouseNote)
        return;

    if (mouseNote >= 0)
        keyboard.noteOff (1, mouseNote, 0.0f);

    mouseNote = note;

    if (mouseNote >= 0)
        keyboard.noteOn (1, mouseNote, velocity);
}

void KeyStrip::mouseDown (const juce::MouseEvent& e)   { play (noteAt (e.position), velocityAt (e.position)); }
void KeyStrip::mouseDrag (const juce::MouseEvent& e)   { play (noteAt (e.position), velocityAt (e.position)); }
void KeyStrip::mouseUp (const juce::MouseEvent&)       { play (-1, 0.0f); }

void KeyStrip::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();

    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.fillRoundedRectangle (area, 5.0f);

    for (int note = 21; note <= 108; ++note)
    {
        if (isBlackKey (note))
            continue;

        const auto key = keyBounds (note);
        const float held = visuals.heldKeys[(size_t) note].load();

        if (held > 0.0f)
        {
            g.setGradientFill (juce::ColourGradient (colours::glacier.withAlpha (0.08f), key.getX(), key.getY(),
                                                     colours::glacier.withAlpha (0.35f + 0.5f * held), key.getX(), key.getBottom(), false));
            g.fillRect (key);
        }

        g.setColour (colours::ink.withAlpha (0.09f));
        g.fillRect (key.getRight() - 0.5f, key.getY(), 1.0f, key.getHeight());
    }

    for (int note = 21; note <= 108; ++note)
    {
        if (! isBlackKey (note))
            continue;

        const auto key = keyBounds (note);
        const float held = visuals.heldKeys[(size_t) note].load();

        g.setColour (held > 0.0f ? colours::glacier.interpolatedWith (colours::ink, 0.25f)
                                 : colours::ink.withAlpha (0.74f));
        juce::Path p;
        p.addRoundedRectangle (key.getX(), key.getY(), key.getWidth(), key.getHeight(), 2.5f, 2.5f, false, false, true, true);
        g.fillPath (p);
    }

    g.setColour (colours::ink.withAlpha (0.12f));
    g.drawRoundedRectangle (area.reduced (0.5f), 5.0f, 1.0f);
}

//==============================================================================
StruayEditor::StruayEditor (StruayProcessor& p)
    : AudioProcessorEditor (p),
      owner (p),
      keyStrip (p.keyboardState, p.visuals),
      vblank (this, [this] (double timestamp) { frame (timestamp); })
{
    setOpaque (true);

    menuLook.setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xfffbfcfe));
    menuLook.setColour (juce::PopupMenu::textColourId, colours::ink);
    menuLook.setColour (juce::PopupMenu::headerTextColourId, colours::ink.withAlpha (0.5f));
    menuLook.setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xffe1e9f3));
    menuLook.setColour (juce::PopupMenu::highlightedTextColourId, colours::ink);

    // Soft dots, one per tint, drawn once and reused for every particle.
    const juce::Colour tints[] { juce::Colour (0xff5b6f8f), colours::glacier, juce::Colour (0xffd99bb2), juce::Colour (0xff9d94d6) };
    for (size_t i = 0; i < sprites.size(); ++i)
    {
        sprites[i] = juce::Image (juce::Image::ARGB, 96, 96, true);
        juce::Graphics sg (sprites[i]);
        juce::ColourGradient gradient (tints[i].withAlpha (0.95f), 48.0f, 48.0f, tints[i].withAlpha (0.0f), 96.0f, 48.0f, true);
        gradient.addColour (0.25, tints[i].withAlpha (0.55f));
        gradient.addColour (0.6, tints[i].withAlpha (0.14f));
        sg.setGradientFill (gradient);
        sg.fillEllipse (0.0f, 0.0f, 96.0f, 96.0f);
    }

    headerOverlay.painter = [this] (juce::Graphics& g) { paintHeader (g); };
    panelOverlay.painter = [this] (juce::Graphics& g) { paintSections (g); };
    addAndMakeVisible (headerOverlay);
    addAndMakeVisible (panelOverlay);

    auto& pianoSection = sections[0];
    pianoSection.title = "PIANO";
    pianoSection.columns = 4;
    addDial (pianoSection, id::pianoLevel, "LEVEL");
    addDial (pianoSection, id::felt,       "FELT");
    addDial (pianoSection, id::dynamics,   "DYNAMICS");
    addDial (pianoSection, id::release,    "RELEASE");
    addDial (pianoSection, id::resonance,  "STRINGS");
    addDial (pianoSection, id::noise,      "KEYS");
    addDial (pianoSection, id::tune,       "TUNE");

    auto& grainSection = sections[1];
    grainSection.title = "GRAINS";
    grainSection.columns = 7;
    addDial (grainSection, id::grainLevel, "LEVEL");
    addDial (grainSection, id::gPosition,  "POSITION");
    addDial (grainSection, id::gScan,      "SCAN");
    addDial (grainSection, id::gSpray,     "SPRAY");
    addDial (grainSection, id::gSize,      "SIZE");
    addDial (grainSection, id::gDensity,   "DENSITY");
    addDial (grainSection, id::gDetune,    "DETUNE");
    addDial (grainSection, id::gShimmer,   "OCT UP");
    addDial (grainSection, id::gSub,       "OCT DOWN");
    addDial (grainSection, id::gReverse,   "REVERSE");
    addDial (grainSection, id::gSpread,    "SPREAD");
    addDial (grainSection, id::gAttack,    "ATTACK");
    addDial (grainSection, id::gRelease,   "RELEASE");
    addDial (grainSection, id::gTone,      "TONE");

    auto& spaceSection = sections[2];
    spaceSection.title = "SPACE";
    spaceSection.columns = 6;
    addDial (spaceSection, id::tapeWow,    "WOW");
    addDial (spaceSection, id::tapeWarmth, "WARMTH");
    addDial (spaceSection, id::delayTime,  "TIME");
    addDial (spaceSection, id::delayFb,    "REPEATS");
    addDial (spaceSection, id::delayMix,   "ECHO");
    addDial (spaceSection, id::revSize,    "SIZE");
    addDial (spaceSection, id::revDecay,   "DECAY");
    addDial (spaceSection, id::revDamp,    "DAMPING");
    addDial (spaceSection, id::revShimmer, "SHIMMER");
    addDial (spaceSection, id::revMix,     "REVERB");
    addDial (spaceSection, id::width,      "WIDTH");
    addDial (spaceSection, id::outGain,    "OUTPUT");

    addAndMakeVisible (keyStrip);

    particles.reserve (maxParticles);
    rings.reserve (48);

    setSize (designWidth, designHeight);
}

StruayEditor::~StruayEditor() = default;

Dial& StruayEditor::addDial (Section& section, const char* paramId, const juce::String& label)
{
    auto* dial = dials.add (new Dial (owner.apvts, paramId, label));
    addAndMakeVisible (dial);
    section.dials.push_back (dial);
    return *dial;
}

//==============================================================================
void StruayEditor::resized()
{
    const int margin = 28, gap = 16, pad = 14;
    const int panelTop = 388, panelHeight = 232, titleHeight = 36, rowHeight = 92;

    int totalColumns = 0;
    for (auto& s : sections)
        totalColumns += s.columns;

    const float cell = (float) (getWidth() - 2 * margin - 2 * gap - 6 * pad) / (float) totalColumns;
    float x = (float) margin;

    for (auto& s : sections)
    {
        const float width = cell * (float) s.columns + 2.0f * (float) pad;
        s.bounds = juce::Rectangle<float> (x, (float) panelTop, width, (float) panelHeight).toNearestInt();

        for (size_t i = 0; i < s.dials.size(); ++i)
        {
            const int column = (int) i % s.columns;
            const int row = (int) i / s.columns;
            s.dials[i]->setBounds (juce::Rectangle<float> (x + (float) pad + cell * (float) column,
                                                            (float) (panelTop + titleHeight + row * rowHeight),
                                                            cell, (float) rowHeight - 6.0f).toNearestInt());
        }

        x += width + (float) gap;
    }

    keyStrip.setBounds (margin, 638, getWidth() - 2 * margin, 80);
    headerOverlay.setBounds (0, 0, getWidth(), 78);
    panelOverlay.setBounds (0, panelTop - 4, getWidth(), panelHeight + 8);

    presetArea = { getWidth() / 2 - 170, 22, 340, 36 };
    presetPrev = presetArea.withWidth (44);
    presetNext = presetArea.withLeft (presetArea.getRight() - 44);
    statusArea = { getWidth() - margin - 330, 20, 330, 40 };
}

float StruayEditor::keyX (float pitch) const
{
    const int note = 21 + juce::roundToInt (pitch * 87.0f);
    return (float) keyStrip.getX() + keyStrip.keyCentre (note);
}

float StruayEditor::ribbonY (int ribbon, float x) const
{
    const float nx = x / (float) juce::jmax (1, getWidth());
    const float r = (float) ribbon;
    const float base = canvasCentreY + (r - 2.5f) * 15.0f;
    const float amplitude = 20.0f + 78.0f * energy + 26.0f * grainEnergy;
    const float pi = juce::MathConstants<float>::pi;

    return base + amplitude * (0.6f * std::sin (nx * (2.1f + 0.37f * r) * pi + flow * (0.9f + 0.13f * r) + r * 1.7f)
                             + 0.3f * std::sin (nx * (4.3f + 0.21f * r) * pi - flow * (0.55f + 0.07f * r) + r * 0.9f)
                             + 0.1f * std::sin (nx * 9.0f * pi + flow * 1.7f + r));
}

//==============================================================================
void StruayEditor::frame (double timestamp)
{
    // With nothing sounding, every other display refresh is plenty.
    // Paced by the clock, not by the display: 60 frames a second while something
    // is sounding, 30 when idle, whatever the monitor's refresh rate.
    const bool lively = energy > 0.03f || ! particles.empty() || ! rings.empty();
    if (lastTimestamp > 0.0 && timestamp - lastTimestamp < (lively ? 1.0 / 62.0 : 1.0 / 31.0))
        return;

    ++frameCounter;
    const float dt = lastTimestamp > 0.0 ? (float) juce::jlimit (0.0, 0.05, timestamp - lastTimestamp) : 0.016f;
    lastTimestamp = timestamp;

    const float level = owner.visuals.outputLevel.load();
    const float shaped = std::sqrt (juce::jlimit (0.0f, 1.0f, level));
    energy += (shaped > energy ? 0.22f : 0.035f) * (shaped - energy);

    const float grainLevel = std::sqrt (juce::jlimit (0.0f, 1.0f, owner.visuals.grainLevel.load() * 2.0f));
    grainEnergy += 0.06f * (grainLevel - grainEnergy);
    pedalGlow += 0.12f * (owner.visuals.pedal.load() - pedalGlow);

    flow += dt * (0.2f + 1.25f * energy);

    owner.visuals.drain ([this] (const VisualEvent& e)
    {
        const float x = keyX (e.pitch);

        if (e.type == VisualEvent::noteOn)
        {
            if (rings.size() < 48)
            {
                Ring ring;
                ring.x = x;
                ring.y = ribbonY (2, x);
                ring.reach = 36.0f + 150.0f * e.amount;
                ring.life = 1.5f + e.amount;
                ring.strength = 0.16f + 0.5f * e.amount;
                rings.push_back (ring);
            }

            const int sparks = 3 + (int) (e.amount * 7.0f);
            for (int i = 0; i < sparks && particles.size() < maxParticles; ++i)
            {
                Particle p;
                p.x = x + (random.nextFloat() - 0.5f) * 36.0f;
                p.y = ribbonY (2, x) + (random.nextFloat() - 0.5f) * 30.0f;
                p.vx = (random.nextFloat() - 0.5f) * 26.0f;
                p.vy = -(14.0f + 46.0f * random.nextFloat()) * (0.5f + e.amount);
                p.radius = 3.0f + 7.0f * random.nextFloat();
                p.life = 1.2f + 1.8f * random.nextFloat();
                p.alpha = 0.18f + 0.4f * e.amount;
                p.wobble = random.nextFloat() * 6.0f;
                p.tint = random.nextFloat() < 0.65f ? 0 : 1;
                particles.push_back (p);
            }
        }
        else if (e.type == VisualEvent::grain && particles.size() < maxParticles)
        {
            Particle p;
            p.x = x + (e.pan - 0.5f) * 170.0f + (random.nextFloat() - 0.5f) * 24.0f;
            p.y = ribbonY (2, p.x) + (random.nextFloat() - 0.5f) * (40.0f + 80.0f * grainEnergy);
            p.vx = (e.pan - 0.5f) * 34.0f;
            p.vy = -(8.0f + 24.0f * random.nextFloat()) - 32.0f * juce::jmax (0.0f, e.octave) + 44.0f * juce::jmax (0.0f, -e.octave);
            p.radius = (5.0f + 24.0f * std::sqrt (e.size)) * (e.octave > 0.0f ? 0.6f : e.octave < 0.0f ? 1.5f : 1.0f);
            p.life = 1.1f + e.size * 2.6f;
            p.alpha = 0.1f + 0.36f * e.amount;
            p.wobble = random.nextFloat() * 6.0f;
            p.tint = e.octave > 0.0f ? 2 : e.octave < 0.0f ? 3 : (random.nextFloat() < 0.65f ? 0 : 1);
            particles.push_back (p);
        }
    });

    for (auto& p : particles)
    {
        p.age += dt;
        p.x += (p.vx + 9.0f * std::sin (p.age * 1.3f + p.wobble)) * dt;
        p.y += p.vy * dt;
        p.vy *= 1.0f - 0.25f * dt;
    }

    particles.erase (std::remove_if (particles.begin(), particles.end(),
                                     [] (const Particle& p) { return p.age >= p.life; }), particles.end());

    for (auto& r : rings)
        r.age += dt;

    rings.erase (std::remove_if (rings.begin(), rings.end(),
                                 [] (const Ring& r) { return r.age >= r.life; }), rings.end());

    // The flowing canvas is redrawn every frame; the controls below it only when
    // something there changes, plus a slow refresh for the drifting backdrop.
    const bool backdropDue = backdrop.isNull() || frameCounter % 4 == 0;
    if (backdropDue)
        renderBackdrop();

    renderCanvas();

    juce::uint32 signature = 0;
    for (int note = 21; note <= 108; ++note)
        if (owner.visuals.heldKeys[(size_t) note].load() > 0.0f)
            signature = signature * 31u + (juce::uint32) note * 2654435761u;

    if (signature != keySignature)
    {
        keySignature = signature;
        keyStrip.repaint();
    }

    // The header is re-rendered only when what it says changes.
    const auto libraryState = owner.library.getState();
    const auto signature2 = juce::String (owner.getPresetIndex()) + "|" + juce::String ((int) libraryState) + "|"
                              + juce::String (juce::roundToInt (owner.library.getProgress() * 100.0f)) + "|"
                              + juce::String (owner.visuals.activeGrains.load() / 4);
    if (signature2 != headerSignature)
    {
        headerSignature = signature2;
        headerOverlay.repaint();
    }

    const bool pedalMoved = std::abs (pedalGlow - paintedPedalGlow) > 0.004f;
    if (frameCounter % 12 == 0 || pedalMoved)
        repaint();
    else
        repaint (0, 0, getWidth(), canvasBottom());
}

//==============================================================================
void StruayEditor::renderBackdrop()
{
    const int w = juce::jmax (1, getWidth() / 2), h = juce::jmax (1, getHeight() / 2);
    if (backdrop.getWidth() != w || backdrop.getHeight() != h)
        backdrop = juce::Image (juce::Image::RGB, w, h, false);

    juce::Graphics g (backdrop);
    const auto area = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
    g.setGradientFill (juce::ColourGradient (colours::paper, 0.0f, 0.0f, colours::mist, 0.0f, area.getBottom(), false));
    g.fillRect (area);

    struct Blob { juce::Colour colour; float fx, fy, speed, phase, radius; };
    const Blob blobs[] {
        { colours::glacier, 0.24f, 0.30f, 0.11f, 0.0f, 460.0f },
        { colours::blush,   0.72f, 0.26f, 0.08f, 2.1f, 420.0f },
        { colours::lichen,  0.52f, 0.62f, 0.06f, 4.0f, 500.0f },
    };

    for (const auto& b : blobs)
    {
        const float cx = area.getWidth() * (b.fx + 0.09f * std::sin (flow * b.speed * 3.0f + b.phase));
        const float cy = area.getHeight() * (b.fy + 0.07f * std::cos (flow * b.speed * 2.3f + b.phase));
        const float radius = 0.5f * b.radius * (1.0f + 0.25f * energy);

        g.setGradientFill (juce::ColourGradient (b.colour.withAlpha (0.2f + 0.14f * energy), cx, cy,
                                                 b.colour.withAlpha (0.0f), cx + radius, cy, true));
        g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
    }
}

void StruayEditor::renderCanvas()
{
    // The ribbons are soft shapes, so they are drawn at half size on top of the
    // backdrop and scaled up: a fraction of the fill work, and no visible loss.
    const int w = juce::jmax (1, getWidth() / 2), h = juce::jmax (1, canvasBottom() / 2);
    if (canvas.getWidth() != w || canvas.getHeight() != h)
        canvas = juce::Image (juce::Image::RGB, w, h, false);

    juce::Graphics g (canvas);
    g.drawImageAt (backdrop, 0, 0);
    g.addTransform (juce::AffineTransform::scale (0.5f));
    paintRibbons (g);
}

void StruayEditor::paintRibbons (juce::Graphics& g)
{
    const juce::Colour ribbonColours[numRibbons] {
        colours::glacier, colours::lilac, colours::blush, colours::lichen, colours::glacier, juce::Colour (0xff7d8aa3)
    };

    const float width = (float) getWidth();
    const float step = 14.0f;
    const int points = (int) (width / step) + 2;
    const float pi = juce::MathConstants<float>::pi;

    std::vector<float> centre ((size_t) points), half ((size_t) points);

    for (int r = 0; r < numRibbons; ++r)
    {
        for (int i = 0; i < points; ++i)
        {
            const float x = (float) i * step;
            const float nx = x / width;
            centre[(size_t) i] = ribbonY (r, x);
            // Each ribbon tapers to nothing at both edges of the window. (Fading it with a
            // faint alpha gradient instead shows up as vertical banding.)
            const float taper = std::pow (juce::jmax (0.0f, std::sin (nx * pi)), 0.55f);
            half[(size_t) i] = (7.0f + 19.0f * (0.5f + 0.5f * std::sin (nx * 3.0f * pi + flow * 0.6f + (float) r * 2.1f)))
                                 * (1.0f + 1.1f * energy + 0.5f * grainEnergy) * taper;
        }

        g.setColour (ribbonColours[r].withAlpha (0.085f + 0.07f * energy));

        // Three nested bands: where they overlap the ribbon is denser, so its edges stay soft.
        for (const float thickness : { 1.0f, 0.62f, 0.28f })
        {
            juce::Path band;
            band.startNewSubPath (0.0f, centre[0] - half[0] * thickness);
            for (int i = 1; i < points; ++i)
                band.lineTo ((float) i * step, centre[(size_t) i] - half[(size_t) i] * thickness);
            for (int i = points - 1; i >= 0; --i)
                band.lineTo ((float) i * step, centre[(size_t) i] + half[(size_t) i] * thickness);
            band.closeSubPath();
            g.fillPath (band);
        }

        // A hairline along the spine of each ribbon.
        juce::Path spine;
        spine.startNewSubPath (0.0f, centre[0]);
        for (int i = 1; i < points; ++i)
            spine.lineTo ((float) i * step, centre[(size_t) i]);

        juce::ColourGradient line (colours::ink.withAlpha (0.0f), 0.0f, 0.0f, colours::ink.withAlpha (0.0f), width, 0.0f, false);
        line.addColour (0.5, colours::ink.withAlpha (0.05f + 0.16f * energy));
        g.setGradientFill (line);
        g.strokePath (spine, juce::PathStrokeType (1.1f));
    }
}

void StruayEditor::paintParticles (juce::Graphics& g)
{
    const float keysTop = (float) sections[0].bounds.getY() - 6.0f;

    for (const auto& r : rings)
    {
        const float t = r.age / r.life;
        const float eased = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
        const float fade = (1.0f - t) * (1.0f - t);

        // The struck string, falling away towards its key.
        juce::ColourGradient string (colours::ink.withAlpha (r.strength * fade * 0.55f), r.x, r.y,
                                     colours::ink.withAlpha (0.0f), r.x, keysTop, false);
        g.setGradientFill (string);
        g.fillRect (r.x - 0.5f, r.y, 1.0f, keysTop - r.y);

        const float radius = r.reach * eased;
        g.setColour (colours::ink.withAlpha (r.strength * fade * 0.55f));
        g.drawEllipse (r.x - radius, r.y - radius * 0.42f, radius * 2.0f, radius * 0.84f, 1.0f);
        g.setColour (colours::glacier.withAlpha (r.strength * fade * 0.8f));
        g.drawEllipse (r.x - radius * 0.6f, r.y - radius * 0.25f, radius * 1.2f, radius * 0.5f, 1.4f);
    }

    for (const auto& p : particles)
    {
        const float t = p.age / p.life;
        const float fade = std::sin (juce::MathConstants<float>::pi * juce::jlimit (0.0f, 1.0f, t));
        const float radius = p.radius * (0.7f + 0.6f * t);

        g.setOpacity (juce::jlimit (0.0f, 1.0f, p.alpha * fade));
        g.drawImage (sprites[(size_t) p.tint], juce::Rectangle<float> (p.x - radius, p.y - radius, radius * 2.0f, radius * 2.0f));
    }

    g.setOpacity (1.0f);
}

void StruayEditor::paintHeader (juce::Graphics& g)
{
    g.setColour (colours::ink.withAlpha (0.86f));
    g.setFont (lightFont (30.0f, 0.42f));
    g.drawText ("STRUAY", 30, 16, 300, 38, juce::Justification::centredLeft, false);

    g.setColour (colours::ink.withAlpha (0.42f));
    g.setFont (lightFont (11.5f, 0.2f));
    g.drawText ("GRAND PIANO  /  GRAIN CLOUDS  /  SPACE", 32, 52, 420, 16, juce::Justification::centredLeft, false);

    // Preset selector
    const auto& presets = getFactoryPresets();
    const int index = juce::jlimit (0, (int) presets.size() - 1, owner.getPresetIndex());

    g.setColour (colours::ink.withAlpha (0.82f));
    g.setFont (lightFont (19.0f, 0.1f));
    g.drawText (presets[(size_t) index].name, presetArea, juce::Justification::centred, false);

    g.setColour (colours::ink.withAlpha (0.45f));
    for (const bool forward : { false, true })
    {
        const auto c = (forward ? presetNext : presetPrev).toFloat().getCentre();
        const float d = forward ? 4.0f : -4.0f;
        juce::Path chevron;
        chevron.startNewSubPath (c.x - d, c.y - 6.0f);
        chevron.lineTo (c.x + d, c.y);
        chevron.lineTo (c.x - d, c.y + 6.0f);
        g.strokePath (chevron, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour (colours::ink.withAlpha (0.12f));
    g.fillRect ((float) presetArea.getX() + 60.0f, (float) presetArea.getBottom() + 1.0f, (float) presetArea.getWidth() - 120.0f, 1.0f);

    // Sample library status
    const auto state = owner.library.getState();
    juce::String status;

    switch (state)
    {
        case SampleLibrary::State::loading:  status = "Loading the piano  " + juce::String (juce::roundToInt (owner.library.getProgress() * 100.0f)) + " %"; break;
        case SampleLibrary::State::ready:    status = owner.library.getStatusText(); break;
        case SampleLibrary::State::missing:  status = "Piano samples not found  /  click to locate"; break;
        case SampleLibrary::State::failed:   status = "Could not read the samples  /  click to locate"; break;
        case SampleLibrary::State::idle:     break;
    }

    const bool problem = state == SampleLibrary::State::missing || state == SampleLibrary::State::failed;
    g.setColour (problem ? juce::Colour (0xffb4566b) : colours::ink.withAlpha (0.46f));
    g.setFont (lightFont (12.0f, 0.06f));
    g.drawText (status, statusArea.withTrimmedBottom (12), juce::Justification::centredRight, false);

    if (state == SampleLibrary::State::loading)
    {
        const auto bar = juce::Rectangle<float> ((float) statusArea.getRight() - 180.0f, (float) statusArea.getBottom() - 9.0f, 180.0f, 1.5f);
        g.setColour (colours::ink.withAlpha (0.12f));
        g.fillRect (bar);
        g.setColour (colours::ink.withAlpha (0.7f));
        g.fillRect (bar.withWidth (bar.getWidth() * owner.library.getProgress()));
    }
    else
    {
        const int grainCount = owner.visuals.activeGrains.load();
        if (grainCount > 0)
        {
            g.setColour (colours::ink.withAlpha (0.3f));
            g.setFont (lightFont (10.5f, 0.16f));
            g.drawText (juce::String (grainCount) + " GRAINS", statusArea.withTrimmedTop (22), juce::Justification::centredRight, false);
        }
    }
}

void StruayEditor::paintSections (juce::Graphics& g)
{
    const juce::Colour accents[] { colours::glacier, colours::lilac, colours::blush };

    const auto offset = panelOverlay.getPosition().toFloat();

    for (size_t i = 0; i < sections.size(); ++i)
    {
        const auto area = sections[i].bounds.toFloat() - offset;

        g.setColour (juce::Colours::white.withAlpha (0.44f));
        g.fillRoundedRectangle (area, 16.0f);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawRoundedRectangle (area.reduced (0.5f), 16.0f, 1.0f);
        g.setColour (colours::ink.withAlpha (0.045f));
        g.drawRoundedRectangle (area.expanded (0.5f), 16.5f, 1.0f);

        g.setColour (accents[i]);
        g.fillEllipse (area.getX() + 20.0f, area.getY() + 16.0f, 7.0f, 7.0f);

        g.setColour (colours::ink.withAlpha (0.6f));
        g.setFont (lightFont (11.5f, 0.34f));
        g.drawText (sections[i].title, juce::Rectangle<float> (area.getX() + 36.0f, area.getY() + 9.0f, 200.0f, 20.0f),
                    juce::Justification::centredLeft, false);
    }

}

void StruayEditor::paint (juce::Graphics& g)
{
    if (backdrop.isNull())
        renderBackdrop();

    if (canvas.isNull())
        renderCanvas();

    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);

    const int split = canvasBottom();
    if (g.getClipBounds().getBottom() > split)
    {
        g.drawImage (backdrop, getLocalBounds().toFloat());
        paintedPedalGlow = pedalGlow;

        // Sustain pedal: a soft line resting on the keys.
        if (pedalGlow > 0.01f)
        {
            const auto keys = keyStrip.getBounds().toFloat();
            juce::ColourGradient glow (colours::glacier.withAlpha (0.0f), keys.getX(), 0.0f,
                                       colours::glacier.withAlpha (0.0f), keys.getRight(), 0.0f, false);
            glow.addColour (0.5, colours::glacier.withAlpha (0.85f * pedalGlow));
            g.setGradientFill (glow);
            g.fillRect (keys.getX(), keys.getY() - 7.0f, keys.getWidth(), 2.0f);
        }
    }

    g.drawImage (canvas, juce::Rectangle<float> (0.0f, 0.0f, (float) getWidth(), (float) split));
    paintParticles (g);
}

//==============================================================================
void StruayEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto& order = getPresetOrder();
    const auto presetCount = (int) order.size();
    const int place = (int) (std::find (order.begin(), order.end(), owner.getPresetIndex()) - order.begin()) % presetCount;
    const auto point = e.getPosition();

    if (presetPrev.contains (point))
        owner.applyPreset (order[(size_t) ((place + presetCount - 1) % presetCount)]);
    else if (presetNext.contains (point))
        owner.applyPreset (order[(size_t) ((place + 1) % presetCount)]);
    else if (presetArea.contains (point))
        showPresetMenu();
    else if (statusArea.contains (point))
        showLibraryMenu();
}

void StruayEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&menuLook);

    const auto& presets = getFactoryPresets();
    juce::String group;
    for (const int i : getPresetOrder())
    {
        const auto& preset = presets[(size_t) i];
        if (group != preset.group)
        {
            group = preset.group;
            menu.addSectionHeader (group);
        }
        menu.addItem (i + 1, preset.name, true, i == owner.getPresetIndex());
    }

    juce::Component::SafePointer<StruayEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                                                  .withTargetScreenArea (localAreaToGlobal (presetArea))
                                                  .withMinimumWidth (220),
                        [safe] (int result)
                        {
                            if (safe != nullptr && result > 0)
                                safe->owner.applyPreset (result - 1);
                        });
}

void StruayEditor::showLibraryMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&menuLook);

    auto* quality = owner.apvts.getParameter (id::quality);
    const int current = juce::roundToInt (quality->convertFrom0to1 (quality->getValue()));

    menu.addSectionHeader ("Sample detail");
    menu.addItem (1, "Light  -  4 velocity layers", true, current == 0);
    menu.addItem (2, "Standard  -  8 velocity layers", true, current == 1);
    menu.addItem (3, "Full  -  16 velocity layers", true, current == 2);
    menu.addSeparator();
    menu.addItem (10, "Locate the sample folder...");

    const auto folder = owner.library.getFolder();
    if (folder.isDirectory())
        menu.addItem (11, folder.getFullPathName(), false);

    juce::Component::SafePointer<StruayEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                                                  .withTargetScreenArea (localAreaToGlobal (statusArea)),
                        [safe] (int result)
                        {
                            if (safe == nullptr)
                                return;

                            if (result >= 1 && result <= 3)
                            {
                                auto* q = safe->owner.apvts.getParameter (id::quality);
                                q->setValueNotifyingHost (q->convertTo0to1 ((float) (result - 1)));
                            }
                            else if (result == 10)
                            {
                                safe->chooser = std::make_unique<juce::FileChooser> (
                                    "Choose the Salamander Grand Piano folder",
                                    juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));

                                safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                                            [safe] (const juce::FileChooser& fc)
                                                            {
                                                                const auto chosen = fc.getResult();
                                                                if (safe == nullptr || ! chosen.isDirectory())
                                                                    return;

                                                                if (! safe->owner.setSampleFolder (chosen))
                                                                    juce::AlertWindow::showMessageBoxAsync (
                                                                        juce::MessageBoxIconType::InfoIcon, "Struay",
                                                                        "That folder does not contain the Salamander Grand Piano V3 samples (A0v1.flac and friends).");
                                                            });
                            }
                        });
}
