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

    // fx modules: { x, width }
    const int kFxX[3] = { 409, 919, 1424 };
    constexpr int kFxW = 495;

    // walnut side cheek, rounded across its width, with grain and two brass screws
    void drawWoodCheek (juce::Graphics& g, juce::Rectangle<float> r)
    {
        juce::ColourGradient body (juce::Colour (0xff3a1c0c), r.getX(), 0.f, juce::Colour (0xff2c1408), r.getRight(), 0.f, false);
        body.addColour (0.22, juce::Colour (0xff8a4f27));
        body.addColour (0.55, juce::Colour (0xff6e3a1b));
        g.setGradientFill (body);
        g.fillRect (r);

        juce::Random rnd (7);
        for (int i = 0; i < 46; ++i)
        {
            const float x = r.getX() + rnd.nextFloat() * r.getWidth();
            const float sway = 2.f + rnd.nextFloat() * 5.f, y0 = r.getY() + rnd.nextFloat() * r.getHeight() - 100.f;
            const float len = 120.f + rnd.nextFloat() * 420.f;
            juce::Path p;
            p.startNewSubPath (x, y0);
            p.cubicTo (x + sway, y0 + len * 0.33f, x - sway, y0 + len * 0.66f, x + sway * 0.5f, y0 + len);
            g.setColour ((i % 3 == 0 ? juce::Colour (0xffd29560) : juce::Colour (0xff1e0b03)).withAlpha (0.18f + rnd.nextFloat() * 0.22f));
            g.strokePath (p, juce::PathStrokeType (0.5f + rnd.nextFloat() * 1.4f));
        }
        g.setColour (juce::Colour (0x55ffd9a8)); g.fillRect (r.getX() + 2.f, r.getY(), 1.5f, r.getHeight());
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRect (r.getX(), r.getY(), 1.5f, r.getHeight());
        g.fillRect (r.getRight() - 2.f, r.getY(), 2.f, r.getHeight());

        for (float cy : { r.getY() + 22.f, r.getBottom() - 22.f })
        {
            const float cx = r.getCentreX();
            g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (cx - 8.f, cy - 6.5f, 16.f, 16.f);
            juce::ColourGradient br (juce::Colour (0xfff6e2a4), cx - 4.f, cy - 5.f, juce::Colour (0xff6b5220), cx + 6.f, cy + 7.f, true);
            g.setGradientFill (br); g.fillEllipse (cx - 7.f, cy - 7.f, 14.f, 14.f);
            g.setColour (juce::Colour (0xff3a2b0c)); g.drawLine (cx - 4.f, cy + 3.f, cx + 4.f, cy - 3.f, 1.8f);
        }
    }

    // raised, brushed-metal module plate
    void drawPlate (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (r.translated (0.f, 3.f), 6.f);
        juce::ColourGradient gr (juce::Colour (0xff2d2e34), 0.f, r.getY(), juce::Colour (0xff151619), 0.f, r.getBottom(), false);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (r, 6.f);
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        for (float y = r.getY() + 2.f; y < r.getBottom() - 2.f; y += 3.f)
            g.fillRect (r.getX() + 2.f, y, r.getWidth() - 4.f, 1.f);
        juce::ColourGradient edge (juce::Colours::white.withAlpha (0.28f), 0.f, r.getY(),
                                   juce::Colours::black.withAlpha (0.8f), 0.f, r.getBottom(), false);
        g.setGradientFill (edge);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.4f);
    }
}

