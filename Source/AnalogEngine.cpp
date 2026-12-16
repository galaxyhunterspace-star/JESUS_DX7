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

juce::StringArray lfoShapeNames() { return { "Triangle", "Sine", "Saw Up", "Saw Down", "Square", "S&H", "Random" }; }
juce::StringArray lfoDestNames()
{
    return { "Off", "Pitch", "Shape / PW", "Cutoff", "Amplitude", "Sync", "FM", "Ring Mod", "Sub Level", "Noise" };
}

namespace
{
    // moves the middle of the cycle to w (phase distortion); w = 0.5 leaves the wave unchanged
    double warp (double p, double w) { return p < w ? 0.5 * p / w : 0.5 + 0.5 * (p - w) / (1.0 - w); }

    float pulseBase (int wave) { return wave == Square ? 0.5f : wave == Pulse25 ? 0.25f : wave == Pulse10 ? 0.1f : 0.35f; }
}

float idealSample (int wave, float p, float shape)
{
    if (wave >= Square && wave <= Pwm)
        return p < juce::jlimit (0.03f, 0.97f, pulseBase (wave) + 0.45f * shape) ? 1.f : -1.f;
    if (wave < SuperSaw || (wave > SuperSaw && wave < WhiteNoise))
        p = (float) warp (p, 0.5 + 0.45 * shape);
    switch (wave)
    {
        case Sine:      return shapeAt (ShSine, p);
        case Triangle:  return shapeAt (ShTriangle, p);
        case Saw:       return shapeAt (ShSaw, p);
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
        v.phase[0] = v.fmPhase[0] = v.subPhase = v.ringPhase = 0.0;
        v.ic1 = v.ic2 = v.drift = v.driftTarget = v.driftClock = 0.f;
        for (int k = 1; k < kCopies; ++k) { v.phase[k] = random.nextDouble(); v.fmPhase[k] = 0.0; }
        for (auto& p : v.saw) p = random.nextDouble();          // free-running saws
        v.pink[0] = v.pink[1] = v.pink[2] = 0.f;
    }
    v.midiNote = note;
    v.sounding = juce::jlimit (0, 127, note + transpose);
    const float vel = (float) velocity / 127.f;
    v.gain = 0.25f + 0.75f * vel * vel;
    v.fenv = 1.f;
    v.age_s = 0.0;                                              // LFOs restart with every key
    for (auto& l : v.lfo) { l.phase = 0.0; l.held = random.nextFloat() * 2.f - 1.f; l.next = random.nextFloat() * 2.f - 1.f; }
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

float Engine::lfoValue (Lfo& l, const LfoParams& p, int numSamples)
{
    const float x = (float) l.phase;
    float v = 0.f;
    switch (p.shape)
    {
        case LfoTri:     v = shapeAt (ShTriangle, x); break;
        case LfoSine:    v = sineAt (x); break;
        case LfoSawUp:   v = 2.f * x - 1.f; break;
        case LfoSawDown: v = 1.f - 2.f * x; break;
        case LfoSquare:  v = x < 0.5f ? 1.f : -1.f; break;
        case LfoStep:    v = l.held; break;
        default:         v = l.held + (l.next - l.held) * x * x * (3.f - 2.f * x); break;
    }
    l.phase += p.rate * numSamples / sr;
    if (l.phase >= 1.0)
    {
        l.phase = wrap (l.phase);
        l.held = l.next;
        l.next = random.nextFloat() * 2.f - 1.f;
    }
    return v;
}

void Engine::render (float* out, int numSamples)
{
    juce::FloatVectorOperations::clear (out, numSamples);
    const auto& tab = tables();
    const int wave = juce::jlimit (0, (int) kNumWaves - 1, params.wave);
    const bool isNoise = wave >= WhiteNoise, isPulse = wave >= Square && wave <= Pwm;

    const float attackStep = 1.f / (float) (juce::jmax (0.002f, params.attack) * sr);
    // exponential decay / release: the knob time is how long it takes to fall by 60 dB
    const auto coef = [this] (float seconds) { return (float) std::exp (-6.9078 / (juce::jmax (0.005f, seconds) * sr)); };
    const float decayCoef = coef (params.decay), releaseCoef = coef (params.release), filterCoef = coef (params.filterDecay);
    const float k = 1.f / juce::jmax (0.5f, params.resonance);
    cutoffSmooth.setTargetValue (params.cutoff);

    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int len = juce::jmin (kChunk, numSamples - start);
        const double vibrato = vibratoDepth * std::sin (juce::MathConstants<double>::twoPi * lfoPhase);
        const double autoWidth = 0.4 * std::sin (juce::MathConstants<double>::twoPi * pwmPhase);
        lfoPhase = wrap (lfoPhase + 5.5 * len / sr);
        pwmPhase = wrap (pwmPhase + 0.7 * len / sr);
        const float cutoff = cutoffSmooth.skip (len);

        for (auto& v : voices)
        {
            if (v.stage == Idle) continue;

            // ---- modulation, updated every kChunk samples
            float mod[kNumDests] {};
            float tremolo = 1.f;
            for (int n = 0; n < 2; ++n)
            {
                const auto& lp = params.lfo[n];
                const float fade = lp.delay <= 0.001f ? 1.f : (float) juce::jmin (1.0, v.age_s / lp.delay);
                const float value = lfoValue (v.lfo[n], lp, len);
                const float amount = lp.amount * fade;
                const int dest = juce::jlimit (0, (int) kNumDests - 1, lp.dest);
                if (dest == DestAmp)        tremolo *= 1.f - std::abs (amount) * (0.5f - 0.5f * value * (amount < 0.f ? -1.f : 1.f));
                else if (dest == DestPitch) mod[dest] += value * amount * std::abs (amount) * 12.f;   // fine control near zero
                else                        mod[dest] += value * amount;
            }
            v.age_s += len / sr;

            v.driftClock -= (float) (len / sr);
            if (v.driftClock <= 0.f) { v.driftTarget = random.nextFloat() * 2.f - 1.f; v.driftClock = 0.15f + 0.35f * random.nextFloat(); }
            v.drift += (v.driftTarget - v.drift) * (float) juce::jmin (1.0, 6.0 * len / sr);

            const auto amount01 = [&mod] (float base, int dest) { return juce::jlimit (0.f, 1.f, base + mod[dest]); };
            const float shape = juce::jlimit (-1.f, 1.f, params.shape + mod[DestShape]);
            const float sync = amount01 (params.sync, DestSync), fm = amount01 (params.fm, DestFm), ring = amount01 (params.ring, DestRing);
            const float subLevel = amount01 (params.sub, DestSub), noiseLevel = amount01 (params.noise, DestNoise);

            const double semis = v.sounding - 69 + bend + vibrato + mod[DestPitch] + params.detuneCents / 100.0
                               + v.drift * params.drift * 0.2;
            const double inc = juce::jlimit (0.0, 0.45, 440.0 * std::pow (2.0, semis / 12.0) / sr);

            const double ratio = 1.0 + 3.0 * sync;
            const double width = juce::jlimit (0.03, 0.97, (double) pulseBase (wave) + 0.45 * shape + (wave == Pwm ? autoWidth : 0.0));
            const double middle = 0.5 + 0.45 * shape;
            const double slaveInc = juce::jmin (0.45, inc * ratio);

            // oscillator value at a phase of its own cycle
            auto wavetable = [&] (double p) -> float
            {
                if (isPulse)                                        // difference of two band-limited saws
                {
                    const auto& t = tab.get (ShSaw, slaveInc);
                    return (read (t, p) - read (t, wrap (p + width))) * 0.75f;
                }
                if (shape != 0.f) p = warp (p, middle);
                switch (wave)
                {
                    case Sine:      return read (tab.get (ShSine, slaveInc), p);
                    case Triangle:  return read (tab.get (ShTriangle, slaveInc), p);
                    case Saw:       return read (tab.get (ShSaw, slaveInc), p) * 0.85f;
                    case Trapezoid: return read (tab.get (ShTrapezoid, slaveInc), p);
                    case HalfSine:  return read (tab.get (ShHalfSine, slaveInc), p) * 0.7f;
                    case FullSine:  return read (tab.get (ShFullSine, slaveInc), p) * 0.75f;
                    default:        return read (tab.get (ShOrgan, slaveInc), p);
                }
            };

            // one oscillator copy: FM, then hard sync (slave restarts with every master cycle)
            auto oscillator = [&] (double& phase, double& fmPhase, double step) -> float
            {
                double p = phase;
                if (fm > 0.f) p = wrap (p + 0.35 * fm * sineAt ((float) fmPhase));
                float s;
                if (sync > 0.f)
                {
                    s = wavetable (wrap (p * ratio));
                    const float jump = wavetable (0.0) - wavetable (wrap (ratio));     // smooth the reset (polyBLEP)
                    if (phase < step)            { const float x = (float) (phase / step);         s += 0.5f * jump * (2.f * x - x * x - 1.f); }
                    else if (phase > 1.0 - step) { const float x = (float) ((phase - 1.0) / step); s += 0.5f * jump * (x * x + 2.f * x + 1.f); }
                }
                else s = wavetable (p);
                phase = wrap (phase + step);
                fmPhase = wrap (fmPhase + 2.0 * step);
                return s;
            };

            const bool unison = params.unison > 0.f && ! isNoise && wave != SuperSaw;
            const double spread = std::pow (2.0, params.unison * 0.25 / 12.0);       // up to +/-25 cents
            double sawInc[kSaws];
            if (wave == SuperSaw)
                for (int n = 0; n < kSaws; ++n)
                    sawInc[n] = inc * std::pow (2.0, kSawDetune[n] * (2.5 + 5.0 * params.unison + 2.0 * shape) / 12.0);

            // ---- filter coefficients
            const float octaves = params.filterEnv * v.fenv * 7.f + mod[DestCutoff] * 4.f;
            const float fc = juce::jlimit (20.f, (float) sr * 0.45f, cutoff * std::pow (2.f, octaves));
            const float g = std::tan (kPi * fc / (float) sr);
            const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;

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
                v.fenv *= filterCoef;

                float s = 0.f;
                if (isNoise)
                {
                    const float white = random.nextFloat() * 2.f - 1.f;
                    if (wave == WhiteNoise) s = white * 0.7f;
                    else                                             // Paul Kellet's economy pink filter
                    {
                        v.pink[0] = 0.99765f * v.pink[0] + white * 0.0990460f;
                        v.pink[1] = 0.96300f * v.pink[1] + white * 0.2965164f;
                        v.pink[2] = 0.57000f * v.pink[2] + white * 1.0526913f;
                        s = (v.pink[0] + v.pink[1] + v.pink[2] + white * 0.1848f) * 0.2f;
                    }
                }
                else if (wave == SuperSaw)
                {
                    for (int n = 0; n < kSaws; ++n)
                    {
                        s += read (tab.get (ShSaw, sawInc[n]), v.saw[n]) * (n == 3 ? 0.5f : 0.3f);
                        v.saw[n] = wrap (v.saw[n] + sawInc[n]);
                    }
                }
                else
                {
                    s = oscillator (v.phase[0], v.fmPhase[0], inc);
                    if (unison)
                        s = (s + 0.7f * (oscillator (v.phase[1], v.fmPhase[1], inc * spread)
                                         + oscillator (v.phase[2], v.fmPhase[2], inc / spread))) * 0.6f;
                }

                if (ring > 0.f)
                {
                    s *= 1.f - ring + ring * sineAt ((float) v.ringPhase);
                    v.ringPhase = wrap (v.ringPhase + inc * 1.51);
                }
                if (subLevel > 0.f)                                  // square one octave below
                {
                    const auto& t = tab.get (ShSaw, inc * 0.5);
                    s += subLevel * 0.6f * (read (t, v.subPhase) - read (t, wrap (v.subPhase + 0.5)));
                }
                v.subPhase = wrap (v.subPhase + inc * 0.5);
                if (noiseLevel > 0.f) s += noiseLevel * 0.5f * (random.nextFloat() * 2.f - 1.f);

                const float v3 = s - v.ic2, v1 = a1 * v.ic1 + a2 * v3, v2 = v.ic2 + a2 * v.ic1 + a3 * v3;
                v.ic1 = 2.f * v1 - v.ic1;
                v.ic2 = 2.f * v2 - v.ic2;

                out[start + i] += v2 * v.env * v.gain * tremolo * kOutput;
            }
        }
    }
}
}
