#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Fm6DefaultVoice.h"

using APVTS = juce::AudioProcessorValueTreeState;

static juce::AudioParameterIntAttributes semitoneAttrs()
{
    return juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                                                                           { return juce::String (v > 0 ? "+" : "") + juce::String (v); });
}

// ON / LEVEL / PAN / TRANSP of one layer (FM and analog alike)
static void addLayerMix (APVTS::ParameterLayout& layout, int l)
{
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { Fm6::layerOnId (l), 1 },
                "Layer " + juce::String (l + 1) + " On", 0, 1, l == 0 ? 1 : 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { Fm6::layerVolId (l), 1 },
                "Layer " + juce::String (l + 1) + " Level", juce::NormalisableRange<float> (-48.f, 6.f, 0.1f), 0.f));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { Fm6::layerPanId (l), 1 },
                "Layer " + juce::String (l + 1) + " Pan", -50, 50, 0,
                juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                { return v == 0 ? juce::String ("C") : juce::String (v < 0 ? "L" : "R") + juce::String (std::abs (v)); })));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { Fm6::layerTransId (l), 1 },
                "Layer " + juce::String (l + 1) + " Transpose", -24, 24, 0, semitoneAttrs()));
}

APVTS::ParameterLayout Fm6Processor::createLayout()
{
    APVTS::ParameterLayout layout;
    for (int l = 0; l < kLayers; ++l)
        for (auto& p : Fm6::table (l))
            layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { p.id, 1 }, p.name, p.min, p.max, p.def));
    for (int l = 0; l < kAllLayers; ++l)
        addLayerMix (layout, l);

    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "master", 1 }, "Master Volume",
        juce::NormalisableRange<float> (-48.f, 6.f, 0.1f), 0.f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "cutoff", 1 }, "Filter Cutoff",
        juce::NormalisableRange<float> (40.f, 20000.f, 0.f, 0.3f), 20000.f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "reso", 1 }, "Filter Resonance",
        juce::NormalisableRange<float> (0.5f, 10.f, 0.01f, 0.5f), 0.707f));
    auto fx = [&layout] (const char* id, const char* name, float mn, float mx, float def, float skew, float mul, const char* unit)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (mn, mx, 0.01f, skew), def,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([mul, unit] (float v, int) { return juce::String (v * mul, mul == 1.f && v < 20.f ? 2 : 0) + unit; })
                .withValueFromStringFunction ([mul] (const juce::String& t) { return t.getFloatValue() / mul; })));
    };
    fx ("chorus",    "Chorus",          0.f, 1.f, 0.f,   1.f, 100.f, " %");
    fx ("cho_rate",  "Chorus Rate",     0.1f, 5.f, 0.9f, 0.5f, 1.f, " Hz");
    fx ("cho_depth", "Chorus Depth",    0.f, 1.f, 0.3f,  1.f, 100.f, " %");
    fx ("cho_fb",    "Chorus Feedback", -0.9f, 0.9f, 0.f, 1.f, 100.f, " %");
    fx ("reverb",    "Reverb",          0.f, 1.f, 0.f,   1.f, 100.f, " %");
    fx ("rev_size",  "Reverb Size",     0.f, 1.f, 0.55f, 1.f, 100.f, " %");
    fx ("rev_damp",  "Reverb Damping",  0.f, 1.f, 0.5f,  1.f, 100.f, " %");
    fx ("rev_width", "Reverb Width",    0.f, 1.f, 1.f,   1.f, 100.f, " %");
    fx ("delay",     "Delay",           0.f, 1.f, 0.f,   1.f, 100.f, " %");
    fx ("dly_time",  "Delay Time",      20.f, 1500.f, 375.f, 0.5f, 1.f, " ms");
    fx ("dly_fb",    "Delay Feedback",  0.f, 0.9f, 0.35f, 1.f, 100.f, " %");
    fx ("dly_tone",  "Delay Tone",      500.f, 12000.f, 5000.f, 0.4f, 1.f, " Hz");
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "dly_pp", 1 }, "Delay Ping-Pong", 0, 1, 0));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "bend", 1 }, "Pitch Bend Range", 1, 12, 2));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "master_transpose", 1 }, "Transpose", -24, 24, 0, semitoneAttrs()));

    // ---- analog oscillators of layers 4-7
    for (int l = kLayers; l < kAllLayers; ++l)
    {
        const auto n = "Layer " + juce::String (l + 1) + " ";
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { Fm6::analogId (l, "wave"), 1 },
                    n + "Waveform", Analog::waveNames(), (int) Analog::Saw));
        auto time = [&] (const char* key, const char* name, float max, float def)
        {
            layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { Fm6::analogId (l, key), 1 }, n + name,
                juce::NormalisableRange<float> (0.002f, max, 0.001f, 0.3f), def,
                juce::AudioParameterFloatAttributes()
                    .withStringFromValueFunction ([] (float v, int) { return v < 1.f ? juce::String (juce::roundToInt (v * 1000.f)) + " ms"
                                                                                    : juce::String (v, 2) + " s"; })
                    .withValueFromStringFunction ([] (const juce::String& t)
                    { return t.containsIgnoreCase ("ms") ? t.getFloatValue() / 1000.f : t.getFloatValue(); })));
        };
        time ("attack", "Attack", 5.f, 0.005f);
        time ("decay", "Decay", 10.f, 0.5f);
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { Fm6::analogId (l, "sustain"), 1 }, n + "Sustain",
            juce::NormalisableRange<float> (0.f, 1.f, 0.01f), 0.8f,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; })
                .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 100.f; })));
        time ("release", "Release", 10.f, 0.3f);
        layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { Fm6::analogId (l, "detune"), 1 },
                    n + "Detune", -50, 50, 0,
                    juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                    { return juce::String (v > 0 ? "+" : "") + juce::String (v) + " ct"; })));
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { Fm6::analogId (l, "cutoff"), 1 }, n + "Filter Cutoff",
            juce::NormalisableRange<float> (40.f, 20000.f, 0.f, 0.3f), 20000.f,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([] (float v, int) { return v < 1000.f ? juce::String (juce::roundToInt (v)) + " Hz"
                                                                                   : juce::String (v / 1000.f, 1) + " kHz"; })
                .withValueFromStringFunction ([] (const juce::String& t)
                { return t.containsIgnoreCase ("k") ? t.getFloatValue() * 1000.f : t.getFloatValue(); })));
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { Fm6::analogId (l, "reso"), 1 }, n + "Filter Resonance",
            juce::NormalisableRange<float> (0.5f, 10.f, 0.01f, 0.5f), 0.707f,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2); })));

        // ---- modulation; every default is neutral, so earlier projects sound the same
        auto percent = [&] (const char* key, const char* name, int min)
        {
            layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { Fm6::analogId (l, key), 1 }, n + name, min, 100, 0,
                        juce::AudioParameterIntAttributes().withStringFromValueFunction ([min] (int v, int)
                        { return juce::String (min < 0 && v > 0 ? "+" : "") + juce::String (v) + " %"; })));
        };
        percent ("fenv", "Filter Env Amount", -100);
        time ("fdecay", "Filter Env Decay", 10.f, 0.4f);
        percent ("shape", "Shape / Pulse Width", -100);
        percent ("sub", "Sub Oscillator", 0);
        percent ("noise", "Noise", 0);
        percent ("unison", "Unison", 0);
        percent ("sync", "Hard Sync", 0);
        percent ("ring", "Ring Mod", 0);
        percent ("fm", "FM", 0);
        percent ("drift", "Drift", 0);
        for (int f = 1; f <= 2; ++f)
        {
            const auto id = [l, f] (const char* key) { return Fm6::analogId (l, ("lfo" + juce::String (f) + "_" + key).toRawUTF8()); };
            const auto name = n + "LFO " + juce::String (f) + " ";
            layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id ("shape"), 1 }, name + "Shape",
                        Analog::lfoShapeNames(), (int) Analog::LfoTri));
            layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id ("dest"), 1 }, name + "Destination",
                        Analog::lfoDestNames(), (int) Analog::DestOff));
            layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id ("rate"), 1 }, name + "Rate",
                juce::NormalisableRange<float> (0.05f, 30.f, 0.01f, 0.4f), f == 1 ? 5.f : 0.5f,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " Hz"; })));
            layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id ("delay"), 1 }, name + "Delay",
                juce::NormalisableRange<float> (0.f, 5.f, 0.01f, 0.5f), 0.f,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " s"; })));
            layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id ("amt"), 1 }, name + "Amount", -100, 100, 0));
        }
    }
    return layout;
}

