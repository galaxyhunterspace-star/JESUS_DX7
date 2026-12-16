#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cstdint>

// Polyphonic "analog" voice used by layers 4-7: oscillator (+ sub, noise, unison, sync, ring, FM, drift),
// its own low-pass with a decay envelope, ADSR amplifier and two LFOs.
// Periodic waves are band-limited wavetables (one table per octave), so high notes do not alias.
namespace Analog
{
    enum Wave { Sine, Triangle, Saw, Square, Pulse25, Pulse10, Pwm, SuperSaw, Trapezoid,
                HalfSine, FullSine, Organ, WhiteNoise, PinkNoise, kNumWaves };

    juce::StringArray waveNames();
    float idealSample (int wave, float phase, float shape = 0.f);   // phase 0..1, for the picture on the panel
    juce::StringArray lfoShapeNames();
    juce::StringArray lfoDestNames();
    enum LfoShape { LfoTri, LfoSine, LfoSawUp, LfoSawDown, LfoSquare, LfoStep, LfoSmooth, kNumLfoShapes };
    enum LfoDest { DestOff, DestPitch, DestShape, DestCutoff, DestAmp, DestSync, DestFm, DestRing, DestSub, DestNoise, kNumDests };

    struct LfoParams
    {
        int shape = LfoTri, dest = DestOff;
        float rate = 5.f, delay = 0.f, amount = 0.f;     // Hz, fade-in seconds, -1..1
    };

    struct Params
    {
        int wave = Saw;
        float attack = 0.005f, decay = 0.3f, sustain = 0.8f, release = 0.3f;   // seconds, sustain 0..1
        float detuneCents = 0.f;
        float cutoff = 20000.f, resonance = 0.707f;                             // this layer's own low-pass
        float filterEnv = 0.f, filterDecay = 0.4f;                              // -1..1, seconds
        float shape = 0.f;                                                      // -1..1: pulse width / phase shaping
        float sub = 0.f, noise = 0.f, unison = 0.f, sync = 0.f, ring = 0.f, fm = 0.f, drift = 0.f;   // 0..1
        LfoParams lfo[2];
    };

    class Engine
    {
    public:
        void prepare (double sampleRate);
        void setParams (const Params& p) { params = p; }
        void setPitchBend (int value14bit, float rangeSemitones);
        void setVibrato (float semitones) { vibratoDepth = semitones; }
        void setTranspose (int semitones) { transpose = semitones; }   // applies to new notes
        void noteOn (int note, int velocity);
        void noteOff (int note);
        void sustainPedal (bool down);
        void allNotesOff();
        void render (float* out, int numSamples);                     // mono, overwrites

    private:
        static constexpr int kVoices = 16, kSaws = 7, kCopies = 3, kChunk = 16;
        enum Stage { Idle, Attack, Decay, Release };

        struct Lfo { double phase = 0.0; float held = 0.f, next = 0.f; };

        struct Voice
        {
            int midiNote = -1, sounding = 60;
            Stage stage = Idle;
            bool keyDown = false, sustained = false;
            float env = 0.f, gain = 0.f, fenv = 0.f;
            double phase[kCopies] {}, fmPhase[kCopies] {}, saw[kSaws] {}, subPhase = 0.0, ringPhase = 0.0, age_s = 0.0;
            float pink[3] {};
            float ic1 = 0.f, ic2 = 0.f;                        // filter state
            float drift = 0.f, driftTarget = 0.f, driftClock = 0.f;
            Lfo lfo[2];
            uint64_t age = 0;
        };

        float lfoValue (Lfo&, const LfoParams&, int numSamples);
        void release (Voice&);

        Voice voices[kVoices];
        Params params;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoffSmooth { 20000.f };
        juce::Random random;
        double sr = 44100.0, lfoPhase = 0.0, pwmPhase = 0.0;
        float bend = 0.f, vibratoDepth = 0.f;
        int transpose = 0;
        bool sustain = false;
        uint64_t counter = 0;
    };
}
