#include "PluginEditor.h"

namespace
{
    const juce::Colour kLcdBg (0xffa9bd6a), kLcdFg (0xff1d2410), kOrange (0xfff08a24),
                       kText (0xffe9e6dc), kLed (0xffff4a2a), kCream (0xfff1eee2),
                       kTick (0xff9a968a), kModule (0xff101013), kModuleEdge (0xff2c2c32);

    const juce::Colour kGreenBtn (0xff1f8a72), kGreenText (0xff04130f), kGreenLed (0xffe6ffb0);
    const juce::Colour kRedBtn (0xffa23b31), kEditBtn (0xff256843), kMixBtn (0xff24736e), kLoadBtn (0xff38609d),
                       kSaveBtn (0xffa76028), kOpBtn (0xff2e5575), kBigBtn (0xff1d7361);

    // left edge of operator module i in the top section (6 modules, 243 px wide, ~253 px pitch)
    int opX (int i) { return 409 + juce::roundToInt ((float) i * 253.4f); }

    juce::Font mono (float h, bool bold = true)
    { return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain)); }
    juce::Font sans (float h, bool bold = false)
    { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

    juce::String noteName (int semis)   // 0 = C
    {
        static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (n[semis % 12]);
    }

    // wooden side cheek / rail with a bit of grain
    void drawWood (juce::Graphics& g, juce::Rectangle<int> r, bool verticalGrain)
    {
        juce::ColourGradient wg (juce::Colour (0xff1c1c1f), (float) r.getX(), (float) r.getY(),
                                 juce::Colour (0xff09090a), (float) (verticalGrain ? r.getRight() : r.getX()),
                                 (float) (verticalGrain ? r.getY() : r.getBottom()), false);
        g.setGradientFill (wg);
        g.fillRect (r);
        g.setColour (juce::Colour (0x12ffffff));
        if (verticalGrain)
            for (int xx = r.getX() + 3; xx < r.getRight(); xx += 5)
                g.drawVerticalLine (xx, (float) r.getY(), (float) r.getBottom());
        else
            for (int yy = r.getY() + 3; yy < r.getBottom(); yy += 5)
                g.drawHorizontalLine (yy, (float) r.getX(), (float) r.getRight());
    }
}

// Edit-mode parameter buttons (1..32). action: 0 = edit parameter, 1 = init voice, 2 = store, 3 = rename
const Fm6Editor::Slot Fm6Editor::slots[32] = {
    { "ALGORITHM",  "ALGORITHM SELECT", "algorithm", false, 1, 0 }, { "FEEDBACK", "FEEDBACK", "feedback", false, 1, 0 },
    { "OSC SYNC",   "OSC KEY SYNC",     "oks",       false, 1, 0 }, { "LFO SPEED", "LFO SPEED", "lfo_speed", false, 1, 0 },
    { "LFO DELAY",  "LFO DELAY",        "lfo_delay", false, 1, 0 }, { "LFO PMD", "LFO PITCH MOD DEPTH", "lfo_pmd", false, 1, 0 },
    { "LFO AMD",    "LFO AMP MOD DEPTH","lfo_amd",   false, 1, 0 }, { "LFO SYNC", "LFO KEY SYNC", "lfo_sync", false, 1, 0 },
    { "LFO WAVE",   "LFO WAVEFORM",     "lfo_wave",  false, 1, 0 }, { "PITCH MOD", "PITCH MOD SENS", "pms", false, 1, 0 },
    { "EG RATE",    "EG RATE",          "r",         true,  4, 0 }, { "EG LEVEL", "EG LEVEL", "l", true, 4, 0 },
    { "BRK POINT",  "KBD LEV SCL BRK PT","bp",       true,  1, 0 }, { "L DEPTH", "KBD LEV SCL LFT DEPTH", "ld", true, 1, 0 },
    { "R DEPTH",    "KBD LEV SCL RGT DEPTH","rd",    true,  1, 0 }, { "L CURVE", "KBD LEV SCL LFT CURVE", "lc", true, 1, 0 },
    { "R CURVE",    "KBD LEV SCL RGT CURVE","rc",    true,  1, 0 }, { "RATE SCALE", "KBD RATE SCALING", "rs", true, 1, 0 },
    { "AMP MOD",    "AMP MOD SENS",     "ams",       true,  1, 0 }, { "VEL SENS", "KEY VELOCITY SENS", "vs", true, 1, 0 },
    { "OUT LEVEL",  "OPERATOR OUTPUT LVL","ol",      true,  1, 0 }, { "OSC MODE", "OSC MODE", "mode", true, 1, 0 },
    { "COARSE",     "FREQ COARSE",      "coarse",    true,  1, 0 }, { "FINE", "FREQ FINE", "fine", true, 1, 0 },
    { "DETUNE",     "OSC DETUNE",       "det",       true,  1, 0 }, { "OP ON/OFF", "OPERATOR ON/OFF", "on", true, 1, 0 },
    { "PEG RATE",   "PITCH EG RATE",    "peg_r",     false, 4, 0 }, { "PEG LEVEL", "PITCH EG LEVEL", "peg_l", false, 4, 0 },
    { "TRANSPOSE",  "TRANSPOSE",        "transpose", false, 1, 0 }, { "INIT VOICE", "INIT VOICE", "", false, 1, 1 },
    { "STORE",      "STORE TO VOICE",   "",          false, 1, 2 }, { "NAME", "VOICE NAME", "", false, 1, 3 } };

