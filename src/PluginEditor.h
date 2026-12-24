// Flatey - interface: a white, slowly flowing canvas that moves with the sound.
#pragma once

#include "PluginProcessor.h"

namespace flatey::ui
{
    namespace colours
    {
        const juce::Colour ink     { 0xff2a3140 };
        const juce::Colour paper   { 0xfffcfcfe };
        const juce::Colour mist    { 0xffeef2f7 };
        const juce::Colour glacier { 0xff8fb3d9 };
        const juce::Colour blush   { 0xffe6b8c7 };
        const juce::Colour lichen  { 0xffa9cdbb };
        const juce::Colour lilac   { 0xffb9b3e0 };
    }

    juce::Font lightFont (float height, float kerning = 0.0f);

    //==============================================================================
    /** A thin-line rotary control with its name underneath; the name gives way
        to the value while the pointer is on it. */
    class Dial final : public juce::Slider
    {
    public:
        Dial (juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& labelText);
        void paint (juce::Graphics&) override;

    private:
        juce::String label;
        bool bipolar = false;
        juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    };

    //==============================================================================
    /** Text and panels that rarely change: painted once into a cached image and
        composited over the moving canvas, instead of being laid out every frame. */
    class Overlay final : public juce::Component
    {
    public:
        Overlay()
        {
            setInterceptsMouseClicks (false, false);
            setBufferedToImage (true);
        }

        void paint (juce::Graphics& g) override     { if (painter) painter (g); }

        std::function<void (juce::Graphics&)> painter;
    };

    //==============================================================================
    /** An 88-key strip that shows what is held and can be played with the mouse. */
    class KeyStrip final : public juce::Component
    {
    public:
        KeyStrip (juce::MidiKeyboardState& state, flatey::VisualBus& bus);
        ~KeyStrip() override;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

        /** Horizontal centre of a key, in this component's coordinates. */
        float keyCentre (int note) const;

    private:
        int noteAt (juce::Point<float>) const;
        float velocityAt (juce::Point<float>) const;
        juce::Rectangle<float> keyBounds (int note) const;
        void play (int note, float velocity);

        juce::MidiKeyboardState& keyboard;
        flatey::VisualBus& visuals;
        int mouseNote = -1;
    };
}

//==============================================================================
class FlateyEditor final : public juce::AudioProcessorEditor
{
public:
    explicit FlateyEditor (FlateyProcessor&);
    ~FlateyEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    /** Steps the animation by hand; used by the offline snapshot check. */
    void advance (double seconds)       { frame (lastTimestamp + juce::jmax (seconds, 0.034)); }

private:
    struct Particle
    {
        float x = 0, y = 0, vx = 0, vy = 0;
        float age = 0, life = 1, radius = 4, alpha = 0.3f, wobble = 0;
        int tint = 0;
    };

    struct Ring
    {
        float x = 0, y = 0, age = 0, life = 1, reach = 80, strength = 0.5f;
    };

    struct Section
    {
        juce::String title;
        juce::Rectangle<int> bounds;
        int columns = 1;
        std::vector<flatey::ui::Dial*> dials;
    };

    void frame (double timestampSeconds);
    void renderBackdrop();
    void renderCanvas();
    int canvasBottom() const            { return (sections[0].bounds.getY() - 4) & ~1; }
    void paintRibbons (juce::Graphics&);
    void paintParticles (juce::Graphics&);
    void paintHeader (juce::Graphics&);
    void paintSections (juce::Graphics&);

    float ribbonY (int ribbon, float x) const;
    float keyX (float pitch) const;
    void showPresetMenu();
    void showLibraryMenu();
    flatey::ui::Dial& addDial (Section&, const char* paramId, const juce::String& label);

    FlateyProcessor& owner;
    juce::LookAndFeel_V4 menuLook;

    flatey::ui::Overlay headerOverlay, panelOverlay;
    juce::String headerSignature;
    juce::OwnedArray<flatey::ui::Dial> dials;
    std::array<Section, 3> sections;
    flatey::ui::KeyStrip keyStrip;

    juce::Rectangle<int> presetArea, presetPrev, presetNext, statusArea;
    std::unique_ptr<juce::FileChooser> chooser;

    std::vector<Particle> particles;
    std::vector<Ring> rings;
    std::array<juce::Image, 4> sprites;
    juce::Random random;

    double lastTimestamp = 0.0;
    float flow = 0.0f;         // accumulated phase of the ribbons
    float energy = 0.0f;       // smoothed output level
    float grainEnergy = 0.0f;
    float pedalGlow = 0.0f;

    juce::Image backdrop;      // the slow-moving background, drawn at half size and reused
    juce::Image canvas;        // backdrop plus ribbons for the top of the window, also half size
    int frameCounter = 0;
    juce::uint32 keySignature = 0;
    float paintedPedalGlow = 0.0f;

    juce::VBlankAttachment vblank;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FlateyEditor)
};
