#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Fm6DefaultVoice.h"

using APVTS = juce::AudioProcessorValueTreeState;

static juce::AudioParameterIntAttributes semitoneAttrs()
{
    return juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                                                                           { return juce::String (v > 0 ? "+" : "") + juce::String (v); });
}

APVTS::ParameterLayout Fm6Processor::createLayout()
{
    APVTS::ParameterLayout layout;
    for (int l = 0; l < kLayers; ++l)
        for (auto& p : Fm6::table (l))
            layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { p.id, 1 }, p.name, p.min, p.max, p.def));
    for (int l = 0; l < kLayers; ++l)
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

    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "master", 1 }, "Master Volume",
        juce::NormalisableRange<float> (-48.f, 6.f, 0.1f), 0.f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "cutoff", 1 }, "Filter Cutoff",
        juce::NormalisableRange<float> (40.f, 20000.f, 0.f, 0.3f), 20000.f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "reso", 1 }, "Filter Resonance",
        juce::NormalisableRange<float> (0.5f, 10.f, 0.01f, 0.5f), 0.707f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "chorus", 1 }, "Chorus",
        juce::NormalisableRange<float> (0.f, 1.f, 0.01f), 0.f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "reverb", 1 }, "Reverb",
        juce::NormalisableRange<float> (0.f, 1.f, 0.01f), 0.f));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "bend", 1 }, "Pitch Bend Range", 1, 12, 2));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "master_transpose", 1 }, "Transpose", -24, 24, 0, semitoneAttrs()));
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
        pLayerOn[l]  = apvts.getRawParameterValue (Fm6::layerOnId (l));
        pLayerVol[l] = apvts.getRawParameterValue (Fm6::layerVolId (l));
        pLayerPan[l] = apvts.getRawParameterValue (Fm6::layerPanId (l));
        pLayerTrans[l] = apvts.getRawParameterValue (Fm6::layerTransId (l));
    }
    pMaster = apvts.getRawParameterValue ("master");
    pCutoff = apvts.getRawParameterValue ("cutoff");
    pReso   = apvts.getRawParameterValue ("reso");
    pChorus = apvts.getRawParameterValue ("chorus");
    pReverb = apvts.getRawParameterValue ("reverb");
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
    layerTmp.setSize (1, blockSize);
    for (auto& e : engine) e.allNotesOff();
}

void Fm6Processor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        for (int l = 0; l < kLayers; ++l)                      // only layers that are switched on get new notes
            if (pLayerOn[l]->load() > 0.5f) engine[l].noteOn (m.getNoteNumber(), m.getVelocity());
    }
    else if (m.isNoteOff())        for (auto& e : engine) e.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())     pitchBend = m.getPitchWheelValue();
    else if (m.isControllerOfType (64))  for (auto& e : engine) e.sustainPedal (m.getControllerValue() >= 64);
    else if (m.isControllerOfType (1))   modWheel = m.getControllerValue();
    else if (m.isAllNotesOff() || m.isAllSoundOff()) for (auto& e : engine) e.allNotesOff();
}

void Fm6Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (layerTmp.getNumSamples() < n) layerTmp.setSize (1, n, false, false, true);
    buffer.clear();

    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    // per-layer voice (patch), pitch bend and level for this block
    float gainToL[kLayers], gainToR[kLayers];
    const int mw = modWheel.load();
    for (int l = 0; l < kLayers; ++l)
    {
        char patch[156];
        buildPatch (l, patch);
        if (mw > 0) patch[139] = (char) juce::jmax ((int) patch[139], mw * 99 / 127);   // mod wheel -> LFO pitch depth
        engine[l].setPatch (patch);
        engine[l].setPitchBend (pitchBend.load(), pBend->load());

        const bool on = pLayerOn[l]->load() > 0.5f;
        if (prevOn[l] && ! on) engine[l].allNotesOff();            // layer switched off: release its notes
        prevOn[l] = on;
        // transpose of new notes = master transpose + layer transpose (+ the voice's own transpose inside the engine)
        engine[l].setTranspose (juce::roundToInt (pMasterTranspose->load() + pLayerTrans[l]->load()));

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
        for (int l = 0; l < kLayers; ++l)
        {
            engine[l].render (tmp, len);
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
    for (int l = 0; l < kLayers; ++l) { prevGainL[l] = gainToL[l]; prevGainR[l] = gainToR[l]; }

    // extras: filter -> volume (stereo) -> chorus -> reverb
    filter.setCutoffFrequency (juce::jlimit (20.f, (float) getSampleRate() * 0.45f, pCutoff->load()));
    filter.setResonance (pReso->load());
    juce::dsp::AudioBlock<float> fullBlock (buffer);
    filter.process (juce::dsp::ProcessContextReplacing<float> (fullBlock));
    buffer.applyGain (juce::Decibels::decibelsToGain (pMaster->load()));

    if (const float c = pChorus->load(); c > 0.001f)
    {
        chorus.setMix (c);
        juce::dsp::AudioBlock<float> block (buffer);
        chorus.process (juce::dsp::ProcessContextReplacing<float> (block));
    }
    if (const float r = pReverb->load(); r > 0.001f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.55f; rp.damping = 0.5f; rp.wetLevel = r * 0.45f; rp.dryLevel = 1.f - r * 0.25f; rp.width = 1.f;
        reverb.setParameters (rp);
        reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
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
