#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <vector>

class HarryGatorProcessor : public juce::AudioProcessor
{
public:
    static constexpr int MaxSteps = 64;
    static constexpr int NumPatterns = 8;
    static constexpr int NumRates = 8;
    static constexpr int NumRepeatValues = 6;
    static const int repeatValues[NumRepeatValues];   // 1 (no repeat), 2, 3, 4, 6, 8

    HarryGatorProcessor();
    ~HarryGatorProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "HarryGator"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- parameters ----
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float param (const char* id) const;
    void setParam (const char* id, float plainValue);   // message thread

    // ---- patterns (edited on the message thread, read by the audio thread) ----
    using StepArray = std::array<std::atomic<int>, MaxSteps>;
    std::array<StepArray, NumPatterns> stepOn {}, stepLvl {}, stepRep {};
    std::atomic<int> curPattern { 0 };          // pattern that plays and is shown (param or MIDI C0-G0)

    void selectPattern (int p);                 // from the editor
    void setStep (int pattern, int s, bool isOn, int level, int repeat);
    bool patternHasSteps (int pattern) const;

    void generate();
    void randomizeLevels();
    void clearPattern();
    void shiftPattern (int dir);
    void flipPattern();
    void copyPattern();
    void pastePattern();
    bool hasClipboard() const { return clipboardFull; }
    void undo();
    bool hasUndo() const { return undoAvailable; }

    static double stepBeatsFor (int rateIndex);
    int stepClass (int step) const;             // 0 = on the beat, 1 = off-beat 8th, 2 = other
    static float levelToGain (int level);

    // ---- display ----
    std::atomic<int> displayStep { -1 };
    std::atomic<float> displayGain { 1.0f };
    std::atomic<int> displayState { 0 };        // 0 = pass-through, 1 = playing, 2 = free run, 3 = MIDI
    std::atomic<bool> midiHeld { false };

    // ---- presets ----
    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);

    int editorWidth = 1080, editorHeight = 450;

private:
    struct PatternCopy { std::array<int, MaxSteps> on {}, lvl {}, rep {}; };
    PatternCopy readPattern (int p) const;
    void writePattern (int p, const PatternCopy&);
    void pushUndo();
    int makeLevel (int cls);

    PatternCopy undoPattern, clipboard;
    int undoPatternIndex = 0;
    bool undoAvailable = false, clipboardFull = false;
    juce::Random rng;

    std::unique_ptr<juce::XmlElement> makeStateXml (bool includeEditor);
    void applyStateXml (const juce::XmlElement&, bool includeEditor);

    // ---- audio ----
    double sr = 44100.0;
    std::vector<float> ring[2];
    juce::int64 mask = 0, wp = 0;           // write position (absolute, wraps by mask)
    juce::int64 lastReadIdx = 0, tailIdx = 0;
    int tailLeft = 0, fadeLen = 96;
    float gain = 1.0f;

    // sequencer
    double freePos = 0.0;
    bool wasRun = false;
    juce::int64 curAbsStep = std::numeric_limits<juce::int64>::min();
    juce::int64 stepCounter = 0, stepStartWp = 0;
    double stepSamples = 1.0;
    int curStepOn = 0, curStepLvl = 127, curStepRep = 1, curSliceLen = 0, curStepIndex = -1;
    int lastPatternParam = -1;

    // MIDI direct
    int heldNotes = 0, midiVel = 127;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarryGatorProcessor)
};
