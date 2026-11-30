#include "PluginEditor.h"

using namespace juce;

namespace
{
    // StageDeck palette (dark blue, FabFilter Pro-R style)
    const Colour cBgTop   { 0xff22303f }, cBgBottom { 0xff111a23 };
    const Colour cPanel   { 0xff0e161f }, cEdge     { 0xff2a3a4b };
    const Colour cInset   { 0xff1a2633 }, cInset2   { 0xff223244 };
    const Colour cStepOff { 0xff16212c }, cStepBeat { 0xff1d2a38 };
    const Colour cText    { 0xffe9eef3 }, cDim      { 0xff8394a6 }, cFaint { 0xff3b4d60 };
    const Colour cBlue    { 0xff5ab4e8 }, cBlueHi   { 0xff9fd6f7 }, cBlueDk { 0xff2f6f99 };
    const Colour cGold    { 0xfff2c14e }, cGoldDk   { 0xff8a6d27 };
    const Colour cRed     { 0xffe5675a };
    const Colour cGreen   { 0xff6cc36b };

    // Harry
    const Colour hSkin { 0xff5fb35a }, hDark { 0xff3a7d3d }, hLine { 0xff1d4a26 }, hBelly { 0xffbcd98c },
                 hMouth { 0xff6e1f2b }, hTongue { 0xffd8697a };

    constexpr float G = 8.0f;

    Font uiFont (float h, bool bold = false)
    {
        auto o = FontOptions (h);
        return Font (bold ? o.withStyle ("Bold") : o);
    }

    double nowSeconds() { return Time::getMillisecondCounterHiRes() / 1000.0; }

    const char* rateNames[] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64" };
}

//==============================================================================
HarryGatorEditor::HarryGatorEditor (HarryGatorProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    sliders = {{
        { "steps",     "STEPS",          1.0f,  64.0f,  16.0f, 1.0f, 1.0f,   1.0f, cBlue, {} },
        { "rate",      "RATE",           0.0f,   7.0f,   3.0f, 1.0f, 1.0f,   0.0f, cBlue, {} },
        { "swing",     "SWING",          0.0f, 100.0f,   0.0f, 1.0f, 2.0f,   0.0f, cBlue, {} },
        { "gatelen",   "GATE LENGTH",    5.0f, 100.0f,  75.0f, 1.0f, 2.0f,   5.0f, cGreen, {} },
        { "attack",    "ATTACK",         0.0f,  50.0f,   1.0f, 0.1f, 0.5f,   0.0f, cGreen, {} },
        { "release",   "RELEASE",        0.0f, 300.0f,   8.0f, 0.5f, 2.0f,   0.0f, cGreen, {} },
        { "density",   "DENSITY",        0.0f, 100.0f,  60.0f, 1.0f, 2.0f,   0.0f, cGold, {} },
        { "variation", "LEVEL VARIATION",0.0f, 100.0f,  25.0f, 1.0f, 2.0f,   0.0f, cGold, {} },
        { "repeats",   "REPEATS",        0.0f, 100.0f,  25.0f, 1.0f, 2.0f,   0.0f, cGold, {} },
        { "mix",       "MIX",            0.0f, 100.0f, 100.0f, 1.0f, 2.0f,   0.0f, cBlue, {} },
        { "output",    "OUTPUT",       -24.0f,  12.0f,   0.0f, 0.1f, 0.5f,   0.0f, cBlue, {} },
    }};
    layout();

    // read the remembered size first: setResizeLimits() triggers resized(), which stores the size
    const int savedW = jlimit ((int) (W * 0.7f), (int) (W * 2.4f), proc.editorWidth);
    setResizable (true, true);
    setResizeLimits ((int) (W * 0.7f), (int) (H * 0.7f), (int) (W * 2.4f), (int) (H * 2.4f));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) W / (double) H);
    setSize (savedW, roundToInt (savedW * (float) H / (float) W));
    nextBlink = nowSeconds() + 2.5;
    startTimerHz (60);
}

void HarryGatorEditor::resized()
{
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();
    sc = (float) getWidth() / (float) W;
}

void HarryGatorEditor::timerCallback()
{
    // Harry's jaw follows the gate: open when the audio plays, snapped shut when it's gated
    const float g = proc.displayGain.load();
    const float target = std::sqrt (jlimit (0.0f, 1.0f, g));
    jaw += (target - jaw) * (target < jaw ? 0.75f : 0.45f);

    const double now = nowSeconds();
    if (now >= nextBlink)
    {
        blink = 1.0f;
        nextBlink = now + 2.5 + Random::getSystemRandom().nextDouble() * 4.0;
    }
    blink = jmax (0.0f, blink - 0.12f);
    repaint();
}

