#include "PluginProcessor.h"
#include "PluginEditor.h"

const int HarryGatorProcessor::repeatValues[NumRepeatValues] = { 1, 2, 3, 4, 6, 8 };

namespace
{
    const juce::StringArray rateNames    { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64" };
    const juce::StringArray patternNames { "A", "B", "C", "D", "E", "F", "G", "H" };
    constexpr int patternNoteLow = 12;   // C0 .. G0 pick patterns A .. H
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout HarryGatorProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 },      "Mode", StringArray { "Steps", "MIDI" }, 0));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "invert", 1 },    "Invert", false));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "run", 1 },       "Run (free)", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "pattern", 1 },   "Pattern", patternNames, 0));
    l.add (std::make_unique<AudioParameterInt>    (ParameterID { "steps", 1 },     "Steps", 1, MaxSteps, 16));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "rate", 1 },      "Rate", rateNames, 3));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "swing", 1 },     "Swing", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "gatelen", 1 },   "Gate Length", NormalisableRange<float> (5.0f, 100.0f, 1.0f), 75.0f));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "attack", 1 },    "Attack", NormalisableRange<float> (0.0f, 50.0f, 0.1f), 1.0f));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "release", 1 },   "Release", NormalisableRange<float> (0.0f, 300.0f, 0.5f), 8.0f));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "density", 1 },   "Density", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 60.0f));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "variation", 1 }, "Level Variation", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 25.0f));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "repeats", 1 },   "Repeats", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 25.0f));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "mix", 1 },       "Mix", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "output", 1 },    "Output", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    return l;
}

HarryGatorProcessor::HarryGatorProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    // pattern A: a classic trance-gate chop, the rest empty
    static const int a[16] = { 1, 0, 1, 1, 1, 0, 1, 0, 1, 0, 1, 1, 1, 0, 1, 0 };
    for (int p = 0; p < NumPatterns; ++p)
        for (int i = 0; i < MaxSteps; ++i)
        {
            stepOn[(size_t) p][(size_t) i] = p == 0 ? a[i % 16] : 0;
            stepLvl[(size_t) p][(size_t) i] = 127;
            stepRep[(size_t) p][(size_t) i] = 1;
        }
}

float HarryGatorProcessor::param (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    return 0.0f;
}

void HarryGatorProcessor::setParam (const char* id, float plainValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
        p->endChangeGesture();
    }
}

bool HarryGatorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return in == out;
}

void HarryGatorProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    // ring buffer: at least 8 s (longest step = 1/4 note at a very slow tempo)
    juce::int64 size = 1;
    while (size < (juce::int64) (sampleRate * 8.0)) size <<= 1;
    for (auto& r : ring) r.assign ((size_t) size, 0.0f);
    mask = size - 1;
    wp = size;                  // start one lap in, so "earlier" indices are never negative
    lastReadIdx = wp - 1;
    tailLeft = 0;
    fadeLen = juce::jmax (16, (int) (sampleRate * 0.002));   // 2 ms crossfade on every jump in the audio
    gain = 1.0f;
    curAbsStep = std::numeric_limits<juce::int64>::min();
    heldNotes = 0;
}

juce::AudioProcessorEditor* HarryGatorProcessor::createEditor() { return new HarryGatorEditor (*this); }

//==============================================================================
// Pattern
double HarryGatorProcessor::stepBeatsFor (int r)
{
    static const double v[NumRates] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625 };
    return v[juce::jlimit (0, NumRates - 1, r)];
}

int HarryGatorProcessor::stepClass (int s) const
{
    double ph = s * stepBeatsFor ((int) param ("rate"));
    ph -= std::floor (ph + 0.0001);
    if (std::abs (ph) < 0.001) return 0;
    if (std::abs (ph - 0.5) < 0.001) return 1;
    return 2;
}

float HarryGatorProcessor::levelToGain (int level)
{
    return std::pow (juce::jlimit (0.0f, 1.0f, level / 127.0f), 1.5f);
}

void HarryGatorProcessor::selectPattern (int p)
{
    p = juce::jlimit (0, NumPatterns - 1, p);
    curPattern = p;
    setParam ("pattern", (float) p);
}