// ---------------------------------------------------------------- Look and feel
int Fm6LookAndFeel::getSliderThumbRadius (juce::Slider& s)
{
    if ((bool) s.getProperties() [juce::Identifier ("wheel")]) return 21;
    return s.getWidth() < 26 ? 5 : 9;
}

void Fm6LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float a0, float a1, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (1.f);
    const float radius = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = a0 + pos * (a1 - a0);

    // dotted scale ring
    g.setColour (kTick.withAlpha (0.75f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = a0 + (float) i / 10.f * (a1 - a0);
        g.drawLine (juce::Line<float> (c.getPointOnCircumference (radius, a),
                                       c.getPointOnCircumference (radius - 2.f, a)), i % 5 == 0 ? 1.5f : 1.f);
    }

    // knob body
    const float kr = radius * 0.8f;
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (c.x - kr, c.y - kr + 1.5f, kr * 2.f, kr * 2.f);
    juce::ColourGradient grad (juce::Colour (0xff505157), c.x - kr * 0.5f, c.y - kr * 0.7f,
                               juce::Colour (0xff141416), c.x + kr * 0.6f, c.y + kr, true);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.f, kr * 2.f);
    g.setColour (juce::Colour (0xff060607));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2.f, kr * 2.f, 1.2f);

    // pointer line
    g.setColour (kCream);
    g.drawLine (juce::Line<float> (c.getPointOnCircumference (kr * 0.3f, angle),
                                   c.getPointOnCircumference (kr * 0.92f, angle)), 1.8f);
}

void Fm6LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const float cx = (float) x + (float) w * 0.5f;

    if ((bool) s.getProperties() [juce::Identifier ("wheel")])
    {
        // pitch / mod wheel: ribbed wheel moving in a dark slot
        const float slotW = (float) w - 6.f;
        auto slot = juce::Rectangle<float> (cx - slotW * 0.5f, (float) y, slotW, (float) h);
        g.setColour (juce::Colour (0xff050506));
        g.fillRoundedRectangle (slot, 5.f);
        g.setColour (kModuleEdge);
        g.drawRoundedRectangle (slot, 5.f, 1.f);

        auto cap = juce::Rectangle<float> (slot.getX() + 2.f, pos - 21.f, slot.getWidth() - 4.f, 42.f);
        juce::ColourGradient wg (juce::Colour (0xff26262a), cap.getX(), 0.f, juce::Colour (0xff26262a), cap.getRight(), 0.f, false);
        wg.addColour (0.5, juce::Colour (0xff5a5a62));
        g.setGradientFill (wg);
        g.fillRoundedRectangle (cap, 4.f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        for (float ly = cap.getY() + 4.f; ly < cap.getBottom() - 2.f; ly += 4.f)
            g.drawHorizontalLine ((int) ly, cap.getX() + 2.f, cap.getRight() - 2.f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (cap, 4.f, 1.f);
        return;
    }

    if (! s.isEnabled()) g.beginTransparencyLayer (0.4f);

    const bool narrow = w < 26;
    const float slotW = narrow ? 4.f : 7.f;
    const float inset = narrow ? 5.f : 9.f;
    auto slot = juce::Rectangle<float> (cx - slotW * 0.5f, (float) y + inset, slotW, (float) h - inset * 2.f);
    g.setColour (juce::Colour (0xff050506));
    g.fillRoundedRectangle (slot, slotW * 0.5f);
    g.setColour (juce::Colour (0xff3c3c42));
    g.drawRoundedRectangle (slot, slotW * 0.5f, 0.8f);

    // fader cap
    const float cw = narrow ? 14.f : 34.f, ch = narrow ? 9.f : 17.f;
    auto cap = juce::Rectangle<float> (cx - cw * 0.5f, pos - ch * 0.5f, cw, ch);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (cap.translated (0.f, 1.5f), 2.f);
    juce::ColourGradient cg (juce::Colour (0xff6a6b72), 0.f, cap.getY(), juce::Colour (0xff2f3034), 0.f, cap.getBottom(), false);
    g.setGradientFill (cg);
    g.fillRoundedRectangle (cap, 2.f);
    g.setColour (kCream.withAlpha (0.7f));
    g.drawHorizontalLine ((int) pos, cap.getX() + 2.f, cap.getRight() - 2.f);
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (cap, 2.f, 0.8f);

    if (! s.isEnabled()) g.endTransparencyLayer();
}

void Fm6LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const bool big = (bool) b.getProperties() [juce::Identifier ("big")];
    const float cr = big ? 4.f : 3.f;
    auto base = b.findColour (juce::TextButton::buttonColourId);
    if (down) base = base.darker (0.25f);
    else if (highlighted) base = base.brighter (0.1f);
    if (down) r = r.translated (0.f, 1.f);

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (r.translated (0.f, 1.2f), cr);
    juce::ColourGradient gr (base.brighter (0.12f), 0.f, r.getY(), base.darker (0.18f), 0.f, r.getBottom(), false);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (r, cr);
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.drawRoundedRectangle (r, cr, 1.f);

    if (b.getToggleState() && ! big)   // LED bar on the top edge
    {
        auto led = b.findColour (juce::TextButton::buttonOnColourId);
        const float bw = r.getHeight() < 20.f ? r.getWidth() * 0.42f : juce::jmax (4.f, r.getWidth() - 14.f);
        auto bar = juce::Rectangle<float> (r.getCentreX() - bw * 0.5f, r.getY() + 2.5f, bw, 2.f);
        g.setColour (led.withAlpha (0.3f));
        g.fillRoundedRectangle (bar.expanded (1.5f), 2.f);
        g.setColour (led);
        g.fillRoundedRectangle (bar, 1.f);
    }
}

