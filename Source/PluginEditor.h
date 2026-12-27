#pragma once
#include "PluginProcessor.h"

struct AzaLook : juce::LookAndFeel_V4
{
    AzaLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override {}
};

// Botón con dibujo propio (iconos, LEDs, interruptores).
struct PaintButton : juce::Button
{
    PaintButton() : juce::Button ({}) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    std::function<void (juce::Graphics&, juce::Rectangle<float>, bool)> painter;
    void paintButton (juce::Graphics& g, bool over, bool) override { if (painter) painter (g, getLocalBounds().toFloat(), over); }
};

class Canvas : public juce::Component, private juce::Timer
{
public:
    explicit Canvas (ReversaProcessor&);
    ~Canvas() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    juce::Slider& knob (const char* id, int cx, int cy, int r, const char* suffix, int decimals, bool red = false);
    PaintButton& button (juce::Rectangle<int>, const juce::String& tip);
    PaintButton& toggle (const char* id, juce::Rectangle<int>, const juce::String& tip, bool isSwitch);
    PaintButton& led (const char* id, int x, int y, juce::Colour, const juce::String& tip);
    void rebuildWaves();
    void loadFile();

    ReversaProcessor& proc;
    AzaLook look;
    juce::OwnedArray<juce::Slider> sliders;
    juce::OwnedArray<PaintButton> buttons;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sliderLinks;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonLinks;
    juce::ComboBox presetBox;
    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<float> mainWave, wetWave;
    int seenVersion = -1, mode = 0, filterDrag = 0;
    bool draggingOut = false;
    float levelL = 0, levelR = 0;
};

class ReversaEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer
{
public:
    explicit ReversaEditor (ReversaProcessor&);
    void resized() override;
private:
    Canvas canvas;
    juce::TooltipWindow tips { this };
};
