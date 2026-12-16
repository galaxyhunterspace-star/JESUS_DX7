#include "AnalogEngine.h"
#include <array>
#include <cmath>
#include <vector>

namespace Analog
{
namespace
{
    constexpr int kOrder = 11, kSize = 1 << kOrder, kLevels = 10;   // level L keeps (kSize / 2) >> L harmonics
    constexpr float kPi = juce::MathConstants<float>::pi, kTwoPi = juce::MathConstants<float>::twoPi;
    constexpr float kOutput = 0.25f;                                // one voice at full velocity

    float sineAt (float p) { return std::sin (kTwoPi * p); }

    // one band-limited table set per shape; the pulse waves are built from two saws
    enum Shape { ShSine, ShTriangle, ShSaw, ShTrapezoid, ShHalfSine, ShFullSine, ShOrgan, kShapes };

    float shapeAt (int shape, float p)
    {
        const float tri = p < 0.25f ? 4.f * p : (p < 0.75f ? 2.f - 4.f * p : 4.f * p - 4.f);
        switch (shape)
        {
            case ShSine:      return sineAt (p);
            case ShTriangle:  return tri;
            case ShSaw:       return 2.f * p - 1.f;
            case ShTrapezoid: return juce::jlimit (-1.f, 1.f, 2.5f * tri);
            case ShHalfSine:  return 2.f * (juce::jmax (0.f, sineAt (p)) - 1.f / kPi);
            case ShFullSine:  return 2.f * (std::abs (sineAt (p * 0.5f)) - 2.f / kPi);
            case ShOrgan:     return (sineAt (p) + 0.6f * sineAt (2 * p) + 0.45f * sineAt (3 * p)
                                      + 0.3f * sineAt (4 * p) + 0.25f * sineAt (6 * p) + 0.2f * sineAt (8 * p)) / 1.9f;
            default:          return 0.f;
        }
    }

    struct Tables
    {
        using Table = std::array<float, kSize + 1>;
        std::vector<Table> data;

        Tables() : data ((size_t) (kShapes * kLevels))
        {
            juce::dsp::FFT fft (kOrder);
            std::vector<float> spectrum (2 * kSize), work (2 * kSize);
            for (int s = 0; s < kShapes; ++s)
            {
                std::fill (spectrum.begin(), spectrum.end(), 0.f);
                for (int i = 0; i < kSize; ++i) spectrum[(size_t) i] = shapeAt (s, (float) i / kSize);
                fft.performRealOnlyForwardTransform (spectrum.data());
                for (int l = 0; l < kLevels; ++l)
                {
                    work = spectrum;
                    const int keep = juce::jmin ((kSize / 2) >> l, kSize / 2 - 1);
                    work[0] = work[1] = 0.f;                                   // no DC
                    for (int bin = 1; bin < kSize; ++bin)
                        if (juce::jmin (bin, kSize - bin) > keep)
                            work[(size_t) (2 * bin)] = work[(size_t) (2 * bin + 1)] = 0.f;
                    fft.performRealOnlyInverseTransform (work.data());
                    auto& t = data[(size_t) (s * kLevels + l)];
                    for (int i = 0; i < kSize; ++i) t[(size_t) i] = work[(size_t) i];
                    t[kSize] = t[0];
                }
            }
        }

        // richest table whose top harmonic stays below Nyquist for this phase increment
        const Table& get (int shape, double inc) const
        {
            int l = 0;
            while (l < kLevels - 1 && ((kSize / 2) >> l) * inc > 0.5) ++l;
            return data[(size_t) (shape * kLevels + l)];
        }
    };

    const Tables& tables() { static const Tables t; return t; }

    float read (const Tables::Table& t, double phase)
    {
        const double x = phase * kSize;
        const int i = juce::jlimit (0, kSize - 1, (int) x);
        const float f = (float) (x - i);
        return t[(size_t) i] + f * (t[(size_t) i + 1] - t[(size_t) i]);
    }

    double wrap (double p) { return p - std::floor (p); }