juce::Font Fm6LookAndFeel::getTextButtonFont (juce::TextButton& b, int buttonHeight)
{
    if ((bool) b.getProperties() [juce::Identifier ("big")])
        return juce::Font (juce::FontOptions (19.f, juce::Font::plain));
    return juce::Font (juce::FontOptions (juce::jlimit (9.f, 13.f, (float) buttonHeight * 0.42f), juce::Font::bold));
}

void Fm6LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto area = b.getLocalBounds().toFloat();
    const float sz = juce::jmin (area.getHeight() - 6.f, 14.f);
    auto box = juce::Rectangle<float> (area.getX() + 2.f, area.getCentreY() - sz * 0.5f, sz, sz);
    g.setColour (juce::Colour (0xff050506));
    g.fillRoundedRectangle (box, 2.f);
    g.setColour (highlighted ? kTick : kModuleEdge);
    g.drawRoundedRectangle (box, 2.f, 1.f);
    if (b.getToggleState())
    {
        g.setColour (kLed.withAlpha (0.35f));
        g.fillRoundedRectangle (box.reduced (1.f), 2.f);
        g.setColour (kLed);
        g.fillRoundedRectangle (box.reduced (3.f), 1.5f);
    }
    g.setColour (b.findColour (juce::ToggleButton::textColourId));
    g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
    g.drawText (b.getButtonText(), area.withTrimmedLeft (sz + 8.f).toNearestInt(), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- Knob
Fm6Editor::Knob::Knob (juce::RangedAudioParameter& p, const juce::String& text, juce::Slider::SliderStyle style)
{
    s.setSliderStyle (style);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setPopupDisplayEnabled (true, true, nullptr);
    bind (p);
    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (sans (9.5f));
    l.setBorderSize ({ 0, 0, 0, 0 });
    l.setMinimumHorizontalScale (0.6f);
    l.setColour (juce::Label::textColourId, kText);
    addAndMakeVisible (s); addAndMakeVisible (l);
}
void Fm6Editor::Knob::bind (juce::RangedAudioParameter& p)
{
    att.reset();
    s.setDoubleClickReturnValue (true, p.convertFrom0to1 (p.getDefaultValue()));
    att = std::make_unique<juce::SliderParameterAttachment> (p, s);
}
void Fm6Editor::Knob::resized()
{
    auto r = getLocalBounds();
    l.setBounds (r.removeFromBottom (14));
    s.setBounds (r);
}

std::unique_ptr<Fm6Editor::Knob> Fm6Editor::makeKnob (const juce::String& id, const juce::String& text, juce::Slider::SliderStyle st, bool layered)
{
    auto k = std::make_unique<Knob> (*proc.apvts.getParameter ((layered ? pfx() : juce::String()) + id), text, st);
    k->baseId = id;
    k->layered = layered;
    content.addAndMakeVisible (*k);
    return k;
}

// ---------------------------------------------------------------- Editor
Fm6Editor::Fm6Editor (Fm6Processor& p)
    : AudioProcessorEditor (&p), proc (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    auto styleBtn = [] (juce::TextButton& b, juce::Colour c)
    {
        b.setColour (juce::TextButton::buttonColourId, c);
        b.setColour (juce::TextButton::buttonOnColourId, kGreenLed);
        b.setColour (juce::TextButton::textColourOffId, kCream);
        b.setColour (juce::TextButton::textColourOnId, kCream);
    };
    styleBtn (btnVoice, kRedBtn);  styleBtn (btnEdit, kEditBtn);  styleBtn (btnMixer, kMixBtn);
    styleBtn (btnLoad, kLoadBtn);  styleBtn (btnSave, kSaveBtn);
    styleBtn (btnMinus, kBigBtn);  styleBtn (btnPlus, kBigBtn);
    for (auto* b : { &btnMinus, &btnPlus }) b->getProperties().set (juce::Identifier ("big"), true);
    for (auto* b : { &btnVoice, &btnEdit, &btnLoad, &btnSave, &btnMinus, &btnPlus, &btnMixer }) content.addAndMakeVisible (*b);
    btnMixer.onClick = [this] { setMixerVisible (! showMixer); };
    for (int i = 0; i < 6; ++i)
    {
        opBtn[i].setButtonText ("OP " + juce::String (i + 1)); styleBtn (opBtn[i], kOpBtn); content.addAndMakeVisible (opBtn[i]);
        opBtn[i].onClick = [this, i] { selOp = i + 1; configureDataSlider(); };
    }
    for (int i = 0; i < 32; ++i)
    {
        numBtn[i].setButtonText (juce::String (i + 1)); styleBtn (numBtn[i], kGreenBtn); content.addAndMakeVisible (numBtn[i]);
        numBtn[i].setColour (juce::TextButton::textColourOffId, kGreenText);
        numBtn[i].setColour (juce::TextButton::textColourOnId, kGreenText);
        numBtn[i].onClick = [this, i] { onNumber (i); };
    }
    btnVoice.onClick = [this] { editMode = false; configureDataSlider(); };
    btnEdit.onClick  = [this] { editMode = true;  configureDataSlider(); };
    btnLoad.onClick  = [this] { chooseFile (false); };
    btnSave.onClick  = [this] { chooseFile (true); };
    btnMinus.onClick = [this] { dataSlider.setValue (dataSlider.getValue() - 1); };
    btnPlus.onClick  = [this] { dataSlider.setValue (dataSlider.getValue() + 1); };

    auto vslider = [this] (juce::Slider& s, double mn, double mx, double def)
    {
        s.setSliderStyle (juce::Slider::LinearVertical);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRange (mn, mx, 1.0); s.setValue (def, juce::dontSendNotification);
        content.addAndMakeVisible (s);
    };
    vslider (dataSlider, 0, 99, 0);
    dataSlider.onValueChange = [this]
    {
        if (selParam == nullptr) return;
        const float v = (float) dataSlider.getValue();
        if (std::abs (selParam->convertFrom0to1 (selParam->getValue()) - v) > 0.01f)
        {
            selParam->beginChangeGesture();
            selParam->setValueNotifyingHost (selParam->convertTo0to1 (v));
            selParam->endChangeGesture();
        }
    };

    masterSlider.setSliderStyle (juce::Slider::LinearVertical);
    masterSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    masterSlider.setPopupDisplayEnabled (true, true, nullptr);
    content.addAndMakeVisible (masterSlider);
    masterAtt = std::make_unique<juce::SliderParameterAttachment> (*proc.apvts.getParameter ("master"), masterSlider);

    vslider (bendWheel, 0, 16383, 8192);
    bendWheel.getProperties().set (juce::Identifier ("wheel"), true);
    bendWheel.onValueChange = [this] { proc.pitchBend = (int) bendWheel.getValue(); };
    bendWheel.onDragEnd = [this] { bendWheel.setValue (8192, juce::sendNotificationSync); };   // spring back
    vslider (modWheel, 0, 127, 0);
    modWheel.getProperties().set (juce::Identifier ("wheel"), true);
    modWheel.onValueChange = [this] { proc.modWheel = (int) modWheel.getValue(); };

    for (auto* l : { &dataLabel, &masterLabel, &bendLabel, &modLabel })
    {
        l->setJustificationType (juce::Justification::centred); l->setFont (sans (10.5f, true));
        l->setColour (juce::Label::textColourId, kText); content.addAndMakeVisible (*l);
    }
    dataLabel.setText ("DATA ENTRY", juce::dontSendNotification);
    masterLabel.setText ("VOLUME", juce::dontSendNotification);
    bendLabel.setText ("PITCH", juce::dontSendNotification);
    modLabel.setText ("MOD", juce::dontSendNotification);

    // ---- operator mixer
    for (int op = 1; op <= 6; ++op)
    {
        auto& c = cols[op - 1];
        c.title.setText ("OPERATOR " + juce::String (op), juce::dontSendNotification);
        c.title.setFont (sans (11.5f)); c.title.setColour (juce::Label::textColourId, kOrange);
        content.addAndMakeVisible (c.title); content.addAndMakeVisible (c.on);
        c.on.setColour (juce::ToggleButton::textColourId, kText);
        c.onAtt = std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter (pfx() + Fm6::opId (op, "on")), c.on);
        for (int i = 1; i <= 4; ++i) c.egs.push_back (makeKnob (Fm6::opId (op, "r" + juce::String (i)), "R" + juce::String (i), juce::Slider::LinearVertical));
        for (int i = 1; i <= 4; ++i) c.egs.push_back (makeKnob (Fm6::opId (op, "l" + juce::String (i)), "L" + juce::String (i), juce::Slider::LinearVertical));
        const std::pair<const char*, const char*> ks[] = { { "ol", "Level" }, { "coarse", "Coarse" }, { "fine", "Fine" },
                                                            { "det", "Detune" }, { "vs", "Vel" }, { "rs", "RateSc" } };
        for (auto& k : ks) c.knobs.push_back (makeKnob (Fm6::opId (op, k.first), k.second));
    }
    // ---- global knobs
    const std::pair<const char*, const char*> gs[] = { { "algorithm", "Algorithm" }, { "feedback", "Feedback" }, { "lfo_speed", "LFO Speed" },
        { "lfo_delay", "LFO Delay" }, { "lfo_pmd", "LFO PMD" }, { "lfo_amd", "LFO AMD" }, { "lfo_wave", "LFO Wave" },
        { "pms", "Pitch Mod" } };
    for (auto& g : gs) globalKnobs.push_back (makeKnob (g.first, g.second));
    // global transpose (all layers, in semitones); the voice's own transpose stays on the TRANSPOSE parameter button
    globalKnobs.push_back (makeKnob ("master_transpose", "Transpose", juce::Slider::RotaryHorizontalVerticalDrag, false));
    const std::pair<const char*, const char*> es[] = { { "cutoff", "Cutoff" }, { "reso", "Resonance" }, { "chorus", "Chorus" },
        { "reverb", "Reverb" }, { "bend", "Bend Range" } };
    for (auto& e : es) extraKnobs.push_back (makeKnob (e.first, e.second, juce::Slider::RotaryHorizontalVerticalDrag, false));

    for (auto* b : { &oksBtn, &lfoSyncBtn }) { b->setColour (juce::ToggleButton::textColourId, kText); content.addAndMakeVisible (*b); }
    oksAtt = std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter (pfx() + "oks"), oksBtn);
    lfoSyncAtt = std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter (pfx() + "lfo_sync"), lfoSyncBtn);

    // ---- layers: LAYER 1/2/3 select what the panel edits; ON switches a layer in or out; LEVEL sets its volume
    for (int i = 0; i < 3; ++i)
    {
        layerBtn[i].setButtonText ("LAYER " + juce::String (i + 1));
        styleBtn (layerBtn[i], kEditBtn);
        layerBtn[i].onClick = [this, i] { proc.setEditLayer (i); rebindLayer(); };
        content.addAndMakeVisible (layerBtn[i]);

        layerOn[i].setButtonText ("ON");
        layerOn[i].setColour (juce::ToggleButton::textColourId, kText);
        layerOnAtt[i] = std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter (Fm6::layerOnId (i)), layerOn[i]);
        content.addAndMakeVisible (layerOn[i]);

        layerVol[i].setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        layerVol[i].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        layerVol[i].setPopupDisplayEnabled (true, true, nullptr);
        layerVolAtt[i] = std::make_unique<juce::SliderParameterAttachment> (*proc.apvts.getParameter (Fm6::layerVolId (i)), layerVol[i]);
        layerVol[i].setDoubleClickReturnValue (true, 0.0);
        content.addAndMakeVisible (layerVol[i]);

        for (auto* s : { &layerPan[i], &layerTrans[i] })
        {
            s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s->setPopupDisplayEnabled (true, true, nullptr);
            content.addAndMakeVisible (*s);
        }
        layerPanAtt[i]   = std::make_unique<juce::SliderParameterAttachment> (*proc.apvts.getParameter (Fm6::layerPanId (i)), layerPan[i]);
        layerTransAtt[i] = std::make_unique<juce::SliderParameterAttachment> (*proc.apvts.getParameter (Fm6::layerTransId (i)), layerTrans[i]);
        layerPan[i].setDoubleClickReturnValue (true, 0.0);
        layerTrans[i].setDoubleClickReturnValue (true, 0.0);
    }
    updateLayerButtons();

    keyboard.setAvailableRange (36, 96);      // 61 keys, C1-C6 like the DX7
    keyboard.setLowestVisibleKey (36);
    keyboard.setOctaveForMiddleC (3);         // Yamaha naming: middle C = C3
    keyboard.setScrollButtonsVisible (false);
    keyboard.setKeyWidth (32.f);
    keyboard.setBlackNoteLengthProportion (0.62f);
    keyboard.setBlackNoteWidthProportion (0.6f);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xfff1eee2));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff222225));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff8a8678));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, kOrange.withAlpha (0.55f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, juce::Colours::white.withAlpha (0.12f));
    keyboard.setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0xff3a3a40));
    content.addAndMakeVisible (keyboard);

    configureDataSlider();
    addAndMakeVisible (content);
    setResizable (true, true);   // drag the bottom-right corner; aspect ratio is kept
    setMixerVisible (true);
    startTimerHz (20);
}