// ---------------------------------------------------------------- Keyboard
void Fm6Keyboard::drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> a, bool isDown, bool isOver,
                                 juce::Colour line, juce::Colour text)
{
    juce::ColourGradient ivory (juce::Colour (0xffd9d5c6), 0.f, a.getY(), juce::Colour (0xfffffcf0), 0.f, a.getBottom(), false);
    g.setGradientFill (ivory);
    g.fillRect (a);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.fillRect (a.getX() + 1.f, a.getY(), 1.5f, a.getHeight());
    const float lip = isDown ? 4.f : 11.f;                               // front face of the key
    juce::ColourGradient front (juce::Colour (0xffc4bfad), 0.f, a.getBottom() - lip, juce::Colour (0xff8d897b), 0.f, a.getBottom(), false);
    g.setGradientFill (front);
    g.fillRoundedRectangle (a.getX() + 1.f, a.getBottom() - lip, a.getWidth() - 2.f, lip, 2.5f);
    juce::MidiKeyboardComponent::drawWhiteNote (note, g, a, isDown, isOver, line, text);
    juce::ColourGradient shadow (juce::Colours::black.withAlpha (0.35f), 0.f, a.getY(), juce::Colours::transparentBlack, 0.f, a.getY() + 14.f, false);
    g.setGradientFill (shadow);
    g.fillRect (a.withHeight (14.f));
}

void Fm6Keyboard::drawBlackNote (int, juce::Graphics& g, juce::Rectangle<float> a, bool isDown, bool isOver, juce::Colour)
{
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (a.translated (3.f, isDown ? 1.f : 4.f), 3.f);   // shadow on the white keys
    g.setColour (juce::Colour (0xff050506));
    g.fillRoundedRectangle (a, 3.f);
    auto top = a.reduced (2.5f, 0.f).withTrimmedBottom (isDown ? 5.f : 13.f);
    auto base = isDown ? juce::Colour (0xffb86a1c) : juce::Colour (isOver ? 0xff4a4b52 : 0xff33343a);
    juce::ColourGradient gr (base.darker (0.5f), top.getX(), 0.f, base.darker (0.5f), top.getRight(), 0.f, false);
    gr.addColour (0.35, base.brighter (0.2f));
    g.setGradientFill (gr);
    g.fillRoundedRectangle (top, 2.f);
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.fillRect (top.getX() + 1.f, top.getBottom() - 1.5f, top.getWidth() - 2.f, 1.f);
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
    auto circle = [&] (float r, float dy) { return juce::Rectangle<float> (c.x - r, c.y - r + dy, r * 2.f, r * 2.f); };

    // scale ring, lit up to the current position
    for (int i = 0; i <= 10; ++i)
    {
        const float t = (float) i / 10.f, a = a0 + t * (a1 - a0);
        g.setColour (t <= pos + 0.001f ? kOrange : kTick.withAlpha (0.6f));
        g.drawLine (juce::Line<float> (c.getPointOnCircumference (radius, a),
                                       c.getPointOnCircumference (radius - 2.2f, a)), i % 5 == 0 ? 1.8f : 1.1f);
    }

    const float kr = radius * 0.8f;
    g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillEllipse (circle (kr * 1.04f, kr * 0.26f));   // drop shadow
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillEllipse (circle (kr, kr * 0.15f));
    // metal skirt
    juce::ColourGradient ring (juce::Colour (0xffd7d9de), c.x - kr * 0.7f, c.y - kr * 0.8f,
                               juce::Colour (0xff2a2b30), c.x + kr * 0.7f, c.y + kr * 0.8f, false);
    ring.addColour (0.5, juce::Colour (0xff6e7077));
    g.setGradientFill (ring); g.fillEllipse (circle (kr, 0.f));
    g.setColour (juce::Colour (0xff050506)); g.drawEllipse (circle (kr, 0.f), 1.f);
    // raised black cap with a highlight
    const float cr = kr * 0.74f, lift = -kr * 0.07f;
    g.setColour (juce::Colours::black.withAlpha (0.7f)); g.fillEllipse (circle (cr * 1.04f, kr * 0.07f));
    juce::ColourGradient cap (juce::Colour (0xff6b6d75), c.x - cr * 0.45f, c.y - cr * 0.65f + lift,
                              juce::Colour (0xff101113), c.x + cr * 0.7f, c.y + cr + lift, true);
    g.setGradientFill (cap); g.fillEllipse (circle (cr, lift));
    g.setColour (juce::Colours::white.withAlpha (0.18f)); g.drawEllipse (circle (cr - 0.6f, lift), 0.8f);

    const auto pc = c.translated (0.f, lift);
    g.setColour (kCream);
    g.drawLine (juce::Line<float> (pc.getPointOnCircumference (cr * 0.25f, angle),
                                   pc.getPointOnCircumference (cr * 0.94f, angle)), juce::jmax (1.8f, kr * 0.11f));
}