static void defaultPatch (char out[156])
{
    std::memset (out, 0, 156);
    for (auto& p : Fm6::table())
        if (p.patchIndex >= 0)
            out[p.patchIndex] = (char) (p.id == "algorithm" ? p.def - 1 : p.def);
    const char* n = "INIT VOICE";
    for (int i = 0; i < 10; ++i) out[145 + i] = n[i];
    out[155] = 0x3f;
}

Fm6Processor::Fm6Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FM6", createLayout())
{
    for (int l = 0; l < kLayers; ++l)
    {
        for (auto& p : Fm6::table (l))
            paramPtrs[l].push_back (apvts.getRawParameterValue (p.id));
    }
    for (int l = 0; l < kAllLayers; ++l)
    {
        pLayerOn[l]  = apvts.getRawParameterValue (Fm6::layerOnId (l));
        pLayerVol[l] = apvts.getRawParameterValue (Fm6::layerVolId (l));
        pLayerPan[l] = apvts.getRawParameterValue (Fm6::layerPanId (l));
        pLayerTrans[l] = apvts.getRawParameterValue (Fm6::layerTransId (l));
    }
    for (int a = 0; a < kAnalogLayers; ++a)
    {
        auto get = [this, a] (const char* key) { return apvts.getRawParameterValue (Fm6::analogId (kLayers + a, key)); };
        pAnalog[a] = { get ("wave"), get ("attack"), get ("decay"), get ("sustain"), get ("release"), get ("detune"), get ("cutoff"), get ("reso"),
                       get ("fenv"), get ("fdecay"), get ("shape"), get ("sub"), get ("noise"), get ("unison"),
                       get ("sync"), get ("ring"), get ("fm"), get ("drift"),
                       { { get ("lfo1_shape"), get ("lfo1_dest"), get ("lfo1_rate"), get ("lfo1_delay"), get ("lfo1_amt") },
                         { get ("lfo2_shape"), get ("lfo2_dest"), get ("lfo2_rate"), get ("lfo2_delay"), get ("lfo2_amt") } } };
    }
    pMaster = apvts.getRawParameterValue ("master");
    pCutoff = apvts.getRawParameterValue ("cutoff");
    pReso   = apvts.getRawParameterValue ("reso");
    pChorus = apvts.getRawParameterValue ("chorus");
    pReverb = apvts.getRawParameterValue ("reverb");
    pChoRate  = apvts.getRawParameterValue ("cho_rate");
    pChoDepth = apvts.getRawParameterValue ("cho_depth");
    pChoFb    = apvts.getRawParameterValue ("cho_fb");
    pRevSize  = apvts.getRawParameterValue ("rev_size");
    pRevDamp  = apvts.getRawParameterValue ("rev_damp");
    pRevWidth = apvts.getRawParameterValue ("rev_width");
    pDelay    = apvts.getRawParameterValue ("delay");
    pDlyTime  = apvts.getRawParameterValue ("dly_time");
    pDlyFb    = apvts.getRawParameterValue ("dly_fb");
    pDlyTone  = apvts.getRawParameterValue ("dly_tone");
    pDlyPP    = apvts.getRawParameterValue ("dly_pp");
    pBend   = apvts.getRawParameterValue ("bend");
    pMasterTranspose = apvts.getRawParameterValue ("master_transpose");

    char init[156]; defaultPatch (init);
    for (auto& v : bank) Fm6Patch::pack (init, v);
    std::memcpy (bank[0], kFactoryVoice1, 128);
    for (int l = 0; l < kLayers; ++l) loadVoiceInto (l, 0);
}