//==============================================================================
void HarryGatorEditor::layout()
{
    using R = Rectangle<float>;
    const float h1 = 80.0f;
    const float y1 = G, y2 = y1 + h1 + G;
    const float h3 = 142.0f;
    const float y3 = H - G - h3;
    const float h2 = y3 - G - y2;

    // ---- row 1 ----
    const float tW = 330.0f, trW = 270.0f;
    pTitle     = R (G, y1, tW, h1);
    pTransport = R (pTitle.getRight() + G, y1, trW, h1);
    pPatterns  = R (pTransport.getRight() + G, y1, W - G - (pTransport.getRight() + G), h1);
    harryRect  = R (pTitle.getX() + 8, y1 + 6, 104, 68);

    const float by = y1 + 36.0f, bh = 28.0f;
    {
        const float bw = (trW - 24 - 12) / 3.0f;
        bRun    = R (pTransport.getX() + 12, by, bw, bh);
        bMode   = R (bRun.getRight() + 6, by, bw, bh);
        bInvert = R (bMode.getRight() + 6, by, bw, bh);
    }
    {
        const float gap = 6.0f;
        const float bw = (pPatterns.getWidth() - 24 - gap * 7) / 8.0f;
        for (int i = 0; i < HarryGatorProcessor::NumPatterns; ++i)
            bPat[(size_t) i] = R (pPatterns.getX() + 12 + i * (bw + gap), by, bw, bh);
    }

    // ---- row 2: steps ----
    pSteps = R (G, y2, W - 2 * G, h2);
    {
        const float hy = y2 + 7, hh = 20;
        const std::pair<R*, float> btns[] = { { &bGen, 80 }, { &bLevels, 66 }, { &bClear, 54 }, { &bUndo, 50 },
                                              { &bLeft, 30 }, { &bRight, 30 }, { &bFlip, 46 }, { &bCopy, 50 }, { &bPaste, 54 } };
        float total = 0; for (auto& b : btns) total += b.second;
        total += 6.0f * 8;
        float x = pSteps.getRight() - 30 - total;
        for (auto& b : btns) { *b.first = R (x, hy, b.second, hh); x += b.second + 6; }
    }
    sx = pSteps.getX() + 12;
    sw = pSteps.getWidth() - 24;
    sy = y2 + 38;
    sbh = h2 - 38 - 54;
    numY = sy + sbh + 3;
    repY = numY + 15;

    // ---- row 3 ----
    const float pw = std::floor ((W - 2 * G - 3 * G) / 4.0f);
    pTiming = R (G, y3, pw, h3);
    pGate   = R (pTiming.getRight() + G, y3, pw, h3);
    pGen    = R (pGate.getRight() + G, y3, pw, h3);
    pOut    = R (pGen.getRight() + G, y3, W - G - (pGen.getRight() + G), h3);

    const R panels[] = { pTiming, pGate, pGen, pOut };
    for (int i = 0; i < (int) sliders.size(); ++i)
    {
        const auto& p = panels[i / 3];
        sliders[(size_t) i].rect = R (p.getX() + 14, y3 + 32 + (i % 3) * 34.0f, p.getWidth() - 28, 30);
    }
    const float hb = (pOut.getWidth() - 28 - 8) / 2.0f;
    bSave = R (pOut.getX() + 14, y3 + 32 + 2 * 34.0f + 6, hb, 24);
    bLoad = R (bSave.getRight() + 8, bSave.getY(), hb, 24);
}

int HarryGatorEditor::numSteps() const { return jlimit (1, HarryGatorProcessor::MaxSteps, (int) proc.param ("steps")); }

Rectangle<float> HarryGatorEditor::stepRect (int i) const
{
    const int n = numSteps();
    const float gap = n > 32 ? 2.0f : (n > 16 ? 3.0f : 5.0f);
    const float bw = (sw - gap * (n - 1)) / n;
    return { sx + i * (bw + gap), sy, bw, sbh };
}

Rectangle<float> HarryGatorEditor::repRect (int i) const
{
    auto r = stepRect (i);
    return { r.getX(), repY, r.getWidth(), repH };
}

int HarryGatorEditor::stepAtX (float x) const
{
    if (x < sx || x >= sx + sw) return -1;
    const int n = numSteps();
    const float gap = n > 32 ? 2.0f : (n > 16 ? 3.0f : 5.0f);
    const float bw = (sw - gap * (n - 1)) / n;
    return jlimit (0, n - 1, (int) std::floor ((x - sx) / (bw + gap)));
}

Rectangle<float> HarryGatorEditor::buttonRect (Kind k, int index) const
{
    switch (k)
    {
        case BtnRun: return bRun;       case BtnMode: return bMode;     case BtnInvert: return bInvert;
        case BtnPattern: return index >= 0 && index < HarryGatorProcessor::NumPatterns ? bPat[(size_t) index] : Rectangle<float>();
        case BtnGen: return bGen;       case BtnLevels: return bLevels; case BtnClear: return bClear;   case BtnUndo: return bUndo;
        case BtnLeft: return bLeft;     case BtnRight: return bRight;   case BtnFlip: return bFlip;
        case BtnCopy: return bCopy;     case BtnPaste: return bPaste;
        case BtnSave: return bSave;     case BtnLoad: return bLoad;
        case Harry: return harryRect;
        case None: case StepBar: case StepRep: case Slider: default: return {};
    }
}

