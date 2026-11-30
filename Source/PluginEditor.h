#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

class HarryGatorEditor : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit HarryGatorEditor (HarryGatorProcessor&);
    ~HarryGatorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr int W = 1080, H = 450;   // design size; the whole UI scales from this

private:
    void timerCallback() override;

    enum Kind { None, BtnRun, BtnMode, BtnInvert, BtnPattern,
                BtnGen, BtnLevels, BtnClear, BtnUndo, BtnLeft, BtnRight, BtnFlip, BtnCopy, BtnPaste,
                BtnSave, BtnLoad, Harry, StepBar, StepRep, Slider };
    struct Target { Kind kind = None; int index = -1; };

    struct SliderDef
    {
        const char* id; const char* label;
        float lo, hi, def, step, wheel, origin;
        juce::Colour colour;
        juce::Rectangle<float> rect;
    };

    void layout();
    juce::Point<float> toDesign (juce::Point<float> p) const { return { p.x / sc, p.y / sc }; }
    Target findTarget (juce::Point<float>) const;
    juce::Rectangle<float> buttonRect (Kind, int index = -1) const;
    int numSteps() const;
    juce::Rectangle<float> stepRect (int) const;
    juce::Rectangle<float> repRect (int) const;
    int stepAtX (float x) const;
    juce::String formatValue (int sliderIndex, float v) const;
    void setSliderValue (int sliderIndex, float v);
    void cycleRepeat (int step, int dir);
    void savePreset();
    void loadPreset();
    void flash (const juce::String& text) { message = text; messageTime = juce::Time::getMillisecondCounterHiRes() / 1000.0; }

    void drawPanel (juce::Graphics&, juce::Rectangle<float>, const juce::String& title, juce::Colour dot) const;
    void drawPill (juce::Graphics&, juce::Rectangle<float>, const juce::String& text, juce::Colour fill, juce::Colour textCol,
                   float fontSize = 12.0f, juce::Colour outline = {}) const;
    void drawSlider (juce::Graphics&, int index) const;
    void drawHarry (juce::Graphics&, juce::Rectangle<float> area) const;

    HarryGatorProcessor& proc;
    float sc = 1.0f;

    juce::Rectangle<float> pTitle, pTransport, pPatterns, pSteps, pTiming, pGate, pGen, pOut, harryRect;
    juce::Rectangle<float> bRun, bMode, bInvert, bGen, bLevels, bClear, bUndo, bLeft, bRight, bFlip, bCopy, bPaste, bSave, bLoad;
    std::array<juce::Rectangle<float>, HarryGatorProcessor::NumPatterns> bPat;
    float sx = 0, sy = 0, sw = 0, sbh = 0, numY = 0, repY = 0;
    static constexpr float repH = 16.0f;
    std::array<SliderDef, 11> sliders;

    Target hover, active;
    float dragStartX = 0, dragStartVal = 0;
    // step editing: 1 = paint on, 2 = level drag (pending), 3 = erase
    int stepMode = 0, dragStep = -1, dragStartLvl = 0;
    float dragStartY = 0;
    bool stepMoved = false;

    // Harry
    float jaw = 1.0f, blink = 0.0f;
    double nextBlink = 0.0, snapTime = -100.0;
    float lastGain = 1.0f;

    juce::String message;
    double messageTime = -100.0;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarryGatorEditor)
};