void Fm6Processor::buildPatch (int layer, char out[156]) const
{
    std::memset (out, 0, 156);
    const auto& tab = Fm6::table (layer);
    for (size_t i = 0; i < tab.size(); ++i)
    {
        const auto& p = tab[i];
        if (p.patchIndex < 0) continue;
        int v = juce::roundToInt (paramPtrs[layer][i]->load());
        if (Fm6::baseId (p.id) == "algorithm") --v;
        out[p.patchIndex] = (char) juce::jlimit (0, 99, v);
    }
    for (int i = 0; i < 10; ++i)
        out[145 + i] = i < editName[layer].length() ? (char) editName[layer][i] : ' ';
    out[155] = 0x3f;
}

void Fm6Processor::applyPatchToParams (int layer, const char patch[156])
{
    for (auto& p : Fm6::table (layer))
    {
        int v = p.patchIndex >= 0 ? (int) (unsigned char) patch[p.patchIndex] : 1;  // op on = 1
        if (Fm6::baseId (p.id) == "algorithm") ++v;
        v = juce::jlimit (p.min, p.max, v);
        if (auto* prm = apvts.getParameter (p.id))
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v));
    }
}

juce::String Fm6Processor::voiceName (int i) const
{
    char n[11] {};
    for (int k = 0; k < 10; ++k) { char c = (char) bank[juce::jlimit (0, 31, i)][118 + k]; n[k] = (c >= 32 && c < 127) ? c : ' '; }
    return juce::String (n).trimEnd();
}

