// Optional developer test: audio smoke test for the 3 layers + PNG snapshot of the editor.
#include "PluginProcessor.h"
#include <cstdio>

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

    // state round trip
    setP (p, "layer1_on", 1.f); setP (p, "layer2_on", 1.f);
    juce::MemoryBlock mb;
    p.getStateInformation (mb);
    Fm6Processor q;
    q.setStateInformation (mb.getData(), (int) mb.getSize());
    check (q.apvts.getRawParameterValue ("layer2_on")->load() > 0.5f
           && juce::roundToInt (q.apvts.getRawParameterValue ("l2_algorithm")->load()) == 7, "state restores layers and parameters");
    check (q.getEditLayer() == 1 && q.getCurrentVoice() == 1, "state restores edit layer and voice");

    std::printf ("%d failure(s)\n", fails);

    p.setEditLayer (1);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (1948, 627);
    ed->setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds());
    juce::File out ("/tmp/fm6_ui.png");
    out.deleteFile();
    juce::FileOutputStream fo (out);
    juce::PNGImageFormat().writeImageToStream (img, fo);
    std::printf ("snapshot %dx%d\n", img.getWidth(), img.getHeight());
    ed.reset();
    return fails == 0 ? 0 : 1;
}