void Fm6LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const float cx = (float) x + (float) w * 0.5f;

    if ((bool) s.getProperties() [juce::Identifier ("wheel")])
    {
        // pitch / mod wheel: ribbed cylinder in a recessed slot
        const float slotW = (float) w - 6.f;
        auto slot = juce::Rectangle<float> (cx - slotW * 0.5f, (float) y, slotW, (float) h);
        g.setColour (juce::Colour (0xff030304));
        g.fillRoundedRectangle (slot.expanded (2.f), 6.f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawRoundedRectangle (slot.expanded (3.f), 7.f, 1.f);

        auto cap = juce::Rectangle<float> (slot.getX() + 2.f, pos - 21.f, slot.getWidth() - 4.f, 42.f);
        juce::ColourGradient wg (juce::Colour (0xff0e0e10), 0.f, cap.getY(), juce::Colour (0xff0e0e10), 0.f, cap.getBottom(), false);
        wg.addColour (0.45, juce::Colour (0xff85868f));
        g.setGradientFill (wg);
        g.fillRoundedRectangle (cap, 4.f);
        for (float ly = cap.getY() + 4.f; ly < cap.getBottom() - 3.f; ly += 5.f)
        {
            g.setColour (juce::Colours::black.withAlpha (0.65f)); g.fillRect (cap.getX() + 1.f, ly, cap.getWidth() - 2.f, 2.f);
            g.setColour (juce::Colours::white.withAlpha (0.2f));  g.fillRect (cap.getX() + 1.f, ly + 2.f, cap.getWidth() - 2.f, 1.f);
        }
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (cap, 4.f, 1.f);
        return;
    }

    if (! s.isEnabled()) g.beginTransparencyLayer (0.4f);

    const bool narrow = w < 26;
    const float slotW = narrow ? 4.f : 7.f;
    const float inset = narrow ? 5.f : 9.f;
    auto slot = juce::Rectangle<float> (cx - slotW * 0.5f, (float) y + inset, slotW, (float) h - inset * 2.f);
    g.setColour (juce::Colours::white.withAlpha (0.2f));
    g.fillRoundedRectangle (slot.expanded (1.f).translated (0.5f, 0.8f), slotW * 0.6f);
    g.setColour (juce::Colour (0xff020203));
    g.fillRoundedRectangle (slot, slotW * 0.5f);

    // chunky fader cap: side face below, sloped metal top, white index line
    const float cw = narrow ? 17.f : 34.f, ch = narrow ? 11.f : 19.f, depth = narrow ? 2.5f : 4.f;
    auto cap = juce::Rectangle<float> (cx - cw * 0.5f, pos - ch * 0.5f - depth * 0.5f, cw, ch);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (cap.translated (1.f, depth + 2.f), 3.f);
    g.setColour (juce::Colour (0xff3a3b41));
    g.fillRoundedRectangle (cap.translated (0.f, depth), 3.f);
    juce::ColourGradient cg (juce::Colour (0xffe4e6ea), 0.f, cap.getY(), juce::Colour (0xffa9abb2), 0.f, cap.getBottom(), false);
    cg.addColour (0.45, juce::Colour (0xff6d6f76));
    cg.addColour (0.55, juce::Colour (0xffd0d2d8));
    g.setGradientFill (cg);
    g.fillRoundedRectangle (cap, 3.f);
    g.setColour (juce::Colour (0xff17181b));
    g.fillRect (cap.getX() + 2.f, cap.getCentreY() - 1.f, cap.getWidth() - 4.f, 2.f);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawRoundedRectangle (cap, 3.f, 0.8f);

    if (! s.isEnabled()) g.endTransparencyLayer();
}