void Fm6Processor::loadVoiceInto (int layer, int index)
{
    index = juce::jlimit (0, 31, index);
    char patch[156];
    Fm6Patch::unpack (bank[index], patch);
    applyPatchToParams (layer, patch);
    editName[layer] = voiceName (index);
    currentVoice[layer] = index;
}

void Fm6Processor::loadVoice (int index) { loadVoiceInto (editLayer.load(), index); }

void Fm6Processor::storeVoice (int index)
{
    const int layer = editLayer.load();
    index = juce::jlimit (0, 31, index);
    char patch[156];
    buildPatch (layer, patch);
    Fm6Patch::pack (patch, bank[index]);
    currentVoice[layer] = index;
}

void Fm6Processor::initVoice()
{
    char patch[156]; defaultPatch (patch);
    applyPatchToParams (editLayer.load(), patch);
    editName[editLayer.load()] = "INIT VOICE";
}

bool Fm6Processor::loadSysex (const juce::File& f)
{
    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb)) return false;
    auto* d = (const unsigned char*) mb.getData();
    if (mb.getSize() >= 4104 && d[0] == 0xF0 && d[1] == 0x43 && d[3] == 0x09)
        std::memcpy (bank, d + 6, 4096);
    else if (mb.getSize() == 4096)
        std::memcpy (bank, d, 4096);
    else
        return false;
    loadVoice (currentVoice[editLayer.load()]);
    return true;
}

bool Fm6Processor::saveSysex (const juce::File& f) const
{
    juce::MemoryBlock mb (4104, true);
    auto* d = (unsigned char*) mb.getData();
    const unsigned char hdr[6] = { 0xF0, 0x43, 0x00, 0x09, 0x20, 0x00 };
    std::memcpy (d, hdr, 6);
    std::memcpy (d + 6, bank, 4096);
    int sum = 0;
    for (int i = 0; i < 4096; ++i) sum += d[6 + i];
    d[4102] = (unsigned char) ((-sum) & 0x7f);
    d[4103] = 0xF7;
    return f.replaceWithData (mb.getData(), mb.getSize());
}