HarryGatorEditor::Target HarryGatorEditor::findTarget (Point<float> p) const
{
    for (auto k : { BtnRun, BtnMode, BtnInvert, BtnGen, BtnLevels, BtnClear, BtnUndo, BtnLeft, BtnRight,
                    BtnFlip, BtnCopy, BtnPaste, BtnSave, BtnLoad, Harry })
        if (buttonRect (k).contains (p)) return { k, -1 };

    for (int i = 0; i < HarryGatorProcessor::NumPatterns; ++i)
        if (bPat[(size_t) i].contains (p)) return { BtnPattern, i };

    for (int i = 0; i < (int) sliders.size(); ++i)
        if (sliders[(size_t) i].rect.contains (p)) return { Slider, i };

    const int s = stepAtX (p.x);
    if (s >= 0)
    {
        if (p.y >= sy - 4 && p.y < sy + sbh) return { StepBar, s };
        if (p.y >= repY && p.y < repY + repH) return { StepRep, s };
    }
    return {};
}

//==============================================================================
String HarryGatorEditor::formatValue (int i, float v) const
{
    const String id (sliders[(size_t) i].id);
    if (id == "steps")   return String ((int) v);
    if (id == "rate")    return rateNames[jlimit (0, 7, (int) v)];
    if (id == "attack")  return String (v, 1) + " ms";
    if (id == "release") return String (v, v < 10.0f ? 1 : 0) + " ms";
    if (id == "output")  return (v >= 0 ? "+" : "") + String (v, 1) + " dB";
    return String ((int) v) + "%";
}

void HarryGatorEditor::setSliderValue (int i, float v)
{
    const auto& d = sliders[(size_t) i];
    v = jlimit (d.lo, d.hi, std::floor (v / d.step + 0.5f) * d.step);
    if (std::abs (v - proc.param (d.id)) > 1.0e-6f) proc.setParam (d.id, v);
}

void HarryGatorEditor::cycleRepeat (int s, int dir)
{
    const int p = proc.curPattern.load();
    const int cur = proc.stepRep[(size_t) p][(size_t) s].load();
    int idx = 0;
    for (int k = 0; k < HarryGatorProcessor::NumRepeatValues; ++k)
        if (HarryGatorProcessor::repeatValues[k] == cur) idx = k;
    idx = (idx + dir + HarryGatorProcessor::NumRepeatValues) % HarryGatorProcessor::NumRepeatValues;
    proc.setStep (p, s, true, proc.stepLvl[(size_t) p][(size_t) s].load(), HarryGatorProcessor::repeatValues[idx]);
}

//==============================================================================
void HarryGatorEditor::drawPanel (Graphics& g, Rectangle<float> r, const String& title, Colour dot) const
{
    g.setColour (cPanel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (cEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour (cDim);
        g.setFont (uiFont (11.5f, true));
        g.drawText (title, Rectangle<float> ((float) (r.getX() + 12), (float) (r.getY() + 9), (float) (r.getWidth() - 40), (float) (14)), Justification::centredLeft);
        g.setColour (dot);
        g.fillEllipse (r.getRight() - 19, r.getY() + 12, 7, 7);
    }
}

void HarryGatorEditor::drawPill (Graphics& g, Rectangle<float> r, const String& text, Colour fill, Colour textCol,
                                 float fontSize, Colour outline) const
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, r.getHeight() / 2.0f);
    if (! outline.isTransparent())
    {
        g.setColour (outline);
        g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() / 2.0f, 1.0f);
    }
    if (text.isNotEmpty())
    {
        g.setColour (textCol);
        g.setFont (uiFont (fontSize, true));
        g.drawText (text, r, Justification::centred);
    }
}

void HarryGatorEditor::drawSlider (Graphics& g, int i) const
{
    const auto& d = sliders[(size_t) i];
    const auto r = d.rect;
    const float v = proc.param (d.id);
    const bool isActive = active.kind == Slider && active.index == i;
    const bool isHover = hover.kind == Slider && hover.index == i;
    g.setFont (uiFont (11.5f, true));
    g.setColour (isActive || isHover ? cText : cDim);
    g.drawText (d.label, Rectangle<float> ((float) (r.getX()), (float) (r.getY()), (float) (r.getWidth() * 0.6f), (float) (15)), Justification::centredLeft);
    g.setFont (uiFont (12.5f, true));
    g.setColour (isActive ? d.colour : cText);
    g.drawText (formatValue (i, v), Rectangle<float> ((float) (r.getX() + r.getWidth() * 0.35f), (float) (r.getY()), (float) (r.getWidth() * 0.65f), (float) (15)), Justification::centredRight);

    const float t = (v - d.lo) / (d.hi - d.lo), t0 = (d.origin - d.lo) / (d.hi - d.lo);
    g.setColour (cFaint);
    g.fillRoundedRectangle (r.getX(), r.getY() + 21, r.getWidth(), 3.0f, 1.5f);
    g.setColour (d.colour.withAlpha (isActive || isHover ? 1.0f : 0.8f));
    g.fillRoundedRectangle (r.getX() + std::min (t, t0) * r.getWidth(), r.getY() + 21, std::abs (t - t0) * r.getWidth(), 3.0f, 1.5f);
    const float kx = r.getX() + t * r.getWidth();
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (kx - 5.0f, r.getY() + 17.5f, 10.0f, 11.0f, 3.0f);
    g.setColour (isActive ? Colours::white : d.colour);
    g.fillRoundedRectangle (kx - 4.5f, r.getY() + 16.5f, 9.0f, 10.0f, 3.0f);
}