void Fm6Editor::updateLayerButtons()
{
    for (int i = 0; i < 3; ++i)
        layerBtn[i].setToggleState (i == proc.getEditLayer(), juce::dontSendNotification);
}

void Fm6Editor::rebindLayer()
{
    const auto p = pfx();
    auto param = [this] (const juce::String& id) -> juce::RangedAudioParameter& { return *proc.apvts.getParameter (id); };
    for (int op = 1; op <= 6; ++op)
    {
        auto& col = cols[op - 1];
        col.onAtt.reset();
        col.onAtt = std::make_unique<juce::ButtonParameterAttachment> (param (p + Fm6::opId (op, "on")), col.on);
        for (auto& k : col.egs)   k->bind (param (p + k->baseId));
        for (auto& k : col.knobs) k->bind (param (p + k->baseId));
    }
    for (auto& k : globalKnobs) if (k->layered) k->bind (param (p + k->baseId));
    oksAtt.reset();     oksAtt = std::make_unique<juce::ButtonParameterAttachment> (param (p + "oks"), oksBtn);
    lfoSyncAtt.reset(); lfoSyncAtt = std::make_unique<juce::ButtonParameterAttachment> (param (p + "lfo_sync"), lfoSyncBtn);
    updateLayerButtons();
    configureDataSlider();
}

