#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Fm6Params.h"
#include "Fm6Engine.h"
#include "AnalogEngine.h"

class Fm6Processor : public juce::AudioProcessor
{
public:
    static constexpr int kLayers = 3;                              // FM layers 1-3
    static constexpr int kAnalogLayers = 4;                        // analog layers 4-7
    static constexpr int kAllLayers = kLayers + kAnalogLayers;

    Fm6Processor();
    ~Fm6Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "GH7"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 32; }
    int getCurrentProgram() override { return currentVoice[editLayer.load()]; }
    void setCurrentProgram (int i) override { loadVoice (i); }
    const juce::String getProgramName (int i) override { return voiceName (i); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- layers: the editor edits one layer at a time ("edit layer"); all voice functions below act on it ----
    int getEditLayer() const { return editLayer.load(); }
    void setEditLayer (int l) { editLayer = juce::jlimit (0, kLayers - 1, l); }

    // ---- voice bank (32 voices, packed DX7 format; shared by all layers) ----
    juce::String voiceName (int index) const;
    void loadVoice (int index);                 // bank -> parameters of the edit layer
    void storeVoice (int index);                // parameters of the edit layer -> bank
    void initVoice();
    bool loadSysex (const juce::File& f);
    bool saveSysex (const juce::File& f) const;
    juce::String getEditName() const { return editName[editLayer.load()]; }
    void setEditName (const juce::String& s) { editName[editLayer.load()] = s.substring (0, 10); }
    int getCurrentVoice() const { return currentVoice[editLayer.load()]; }

    // ---- on-screen controls ----
    juce::MidiKeyboardState keyboardState;
    std::atomic<int> pitchBend { 0x2000 }, modWheel { 0 };

    juce::AudioProcessorValueTreeState apvts;

private:
    void buildPatch (int layer, char out[156]) const;
    void applyPatchToParams (int layer, const char patch[156]);
    void loadVoiceInto (int layer, int index);
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidi (const juce::MidiMessage&);
    void processDelay (juce::AudioBuffer<float>&);

    Fm6Engine engine[kLayers];
    Analog::Engine analog[kAnalogLayers];
    struct AnalogPtrs { std::atomic<float> *wave {}, *attack {}, *decay {}, *sustain {}, *release {}, *detune {}, *cutoff {}, *reso {},
                               *fenv {}, *fdecay {}, *shape {}, *sub {}, *noise {}, *unison {}, *sync {}, *ring {}, *fm {}, *drift {};
                        struct { std::atomic<float> *shape {}, *dest {}, *rate {}, *delay {}, *amt {}; } lfo[2]; };
    AnalogPtrs pAnalog[kAnalogLayers];
    std::vector<std::atomic<float>*> paramPtrs[kLayers];
    std::atomic<float> *pMaster {}, *pCutoff {}, *pReso {}, *pChorus {}, *pReverb {}, *pBend {};
    std::atomic<float> *pLayerOn[kAllLayers] {}, *pLayerVol[kAllLayers] {}, *pLayerPan[kAllLayers] {}, *pLayerTrans[kAllLayers] {};
    std::atomic<float> *pMasterTranspose {};
    std::atomic<float> *pChoRate {}, *pChoDepth {}, *pChoFb {}, *pRevSize {}, *pRevDamp {}, *pRevWidth {};
    std::atomic<float> *pDelay {}, *pDlyTime {}, *pDlyFb {}, *pDlyTone {}, *pDlyPP {};

    unsigned char bank[32][128] {};
    juce::String editName[kLayers] { "INIT VOICE", "INIT VOICE", "INIT VOICE" };
    int currentVoice[kLayers] { 0, 0, 0 };
    std::atomic<int> editLayer { 0 };
    float prevGainL[kAllLayers] { 1.f }, prevGainR[kAllLayers] { 1.f };   // layer level x pan, per channel
    bool prevOn[kAllLayers] { true };

    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::dsp::Chorus<float> chorus;
    juce::Reverb reverb;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine;
    juce::SmoothedValue<float> delaySamples, delayMix;
    float delayLp[2] {};
    bool delayActive = false;
    juce::AudioBuffer<float> layerTmp;   // one layer rendered in mono, then mixed into the stereo output with level and pan

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Fm6Processor)
};