//==============================================================================
// Harry: an original cartoon alligator. His upper jaw follows the gate.
void HarryGatorEditor::drawHarry (Graphics& g, Rectangle<float> area) const
{
    Graphics::ScopedSaveState ss (g);
    g.addTransform (AffineTransform::scale (area.getWidth() / 100.0f, area.getHeight() / 66.0f)
                        .translated (area.getX(), area.getY()));

    const float hx = 26.0f, hy = 45.0f;                    // jaw hinge
    const float angle = -jaw * 0.46f;                      // negative = snout up
    const auto upperT = AffineTransform::rotation (angle, hx, hy);

    // little body / neck behind the head
    {
        Path body;
        body.startNewSubPath (0, 66);
        body.quadraticTo (-2, 44, 12, 40);
        body.lineTo (22, 52);
        body.quadraticTo (18, 62, 24, 66);
        body.closeSubPath();
        g.setColour (hDark);
        g.fillPath (body);
    }

    // mouth inside (drawn first so the jaws cover its edges)
    {
        Graphics::ScopedSaveState s1 (g);
        const auto tip = Point<float> (93, 45).transformedBy (upperT);
        Path mouth;
        mouth.startNewSubPath (hx - 2, hy);
        mouth.lineTo (tip);
        mouth.lineTo (93, 46.5f);
        mouth.closeSubPath();
        g.setColour (hMouth);
        g.fillPath (mouth);
        if (jaw > 0.15f)
        {
            Path tongue;
            tongue.addEllipse (40, 41.5f - jaw * 2.0f, 30, 6 + jaw * 2.0f);
            g.setColour (hTongue);
            g.reduceClipRegion (mouth);
            g.fillPath (tongue);
        }
    }
    // lower jaw
    {
        Path lower;
        lower.startNewSubPath (6, 46);
        lower.quadraticTo (10, 60, 30, 58);
        lower.lineTo (84, 52.5f);
        lower.quadraticTo (97, 51, 96, 46);
        lower.lineTo (hx, 46);
        lower.closeSubPath();
        g.setColour (hSkin);
        g.fillPath (lower);
        Path belly;
        belly.startNewSubPath (22, 55.5f);
        belly.lineTo (82, 50.5f);
        g.setColour (hBelly);
        g.strokePath (belly, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));

        // lower teeth
        g.setColour (Colours::white);
        for (float x = 46; x <= 88; x += 9)
        {
            Path t;
            t.addTriangle (x, 46.2f, x + 4.2f, 46.2f, x + 2.1f, 41.8f);
            g.fillPath (t);
        }
        g.setColour (hLine);
        g.strokePath (lower, PathStrokeType (1.3f));
    }

    // upper jaw / head
    {
        Graphics::ScopedSaveState s2 (g);
        g.addTransform (upperT);

        g.setColour (Colours::white);
        for (float x = 40; x <= 86; x += 9)
        {
            Path t;
            t.addTriangle (x, 44.6f, x + 4.4f, 44.6f, x + 2.2f, 49.4f);
            g.fillPath (t);
        }

        Path upper;
        upper.startNewSubPath (4, 46);
        upper.quadraticTo (3, 27, 21, 23);
        upper.quadraticTo (29, 9, 41, 15);
        upper.quadraticTo (47, 22, 57, 26);
        upper.lineTo (87, 32);
        upper.quadraticTo (99, 33.5f, 98.5f, 40.5f);
        upper.quadraticTo (98, 45.2f, 92, 45.2f);
        upper.lineTo (hx, 45.2f);
        upper.closeSubPath();
        g.setColour (hSkin);
        g.fillPath (upper);

        // back bumps
        g.setColour (hDark);
        for (auto c : { Point<float> (10, 31), Point<float> (16, 27), Point<float> (54, 28), Point<float> (64, 30) })
            g.fillEllipse (c.x - 2.4f, c.y - 1.6f, 4.8f, 3.2f);
        // nostril
        g.fillEllipse (91, 33.2f, 3.6f, 2.4f);
        g.setColour (hLine);
        g.strokePath (upper, PathStrokeType (1.3f));

        // eye
        const float ex = 35.5f, ey = 20.5f, er = 6.6f;
        g.setColour (Colours::white);
        g.fillEllipse (ex - er, ey - er, er * 2, er * 2);
        g.setColour (Colour (0xff15212b));
        g.fillEllipse (ex + 0.6f, ey - 4.2f, 3.2f, 8.4f);
        g.setColour (Colours::white);
        g.fillEllipse (ex + 1.3f, ey - 3.4f, 1.3f, 1.3f);
        if (blink > 0.0f)
        {
            g.setColour (hSkin);
            g.fillRect (ex - er - 0.5f, ey - er - 0.5f, er * 2 + 1, (er * 2 + 1) * jmin (1.0f, blink * 1.4f));
        }
        g.setColour (hLine);
        g.drawEllipse (ex - er, ey - er, er * 2, er * 2, 1.2f);
    }
}