void HarryGatorProcessor::setStep (int p, int s, bool isOn, int level, int repeat)
{
    if (p < 0 || p >= NumPatterns || s < 0 || s >= MaxSteps) return;
    int rep = 1;
    for (int v : repeatValues) if (v <= repeat) rep = v;
    stepLvl[(size_t) p][(size_t) s] = juce::jlimit (1, 127, level);
    stepRep[(size_t) p][(size_t) s] = rep;
    stepOn[(size_t) p][(size_t) s] = isOn ? 1 : 0;
}

bool HarryGatorProcessor::patternHasSteps (int p) const
{
    for (auto& v : stepOn[(size_t) juce::jlimit (0, NumPatterns - 1, p)])
        if (v.load()) return true;
    return false;
}

HarryGatorProcessor::PatternCopy HarryGatorProcessor::readPattern (int p) const
{
    PatternCopy c;
    for (size_t i = 0; i < (size_t) MaxSteps; ++i)
    {
        c.on[i] = stepOn[(size_t) p][i].load();
        c.lvl[i] = stepLvl[(size_t) p][i].load();
        c.rep[i] = stepRep[(size_t) p][i].load();
    }
    return c;
}

void HarryGatorProcessor::writePattern (int p, const PatternCopy& c)
{
    for (int i = 0; i < MaxSteps; ++i)
        setStep (p, i, c.on[(size_t) i] != 0, c.lvl[(size_t) i], c.rep[(size_t) i]);
}

void HarryGatorProcessor::pushUndo()
{
    undoPatternIndex = curPattern.load();
    undoPattern = readPattern (undoPatternIndex);
    undoAvailable = true;
}

void HarryGatorProcessor::undo()
{
    if (! undoAvailable) return;
    auto current = readPattern (undoPatternIndex);
    writePattern (undoPatternIndex, undoPattern);
    undoPattern = current;   // pressing UNDO again redoes
    if (curPattern.load() != undoPatternIndex) selectPattern (undoPatternIndex);
}

int HarryGatorProcessor::makeLevel (int cls)
{
    double v = cls == 0 ? 127.0 : (cls == 1 ? 115.0 : 100.0);
    v -= rng.nextDouble() * param ("variation") / 100.0 * 70.0;
    return juce::jlimit (20, 127, (int) std::floor (v + 0.5));
}

void HarryGatorProcessor::generate()
{
    pushUndo();
    const int p = curPattern.load();
    const int n = (int) param ("steps");
    const double d = param ("density") / 100.0;
    const double reps = param ("repeats") / 100.0;
    PatternCopy c = readPattern (p);
    for (int s = 0; s < n; ++s)
    {
        const int cls = stepClass (s);
        const double pr = cls == 0 ? std::min (1.0, 0.45 + 0.8 * d)
                        : cls == 1 ? std::min (1.0, 0.25 + 0.8 * d)
                                   : 0.9 * std::pow (d, 1.2);
        c.on[(size_t) s] = rng.nextDouble() < pr ? 1 : 0;
        c.lvl[(size_t) s] = makeLevel (cls);
        c.rep[(size_t) s] = 1;
        if (c.on[(size_t) s])
        {
            double rp = reps * 0.3;
            if (s >= n - std::max (2, n / 8)) rp += reps * 0.45;   // stutters love the end of the bar
            if (rng.nextDouble() < rp)
            {
                const double r = rng.nextDouble();
                const bool late = s >= n - std::max (2, n / 8);
                c.rep[(size_t) s] = r < 0.4 ? 2 : (r < 0.65 ? 3 : (r < 0.85 ? 4 : (late ? 8 : 6)));
            }
        }
    }
    writePattern (p, c);
}

void HarryGatorProcessor::randomizeLevels()
{
    pushUndo();
    const int p = curPattern.load();
    auto c = readPattern (p);
    for (int s = 0; s < MaxSteps; ++s) c.lvl[(size_t) s] = makeLevel (stepClass (s));
    writePattern (p, c);
}