void Fm6LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const bool big = (bool) b.getProperties() [juce::Identifier ("big")];
    const float cr = big ? 5.f : 3.5f;
    const float depth = big ? 5.f : 3.f;
    auto base = b.findColour (juce::TextButton::buttonColourId);
    if (highlighted) base = base.brighter (0.12f);

    g.setColour (juce::Colours::black.withAlpha (0.65f));           // shadow / socket
    g.fillRoundedRectangle (r.translated (0.f, 0.8f).expanded (0.8f), cr);
    g.setColour (base.darker (1.1f));                               // side wall
    g.fillRoundedRectangle (r, cr);

    auto face = r.withTrimmedBottom (depth).translated (0.f, down ? depth - 1.f : 0.f);
    juce::ColourGradient gr (base.brighter (0.35f), 0.f, face.getY(), base.darker (0.15f), 0.f, face.getBottom(), false);
    gr.addColour (0.5, base);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (face, cr);
    g.setColour (juce::Colours::white.withAlpha (down ? 0.1f : 0.35f));
    g.fillRect (face.getX() + cr, face.getY() + 0.5f, face.getWidth() - cr * 2.f, 1.f);

    if (b.getToggleState() && ! big)   // LED bar on the top edge
    {
        auto led = b.findColour (juce::TextButton::buttonOnColourId);
        const float bw = r.getHeight() < 20.f ? r.getWidth() * 0.42f : juce::jmax (4.f, r.getWidth() - 14.f);
        auto bar = juce::Rectangle<float> (face.getCentreX() - bw * 0.5f, face.getY() + 1.5f, bw, 2.f);
        g.setColour (led.withAlpha (0.35f));
        g.fillRoundedRectangle (bar.expanded (1.8f), 2.f);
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
    juce::ColourGradient bezel (juce::Colour (highlighted ? 0xffe0e2e8 : 0xffb9bbc2), 0.f, box.getY(),
                                juce::Colour (0xff2b2c31), 0.f, box.getBottom(), false);
    g.setGradientFill (bezel);
    g.fillEllipse (box);
    auto lens = box.reduced (2.5f);
    const bool lit = b.getToggleState();
    juce::ColourGradient dome (lit ? juce::Colour (0xffffc0a8) : juce::Colour (0xff55565d), lens.getX() + lens.getWidth() * 0.35f, lens.getY() + 2.f,
                               lit ? juce::Colour (0xffd4210a) : juce::Colour (0xff0c0c0e), lens.getRight(), lens.getBottom(), true);
    g.setGradientFill (dome);
    g.fillEllipse (lens);
    if (lit) { g.setColour (kLed.withAlpha (0.25f)); g.fillEllipse (box.expanded (2.f)); }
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
    styleBtn (btnLoad, kLoadBtn);  styleBtn (btnFx, kMixBtn);  styleBtn (btnSave, kSaveBtn);
    styleBtn (btnMinus, kBigBtn);  styleBtn (btnPlus, kBigBtn);
    for (auto* b : { &btnMinus, &btnPlus }) b->getProperties().set (juce::Identifier ("big"), true);
    for (auto* b : { &btnVoice, &btnEdit, &btnLoad, &btnSave, &btnMinus, &btnPlus, &btnMixer, &btnFx }) content.addAndMakeVisible (*b);
    btnMixer.onClick = [this] { setMixerVisible (! showMixer); };
    btnFx.onClick = [this]
    {
        showFx = ! (showFx && showMixer);          // opens the top section if it is collapsed
        setMixerVisible (true);
    };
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
    btnEdit.onClick  = [this] { editMode = true; showFx = false; setMixerVisible (true); configureDataSlider(); };   // back to the operators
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
        { "reverb", "Reverb" }, { "delay", "Delay" }, { "bend", "Bend Range" } };
    for (auto& e : es) extraKnobs.push_back (makeKnob (e.first, e.second, juce::Slider::RotaryHorizontalVerticalDrag, false));

    // ---- effects module: delay, reverb, chorus (4 knobs each, value shown under the knob)
    const std::pair<const char*, const char*> fxs[] = {
        { "delay", "MIX" },  { "dly_time", "TIME" },  { "dly_fb", "FEEDBACK" }, { "dly_tone", "TONE" },
        { "reverb", "MIX" }, { "rev_size", "SIZE" },  { "rev_damp", "DAMPING" }, { "rev_width", "WIDTH" },
        { "chorus", "MIX" }, { "cho_rate", "RATE" },  { "cho_depth", "DEPTH" },  { "cho_fb", "FEEDBACK" } };
    for (auto& f : fxs)
    {
        auto k = makeKnob (f.first, f.second, juce::Slider::RotaryHorizontalVerticalDrag, false);
        k->s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        k->s.setColour (juce::Slider::textBoxTextColourId, kOrange);
        k->s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k->s.setPopupDisplayEnabled (false, false, nullptr);
        k->s.updateText();
        k->l.setFont (sans (11.f, true));
        fxKnobs.push_back (std::move (k));
    }
    pingPongBtn.setColour (juce::ToggleButton::textColourId, kText);
    content.addAndMakeVisible (pingPongBtn);
    pingPongAtt = std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter ("dly_pp"), pingPongBtn);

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