void Fm6Processor::prepareToPlay (double sr, int blockSize)
{
    Fm6Engine::initTables (sr);
    juce::dsp::ProcessSpec st    { sr, (juce::uint32) blockSize, 2 };
    filter.prepare (st);   // the filter now runs on the stereo mix (layers are panned before it)
    filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    chorus.prepare (st);
    chorus.setRate (0.9f); chorus.setDepth (0.3f); chorus.setCentreDelay (8.f); chorus.setFeedback (0.f);
    reverb.setSampleRate (sr);
    delayLine.setMaximumDelayInSamples ((int) (sr * 1.6) + 4);
    delayLine.prepare (st);
    delaySamples.reset (sr, 0.15);                  // glide when the time knob moves (no clicks)
    delaySamples.setCurrentAndTargetValue ((float) (pDlyTime->load() * 0.001 * sr));
    delayMix.reset (sr, 0.02);
    delayMix.setCurrentAndTargetValue (pDelay->load());
    delayLp[0] = delayLp[1] = 0.f;
    delayActive = false;
    layerTmp.setSize (1, blockSize);
    for (auto& e : engine) e.allNotesOff();
    for (auto& a : analog) a.prepare (sr);
}

void Fm6Processor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        for (int l = 0; l < kLayers; ++l)                      // only layers that are switched on get new notes
            if (pLayerOn[l]->load() > 0.5f) engine[l].noteOn (m.getNoteNumber(), m.getVelocity());
        for (int a = 0; a < kAnalogLayers; ++a)
            if (pLayerOn[kLayers + a]->load() > 0.5f) analog[a].noteOn (m.getNoteNumber(), m.getVelocity());
    }
    else if (m.isNoteOff())
    {
        for (auto& e : engine) e.noteOff (m.getNoteNumber());
        for (auto& a : analog) a.noteOff (m.getNoteNumber());
    }
    else if (m.isPitchWheel())     pitchBend = m.getPitchWheelValue();
    else if (m.isControllerOfType (64))
    {
        for (auto& e : engine) e.sustainPedal (m.getControllerValue() >= 64);
        for (auto& a : analog) a.sustainPedal (m.getControllerValue() >= 64);
    }
    else if (m.isControllerOfType (1))   modWheel = m.getControllerValue();
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        for (auto& e : engine) e.allNotesOff();
        for (auto& a : analog) a.allNotesOff();
    }
}