    constexpr double kSawDetune[7] = { -0.1100, -0.0629, -0.0195, 0.0, 0.0199, 0.0622, 0.1075 };   // fraction of a semitone x 2.5
}

juce::StringArray waveNames()
{
    return { "Sine", "Triangle", "Saw", "Square", "Pulse 25%", "Pulse 10%", "PWM", "Super Saw", "Trapezoid",
             "Half Sine", "Full-wave Sine", "Organ", "White Noise", "Pink Noise" };
}

float idealSample (int wave, float p)
{
    const auto pulse = [p] (float w) { return p < w ? 1.f : -1.f; };
    switch (wave)
    {
        case Sine:      return shapeAt (ShSine, p);
        case Triangle:  return shapeAt (ShTriangle, p);
        case Saw:       return shapeAt (ShSaw, p);
        case Square:    return pulse (0.5f);
        case Pulse25:   return pulse (0.25f);
        case Pulse10:   return pulse (0.1f);
        case Pwm:       return pulse (0.35f);
        case SuperSaw:  return 0.4f * (shapeAt (ShSaw, p) + shapeAt (ShSaw, (float) wrap (p * 1.08 + 0.3))
                                       + shapeAt (ShSaw, (float) wrap (p * 0.92 + 0.65)));
        case Trapezoid: return shapeAt (ShTrapezoid, p);
        case HalfSine:  return shapeAt (ShHalfSine, p) * 0.7f;
        case FullSine:  return shapeAt (ShFullSine, p) * 0.75f;
        case Organ:     return shapeAt (ShOrgan, p);
        default:
        {
            const float n = std::sin (p * 5417.3f + 1.7f) * 4375.85f;               // fixed "random" picture
            return (2.f * (n - std::floor (n)) - 1.f) * (wave == PinkNoise ? 0.55f : 1.f);
        }
    }
}

void Engine::prepare (double sampleRate)
{
    sr = sampleRate;
    tables();                                   // build the wavetables off the audio thread
    filter.prepare ({ sampleRate, (juce::uint32) kChunk, 1 });
    filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    cutoffSmooth.reset (sampleRate, 0.02);      // no zipper noise when the knob moves
    cutoffSmooth.setCurrentAndTargetValue (params.cutoff);
    for (auto& v : voices) v = Voice();
    sustain = false;
    lfoPhase = pwmPhase = 0.0;
}

void Engine::setPitchBend (int v14, float rangeSemis) { bend = (float) (v14 - 0x2000) / 8192.f * rangeSemis; }

void Engine::noteOn (int note, int velocity)
{
    int best = -1;
    for (int i = 0; i < kVoices && best < 0; ++i)
        if (voices[i].stage == Idle) best = i;
    if (best < 0)                                               // steal: oldest released voice, else oldest
        for (int pass = 0; pass < 2 && best < 0; ++pass)
        {
            uint64_t oldest = ~0ull;
            for (int i = 0; i < kVoices; ++i)
                if ((pass == 1 || ! voices[i].keyDown) && voices[i].age < oldest) { oldest = voices[i].age; best = i; }
        }
    auto& v = voices[best];
    if (v.stage == Idle)
    {
        v.env = 0.f;
        v.phase = 0.0;
        for (auto& p : v.saw) p = random.nextDouble();          // free-running saws
        v.pink[0] = v.pink[1] = v.pink[2] = 0.f;
    }
    v.midiNote = note;
    v.sounding = juce::jlimit (0, 127, note + transpose);
    const float vel = (float) velocity / 127.f;
    v.gain = 0.25f + 0.75f * vel * vel;
    v.stage = Attack; v.keyDown = true; v.sustained = false; v.age = ++counter;
}

void Engine::release (Voice& v)
{
    v.sustained = false;
    if (v.stage != Idle) v.stage = Release;
}

void Engine::noteOff (int note)
{
    for (auto& v : voices)
        if (v.stage != Idle && v.keyDown && v.midiNote == note)
        {
            v.keyDown = false;
            if (sustain) v.sustained = true; else release (v);
        }
}

void Engine::sustainPedal (bool down)
{
    sustain = down;
    if (! down)
        for (auto& v : voices)
            if (v.sustained && ! v.keyDown) release (v);
}

void Engine::allNotesOff()
{
    for (auto& v : voices) { v.keyDown = false; release (v); }
}

void Engine::render (float* out, int numSamples)
{
    juce::FloatVectorOperations::clear (out, numSamples);
    const auto& tab = tables();
    const int wave = juce::jlimit (0, (int) kNumWaves - 1, params.wave);

    cutoffSmooth.setTargetValue (params.cutoff);
    filter.setResonance (params.resonance);

    const float attackStep = 1.f / (float) (juce::jmax (0.002f, params.attack) * sr);
    // exponential decay / release: the knob time is how long it takes to fall by 60 dB
    const auto coef = [this] (float seconds) { return (float) std::exp (-6.9078 / (juce::jmax (0.005f, seconds) * sr)); };
    const float decayCoef = coef (params.decay), releaseCoef = coef (params.release);

    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int len = juce::jmin (kChunk, numSamples - start);
        const double vibrato = vibratoDepth * std::sin (juce::MathConstants<double>::twoPi * lfoPhase);
        const double width = 0.5 + 0.4 * std::sin (juce::MathConstants<double>::twoPi * pwmPhase);
        lfoPhase = wrap (lfoPhase + 5.5 * len / sr);
        pwmPhase = wrap (pwmPhase + 0.7 * len / sr);

        for (auto& v : voices)
        {
            if (v.stage == Idle) continue;
            const double semis = v.sounding - 69 + bend + vibrato + params.detuneCents / 100.0;
            const double inc = juce::jlimit (0.0, 0.45, 440.0 * std::pow (2.0, semis / 12.0) / sr);

            double sawInc[kSaws];
            if (wave == SuperSaw)
                for (int k = 0; k < kSaws; ++k) sawInc[k] = inc * std::pow (2.0, kSawDetune[k] * 2.5 / 12.0);

            for (int i = 0; i < len; ++i)
            {
                if (v.stage == Attack)
                {
                    v.env += attackStep;
                    if (v.env >= 1.f) { v.env = 1.f; v.stage = Decay; }
                }
                else if (v.stage == Decay)
                    v.env = params.sustain + (v.env - params.sustain) * decayCoef;
                else
                {
                    v.env *= releaseCoef;
                    if (v.env < 1.0e-4f) { v.stage = Idle; v.env = 0.f; break; }
                }

                const double p = v.phase;
                auto pulse = [&] (double w)          // difference of two band-limited saws
                { const auto& t = tab.get (ShSaw, inc); return read (t, p) - read (t, wrap (p + w)); };

                float s = 0.f;
                switch (wave)
                {
                    case Sine:      s = read (tab.get (ShSine, inc), p); break;
                    case Triangle:  s = read (tab.get (ShTriangle, inc), p); break;
                    case Saw:       s = read (tab.get (ShSaw, inc), p) * 0.85f; break;
                    case Square:    s = pulse (0.5) * 0.75f; break;
                    case Pulse25:   s = pulse (0.25) * 0.75f; break;
                    case Pulse10:   s = pulse (0.1) * 0.75f; break;
                    case Pwm:       s = pulse (width) * 0.75f; break;
                    case Trapezoid: s = read (tab.get (ShTrapezoid, inc), p); break;
                    case HalfSine:  s = read (tab.get (ShHalfSine, inc), p) * 0.7f; break;
                    case FullSine:  s = read (tab.get (ShFullSine, inc), p) * 0.75f; break;
                    case Organ:     s = read (tab.get (ShOrgan, inc), p); break;
                    case SuperSaw:
                        for (int k = 0; k < kSaws; ++k)
                        {
                            s += read (tab.get (ShSaw, sawInc[k]), v.saw[k]) * (k == 3 ? 0.5f : 0.3f);
                            v.saw[k] = wrap (v.saw[k] + sawInc[k]);
                        }
                        break;
                    default:
                    {
                        const float white = random.nextFloat() * 2.f - 1.f;
                        if (wave == WhiteNoise) s = white * 0.7f;
                        else                                     // Paul Kellet's economy pink filter
                        {
                            v.pink[0] = 0.99765f * v.pink[0] + white * 0.0990460f;
                            v.pink[1] = 0.96300f * v.pink[1] + white * 0.2965164f;
                            v.pink[2] = 0.57000f * v.pink[2] + white * 1.0526913f;
                            s = (v.pink[0] + v.pink[1] + v.pink[2] + white * 0.1848f) * 0.2f;
                        }
                        break;
                    }
                }
                v.phase = wrap (p + inc);
                out[start + i] += s * v.env * v.gain * kOutput;
            }
        }

        // one linear low-pass on the sum of this layer's voices
        filter.setCutoffFrequency (juce::jlimit (20.f, (float) sr * 0.45f, cutoffSmooth.skip (len)));
        for (int i = 0; i < len; ++i)
            out[start + i] = filter.processSample (0, out[start + i]);
        filter.snapToZero();
    }
}
}
