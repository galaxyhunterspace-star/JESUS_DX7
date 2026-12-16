// Optional developer test: audio smoke test for the 3 layers + PNG snapshot of the editor.
#include "PluginProcessor.h"
#include <cstdio>
#include <cmath>
#include <vector>

static float playNote (Fm6Processor& p, int note, int blocks = 40)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
    float peak = 0.f;
    for (int b = 0; b < blocks; ++b)
    {
        buf.clear();
        p.processBlock (buf, midi);
        midi.clear();
        peak = juce::jmax (peak, buf.getMagnitude (0, 512));
    }
    midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
    for (int b = 0; b < 4; ++b) { buf.clear(); p.processBlock (buf, midi); midi.clear(); }
    return peak;
}


static void setP (Fm6Processor& p, const juce::String& id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

// Renders a held note and returns its pitch in Hz (zero crossings of the left channel) plus the peak of each channel.
struct Heard { float hz = 0.f, peakL = 0.f, peakR = 0.f; };
static Heard hear (Fm6Processor& p, int note, int blocks = 24)
{
    constexpr int B = 512;
    juce::AudioBuffer<float> buf (2, B);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
    std::vector<float> left;
    Heard h;
    for (int b = 0; b < blocks; ++b)
    {
        buf.clear();
        p.processBlock (buf, midi);
        midi.clear();
        if (b < 6) continue;                                   // let level ramps settle
        h.peakL = juce::jmax (h.peakL, buf.getMagnitude (0, 0, B));
        h.peakR = juce::jmax (h.peakR, buf.getMagnitude (1, 0, B));
        left.insert (left.end(), buf.getReadPointer (0), buf.getReadPointer (0) + B);
    }
    int count = 0; double first = 0, last = 0;
    for (size_t i = 1; i < left.size(); ++i)
        if (left[i - 1] < 0.f && left[i] >= 0.f)
        {
            const double pos = (double) i - 1 + (0.0 - left[i - 1]) / (double) (left[i] - left[i - 1]);
            if (count++ == 0) first = pos;
            last = pos;
        }
    if (count > 2) h.hz = (float) ((count - 1) * 44100.0 / (last - first));
    midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);
    for (int b = 0; b < 8; ++b) { buf.clear(); p.processBlock (buf, midi); midi.clear(); }
    midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
    for (int b = 0; b < 4; ++b) { buf.clear(); p.processBlock (buf, midi); midi.clear(); }
    return h;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    Fm6Processor p;
    p.setPlayConfigDetails (0, 2, 44100.0, 512);
    p.prepareToPlay (44100.0, 512);
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; };

    const float l1 = playNote (p, 60);
    check (l1 > 0.05f, "layer 1 alone makes sound");

    // layer 2 on, with an own voice (bank slot 1 = init voice)
    p.setEditLayer (1);
    p.loadVoice (1);
    setP (p, "layer2_on", 1.f);
    const float l12 = playNote (p, 60);
    check (l12 > l1 * 1.05f, "layer 1 + layer 2 is louder than layer 1 alone");

    // layer 1 off -> only layer 2 is heard
    setP (p, "layer1_on", 0.f);
    const float l2only = playNote (p, 60);
    check (l2only > 0.05f && l2only < l12, "layer 2 alone makes sound");

    // all layers off -> silence
    setP (p, "layer2_on", 0.f);
    playNote (p, 60, 4);                       // let the switch-off ramp finish
    check (playNote (p, 60) < 1.0e-4f, "all layers off is silent");

    // layer 3 on
    setP (p, "layer3_on", 1.f);
    p.setEditLayer (2); p.loadVoice (1);
    check (playNote (p, 64) > 0.05f, "layer 3 alone makes sound");

    // layers keep independent voices
    p.setEditLayer (0);
    check (p.getCurrentVoice() == 0 && p.getEditName() == "E.PIANO 1", "layer 1 still has its own voice (E.PIANO 1)");
    p.setEditLayer (1);
    check (p.getCurrentVoice() == 1 && p.getEditName() == "INIT VOICE", "layer 2 has its own voice (INIT VOICE)");
    // parameters are independent
    setP (p, "l2_algorithm", 7.f);
    check (juce::roundToInt (p.apvts.getRawParameterValue ("algorithm")->load()) == 5
           && juce::roundToInt (p.apvts.getRawParameterValue ("l2_algorithm")->load()) == 7, "layer 1/2 algorithm are independent");


    // ---- transpose and pan (layer 2 alone with the INIT VOICE = a pure sine, so its pitch is easy to measure)
    {
        Fm6Processor t;
        t.setPlayConfigDetails (0, 2, 44100.0, 512);
        t.prepareToPlay (44100.0, 512);
        setP (t, "layer1_on", 0.f); setP (t, "layer2_on", 1.f);
        t.setEditLayer (1); t.loadVoice (1);
        playNote (t, 69, 4);                                   // let the layer switch settle
        auto near = [] (float a, float b) { return std::abs (a - b) < 1.0f; };
        const float a4 = 440.f, semi = std::pow (2.f, 1.f / 12.f);

        check (near (hear (t, 69).hz, a4), "A4 sounds at 440 Hz with no transpose");
        setP (t, "master_transpose", -1.f);
        check (near (hear (t, 69).hz, a4 / semi), "global transpose -1 lowers every note by a semitone");
        setP (t, "master_transpose", 0.f);
        setP (t, "layer2_transpose", 12.f);
        check (near (hear (t, 69).hz, a4 * 2.f), "layer transpose +12 raises the layer by an octave");
        setP (t, "master_transpose", -1.f);
        check (near (hear (t, 69).hz, a4 * 2.f / semi), "layer + global transpose add up");
        // full range: 24 semitones down and 24 semitones up (two octaves each way)
        setP (t, "layer2_transpose", 0.f);
        setP (t, "master_transpose", -24.f);
        check (near (hear (t, 69).hz, a4 / 4.f), "master transpose -24 semitones = two octaves down");
        setP (t, "master_transpose", 24.f);
        check (near (hear (t, 69).hz, a4 * 4.f), "master transpose +24 semitones = two octaves up");
        setP (t, "master_transpose", 0.f);
        setP (t, "layer2_transpose", -24.f);
        check (near (hear (t, 69).hz, a4 / 4.f), "layer transpose -24 semitones = two octaves down");
        setP (t, "layer2_transpose", 24.f);
        check (near (hear (t, 69).hz, a4 * 4.f), "layer transpose +24 semitones = two octaves up");
        setP (t, "layer2_transpose", 0.f);
        setP (t, "master_transpose", 0.f); setP (t, "layer2_transpose", 0.f);
        setP (t, "l2_transpose", 23.f);                        // the voice's own transpose byte (24 = C3 = none)
        check (near (hear (t, 69).hz, a4 / semi), "voice transpose parameter (TRANSPOSE button) works too");
        setP (t, "l2_transpose", 24.f);

        // the pressed key is released correctly even when it sounds at another pitch
        setP (t, "master_transpose", 7.f);
        { juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m;
          m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
          t.processBlock (b, m); m.clear();
          m.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
          float tail = 1.f;
          for (int i = 0; i < 200; ++i) { b.clear(); t.processBlock (b, m); m.clear(); tail = b.getMagnitude (0, 512); }
          check (tail < 1.0e-3f, "note-off releases a transposed note"); }
        setP (t, "master_transpose", 0.f);

        const auto c = hear (t, 69);
        check (c.peakL > 0.05f && std::abs (c.peakL - c.peakR) < 1.0e-4f, "pan centre: both channels equal (same level as before)");
        setP (t, "layer2_pan", -50.f);
        const auto l = hear (t, 69);
        check (l.peakL > 0.05f && l.peakR < 1.0e-4f, "pan hard left: right channel silent");
        setP (t, "layer2_pan", 50.f);
        const auto r = hear (t, 69);
        check (r.peakR > 0.05f && r.peakL < 1.0e-4f, "pan hard right: left channel silent");
        setP (t, "layer2_pan", -25.f);
        const auto h2 = hear (t, 69);
        check (h2.peakL > h2.peakR * 1.5f && h2.peakR > 0.01f, "pan half left: right channel quieter");
        setP (t, "layer2_pan", 0.f);

        // pans are per layer: layer 3 on the right while layer 2 stays centred
        setP (t, "layer3_on", 1.f); setP (t, "layer2_on", 0.f);
        t.setEditLayer (2); t.loadVoice (1);
        setP (t, "layer3_pan", 50.f);
        playNote (t, 69, 4);
        const auto l3 = hear (t, 69);
        check (l3.peakR > 0.05f && l3.peakL < 1.0e-4f, "layer 3 has its own pan");
    }


    // sessions saved before pan / transpose existed still load, with the new parameters at their defaults
    {
        auto st = p.apvts.copyState();
        for (auto id : { "layer1_pan", "layer2_pan", "layer3_pan", "layer1_transpose", "layer2_transpose", "layer3_transpose", "master_transpose" })
        {
            auto c = st.getChildWithProperty ("id", id);
            if (c.isValid()) st.removeChild (c, nullptr);
        }
        Fm6Processor old;
        old.apvts.replaceState (st);
        check (juce::roundToInt (old.apvts.getRawParameterValue ("master_transpose")->load()) == 0
               && juce::roundToInt (old.apvts.getRawParameterValue ("layer2_pan")->load()) == 0, "state without the new parameters loads with defaults");
    }

    // state round trip
    setP (p, "layer1_on", 1.f); setP (p, "layer2_on", 1.f);
    juce::MemoryBlock mb;
    p.getStateInformation (mb);
    Fm6Processor q;
    q.setStateInformation (mb.getData(), (int) mb.getSize());
    check (q.apvts.getRawParameterValue ("layer2_on")->load() > 0.5f
           && juce::roundToInt (q.apvts.getRawParameterValue ("l2_algorithm")->load()) == 7, "state restores layers and parameters");
    check (q.getEditLayer() == 1 && q.getCurrentVoice() == 1, "state restores edit layer and voice");

    // ---- delay: an echo stays audible after the note has ended
    {
        auto tailAfterNote = [] (float mix)
        {
            Fm6Processor d;
            d.setPlayConfigDetails (0, 2, 44100.0, 512);
            d.prepareToPlay (44100.0, 512);
            setP (d, "delay", mix); setP (d, "dly_time", 1000.f);
            d.setEditLayer (0); d.loadVoice (1);
            juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m;
            float tail = 0.f;
            for (int i = 0; i < 180; ++i)
            {
                if (i == 0)  m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
                if (i == 20) m.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
                b.clear(); d.processBlock (b, m); m.clear();
                if (i >= 90) tail = juce::jmax (tail, b.getMagnitude (0, 512));
            }
            return tail;
        };
        check (tailAfterNote (0.f) < 1.0e-3f, "delay off: no echo");
        check (tailAfterNote (0.5f) > 0.01f, "delay on: echo after the note");
    }

    // ---- analog layers 4-6
    {
        Fm6Processor a;
        a.setPlayConfigDetails (0, 2, 44100.0, 512);
        a.prepareToPlay (44100.0, 512);
        setP (a, "layer1_on", 0.f);
        check (playNote (a, 60) < 1.0e-4f, "analog layers are off by default");
        auto near = [] (float x, float y) { return std::abs (x - y) < 1.0f; };
        for (int layer = 4; layer <= 7; ++layer)
        {
            const juce::String n (layer);
            setP (a, "layer" + n + "_on", 1.f);
            playNote (a, 69, 4);
            for (int w = 0; w < Analog::kNumWaves; ++w)
            {
                setP (a, "an" + n + "_wave", (float) w);
                const auto h = hear (a, 69);
                const bool level = h.peakL > 0.03f && h.peakL < 0.6f;
                if (! level || layer == 4)
                    std::printf ("      layer %d %-15s peak %.3f\n", layer, Analog::waveNames()[w].toRawUTF8(), h.peakL);
                check (level, "analog waveform makes sound at a sensible level");
            }
            setP (a, "an" + n + "_wave", (float) Analog::Sine);
            check (near (hear (a, 69).hz, 440.f), "analog sine A4 = 440 Hz");
            setP (a, "layer" + n + "_transpose", 12.f);
            check (near (hear (a, 69).hz, 880.f), "analog layer transpose");
            setP (a, "layer" + n + "_transpose", 0.f);
            setP (a, "layer" + n + "_pan", -50.f);
            const auto l = hear (a, 69);
            check (l.peakL > 0.05f && l.peakR < 1.0e-4f, "analog layer pan");
            setP (a, "layer" + n + "_pan", 0.f);
            const float full = hear (a, 69).peakL;
            setP (a, "layer" + n + "_vol", -12.f);
            check (hear (a, 69).peakL < full * 0.35f, "analog layer level");
            setP (a, "layer" + n + "_vol", 0.f);
            setP (a, "layer" + n + "_on", 0.f);
            playNote (a, 69, 60);
            check (playNote (a, 69) < 1.0e-4f, "analog layer off is silent");
        }
        // each analog layer has its own low-pass
        for (int layer = 4; layer <= 7; ++layer)
        {
            const juce::String n (layer);
            setP (a, "layer" + n + "_on", 1.f); setP (a, "an" + n + "_wave", (float) Analog::Saw);
            const float open = hear (a, 93).peakL;
            setP (a, "an" + n + "_cutoff", 100.f);
            check (hear (a, 93).peakL < open * 0.1f, "analog layer cutoff filters a high note");
            setP (a, "an" + n + "_cutoff", 1760.f); setP (a, "an" + n + "_reso", 0.707f);
            const float flat = hear (a, 93).peakL;
            setP (a, "an" + n + "_reso", 8.f);
            check (hear (a, 93).peakL > flat * 2.f, "analog layer resonance boosts at the cutoff");
            setP (a, "an" + n + "_cutoff", 20000.f); setP (a, "an" + n + "_reso", 0.707f);
            setP (a, "layer" + n + "_on", 0.f);
            playNote (a, 69, 60);
        }
        // modulation: every control must change the sound, and nothing may blow up
        {
            auto render = [] (const std::vector<std::pair<juce::String, float>>& settings)
            {
                Fm6Processor d;
                d.setPlayConfigDetails (0, 2, 44100.0, 512);
                d.prepareToPlay (44100.0, 512);
                setP (d, "layer1_on", 0.f); setP (d, "layer7_on", 1.f);
                for (auto& s : settings) setP (d, s.first, s.second);
                juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m;
                m.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100), 0);
                std::vector<float> x;
                for (int i = 0; i < 60; ++i)
                {
                    b.clear(); d.processBlock (b, m); m.clear();
                    x.insert (x.end(), b.getReadPointer (0), b.getReadPointer (0) + 512);
                }
                return x;
            };
            auto differs = [] (const std::vector<float>& x, const std::vector<float>& y)
            { float m = 0.f; for (size_t i = 0; i < x.size(); ++i) m = juce::jmax (m, std::abs (x[i] - y[i])); return m > 0.01f; };
            auto sane = [] (const std::vector<float>& x)
            { for (float v : x) if (! std::isfinite (v) || std::abs (v) > 2.f) return false; return true; };

            const auto plain = render ({});
            const std::pair<const char*, float> mods[] = { { "shape", 60.f }, { "sub", 80.f }, { "noise", 50.f }, { "unison", 70.f },
                { "sync", 60.f }, { "ring", 80.f }, { "fm", 60.f }, { "drift", 100.f } };
            for (auto& mod : mods)
            {
                const auto x = render ({ { "an7_" + juce::String (mod.first), mod.second } });
                const bool ok = differs (plain, x) && sane (x);
                std::printf ("%s  modulation control: %s\n", ok ? "OK  " : "FAIL", mod.first);
                if (! ok) ++fails;
            }
            const auto filtered = render ({ { "an7_cutoff", 500.f } });
            check (differs (filtered, render ({ { "an7_cutoff", 500.f }, { "an7_fenv", 70.f } })), "filter envelope opens the filter");
            for (int lfo = 1; lfo <= 2; ++lfo)
                for (int dest = 1; dest < Analog::kNumDests; ++dest)
                {
                    const juce::String id = "an7_lfo" + juce::String (lfo) + "_";
                    const auto base = render ({ { "an7_cutoff", 2000.f } });
                    const auto x = render ({ { "an7_cutoff", 2000.f }, { id + "dest", (float) dest }, { id + "amt", 80.f }, { id + "rate", 6.f } });
                    const bool ok = differs (base, x) && sane (x);
                    if (! ok) std::printf ("      lfo %d -> %s\n", lfo, Analog::lfoDestNames()[dest].toRawUTF8());
                    check (ok, "LFO destination works");
                }
            for (int shape = 0; shape < Analog::kNumLfoShapes; ++shape)
                check (differs (plain, render ({ { "an7_lfo1_shape", (float) shape }, { "an7_lfo1_dest", (float) Analog::DestPitch },
                                                 { "an7_lfo1_amt", 60.f } })), "LFO shape works");
            for (int w = 0; w < Analog::kNumWaves; ++w)
                check (sane (render ({ { "an7_wave", (float) w }, { "an7_sync", 100.f }, { "an7_fm", 100.f }, { "an7_shape", -100.f },
                                       { "an7_sub", 100.f }, { "an7_noise", 100.f }, { "an7_unison", 100.f }, { "an7_ring", 100.f },
                                       { "an7_reso", 10.f }, { "an7_cutoff", 900.f }, { "an7_fenv", 100.f } })), "extreme settings stay finite");
        }
        setP (a, "layer5_on", 1.f); setP (a, "an5_wave", (float) Analog::Organ); setP (a, "an5_release", 1.5f);
        juce::MemoryBlock m;
        a.getStateInformation (m);
        Fm6Processor b;
        b.setStateInformation (m.getData(), (int) m.getSize());
        check (juce::roundToInt (b.apvts.getRawParameterValue ("an5_wave")->load()) == Analog::Organ
               && std::abs (b.apvts.getRawParameterValue ("an5_release")->load() - 1.5f) < 0.01f, "analog settings are saved with the project");
    }

    std::printf ("%d failure(s)\n", fails);

    p.setEditLayer (1);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (2020, 627);
    ed->setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds());
    juce::File out ("/tmp/fm6_ui.png");
    out.deleteFile();
    juce::FileOutputStream fo (out);
    juce::PNGImageFormat().writeImageToStream (img, fo);
    std::printf ("snapshot %dx%d\n", img.getWidth(), img.getHeight());
    for (auto* c : ed->getChildComponent (0)->getChildren())
        if (auto* btn = dynamic_cast<juce::TextButton*> (c); btn != nullptr && btn->getButtonText() == "EFFECTS")
            btn->onClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    juce::File fxOut ("/tmp/fm6_fx.png");
    fxOut.deleteFile();
    juce::FileOutputStream fxStream (fxOut);
    juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), fxStream);
    for (auto* c : ed->getChildComponent (0)->getChildren())
        if (auto* btn = dynamic_cast<juce::TextButton*> (c); btn != nullptr && btn->getButtonText() == "EDIT")
            btn->onClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    juce::File editOut ("/tmp/fm6_edit.png");
    editOut.deleteFile();
    juce::FileOutputStream editStream (editOut);
    juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), editStream);
    setP (p, "layer4_on", 1.f); setP (p, "an5_wave", (float) Analog::Pulse25); setP (p, "an6_wave", (float) Analog::SuperSaw); setP (p, "an5_cutoff", 1200.f); setP (p, "an5_reso", 4.f); setP (p, "an4_lfo1_dest", 3.f); setP (p, "an4_lfo1_amt", 40.f);
    setP (p, "an4_cutoff", 1800.f); setP (p, "an4_fenv", 35.f); setP (p, "an4_shape", 40.f); setP (p, "layer7_on", 1.f);
    for (auto* c : ed->getChildComponent (0)->getChildren())
        if (auto* btn = dynamic_cast<juce::TextButton*> (c); btn != nullptr && btn->getButtonText() == "LAYER 4")
            btn->onClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    {
        juce::File anOut ("/tmp/fm6_analog.png");
        anOut.deleteFile();
        juce::FileOutputStream anStream (anOut);
        juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), anStream);
    }
    for (int k = 1; k < 6; ++k)          // one picture per skin
    {
        for (auto* c : ed->getChildComponent (0)->getChildren())
            if (auto* btn = dynamic_cast<juce::TextButton*> (c); btn != nullptr && btn->getButtonText() == "CHANGE SKIN")
                btn->onClick();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        juce::File skinOut ("/tmp/skin" + juce::String (k) + ".png");
        skinOut.deleteFile();
        juce::FileOutputStream skinStream (skinOut);
        juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), skinStream);
    }
    {
        juce::MemoryBlock saved;
        p.getStateInformation (saved);
        Fm6Processor r;
        r.setStateInformation (saved.getData(), (int) saved.getSize());
        const bool ok = (int) r.apvts.state.getProperty ("skin", 0) == 5;
        std::printf ("%s  chosen skin is stored with the state\n", ok ? "OK  " : "FAIL");
    }
    ed.reset();
    return fails == 0 ? 0 : 1;
}