void Fm6Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (layerTmp.getNumSamples() < n) layerTmp.setSize (1, n, false, false, true);
    buffer.clear();

    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    // per-layer voice (patch), pitch bend and level for this block
    float gainToL[kAllLayers], gainToR[kAllLayers];
    const int mw = modWheel.load();
    for (int l = 0; l < kLayers; ++l)
    {
        char patch[156];
        buildPatch (l, patch);
        if (mw > 0) patch[139] = (char) juce::jmax ((int) patch[139], mw * 99 / 127);   // mod wheel -> LFO pitch depth
        engine[l].setPatch (patch);
        engine[l].setPitchBend (pitchBend.load(), pBend->load());

    }
    for (int a = 0; a < kAnalogLayers; ++a)
    {
        const auto& p = pAnalog[a];
        Analog::Params q;
        q.wave = juce::roundToInt (p.wave->load());
        q.attack = p.attack->load(); q.decay = p.decay->load(); q.sustain = p.sustain->load(); q.release = p.release->load();
        q.detuneCents = p.detune->load(); q.cutoff = p.cutoff->load(); q.resonance = p.reso->load();
        q.filterEnv = p.fenv->load() * 0.01f; q.filterDecay = p.fdecay->load();
        q.shape = p.shape->load() * 0.01f;
        q.sub = p.sub->load() * 0.01f; q.noise = p.noise->load() * 0.01f; q.unison = p.unison->load() * 0.01f;
        q.sync = p.sync->load() * 0.01f; q.ring = p.ring->load() * 0.01f; q.fm = p.fm->load() * 0.01f; q.drift = p.drift->load() * 0.01f;
        for (int f = 0; f < 2; ++f)
            q.lfo[f] = { juce::roundToInt (p.lfo[f].shape->load()), juce::roundToInt (p.lfo[f].dest->load()),
                         p.lfo[f].rate->load(), p.lfo[f].delay->load(), p.lfo[f].amt->load() * 0.01f };
        analog[a].setParams (q);
        analog[a].setPitchBend (pitchBend.load(), pBend->load());
        analog[a].setVibrato ((float) mw / 127.f * 0.5f);          // mod wheel -> up to half a semitone of vibrato
    }

    for (int l = 0; l < kAllLayers; ++l)
    {
        const bool on = pLayerOn[l]->load() > 0.5f;
        // transpose of new notes = master transpose + layer transpose (+ the FM voice's own transpose inside the engine)
        const int transpose = juce::roundToInt (pMasterTranspose->load() + pLayerTrans[l]->load());
        if (l < kLayers)
        {
            if (prevOn[l] && ! on) engine[l].allNotesOff();        // layer switched off: release its notes
            engine[l].setTranspose (transpose);
        }
        else
        {
            if (prevOn[l] && ! on) analog[l - kLayers].allNotesOff();
            analog[l - kLayers].setTranspose (transpose);
        }
        prevOn[l] = on;

        // level x pan. Balance-style law: the centre keeps the old unity gain, panning only turns the far side down.
        const float pan = pLayerPan[l]->load() / 50.f;                      // -1 (left) .. +1 (right)
        const float g = on ? juce::Decibels::decibelsToGain (pLayerVol[l]->load()) : 0.f;
        gainToL[l] = g * (pan > 0.f ? 1.f - pan : 1.f);
        gainToR[l] = g * (pan < 0.f ? 1.f + pan : 1.f);
    }

    float* tmp = layerTmp.getWritePointer (0);

    auto renderLayers = [&] (int start, int len)
    {
        const float f0 = (float) start / (float) n, f1 = (float) (start + len) / (float) n;
        for (int l = 0; l < kAllLayers; ++l)
        {
            if (l < kLayers) engine[l].render (tmp, len);
            else             analog[l - kLayers].render (tmp, len);
            const float l0 = prevGainL[l] + (gainToL[l] - prevGainL[l]) * f0, l1 = prevGainL[l] + (gainToL[l] - prevGainL[l]) * f1;
            const float r0 = prevGainR[l] + (gainToR[l] - prevGainR[l]) * f0, r1 = prevGainR[l] + (gainToR[l] - prevGainR[l]) * f1;
            if (l0 != 0.f || l1 != 0.f) buffer.addFromWithRamp (0, start, tmp, len, l0, l1);
            if (r0 != 0.f || r1 != 0.f) buffer.addFromWithRamp (1, start, tmp, len, r0, r1);
        }
    };

    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (pos, n, meta.samplePosition);
        if (t > pos) { renderLayers (pos, t - pos); pos = t; }
        handleMidi (meta.getMessage());
    }
    if (pos < n) renderLayers (pos, n - pos);
    for (int l = 0; l < kAllLayers; ++l) { prevGainL[l] = gainToL[l]; prevGainR[l] = gainToR[l]; }

    // extras: filter -> volume (stereo) -> chorus -> delay -> reverb
    filter.setCutoffFrequency (juce::jlimit (20.f, (float) getSampleRate() * 0.45f, pCutoff->load()));
    filter.setResonance (pReso->load());
    juce::dsp::AudioBlock<float> fullBlock (buffer);
    filter.process (juce::dsp::ProcessContextReplacing<float> (fullBlock));
    buffer.applyGain (juce::Decibels::decibelsToGain (pMaster->load()));

    if (const float c = pChorus->load(); c > 0.001f)
    {
        chorus.setMix (c);
        chorus.setRate (pChoRate->load()); chorus.setDepth (pChoDepth->load()); chorus.setFeedback (pChoFb->load());
        juce::dsp::AudioBlock<float> block (buffer);
        chorus.process (juce::dsp::ProcessContextReplacing<float> (block));
    }
    processDelay (buffer);
    if (const float r = pReverb->load(); r > 0.001f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = pRevSize->load(); rp.damping = pRevDamp->load(); rp.wetLevel = r * 0.45f; rp.dryLevel = 1.f - r * 0.25f; rp.width = pRevWidth->load();
        reverb.setParameters (rp);
        reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    }
}