//==============================================================================
void HarryGatorEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (cBgTop, 0, 0, cBgBottom, 0, (float) getHeight(), false));
    g.fillAll();
    g.addTransform (AffineTransform::scale (sc));

    const int pat = proc.curPattern.load();
    const bool run = proc.param ("run") > 0.5f;
    const bool midiMode = proc.param ("mode") > 0.5f;
    const bool invert = proc.param ("invert") > 0.5f;
    const int playStep = proc.displayStep.load();
    auto hov = [this] (Kind k, int idx = -1) { return hover.kind == k && hover.index == idx && active.kind == None; };

    // ---- title + Harry ----
    drawPanel (g, pTitle, {}, {});
    drawHarry (g, harryRect);
    {
        const float tx = harryRect.getRight() + 10;
        g.setFont (uiFont (27.0f, true));
        const float aw = GlyphArrangement::getStringWidth (uiFont (27.0f, true), "Harry");
        g.setColour (cText);
        g.drawText ("Harry", Rectangle<float> ((float) (tx), (float) (pTitle.getY() + 10), (float) (120), (float) (30)), Justification::centredLeft);
        g.setColour (cGreen);
        g.drawText ("Gator", Rectangle<float> ((float) (tx + aw), (float) (pTitle.getY() + 10), (float) (120), (float) (30)), Justification::centredLeft);
        g.setFont (uiFont (11.0f, true));
        g.setColour (cDim);
        g.drawText ("STEP GATE + STUTTER", Rectangle<float> ((float) (tx + 1), (float) (pTitle.getY() + 38), (float) (200), (float) (14)), Justification::centredLeft);

        String st; Colour stc;
        const int state = proc.displayState.load();
        if (nowSeconds() - messageTime < 3.0) { st = message; stc = cGold; }
        else if (state == 3) { st = proc.midiHeld.load() ? "MIDI  OPEN" : "MIDI  WAITING"; stc = proc.midiHeld.load() ? cGreen : cDim; }
        else if (state == 1) { st = "PLAYING"; stc = cBlue; }
        else if (state == 2) { st = "FREE RUN"; stc = cBlue; }
        else                 { st = "STOPPED  PASS-THRU"; stc = cDim; }
        const float pw = GlyphArrangement::getStringWidth (uiFont (10.5f, true), st) + 18.0f;
        drawPill (g, { tx, pTitle.getY() + 56, pw, 17 }, st, stc.withAlpha (0.18f), stc, 10.5f, stc.withAlpha (0.5f));
    }

    // ---- transport ----
    drawPanel (g, pTransport, "TRANSPORT", cBlue);
    {
        const Colour runFill = run ? (hov (BtnRun) ? cBlueHi : cBlue) : (hov (BtnRun) ? cInset2 : cInset);
        drawPill (g, bRun, {}, runFill, {}, 12.0f, run ? Colour() : cEdge);
        g.setColour (run ? cPanel : cBlue);
        g.setFont (uiFont (13.0f, true));
        g.drawText ("RUN", Rectangle<float> ((float) (bRun.getX() + 14), (float) (bRun.getY()), (float) (36), (float) (bRun.getHeight())), Justification::centredLeft);
        Path tri;
        const float ax = bRun.getRight() - 24, ay = bRun.getCentreY();
        tri.addTriangle (ax, ay - 6, ax, ay + 6, ax + 9, ay);
        g.fillPath (tri);
    }
    drawPill (g, bMode, midiMode ? "MIDI" : "STEPS", midiMode ? (hov (BtnMode) ? cGreen.brighter (0.2f) : cGreen) : (hov (BtnMode) ? cInset2 : cInset),
              midiMode ? cPanel : cText, 12.5f, midiMode ? Colour() : cEdge);
    drawPill (g, bInvert, "INVERT", invert ? (hov (BtnInvert) ? cGold.brighter (0.2f) : cGold) : (hov (BtnInvert) ? cInset2 : cInset),
              invert ? cPanel : cDim, 12.5f, invert ? Colour() : cEdge);

    // ---- patterns ----
    drawPanel (g, pPatterns, "PATTERN", cBlue);
    g.setFont (uiFont (10.5f, true));
    g.setColour (cFaint);
    g.drawText ("MIDI C0-G0 = A-H", Rectangle<float> ((float) (pPatterns.getX()), (float) (pPatterns.getY() + 9), (float) (pPatterns.getWidth() - 30), (float) (14)), Justification::centredRight);
    for (int i = 0; i < HarryGatorProcessor::NumPatterns; ++i)
    {
        const auto r = bPat[(size_t) i];
        const bool sel = i == pat;
        const String name = String::charToString ((juce_wchar) ('A' + i));
        g.setColour (sel ? cBlue : (hov (BtnPattern, i) ? cInset2 : cInset));
        g.fillRoundedRectangle (r, 6.0f);
        if (! sel)
        {
            g.setColour (cEdge);
            g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        }
        g.setColour (sel ? cPanel : cText);
        g.setFont (uiFont (14.0f, true));
        g.drawText (name, r.withTrimmedBottom (4), Justification::centred);
        if (proc.patternHasSteps (i))
        {
            g.setColour (sel ? cPanel : cBlue);
            g.fillEllipse (r.getCentreX() - 2, r.getBottom() - 7, 4, 4);
        }
    }

    // ---- steps ----
    const int n = numSteps();
    const int rate = jlimit (0, 7, (int) proc.param ("rate"));
    drawPanel (g, pSteps, "PATTERN " + String::charToString ((juce_wchar) ('A' + pat)) + "    " + String (n) + " STEPS x " + rateNames[rate]
                              + (invert ? "    INVERTED: STEPS MUTE THE AUDIO" : ""), invert ? cGold : cBlue);

    drawPill (g, bGen, "GENERATE", hov (BtnGen) ? cBlueHi : cBlue, cPanel, 11.0f);
    drawPill (g, bLevels, "LEVELS", hov (BtnLevels) ? cInset2 : cInset, cGold, 11.0f, cEdge);
    drawPill (g, bClear, "CLEAR", hov (BtnClear) ? cInset2 : cInset, cRed, 11.0f, cEdge);
    drawPill (g, bUndo, "UNDO", hov (BtnUndo) ? cInset2 : cInset, proc.hasUndo() ? cText : cFaint, 11.0f, cEdge);
    for (auto [k, r, left] : { std::tuple<Kind, Rectangle<float>, bool> { BtnLeft, bLeft, true }, { BtnRight, bRight, false } })
    {
        drawPill (g, r, {}, hov (k) ? cInset2 : cInset, {}, 11.0f, cEdge);
        Path a;
        const float cx = r.getCentreX(), cy = r.getCentreY();
        if (left) a.addTriangle (cx + 3, cy - 4.5f, cx + 3, cy + 4.5f, cx - 4, cy);
        else      a.addTriangle (cx - 3, cy - 4.5f, cx - 3, cy + 4.5f, cx + 4, cy);
        g.setColour (cText);
        g.fillPath (a);
    }
    drawPill (g, bFlip, "FLIP", hov (BtnFlip) ? cInset2 : cInset, cText, 11.0f, cEdge);
    drawPill (g, bCopy, "COPY", hov (BtnCopy) ? cInset2 : cInset, cText, 11.0f, cEdge);
    drawPill (g, bPaste, "PASTE", hov (BtnPaste) ? cInset2 : cInset, proc.hasClipboard() ? cText : cFaint, 11.0f, cEdge);

    const double stl = HarryGatorProcessor::stepBeatsFor (rate);
    for (int i = 0; i < n; ++i)
    {
        const auto r = stepRect (i);
        const int cls = proc.stepClass (i);
        const bool isOn = proc.stepOn[(size_t) pat][(size_t) i].load() != 0;
        const int lvl = proc.stepLvl[(size_t) pat][(size_t) i].load();
        const int rep = proc.stepRep[(size_t) pat][(size_t) i].load();
        const bool playing = i == playStep;
        const float corner = jmin (5.0f, r.getWidth() * 0.3f);
        const Colour on = rep > 1 ? cGold : (invert ? cRed : cBlue);

        if (isOn)
        {
            g.setColour (on.withAlpha (0.18f));
            g.fillRoundedRectangle (r, corner);
            const float fh = std::max (3.0f, lvl / 127.0f * sbh);
            g.setColour (playing ? on.brighter (0.45f) : on);
            g.fillRoundedRectangle (r.withTop (r.getBottom() - fh), std::min (corner, fh / 2));
            if (rep > 1 && r.getWidth() > 8)
            {
                // slice marks: how the step gets chopped
                g.setColour (cPanel.withAlpha (0.7f));
                for (int k = 1; k < rep; ++k)
                    g.fillRect (r.getX() + r.getWidth() * k / rep - 0.5f, r.getBottom() - fh, 1.0f, fh);
            }
        }
        else
        {
            g.setColour (cls == 0 ? cStepBeat : cStepOff);
            g.fillRoundedRectangle (r, corner);
        }

        const bool hovered = (hover.kind == StepBar && hover.index == i && stepMode != 3) || (stepMode == 2 && dragStep == i);
        if (hovered)
        {
            if (isOn)
            {
                if (r.getWidth() > 16)
                {
                    g.setColour (cText);
                    g.setFont (uiFont (10.5f, true));
                    g.drawText (String (roundToInt (lvl / 127.0f * 100.0f)), r.withHeight (14).translated (0, 3), Justification::centred);
                }
                g.setColour (Colours::white.withAlpha (0.25f));
                g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
            }
            else
            {
                g.setColour (cInset2);
                g.fillRoundedRectangle (r.reduced (2.0f), corner);
            }
        }
        if (playing)
        {
            g.setColour (cText);
            g.fillRoundedRectangle (r.getX(), sy - 6, r.getWidth(), 3.0f, 1.0f);
        }
        if (cls == 0)
        {
            g.setColour (cDim);
            g.setFont (uiFont (10.5f, true));
            g.drawText (String ((int) std::floor (i * stl + 0.001) + 1), Rectangle<float> ((float) (r.getX() - 6), (float) (numY), (float) (r.getWidth() + 12), (float) (12)), Justification::centred);
        }

        const auto rr = repRect (i);
        if (rep > 1)
        {
            g.setColour (isOn ? cGold : cGoldDk);
            g.fillRoundedRectangle (rr, 4.0f);
            g.setColour (cPanel);
            g.setFont (uiFont (r.getWidth() > 14 ? 10.5f : 8.5f, true));
            g.drawText ((r.getWidth() > 14 ? "x" : "") + String (rep), rr, Justification::centred);
        }
        else
        {
            g.setColour (hover.kind == StepRep && hover.index == i ? cInset2 : cInset);
            g.fillRoundedRectangle (rr, 4.0f);
        }
    }

    g.setFont (uiFont (10.5f, true));
    g.setColour (cFaint);
    g.drawText ("CLICK = ON/OFF     DRAG UP/DOWN = LEVEL     RIGHT-CLICK OR BOTTOM ROW = REPEAT (STUTTER)     SHIFT = FINE     DOUBLE-CLICK SLIDER = RESET", Rectangle<float> ((float) (pSteps.getX() + 12), (float) (pSteps.getBottom() - 20), (float) (pSteps.getWidth() - 24), (float) (14)), Justification::centredLeft);

    if (midiMode)
    {
        const auto area = Rectangle<float> (sx - 4, sy - 8, sw + 8, repY + repH - sy + 12);
        g.setColour (cPanel.withAlpha (0.82f));
        g.fillRoundedRectangle (area, 6.0f);
        g.setColour (proc.midiHeld.load() ? cGreen : cText);
        g.setFont (uiFont (16.0f, true));
        g.drawText ("MIDI MODE: HELD NOTES OPEN THE GATE", area.withTrimmedBottom (area.getHeight() / 2 - 4), Justification::centredBottom);
        g.setColour (cDim);
        g.setFont (uiFont (11.5f, true));
        g.drawText (invert ? "INVERT IS ON: HELD NOTES MUTE THE AUDIO   |   VELOCITY = DEPTH"
                           : "VELOCITY = LEVEL   |   NOTES C0-G0 SWITCH PATTERNS   |   CLICK STEPS TO GO BACK TO THE GRID", area.withTrimmedTop (area.getHeight() / 2 + 6), Justification::centredTop);
    }

    // ---- bottom panels ----
    drawPanel (g, pTiming, "TIMING", cBlue);
    drawPanel (g, pGate, "GATE SHAPE", cGreen);
    drawPanel (g, pGen, "GENERATOR", cGold);
    drawPanel (g, pOut, "OUTPUT", cBlue);
    for (int i = 0; i < (int) sliders.size(); ++i) drawSlider (g, i);
    drawPill (g, bSave, "SAVE PRESET", hov (BtnSave) ? cInset2 : cInset, cText, 11.0f, cEdge);
    drawPill (g, bLoad, "LOAD PRESET", hov (BtnLoad) ? cInset2 : cInset, cText, 11.0f, cEdge);
}