void Fm6Editor::setMixerVisible (bool v)
{
    showMixer = v;
    btnMixer.setToggleState (! v, juce::dontSendNotification);   // LED lights while the top section is collapsed
    for (auto& col : cols)
    {
        col.title.setVisible (v); col.on.setVisible (v);
        for (auto& k : col.egs) k->setVisible (v);
        for (auto& k : col.knobs) k->setVisible (v);
    }
    for (auto& k : globalKnobs) k->setVisible (v);
    for (auto& k : extraKnobs) k->setVisible (v);
    oksBtn.setVisible (v); lfoSyncBtn.setVisible (v);
    const int ch = v ? kH : kH - kTopH;
    content.setSize (kW, ch);
    getConstrainer()->setFixedAspectRatio ((double) kW / (double) ch);
    setResizeLimits (kW / 2, ch / 2, kW * 2, ch * 2);        // 50% .. 200%
    setSize (juce::roundToInt ((float) kW * scale), juce::roundToInt ((float) ch * scale));
    content.repaint();
    repaint();
}

Fm6Editor::~Fm6Editor() { stopTimer(); setLookAndFeel (nullptr); }

juce::String Fm6Editor::currentParamId() const
{
    const auto& s = slots[selSlot];
    if (s.action != 0) return {};
    juce::String key = s.key;
    if (s.subs > 1) key += juce::String (selSub + 1);
    return pfx() + (s.perOp ? Fm6::opId (selOp, key) : key);
}

