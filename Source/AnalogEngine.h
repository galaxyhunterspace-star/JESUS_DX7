#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cstdint>

// Polyphonic single-oscillator "analog" voice used by layers 4-6.
// Periodic waves are band-limited wavetables (one table per octave), so high notes do not alias.
namespace Analog
{
    enum Wave { Sine, Triangle, Saw, Square, Pulse25, Pulse10, Pwm, SuperSaw, Trapezoid,
                HalfSine, FullSine, Organ, WhiteNoise, PinkNoise, kNumWaves };

    juce::StringArray waveNames();
    float idealSample (int wave, float phase);   // phase 0..1, for the picture on the panel

    struct Params
    {
        int wave = Saw;
        float attack = 0.005f, decay = 0.3f, sustain = 0.8f, release = 0.3f;   // seconds, sustain 0..1
        float detuneCents = 0.f;
        float cutoff = 20000.f, resonance = 0.707f;                             // this layer's own low-pass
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
        static constexpr int kVoices = 16, kSaws = 7, kChunk = 32;
        enum Stage { Idle, Attack, Decay, Release };

        struct Voice
        {
            int midiNote = -1, sounding = 60;
            Stage stage = Idle;
            bool keyDown = false, sustained = false;
            float env = 0.f, gain = 0.f;
            double phase = 0.0, saw[kSaws] {};
            float pink[3] {};
            uint64_t age = 0;
        };

        void release (Voice&);

        Voice voices[kVoices];
        Params params;
        juce::dsp::StateVariableTPTFilter<float> filter;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoffSmooth { 20000.f };
        juce::Random random;
        double sr = 44100.0, lfoPhase = 0.0, pwmPhase = 0.0;
        float bend = 0.f, vibratoDepth = 0.f;
        int transpose = 0;
        bool sustain = false;
        uint64_t counter = 0;
    };
}