void Fm6Editor::updateTopVisibility()
{
    const bool ops = showMixer && ! showFx, fx = showMixer && showFx;
    btnFx.setToggleState (fx, juce::dontSendNotification);
    for (auto& col : cols)
    {
        col.title.setVisible (ops); col.on.setVisible (ops);
        for (auto& k : col.egs) k->setVisible (ops);
        for (auto& k : col.knobs) k->setVisible (ops);
    }
    for (auto& k : globalKnobs) k->setVisible (showMixer);
    for (auto& k : extraKnobs) k->setVisible (showMixer);
    for (auto& k : fxKnobs) k->setVisible (fx);
    pingPongBtn.setVisible (fx);
    oksBtn.setVisible (showMixer); lfoSyncBtn.setVisible (showMixer);
}

void Fm6Editor::setMixerVisible (bool v)
{
    showMixer = v;
    btnMixer.setToggleState (! v, juce::dontSendNotification);   // LED lights while the top section is collapsed
    updateTopVisibility();
    const int ch = v ? kH : kH - kTopH;
    content.setSize (kW, ch);
    getConstrainer()->setFixedAspectRatio ((double) kFullW / (double) ch);
    setResizeLimits (kFullW / 2, ch / 2, kFullW * 2, ch * 2);        // 50% .. 200%
    setSize (juce::roundToInt ((float) kFullW * scale), juce::roundToInt ((float) ch * scale));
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
    if ((lcd1 + lcd2) != before) content.repaint (800, 227 + (showMixer ? 0 : -kTopH), 212, 74);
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
    // wooden side cheeks: the margin outside the panel plus its 24 px edge strip (left unpainted by the panel)
    g.addTransform (juce::AffineTransform::scale (scale));
    const float h = (float) getHeight() / scale, w = (float) (kSide + 24);
    drawWoodCheek (g, { 0.f, 0.f, w, h });
    drawWoodCheek (g, { (float) kFullW - w, 0.f, w, h });
}

void Fm6Editor::resized()
{
    // the whole UI is laid out at its design size inside "content" and scaled to the window
    scale = (float) getWidth() / (float) kFullW;
    content.setTransform (juce::AffineTransform::translation ((float) kSide, 0.f).scaled (scale));
    content.setTopLeftPosition (0, 0);
}