//==============================================================================
void HarryGatorEditor::mouseMove (const MouseEvent& e)
{
    hover = findTarget (toDesign (e.position));
}

void HarryGatorEditor::mouseExit (const MouseEvent&)
{
    hover = {};
}

void HarryGatorEditor::mouseDown (const MouseEvent& e)
{
    const auto pos = toDesign (e.position);
    const auto t = findTarget (pos);
    active = t;
    const bool right = e.mods.isPopupMenu();
    const int pat = proc.curPattern.load();

    auto toggle = [this] (const char* id) { proc.setParam (id, proc.param (id) > 0.5f ? 0.0f : 1.0f); };

    // in MIDI mode, clicking the grid area brings the step grid back
    if (proc.param ("mode") > 0.5f && (t.kind == StepBar || t.kind == StepRep))
    {
        proc.setParam ("mode", 0.0f);
        active = {};
        return;
    }

    switch (t.kind)
    {
        case BtnRun:     toggle ("run"); break;
        case BtnMode:    toggle ("mode"); break;
        case BtnInvert:  toggle ("invert"); break;
        case BtnPattern: proc.selectPattern (t.index); break;
        case BtnGen:     proc.generate(); break;
        case BtnLevels:  proc.randomizeLevels(); break;
        case BtnClear:   proc.clearPattern(); break;
        case BtnUndo:    proc.undo(); break;
        case BtnLeft:    proc.shiftPattern (-1); break;
        case BtnRight:   proc.shiftPattern (1); break;
        case BtnFlip:    proc.flipPattern(); break;
        case BtnCopy:    proc.copyPattern(); flash ("COPIED " + String::charToString ((juce_wchar) ('A' + pat))); break;
        case BtnPaste:   if (proc.hasClipboard()) { proc.pastePattern(); flash ("PASTED"); } break;
        case BtnSave:    savePreset(); break;
        case BtnLoad:    loadPreset(); break;
        case Harry:      jaw = 0.0f; break;   // poke Harry: he snaps
        case Slider:
            dragStartX = pos.x;
            dragStartVal = proc.param (sliders[(size_t) t.index].id);
            break;
        case StepBar:
        {
            const int s = t.index;
            const bool isOn = proc.stepOn[(size_t) pat][(size_t) s].load() != 0;
            const int lvl = proc.stepLvl[(size_t) pat][(size_t) s].load();
            const int rep = proc.stepRep[(size_t) pat][(size_t) s].load();
            if (right)
            {
                cycleRepeat (s, 1);
                stepMode = 0;
            }
            else if (! isOn)
            {
                proc.setStep (pat, s, true, lvl, rep);
                stepMode = 1;
            }
            else
            {
                stepMode = 2;
                dragStep = s;
                dragStartY = pos.y;
                dragStartLvl = lvl;
                stepMoved = false;
            }
            break;
        }
        case StepRep:    cycleRepeat (t.index, right ? -1 : 1); break;
        case None: default: break;
    }
}

