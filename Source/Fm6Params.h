#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

// One entry per DX7 voice parameter. patchIndex = offset in the 156-byte unpacked voice
// (-1 = not part of the voice, e.g. operator on/off).
struct PDef
{
    juce::String id, name;
    int min, max, def, patchIndex;
};

namespace Fm6
{
    // Operator parameter offsets inside one 21-byte operator block
    enum OpParam { R1 = 0, L1 = 4, BP = 8, LD = 9, RD = 10, LC = 11, RC = 12, RS = 13,
                   AMS = 14, VS = 15, OL = 16, MODE = 17, COARSE = 18, FINE = 19, DET = 20 };

    inline juce::String opId (int op, const juce::String& key) { return "op" + juce::String (op) + "_" + key; }
    inline int opBase (int op) { return (6 - op) * 21; }   // OP6 is stored first in a DX7 voice

    // Layer 0 keeps the original ids (old sessions load unchanged); layers 1 and 2 get the prefixes "l2_" / "l3_".
    inline juce::String layerPfx (int layer) { return layer <= 0 ? juce::String() : "l" + juce::String (layer + 1) + "_"; }
    inline juce::String baseId (const juce::String& id)
    { return (id.startsWith ("l2_") || id.startsWith ("l3_")) ? id.substring (3) : id; }
    inline juce::String layerOnId (int layer)  { return "layer" + juce::String (layer + 1) + "_on"; }
    inline juce::String layerVolId (int layer) { return "layer" + juce::String (layer + 1) + "_vol"; }
    inline juce::String layerPanId (int layer) { return "layer" + juce::String (layer + 1) + "_pan"; }         // -50 (L) .. +50 (R)
    inline juce::String layerTransId (int layer) { return "layer" + juce::String (layer + 1) + "_transpose"; } // semitones, -24 .. +24

    inline std::vector<PDef> buildTable (int layer)
    {
        {
            std::vector<PDef> v;
            for (int op = 1; op <= 6; ++op)
            {
                const int b = opBase (op);
                const juce::String p = "OP" + juce::String (op) + " ";
                for (int i = 0; i < 4; ++i) v.push_back ({ opId (op, "r" + juce::String (i + 1)), p + "EG Rate " + juce::String (i + 1), 0, 99, 99, b + R1 + i });
                const int lv[4] = { 99, 99, 99, 0 };
                for (int i = 0; i < 4; ++i) v.push_back ({ opId (op, "l" + juce::String (i + 1)), p + "EG Level " + juce::String (i + 1), 0, 99, lv[i], b + L1 + i });
                v.push_back ({ opId (op, "bp"),  p + "Breakpoint",     0, 99, 39, b + BP });
                v.push_back ({ opId (op, "ld"),  p + "Left Depth",     0, 99, 0,  b + LD });
                v.push_back ({ opId (op, "rd"),  p + "Right Depth",    0, 99, 0,  b + RD });
                v.push_back ({ opId (op, "lc"),  p + "Left Curve",     0, 3,  0,  b + LC });
                v.push_back ({ opId (op, "rc"),  p + "Right Curve",    0, 3,  0,  b + RC });
                v.push_back ({ opId (op, "rs"),  p + "Rate Scaling",   0, 7,  0,  b + RS });
                v.push_back ({ opId (op, "ams"), p + "Amp Mod Sens",   0, 3,  0,  b + AMS });
                v.push_back ({ opId (op, "vs"),  p + "Key Vel Sens",   0, 7,  0,  b + VS });
                v.push_back ({ opId (op, "ol"),  p + "Output Level",   0, 99, op == 1 ? 99 : 0, b + OL });
                v.push_back ({ opId (op, "mode"),p + "Osc Mode (0=Ratio 1=Fixed)", 0, 1, 0, b + MODE });
                v.push_back ({ opId (op, "coarse"), p + "Freq Coarse", 0, 31, 1,  b + COARSE });
                v.push_back ({ opId (op, "fine"),p + "Freq Fine",      0, 99, 0,  b + FINE });
                v.push_back ({ opId (op, "det"), p + "Detune",         0, 14, 7,  b + DET });
                v.push_back ({ opId (op, "on"),  p + "On",             0, 1,  1, -1 });
            }
            for (int i = 0; i < 4; ++i) v.push_back ({ "peg_r" + juce::String (i + 1), "Pitch EG Rate " + juce::String (i + 1), 0, 99, 99, 126 + i });
            for (int i = 0; i < 4; ++i) v.push_back ({ "peg_l" + juce::String (i + 1), "Pitch EG Level " + juce::String (i + 1), 0, 99, 50, 130 + i });
            v.push_back ({ "algorithm", "Algorithm",       1, 32, 1, 134 });   // stored 0..31
            v.push_back ({ "feedback",  "Feedback",        0, 7,  0, 135 });
            v.push_back ({ "oks",       "Osc Key Sync",    0, 1,  1, 136 });
            v.push_back ({ "lfo_speed", "LFO Speed",       0, 99, 35, 137 });
            v.push_back ({ "lfo_delay", "LFO Delay",       0, 99, 0, 138 });
            v.push_back ({ "lfo_pmd",   "LFO PMD",         0, 99, 0, 139 });
            v.push_back ({ "lfo_amd",   "LFO AMD",         0, 99, 0, 140 });
            v.push_back ({ "lfo_sync",  "LFO Key Sync",    0, 1,  1, 141 });
            v.push_back ({ "lfo_wave",  "LFO Wave",        0, 5,  0, 142 });
            v.push_back ({ "pms",       "Pitch Mod Sens",  0, 7,  3, 143 });
            v.push_back ({ "transpose", "Transpose (C3=24)", 0, 48, 24, 144 });
            const auto pre = layerPfx (layer);
            if (layer > 0)
                for (auto& d : v) { d.id = pre + d.id; d.name = "L" + juce::String (layer + 1) + " " + d.name; }
            return v;
        }
    }

    inline const std::vector<PDef>& table (int layer = 0)
    {
        static const std::vector<PDef> t[3] = { buildTable (0), buildTable (1), buildTable (2) };
        return t[juce::jlimit (0, 2, layer)];
    }

    // analog oscillator parameters of layers 4-6 (ids "an4_wave", "an5_attack", ...)
    inline juce::String analogId (int layer, const char* key) { return "an" + juce::String (layer + 1) + "_" + key; }

    inline const char* lfoWaveName (int w)
    {
        static const char* n[] = { "TRIANGL", "SAW DWN", "SAW UP ", "SQUARE ", "SINE   ", "S/HOLD " };
        return n[juce::jlimit (0, 5, w)];
    }
}