void Fm6Editor::paintContent (juce::Graphics& g)
{
    const int W = kW;
    const int py = showMixer ? 0 : -kTopH;   // when the top section is collapsed everything moves up
    g.setColour (juce::Colour (0xff0e0e10));
    g.fillRect (24, 0, W - 48, kH);

    g.saveState();
    g.addTransform (juce::AffineTransform::translation (0.f, (float) py));

    // ---- top section: logo, global knobs box and the six operator modules
    if (showMixer)
    {
        juce::ColourGradient tg (juce::Colour (0xff18181b), 0.f, 0.f, juce::Colour (0xff0d0d0f), 0.f, (float) kTopH, false);
        g.setGradientFill (tg);
        g.fillRect (24, 0, W - 48, kTopH);

        drawPlate (g, { 30.f, 39.f, 369.f, 134.f });
        if (! showFx)
            for (int i = 0; i < 6; ++i) drawPlate (g, { (float) opX (i), 7.f, 243.f, 168.f });
        else
        {
            const char* names[] = { "DELAY", "REVERB", "CHORUS" };
            for (int i = 0; i < 3; ++i)
            {
                drawPlate (g, { (float) kFxX[i], 7.f, (float) kFxW, 168.f });
                g.setColour (kOrange); g.setFont (sans (15.f, true));
                g.drawText (names[i], kFxX[i] + 16, 13, 160, 18, juce::Justification::centredLeft);
            }
        }

        // embossed model badge
        g.setFont (juce::Font (juce::FontOptions (34.f, juce::Font::bold | juce::Font::italic)));
        g.setColour (juce::Colours::black);                      g.drawText ("GH7", 30, 4, 80, 34, juce::Justification::left);
        g.setColour (juce::Colours::white.withAlpha (0.5f));     g.drawText ("GH7", 28, 1, 80, 34, juce::Justification::left);
        juce::ColourGradient chrome (juce::Colour (0xffffffff), 0.f, 6.f, juce::Colour (0xffa9abb3), 0.f, 32.f, false);
        chrome.addColour (0.55, juce::Colour (0xff7e8089));
        g.setGradientFill (chrome);                              g.drawText ("GH7", 29, 2, 80, 34, juce::Justification::left);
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

    // ---- LCD
    auto lcd = juce::Rectangle<float> (808.f, 236.f, 196.f, 56.f);
    const auto lcdFull = lcd;
    juce::ColourGradient frame (juce::Colour (0xffc9cbd1), 0.f, lcd.getY() - 9.f, juce::Colour (0xff2c2d32), 0.f, lcd.getBottom() + 9.f, false);
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (lcd.expanded (8).translated (0.f, 3.f), 7.f);
    g.setGradientFill (frame); g.fillRoundedRectangle (lcd.expanded (8), 7.f);
    g.setColour (juce::Colour (0xff050505)); g.fillRoundedRectangle (lcd.expanded (4), 5.f);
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
    for (size_t k = 0; k < globalKnobs.size(); ++k) top.push_back (globalKnobs[k].get());   // then the effect and performance knobs, 8 per row
    for (auto& e : extraKnobs) top.push_back (e.get());                                      // Cutoff, Resonance, Chorus, Reverb, Bend Range
    for (size_t k = 0; k < top.size(); ++k)
        top[k]->setBounds (34 + (int) (k % 8) * 45, 46 + (int) (k / 8) * 62, 46, 60);

    for (size_t k = 0; k < fxKnobs.size(); ++k)
        fxKnobs[k]->setBounds (kFxX[k / 4] + 16 + (int) (k % 4) * 118, 40, 108, 128);
    pingPongBtn.setBounds (kFxX[0] + kFxW - 114, 12, 100, 20);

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
    btnFx.setBounds (701, 237 + py, 66, 23);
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
