# GH7 – 6-operator FM synthesizer (VST3), DX7-compatible

A VST3 instrument built on the DX7-compatible FM core from Google's
[music-synthesizer-for-android](https://github.com/google/music-synthesizer-for-android) (Apache-2.0), with a
DX7-style front panel and extra controls.

## Features
* 6 operators, all 32 DX7 algorithms, feedback, 4-stage EGs, pitch EG, LFO (6 waveforms), key-scaling,
  velocity sensitivity, detune, ratio/fixed oscillators – the original DX7 voice parameter set.
* 16-voice polyphony, sustain pedal (CC64), pitch bend (range 1–12 semitones), mod wheel (CC1 -> LFO pitch depth;
  applies to newly played notes, as the engine reads the voice at note-on).
* **Front panel:** 2x16 LCD, VOICE SELECT / EDIT modes, OP 1–6 select, 32 numbered parameter buttons
  (press an EG RATE / EG LEVEL / PEG button again to step R1..R4 / L1..L4), DATA ENTRY slider, -1/+1 buttons, volume slider.
* **Extra controls:** per-operator mixer (ON, EG R1-R4/L1-L4 sliders, Level, Coarse, Fine, Detune, Velocity, Rate scaling),
  global knobs (Algorithm, Feedback, LFO, Pitch mod sens), a master Transpose knob (-24 .. +24 semitones, all layers), plus Filter cutoff/resonance, Chorus, Reverb, Bend range.
* **Layers (3):** LAYER 1 / 2 / 3, each with its own complete voice, an ON switch and LEVEL, PAN and TRANSP knobs
  (pan: L50 .. C .. R50; transpose: -24 .. +24 semitones per layer). Play one, two or all
  three sounds at once. The LAYER buttons choose which layer the front panel edits (voice select, EDIT buttons, operator
  mixer, global knobs); the ON switch and the LEVEL / PAN / TRANSP knobs work on their own layer. Layer 1 keeps the original parameter ids,
  layers 2 and 3 use the prefixes `l2_` / `l3_`. Sound banks (.syx) are shared by the layers; each layer picks its own voice.
* **Analog layers (4, 5, 6, 7):** one analog-style oscillator per layer, each with ON, LEVEL, PAN, TRANSP and 14 waveforms
  (Sine, Triangle, Saw, Square, Pulse 25 %, Pulse 10 %, PWM, Super Saw, Trapezoid, Half Sine, Full-wave Sine, Organ,
  White Noise, Pink Noise). LAYER 4-7 open that layer's panel; EDIT or LAYER 1-3 return to the FM operators.
  * Oscillator: SHAPE/PW, SUB, NOISE, UNISON, DETUNE, hard SYNC, RING mod, FM, DRIFT
  * Filter: low-pass CUTOFF, RESO, envelope amount and decay; amplifier ADSR
  * Two LFOs per voice (restart on each key): 7 shapes, RATE, fade-in DELAY, AMOUNT, one destination each
    (pitch, shape, cutoff, amplitude, sync, FM, ring, sub, noise)
  * SYNC, FM and SHAPE do not apply to the noise waves; SYNC and FM do not apply to Super Saw.
  The global filter and effects apply to FM and analog layers together.
* Loads/saves standard DX7 32-voice SysEx banks (`.syx`); STORE writes the edit voice into the current slot; NAME renames it.
* Transpose: the master knob, each layer's TRANSP knob and the voice's own TRANSPOSE parameter (button 29, as on the DX7) add up.
  They apply to notes played after the change.
* Everything is host-automatable; the bank is saved with the project.

## Build
Requirements: CMake >= 3.22 and a C++17 compiler (Visual Studio 2022 Build Tools / Xcode / GCC). JUCE is downloaded automatically.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --target FM6_VST3

The plug-in appears in `build/FM6_artefacts/Release/VST3/GH7.vst3`. Copy it to
`C:\Program Files\Common Files\VST3` (Windows), `~/Library/Audio/Plug-Ins/VST3` (macOS) or `~/.vst3` (Linux).

No local toolchain? Push the folder to GitHub: the workflow in `.github/workflows/build.yml` builds Windows, macOS and
Linux binaries and publishes them as downloadable artifacts.

Optional developer test: `-DFM6_BUILD_TESTS=ON` builds `FM6SnapshotTest` (audio smoke test + PNG snapshot of the editor).

## Licensing / notes
* JUCE is used under GPLv3, so FM6 as a whole is distributed under GPLv3 (or you need a JUCE commercial licence).
* `Source/msfa/` is Apache-2.0 (Google), lightly patched for MSVC portability.
* "Yamaha" and "DX7" are trademarks of Yamaha Corporation. This project is an independent DX7-compatible synth with a
  DX7-inspired layout; it is not affiliated with Yamaha and does not use its artwork or logo.