void HarryGatorProcessor::clearPattern()
{
    pushUndo();
    const int p = curPattern.load();
    auto c = readPattern (p);
    c.on.fill (0);
    c.rep.fill (1);
    c.lvl.fill (127);
    writePattern (p, c);
}

void HarryGatorProcessor::shiftPattern (int dir)
{
    pushUndo();
    const int p = curPattern.load();
    const int n = juce::jlimit (1, MaxSteps, (int) param ("steps"));
    auto c = readPattern (p), out = c;
    for (int s = 0; s < n; ++s)
    {
        const int from = ((s - dir) % n + n) % n;
        out.on[(size_t) s] = c.on[(size_t) from];
        out.lvl[(size_t) s] = c.lvl[(size_t) from];
        out.rep[(size_t) s] = c.rep[(size_t) from];
    }
    writePattern (p, out);
}

void HarryGatorProcessor::flipPattern()
{
    pushUndo();
    const int p = curPattern.load();
    const int n = juce::jlimit (1, MaxSteps, (int) param ("steps"));
    auto c = readPattern (p);
    for (int s = 0; s < n; ++s)
    {
        c.on[(size_t) s] = c.on[(size_t) s] ? 0 : 1;
        c.rep[(size_t) s] = 1;
    }
    writePattern (p, c);
}

void HarryGatorProcessor::copyPattern()
{
    clipboard = readPattern (curPattern.load());
    clipboardFull = true;
}

void HarryGatorProcessor::pastePattern()
{
    if (! clipboardFull) return;
    pushUndo();
    writePattern (curPattern.load(), clipboard);
}

//==============================================================================
// State
std::unique_ptr<juce::XmlElement> HarryGatorProcessor::makeStateXml (bool includeEditor)
{
    auto root = std::make_unique<juce::XmlElement> ("HARRYGATOR");
    root->setAttribute ("version", 1);
    if (auto xml = apvts.copyState().createXml())
        root->addChildElement (xml.release());

    auto* pats = root->createNewChildElement ("PATTERNS");
    pats->setAttribute ("current", curPattern.load());
    for (int p = 0; p < NumPatterns; ++p)
    {
        juce::StringArray on, lvl, rep;
        for (size_t i = 0; i < (size_t) MaxSteps; ++i)
        {
            on.add (juce::String (stepOn[(size_t) p][i].load()));
            lvl.add (juce::String (stepLvl[(size_t) p][i].load()));
            rep.add (juce::String (stepRep[(size_t) p][i].load()));
        }
        auto* e = pats->createNewChildElement ("P");
        e->setAttribute ("index", p);
        e->setAttribute ("on", on.joinIntoString (","));
        e->setAttribute ("lvl", lvl.joinIntoString (","));
        e->setAttribute ("rep", rep.joinIntoString (","));
    }
    if (includeEditor)
    {
        root->setAttribute ("editorW", editorWidth);
        root->setAttribute ("editorH", editorHeight);
    }
    return root;
}

void HarryGatorProcessor::applyStateXml (const juce::XmlElement& xml, bool includeEditor)
{
    if (auto* p = xml.getChildByName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*p));

    if (auto* pats = xml.getChildByName ("PATTERNS"))
    {
        for (auto* e : pats->getChildWithTagNameIterator ("P"))
        {
            const int p = e->getIntAttribute ("index", -1);
            if (p < 0 || p >= NumPatterns) continue;
            auto on = juce::StringArray::fromTokens (e->getStringAttribute ("on"), ",", "");
            auto lvl = juce::StringArray::fromTokens (e->getStringAttribute ("lvl"), ",", "");
            auto rep = juce::StringArray::fromTokens (e->getStringAttribute ("rep"), ",", "");
            for (int i = 0; i < MaxSteps; ++i)
                setStep (p, i, on[i].getIntValue() != 0,
                         lvl[i].isNotEmpty() ? lvl[i].getIntValue() : 127,
                         rep[i].isNotEmpty() ? rep[i].getIntValue() : 1);
        }
        curPattern = juce::jlimit (0, NumPatterns - 1, pats->getIntAttribute ("current", (int) param ("pattern")));
    }
    lastPatternParam = (int) param ("pattern");

    if (includeEditor)
    {
        editorWidth = xml.getIntAttribute ("editorW", editorWidth);
        editorHeight = xml.getIntAttribute ("editorH", editorHeight);
    }
}

void HarryGatorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    copyXmlToBinary (*makeStateXml (true), destData);
}

void HarryGatorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml != nullptr && xml->hasTagName ("HARRYGATOR"))
        applyStateXml (*xml, true);
}

bool HarryGatorProcessor::savePreset (const juce::File& f)
{
    return makeStateXml (false)->writeTo (f);
}

bool HarryGatorProcessor::loadPreset (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName ("HARRYGATOR")) return false;
    pushUndo();
    applyStateXml (*xml, false);
    return true;
}

//==============================================================================
// Audio
void HarryGatorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    if (nch == 0 || ring[0].empty()) return;

    const bool midiMode = param ("mode") > 0.5f;
    const bool invert = param ("invert") > 0.5f;
    const bool run = param ("run") > 0.5f;
    const int steps = juce::jlimit (1, MaxSteps, (int) param ("steps"));
    const double stepBeats = stepBeatsFor ((int) param ("rate"));
    const double swing = param ("swing") / 100.0;
    const double gateLen = param ("gatelen") / 100.0;
    const float atkInc = 1.0f / (float) juce::jmax (1.0, param ("attack") * 0.001 * sr);
    const float relDec = 1.0f / (float) juce::jmax (1.0, param ("release") * 0.001 * sr);
    const float mix = param ("mix") / 100.0f;
    const float outGain = juce::Decibels::decibelsToGain (param ("output"));

    const int pp = (int) param ("pattern");
    if (pp != lastPatternParam) { lastPatternParam = pp; curPattern = pp; }

    // ---- clock ----
    double bpm = 120.0, ppq = 0.0;
    bool hostPlaying = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hostPlaying = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) ppq = *p; else hostPlaying = false;
            if (auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 999.0, *b);
        }
    const double spb = sr * 60.0 / bpm;   // samples per beat

    bool clock = false;
    double beat0 = 0.0;
    if (hostPlaying)       { clock = true; beat0 = ppq; }
    else if (run)          { if (! wasRun) freePos = 0.0; clock = true; beat0 = freePos; freePos += n / spb; }
    wasRun = run && ! hostPlaying;

    const double firstLen = stepBeats * (1.0 + swing / 3.0);   // 100 % swing = 2:1 (triplet feel)
    const double pairLen = 2.0 * stepBeats;

    auto midiIt = midi.cbegin();
    const auto midiEnd = midi.cend();
    float* out[2] = { buffer.getWritePointer (0), buffer.getWritePointer (nch > 1 ? 1 : 0) };

    for (int i = 0; i < n; ++i)
    {
        // ---- MIDI (sample accurate) ----
        while (midiIt != midiEnd && (*midiIt).samplePosition <= i)
        {
            const auto m = (*midiIt).getMessage();
            const int note = m.getNoteNumber();
            const bool patNote = (m.isNoteOn() || m.isNoteOff()) && note >= patternNoteLow && note < patternNoteLow + NumPatterns;
            if (m.isNoteOn())
            {
                if (patNote) curPattern = note - patternNoteLow;
                else { ++heldNotes; midiVel = m.getVelocity(); }
            }
            else if (m.isNoteOff())
            {
                if (! patNote) heldNotes = juce::jmax (0, heldNotes - 1);
            }
            else if (m.isAllNotesOff() || m.isAllSoundOff())
            {
                heldNotes = 0;
            }
            ++midiIt;
        }

        // ---- write the input into the ring ----
        const float inL = out[0][i];
        const float inR = nch > 1 ? out[1][i] : inL;
        ring[0][(size_t) (wp & mask)] = inL;
        ring[1][(size_t) (wp & mask)] = inR;

        // ---- where to read, how loud ----
        float target = 1.0f;
        juce::int64 readIdx = wp;   // dry = the sample that just came in

        if (midiMode)
        {
            const bool open = heldNotes > 0;
            const float lv = levelToGain (midiVel);
            target = invert ? (open ? 1.0f - lv : 1.0f) : (open ? lv : 0.0f);
            curAbsStep = std::numeric_limits<juce::int64>::min();
            curStepIndex = -1;
        }
        else if (clock)
        {
            const double beat = beat0 + i / spb;
            const double pairIdx = std::floor (beat / pairLen);
            const double within = beat - pairIdx * pairLen;
            const bool second = within >= firstLen;
            const juce::int64 absStep = (juce::int64) pairIdx * 2 + (second ? 1 : 0);

            if (absStep != curAbsStep)
            {
                curAbsStep = absStep;
                const double startBeat = pairIdx * pairLen + (second ? firstLen : 0.0);
                const double lenBeats = second ? pairLen - firstLen : firstLen;
                stepSamples = juce::jmax (1.0, lenBeats * spb);
                stepCounter = juce::jlimit ((juce::int64) 0, (juce::int64) stepSamples, (juce::int64) ((beat - startBeat) * spb));
                stepStartWp = wp - stepCounter;
                curStepIndex = (int) (((absStep % steps) + steps) % steps);
                const int p = curPattern.load();
                curStepOn  = stepOn[(size_t) p][(size_t) curStepIndex].load();
                curStepLvl = stepLvl[(size_t) p][(size_t) curStepIndex].load();
                curStepRep = stepRep[(size_t) p][(size_t) curStepIndex].load();
                curSliceLen = curStepRep > 1 ? juce::jmax (32, (int) (stepSamples / curStepRep)) : 0;
            }

            const float lv = levelToGain (curStepLvl);
            if (curStepOn && curStepRep > 1)
            {
                // stutter: replay the first slice of the step over and over
                const juce::int64 phase = stepCounter % curSliceLen;
                readIdx = stepStartWp + phase;
                target = phase < (juce::int64) (gateLen * curSliceLen) ? lv : 0.0f;
            }
            else if (curStepOn)
            {
                const bool open = stepCounter < (juce::int64) (gateLen * stepSamples);
                target = invert ? (open ? 1.0f - lv : 1.0f) : (open ? lv : 0.0f);
            }
            else
            {
                target = invert ? 1.0f : 0.0f;
            }
            ++stepCounter;
        }
        else
        {
            curAbsStep = std::numeric_limits<juce::int64>::min();
            curStepIndex = -1;
            target = 1.0f;   // transport stopped: let the audio through
        }

        // ---- read, with a short crossfade whenever the read position jumps ----
        if (readIdx != lastReadIdx + 1)
        {
            tailIdx = lastReadIdx + 1;
            tailLeft = fadeLen;
        }
        lastReadIdx = readIdx;
        float sL = ring[0][(size_t) (readIdx & mask)];
        float sR = ring[1][(size_t) (readIdx & mask)];
        if (tailLeft > 0)
        {
            const float w = (float) tailLeft / (float) fadeLen;   // 1 -> 0
            const float tw = std::sin (w * juce::MathConstants<float>::halfPi);
            const float nw = std::cos (w * juce::MathConstants<float>::halfPi);
            sL = sL * nw + ring[0][(size_t) (tailIdx & mask)] * tw;
            sR = sR * nw + ring[1][(size_t) (tailIdx & mask)] * tw;
            ++tailIdx;
            --tailLeft;
        }

        // ---- gate envelope ----
        if (gain < target) gain = juce::jmin (target, gain + atkInc);
        else               gain = juce::jmax (target, gain - relDec);

        out[0][i] = (inL * (1.0f - mix) + sL * gain * mix) * outGain;
        if (nch > 1) out[1][i] = (inR * (1.0f - mix) + sR * gain * mix) * outGain;
        ++wp;
    }

    displayStep = curStepIndex;
    displayGain = gain;
    displayState = midiMode ? 3 : (hostPlaying ? 1 : (clock ? 2 : 0));
    midiHeld = heldNotes > 0;
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HarryGatorProcessor(); }