void Fm6Editor::configureDataSlider()
{
    for (int i = 0; i < 6; ++i) opBtn[i].setToggleState (i + 1 == selOp && editMode, juce::dontSendNotification);
    btnVoice.setToggleState (! editMode, juce::dontSendNotification);
    btnEdit.setToggleState (editMode, juce::dontSendNotification);
    for (int i = 0; i < 32; ++i)
        numBtn[i].setToggleState (editMode ? (i == selSlot) : (i == proc.getCurrentVoice()), juce::dontSendNotification);

    selParam = nullptr;
    if (editMode)
        if (auto id = currentParamId(); id.isNotEmpty())
            selParam = proc.apvts.getParameter (id);
    if (selParam != nullptr)
    {
        auto r = selParam->getNormalisableRange();
        dataSlider.setRange (r.start, r.end, 1.0);
        dataSlider.setValue (selParam->convertFrom0to1 (selParam->getValue()), juce::dontSendNotification);
        dataSlider.setEnabled (true);
    }
    else dataSlider.setEnabled (false);
    refreshLcd();
    repaint();
}

void Fm6Editor::onNumber (int i)
{
    if (! editMode)
    {
        proc.loadVoice (i);
        configureDataSlider();
    }
    else selectSlot (i);
}

void Fm6Editor::askName()
{
    auto* w = new juce::AlertWindow ("Voice name", "Up to 10 characters", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", proc.getEditName());
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Fm6Editor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (r == 1 && safe != nullptr) safe->proc.setEditName (w->getTextEditorContents ("name").toUpperCase());
    }), true);
}

void Fm6Editor::selectSlot (int i)
{
    const auto& s = slots[i];
    if (s.action == 1) { proc.initVoice(); return; }
    if (s.action == 2) { proc.storeVoice (proc.getCurrentVoice()); lcd1 = "STORED TO VOICE"; lcd2 = juce::String (proc.getCurrentVoice() + 1); return; }
    if (s.action == 3) { askName(); return; }
    if (i == selSlot && s.subs > 1) selSub = (selSub + 1) % s.subs;
    else { selSlot = i; selSub = 0; }
    configureDataSlider();
}

juce::String Fm6Editor::formatValue (const juce::String& idIn, int v) const
{
    const auto id = Fm6::baseId (idIn);
    if (id == "oks" || id == "lfo_sync" || id.endsWith ("_on")) return v ? "ON" : "OFF";
    if (id == "lfo_wave") return Fm6::lfoWaveName (v);
    if (id.endsWith ("_mode")) return v ? "FIXED" : "RATIO";
    if (id.endsWith ("_lc") || id.endsWith ("_rc"))
    {
        static const char* c[] = { "-LIN", "-EXP", "+EXP", "+LIN" };
        return c[juce::jlimit (0, 3, v)];
    }
    if (id.endsWith ("_det")) return (v - 7 > 0 ? "+" : "") + juce::String (v - 7);
    if (id == "transpose") return noteName (v) + juce::String (v / 12 + 1);
    if (id.endsWith ("_bp")) return noteName ((v + 9) % 12) + juce::String ((v + 9) / 12 - 1);
    return juce::String (v);
}

void Fm6Editor::refreshLcd()
{
    const auto name = proc.getEditName();
    if (selParam != nullptr && editMode)
    {
        const auto& s = slots[selSlot];
        juce::String l1 = s.perOp ? "OP" + juce::String (selOp) + " " : juce::String();
        l1 += s.lcd;
        if (s.subs > 1) l1 += " " + juce::String (selSub + 1);
        const int v = juce::roundToInt (selParam->convertFrom0to1 (selParam->getValue()));
        lcd1 = l1.substring (0, 16);
        const auto val = formatValue (selParam->paramID, v);
        lcd2 = name.paddedRight (' ', 10).substring (0, 10) + val.paddedLeft (' ', 6).substring (0, 6);
    }
    else
    {
        lcd1 = "L" + juce::String (proc.getEditLayer() + 1) + " VOICE " + juce::String (proc.getCurrentVoice() + 1).paddedLeft ('0', 2);
        lcd2 = name;
    }
}

