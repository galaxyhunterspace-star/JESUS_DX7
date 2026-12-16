#pragma once
#include <cstdint>
#include <memory>

// Thin wrapper around the MSFA (Apache-2.0) DX7-compatible FM core.
// JUCE-free on purpose: msfa headers define global min/max templates.
class Fm6Engine
{
public:
    Fm6Engine();
    ~Fm6Engine();

    static void initTables (double sampleRate);   // call from prepareToPlay

    // 156-byte unpacked DX7 voice (same layout as UnpackPatch output)
    void setPatch (const char* unpacked156);
    void noteOn (int note, int velocity);
    void noteOff (int note);
    void sustainPedal (bool down);
    void allNotesOff();
    void setPitchBend (int value14bit, float rangeSemitones);
    void setTranspose (int semitones);            // extra transpose for new notes (layer + master); the voice's own transpose is applied too
    void render (float* out, int numSamples);     // mono, adds nothing, overwrites

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

namespace Fm6Patch
{
    void unpack (const unsigned char bulk[128], char patch[156]);
    void pack (const char patch[156], unsigned char bulk[128]);
}