// Stereo feedback delay with a low-pass in the feedback path; ping-pong bounces the echoes left / right.
void Fm6Processor::processDelay (juce::AudioBuffer<float>& buffer)
{
    const float mix = pDelay->load();
    delayMix.setTargetValue (mix);
    if (mix <= 0.001f && ! delayMix.isSmoothing())
    {
        if (delayActive) { delayLine.reset(); delayLp[0] = delayLp[1] = 0.f; delayActive = false; }
        return;
    }
    const float sr = (float) getSampleRate();
    delaySamples.setTargetValue (pDlyTime->load() * 0.001f * sr);
    if (! delayActive) { delaySamples.setCurrentAndTargetValue (delaySamples.getTargetValue()); delayActive = true; }
    const float fb = pDlyFb->load();
    const float k = 1.f - std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (pDlyTone->load(), sr * 0.45f) / sr);
    const bool pingPong = pDlyPP->load() > 0.5f;
    float* out[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const float d = delaySamples.getNextValue(), m = delayMix.getNextValue();
        float wet[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            wet[ch] = delayLine.popSample (ch, d);
            delayLp[ch] += k * (wet[ch] - delayLp[ch]);
        }
        if (pingPong)
        {
            delayLine.pushSample (0, 0.5f * (out[0][i] + out[1][i]) + fb * delayLp[1]);
            delayLine.pushSample (1, fb * delayLp[0]);
        }
        else
            for (int ch = 0; ch < 2; ++ch) delayLine.pushSample (ch, out[ch][i] + fb * delayLp[ch]);
        for (int ch = 0; ch < 2; ++ch) out[ch][i] += m * wet[ch];
    }
}

juce::AudioProcessorEditor* Fm6Processor::createEditor() { return new Fm6Editor (*this); }

static juce::String layerKey (const char* base, int l) { return l == 0 ? juce::String (base) : juce::String (base) + juce::String (l + 1); }

void Fm6Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("bank", juce::Base64::toBase64 (bank, sizeof (bank)), nullptr);
    for (int l = 0; l < kLayers; ++l)
    {
        state.setProperty (layerKey ("editName", l), editName[l], nullptr);
        state.setProperty (layerKey ("voice", l), currentVoice[l], nullptr);
    }
    state.setProperty ("editLayer", editLayer.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void Fm6Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto vt = juce::ValueTree::fromXml (*xml);
    if (! vt.isValid()) return;
    juce::MemoryOutputStream mo;
    if (juce::Base64::convertFromBase64 (mo, vt.getProperty ("bank").toString()) && mo.getDataSize() == sizeof (bank))
        std::memcpy (bank, mo.getData(), sizeof (bank));
    for (int l = 0; l < kLayers; ++l)
    {
        editName[l] = vt.getProperty (layerKey ("editName", l), "INIT VOICE").toString();
        currentVoice[l] = juce::jlimit (0, 31, (int) vt.getProperty (layerKey ("voice", l), 0));
    }
    editLayer = juce::jlimit (0, kLayers - 1, (int) vt.getProperty ("editLayer", 0));
    apvts.replaceState (vt);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Fm6Processor(); }