void HarryGatorEditor::mouseDrag (const MouseEvent& e)
{
    const auto pos = toDesign (e.position);
    const int pat = proc.curPattern.load();
    if (active.kind == Slider)
    {
        const auto& d = sliders[(size_t) active.index];
        const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;
        setSliderValue (active.index, dragStartVal + (pos.x - dragStartX) / d.rect.getWidth() * (d.hi - d.lo) * fine);
    }
    else if (active.kind == StepBar)
    {
        auto lvlOf = [&] (int k) { return proc.stepLvl[(size_t) pat][(size_t) k].load(); };
        auto repOf = [&] (int k) { return proc.stepRep[(size_t) pat][(size_t) k].load(); };
        const int s = stepAtX (pos.x);
        if (stepMode == 1 && s >= 0 && ! proc.stepOn[(size_t) pat][(size_t) s].load())
            proc.setStep (pat, s, true, lvlOf (s), repOf (s));
        else if (stepMode == 3 && s >= 0 && proc.stepOn[(size_t) pat][(size_t) s].load())
            proc.setStep (pat, s, false, lvlOf (s), repOf (s));
        else if (stepMode == 2)
        {
            if (! stepMoved)
            {
                if (std::abs (pos.y - dragStartY) > 3) stepMoved = true;
                else if (s >= 0 && s != dragStep)
                {
                    stepMode = 3;
                    for (int k : { dragStep, s })
                        proc.setStep (pat, k, false, lvlOf (k), repOf (k));
                }
            }
            if (stepMode == 2 && stepMoved)
            {
                const float fine = e.mods.isShiftDown() ? 0.25f : 1.0f;
                const int v = jlimit (1, 127, (int) std::floor (dragStartLvl + (dragStartY - pos.y) * 127.0f / sbh * fine + 0.5f));
                proc.setStep (pat, dragStep, true, v, repOf (dragStep));
            }
        }
    }
}