void Fm6Editor::timerCallback()
{
    if (selParam != nullptr && ! dataSlider.isMouseButtonDown())
        dataSlider.setValue (selParam->convertFrom0to1 (selParam->getValue()), juce::dontSendNotification);
    const auto before = lcd1 + lcd2;
    if (! lcd1.startsWith ("STORED")) refreshLcd();
    else if (! numBtn[0].isMouseButtonDown()) { static int t = 0; if (++t > 20) { t = 0; refreshLcd(); } }
    if ((lcd1 + lcd2) != before) content.repaint (808, 227 + (showMixer ? 0 : -kTopH), 196, 74);
}

void Fm6Editor::chooseFile (bool save)
{
    chooser = std::make_unique<juce::FileChooser> (save ? "Save bank as SysEx" : "Load DX7 32-voice SysEx bank",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.syx");
    auto fileFlags = save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                      : juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    chooser->launchAsync (fileFlags, [this, save] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        if (save) proc.saveSysex (f.withFileExtension ("syx"));
        else if (! proc.loadSysex (f)) lcd1 = "BAD SYSEX FILE";
        configureDataSlider();
    });
}

void Fm6Editor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0e0e10));
}

void Fm6Editor::resized()
{
    // the whole UI is laid out at its design size inside "content" and scaled to the window
    scale = (float) getWidth() / (float) kW;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setTopLeftPosition (0, 0);
}

void Fm6Editor::paintContent (juce::Graphics& g)
{
    const int W = kW;
    const int py = showMixer ? 0 : -kTopH;   // when the top section is collapsed everything moves up
    g.fillAll (juce::Colour (0xff0e0e10));

    g.saveState();
    g.addTransform (juce::AffineTransform::translation (0.f, (float) py));

    // ---- top section: logo, global knobs box and the six operator modules
    if (showMixer)
    {
        juce::ColourGradient tg (juce::Colour (0xff18181b), 0.f, 0.f, juce::Colour (0xff0d0d0f), 0.f, (float) kTopH, false);
        g.setGradientFill (tg);
        g.fillRect (0, 0, W, kTopH);

        g.setColour (kModule);
        g.fillRoundedRectangle (30.f, 41.f, 369.f, 109.f, 4.f);
        for (int i = 0; i < 6; ++i) g.fillRoundedRectangle ((float) opX (i), 9.f, 243.f, 165.f, 4.f);
        g.setColour (kModuleEdge);
        g.drawRoundedRectangle (30.f, 41.f, 369.f, 109.f, 4.f, 1.f);
        for (int i = 0; i < 6; ++i) g.drawRoundedRectangle ((float) opX (i), 9.f, 243.f, 165.f, 4.f, 1.f);

        g.setColour (kCream);
        g.setFont (juce::Font (juce::FontOptions (32.f, juce::Font::bold | juce::Font::italic)));
        g.drawText ("FM6", 28, 4, 76, 34, juce::Justification::left);
    }

    // ---- middle band (volume / data entry / buttons / LCD / 1-32 buttons), wheels area, keyboard frame
    juce::ColourGradient mg (juce::Colour (0xff252529), 0.f, 184.f, juce::Colour (0xff141417), 0.f, 344.f, false);
    g.setGradientFill (mg);
    g.fillRect (24, 184, W - 48, 160);
    g.setColour (juce::Colour (0xff2e2e33)); g.fillRect (24, 184, W - 48, 1);
    g.setColour (juce::Colour (0xff0a0a0b)); g.fillRect (24, 344, W - 48, 11);
    g.setColour (juce::Colour (0xff101012)); g.fillRect (24, 355, 230, kH - 355 - 5);                    // wheels area
    g.setColour (juce::Colour (0xff0a0a0b)); g.fillRect (254 + 1590, 355, W - 24 - (254 + 1590), kH - 355 - 5);   // right of the keys
    g.setColour (juce::Colour (0xff0f0f11)); g.fillRect (24, kH - 5, W - 48, 5);
    drawWood (g, { 0, 0, 24, kH }, true);
    drawWood (g, { W - 24, 0, 24, kH }, true);

    // ---- LCD
    auto lcd = juce::Rectangle<float> (817.f, 236.f, 178.f, 56.f);
    const auto lcdFull = lcd;
    g.setColour (juce::Colour (0xff050505)); g.fillRoundedRectangle (lcd.expanded (5), 5.f);
    g.setColour (juce::Colour (0xff3a3a40)); g.drawRoundedRectangle (lcd.expanded (5), 5.f, 1.f);
    g.setColour (kLcdBg); g.fillRoundedRectangle (lcd, 3.f);
    g.setColour (kLcdFg); g.setFont (mono (14.5f));
    g.drawText (lcd1.paddedRight (' ', 16), lcd.removeFromTop (28.f).reduced (8, 0).toNearestInt(), juce::Justification::centredLeft);
    g.drawText (lcd2.paddedRight (' ', 16), lcd.reduced (8, 0).toNearestInt(), juce::Justification::centredLeft);
    g.setColour (kLcdFg.withAlpha (0.07f));
    for (float xx = lcdFull.getX(); xx < lcdFull.getRight(); xx += 3.f)
        g.drawVerticalLine ((int) xx, lcdFull.getY(), lcdFull.getBottom());
    for (float yy = lcdFull.getY(); yy < lcdFull.getBottom(); yy += 3.f)
        g.drawHorizontalLine ((int) yy, lcdFull.getX(), lcdFull.getRight());
    juce::ColourGradient shade (juce::Colours::black.withAlpha (0.28f), 0.f, lcdFull.getY(),
                                juce::Colours::transparentBlack, 0.f, lcdFull.getY() + 10.f, false);
    g.setGradientFill (shade);
    g.fillRoundedRectangle (lcdFull.withHeight (10.f), 3.f);
    g.restoreState();

    // ---- layer knob captions
    g.setFont (sans (8.f)); g.setColour (juce::Colour (0xffd8d5c9));
    for (int i = 0; i < 3; ++i)
    {
        auto cap = [&] (juce::Slider& s, const char* t) { g.drawText (t, s.getX() - 4, s.getBottom() - 1, s.getWidth() + 8, 10, juce::Justification::centred); };
        cap (layerVol[i], "LEVEL"); cap (layerPan[i], "PAN"); cap (layerTrans[i], "TRANSP");
    }

    // ---- labels above the number buttons (positions come from the buttons themselves)
    g.setFont (sans (8.5f)); g.setColour (juce::Colour (0xffd8d5c9));
    for (int i = 0; i < 32; ++i)
        g.drawFittedText (slots[i].label, numBtn[i].getX() - 3, numBtn[i].getY() - 24, numBtn[i].getWidth() + 6, 20,
                          juce::Justification::centredBottom, 2, 0.75f);
}

