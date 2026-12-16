#include "Fm6Engine.h"
#include <cstring>
#include <cstddef>
#include <iostream>
#include "msfa/synth.h"
#include "msfa/controllers.h"
#include "msfa/dx7note.h"
#include "msfa/lfo.h"
#include "msfa/freqlut.h"
#include "msfa/exp2.h"
#include "msfa/sin.h"
#include "msfa/pitchenv.h"
#include "msfa/patch.h"
#include "msfa/aligned_buf.h"

namespace
{
    constexpr int kMaxVoices = 16;
    constexpr int kMaxTailSamples = 48000 * 12;  // free a released voice after ~12 s
}

struct Fm6Engine::Impl
{
    struct Voice
    {
        Dx7Note note;
        int midiNote = -1;
        bool live = false, keyDown = false, sustained = false;
        int releasedFor = 0;
        uint64_t age = 0;
    };

    Voice voices[kMaxVoices];
    Lfo lfo;
    Controllers controllers;
    char patch[156] {};
    char lfoParams[6] {};
    bool sustain = false;
    int transpose = 0;
    uint64_t counter = 0;
    int32_t chunk[N] {};
    int chunkPos = N;

    Impl() { controllers.values_[kControllerPitch] = 0x2000; }

    int allocate()
    {
        int best = -1;
        uint64_t oldest = ~0ull;
        for (int i = 0; i < kMaxVoices; ++i)          // 1) free voice
            if (! voices[i].live) return i;
        for (int i = 0; i < kMaxVoices; ++i)          // 2) oldest released voice
            if (! voices[i].keyDown && voices[i].age < oldest) { oldest = voices[i].age; best = i; }
        if (best >= 0) return best;
        oldest = ~0ull;                               // 3) oldest of all
        for (int i = 0; i < kMaxVoices; ++i)
            if (voices[i].age < oldest) { oldest = voices[i].age; best = i; }
        return best;
    }

    void refill()
    {
        AlignedBuf<int32_t, N> buf;
        int32_t* b = buf.get();
        for (int j = 0; j < N; ++j) b[j] = 0;
        const int32_t lfoVal = lfo.getsample();
        const int32_t lfoDelay = lfo.getdelay();
        for (auto& v : voices)
        {
            if (! v.live) continue;
            v.note.compute (b, lfoVal, lfoDelay, &controllers);
            if (! v.keyDown && ! v.sustained && (v.releasedFor += N) > kMaxTailSamples)
                v.live = false;
        }
        for (int j = 0; j < N; ++j)
            chunk[j] = b[j];
        chunkPos = 0;
    }
};

Fm6Engine::Fm6Engine() : impl (new Impl) {}
Fm6Engine::~Fm6Engine() = default;

void Fm6Engine::initTables (double sr)
{
    Freqlut::init (sr);
    Exp2::init();
    Sin::init();
    Lfo::init (sr);
    PitchEnv::init (sr);
}

void Fm6Engine::setPatch (const char* p)
{
    std::memcpy (impl->patch, p, 156);
    if (std::memcmp (impl->lfoParams, p + 137, 6) != 0)
    {
        std::memcpy (impl->lfoParams, p + 137, 6);
        impl->lfo.reset (impl->lfoParams);
    }
}

void Fm6Engine::setTranspose (int semitones) { impl->transpose = semitones; }

void Fm6Engine::noteOn (int note, int vel)
{
    const int i = impl->allocate();
    if (i < 0) return;
    // msfa ignores the voice's transpose byte (patch[144], 24 = C3 = no shift), so apply it here together with the
    // layer / master transpose. midiNote below stays the key that was pressed, so note-off still matches.
    int sounding = note + ((int) impl->patch[144] - 24) + impl->transpose;
    if (sounding < 0) sounding = 0;
    if (sounding > 127) sounding = 127;
    auto& v = impl->voices[i];
    impl->lfo.keydown();
    v.midiNote = note; v.live = true; v.keyDown = true;
    v.sustained = impl->sustain; v.releasedFor = 0; v.age = ++impl->counter;
    v.note.init (impl->patch, sounding, vel);
}

void Fm6Engine::noteOff (int note)
{
    for (auto& v : impl->voices)
        if (v.live && v.keyDown && v.midiNote == note)
        {
            v.keyDown = false;
            if (impl->sustain) v.sustained = true; else v.note.keyup();
        }
}

void Fm6Engine::sustainPedal (bool down)
{
    impl->sustain = down;
    if (! down)
        for (auto& v : impl->voices)
            if (v.live && v.sustained && ! v.keyDown) { v.note.keyup(); v.sustained = false; }
}

void Fm6Engine::allNotesOff()
{
    for (auto& v : impl->voices)
        if (v.live) { v.note.keyup(); v.keyDown = false; v.sustained = false; }
}

void Fm6Engine::setPitchBend (int v14, float rangeSemis)
{
    // msfa hardcodes +/-3 semitones, so rescale
    const float scaled = 0x2000 + (v14 - 0x2000) * (rangeSemis / 3.0f);
    impl->controllers.values_[kControllerPitch] = (int) scaled;
}

void Fm6Engine::render (float* out, int n)
{
    for (int i = 0; i < n; ++i)
    {
        if (impl->chunkPos >= N) impl->refill();
        const int32_t val = impl->chunk[impl->chunkPos++] >> 4;
        out[i] = (float) val / 16777216.0f;
    }
}

void Fm6Patch::unpack (const unsigned char bulk[128], char patch[156])
{
    UnpackPatch ((const char*) bulk, patch);
}

void Fm6Patch::pack (const char* p, unsigned char* b)
{
    std::memset (b, 0, 128);
    for (int op = 0; op < 6; ++op)
    {
        const char* o = p + op * 21;
        unsigned char* d = b + op * 17;
        std::memcpy (d, o, 11);
        d[11] = (unsigned char) ((o[11] & 3) | ((o[12] & 3) << 2));
        d[12] = (unsigned char) ((o[13] & 7) | ((o[20] & 15) << 3));
        d[13] = (unsigned char) ((o[14] & 3) | ((o[15] & 7) << 2));
        d[14] = (unsigned char) o[16];
        d[15] = (unsigned char) ((o[17] & 1) | ((o[18] & 31) << 1));
        d[16] = (unsigned char) o[19];
    }
    std::memcpy (b + 102, p + 126, 9);
    b[111] = (unsigned char) ((p[135] & 7) | ((p[136] & 1) << 3));
    std::memcpy (b + 112, p + 137, 4);
    b[116] = (unsigned char) ((p[141] & 1) | ((p[142] & 7) << 1) | ((p[143] & 7) << 4));
    std::memcpy (b + 117, p + 144, 11);
}