void HarryGatorEditor::mouseUp (const MouseEvent& e)
{
    const int pat = proc.curPattern.load();
    if (active.kind == StepBar && stepMode == 2 && ! stepMoved)
        proc.setStep (pat, dragStep, false, proc.stepLvl[(size_t) pat][(size_t) dragStep].load(),
                      proc.stepRep[(size_t) pat][(size_t) dragStep].load());
    stepMode = 0;
    dragStep = -1;
    active = {};
    hover = findTarget (toDesign (e.position));
}

void HarryGatorEditor::mouseDoubleClick (const MouseEvent& e)
{
    const auto t = findTarget (toDesign (e.position));
    if (t.kind == Slider)
    {
        const auto& d = sliders[(size_t) t.index];
        proc.setParam (d.id, d.def);
        active = {};
    }
}

void HarryGatorEditor::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (std::abs (w.deltaY) < 1.0e-4f) return;
    const float dir = w.deltaY > 0 ? 1.0f : -1.0f;
    const auto t = findTarget (toDesign (e.position));
    const int pat = proc.curPattern.load();
    if (t.kind == Slider)
    {
        const auto& d = sliders[(size_t) t.index];
        const float stepAmt = d.wheel * (e.mods.isShiftDown() ? 0.25f : 1.0f);
        setSliderValue (t.index, proc.param (d.id) + dir * std::max (stepAmt, d.step));
    }
    else if (t.kind == StepBar && proc.stepOn[(size_t) pat][(size_t) t.index].load())
    {
        const int s = t.index;
        proc.setStep (pat, s, true, proc.stepLvl[(size_t) pat][(size_t) s].load() + (int) dir * (e.mods.isShiftDown() ? 1 : 5),
                      proc.stepRep[(size_t) pat][(size_t) s].load());
    }
    else if (t.kind == StepRep)
    {
        cycleRepeat (t.index, dir > 0 ? 1 : -1);
    }
}

//==============================================================================
// Presets: plain Save As / Open windows, no fixed preset folder
void HarryGatorEditor::savePreset()
{
    chooser = std::make_unique<FileChooser> ("Save HarryGator preset", File(), "*.harrygator");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
        [safe = Component::SafePointer<HarryGatorEditor> (this)] (const FileChooser& fc)
        {
            if (safe == nullptr) return;
            auto f = fc.getResult();
            if (f == File()) return;
            if (! f.hasFileExtension ("harrygator")) f = f.withFileExtension ("harrygator");
            safe->flash (safe->proc.savePreset (f) ? "PRESET SAVED" : "SAVE FAILED");
        });
}

void HarryGatorEditor::loadPreset()
{
    chooser = std::make_unique<FileChooser> ("Load HarryGator preset", File(), "*.harrygator");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
        [safe = Component::SafePointer<HarryGatorEditor> (this)] (const FileChooser& fc)
        {
            if (safe == nullptr) return;
            const auto f = fc.getResult();
            if (f == File()) return;
            safe->flash (safe->proc.loadPreset (f) ? "PRESET LOADED" : "NOT A PRESET");
        });
}