void Fm6Editor::layoutContent()
{
    const int py = showMixer ? 0 : -kTopH;   // front panel moves up when the top section is hidden

    // ---- top section: OSC/LFO key sync, 14 global knobs (2 rows x 7), 6 operator modules
    oksBtn.setBounds (104, 10, 112, 20);
    lfoSyncBtn.setBounds (215, 10, 112, 20);

    std::vector<Knob*> top;
    for (size_t k = 0; k < globalKnobs.size(); ++k) top.push_back (globalKnobs[k].get());   // 7 on row 1, then Pitch Mod + Transpose
    for (auto& e : extraKnobs) top.push_back (e.get());                                      // Cutoff, Resonance, Chorus, Reverb, Bend Range
    for (size_t k = 0; k < top.size(); ++k)
        top[k]->setBounds (37 + (int) (k % 7) * 50, 42 + (int) (k / 7) * 52, 50, 54);

    for (int i = 0; i < 6; ++i)
    {
        auto& c = cols[i];
        const int x = opX (i);
        c.title.setBounds (x + 9, 12, 110, 18);
        c.on.setBounds (x + 196, 11, 44, 20);
        for (int k = 0; k < 8; ++k) c.egs[(size_t) k]->setBounds (x + 5 + k * 30, 25, 24, 60);
        for (int k = 0; k < 6; ++k) c.knobs[(size_t) k]->setBounds (x + 8 + juce::roundToInt ((float) k * 37.6f), 83, 38, 52);
    }

    // ---- middle band
    masterSlider.setBounds (61, 200 + py, 40, 108);   masterLabel.setBounds (46, 185 + py, 70, 14);
    dataSlider.setBounds (156, 200 + py, 40, 108);    dataLabel.setBounds (131, 185 + py, 90, 14);
    btnMinus.setBounds (33, 313 + py, 95, 31);        btnPlus.setBounds (132, 313 + py, 93, 31);

    btnVoice.setBounds (342, 237 + py, 87, 23);       btnEdit.setBounds (435, 237 + py, 54, 23);
    btnMixer.setBounds (495, 237 + py, 55, 23);
    for (int i = 0; i < 3; ++i)   // layer row above the buttons: LAYER n + ON, then LEVEL | PAN | TRANSPOSE knobs
    {
        const int x = 238 + i * 184;
        layerBtn[i].setBounds (x, 190 + py, 58, 22);
        layerOn[i].setBounds (x, 214 + py, 58, 20);
        layerVol[i].setBounds (x + 62, 188 + py, 32, 30);
        layerPan[i].setBounds (x + 102, 188 + py, 32, 30);
        layerTrans[i].setBounds (x + 142, 188 + py, 32, 30);
    }
    btnLoad.setBounds (556, 237 + py, 66, 23);        btnSave.setBounds (628, 237 + py, 66, 23);
    for (int i = 0; i < 6; ++i) opBtn[i].setBounds (342 + juce::roundToInt ((float) i * 59.6f), 268 + py, 54, 23);

    for (int i = 0; i < 32; ++i)
        numBtn[i].setBounds (1119 + juce::roundToInt ((float) (i % 16) * 49.95f), (i < 16 ? 242 : 292) + py, 46, 17);

    // ---- wheels + keyboard
    bendWheel.setBounds (76, 393 + py, 36, 182);      bendLabel.setBounds (64, 371 + py, 60, 14);
    modWheel.setBounds (165, 393 + py, 36, 182);      modLabel.setBounds (154, 371 + py, 60, 14);

    keyboard.setKeyWidth (1590.f / 36.f);             // 61 keys = 36 white keys
    keyboard.setBounds (254, 355 + py, 1590, 267);
}
