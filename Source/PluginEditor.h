#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

// One look of the panel. All colours are ARGB.
struct Fm6Skin
{
    const char* name;
    int knobStyle;                       // 0 = metal skirt, 1 = knurled, 2 = flat with glowing arc
    float corner;                        // button corner radius
    bool wood;                           // side cheeks: wood grain or brushed metal
    juce::uint32 sideDark, sideLight, sideStreak;
    juce::uint32 back, plateTop, plateBottom, bandTop, bandBottom;
    juce::uint32 text, accent, badge;
    juce::uint32 ringLight, ringDark, capLight, capDark, pointer;
    juce::uint32 faderLight, faderDark;
    juce::uint32 lcdBg, lcdFg;
    juce::uint32 voice, edit, mixer, load, save, op, big, num, buttonText, numText;
};

// Yamaha-style FM6 look: coloured membrane buttons with LEDs, dotted-ring knobs, fader caps, wheels
class Fm6LookAndFeel : public juce::LookAndFeel_V4
{
public:
    Fm6LookAndFeel() = default;
    static constexpr int kSkins = 6;
    static const Fm6Skin skins[kSkins];
    const Fm6Skin* skin = &skins[0];
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
};

// the same keyboard, drawn with depth
class Fm6Keyboard : public juce::MidiKeyboardComponent
{
public:
    using juce::MidiKeyboardComponent::MidiKeyboardComponent;
    void drawWhiteNote (int, juce::Graphics&, juce::Rectangle<float>, bool, bool, juce::Colour, juce::Colour) override;
    void drawBlackNote (int, juce::Graphics&, juce::Rectangle<float>, bool, bool, juce::Colour) override;
};

class Fm6Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Fm6Editor (Fm6Processor&);
    ~Fm6Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // all child components live here at the fixed design size; the editor scales it with a transform
    struct Content : juce::Component
    {
        explicit Content (Fm6Editor& o) : owner (o) {}
        void paint (juce::Graphics& g) override { owner.paintContent (g); }
        void resized() override { owner.layoutContent(); }
        Fm6Editor& owner;
    };
    void paintContent (juce::Graphics&);
    void layoutContent();

    struct Knob : juce::Component
    {
        juce::Slider s; juce::Label l;
        std::unique_ptr<juce::SliderParameterAttachment> att;
        juce::String baseId;      // parameter id without the layer prefix
        bool layered = true;      // false = global parameter (effects), never rebound when the layer changes
        Knob (juce::RangedAudioParameter& p, const juce::String& text, juce::Slider::SliderStyle style);
        void bind (juce::RangedAudioParameter& p);
        void resized() override;
    };
    struct OpColumn
    {
        juce::Label title;
        juce::ToggleButton on { "ON" };
        std::unique_ptr<juce::ButtonParameterAttachment> onAtt;
        std::vector<std::unique_ptr<Knob>> egs, knobs;
    };

    struct Slot { const char* label; const char* lcd; const char* key; bool perOp; int subs; int action; };
    static const Slot slots[32];

    void timerCallback() override;
    void onNumber (int i);
    void selectSlot (int i);
    void configureDataSlider();
    juce::String currentParamId() const;
    juce::String formatValue (const juce::String& id, int v) const;
    void refreshLcd();
    std::unique_ptr<Knob> makeKnob (const juce::String& id, const juce::String& text,
                                    juce::Slider::SliderStyle st = juce::Slider::RotaryHorizontalVerticalDrag,
                                    bool layered = true);
    // ---- layers (LAYER 1/2/3): the panel always edits the selected layer
    juce::String pfx() const { return Fm6::layerPfx (proc.getEditLayer()); }
    void rebindLayer();
    void updateLayerButtons();
    static constexpr int kStrips = Fm6Processor::kAllLayers;
    juce::TextButton layerBtn[kStrips];
    juce::ToggleButton layerOn[kStrips];
    juce::Slider layerVol[kStrips];
    std::unique_ptr<juce::ButtonParameterAttachment> layerOnAtt[kStrips];
    std::unique_ptr<juce::SliderParameterAttachment> layerVolAtt[kStrips];
    juce::Slider layerPan[kStrips], layerTrans[kStrips];                      // per-layer pan and transpose knobs
    std::unique_ptr<juce::SliderParameterAttachment> layerPanAtt[kStrips], layerTransAtt[kStrips];
    // ---- analog panel: replaces the operator modules while LAYER 4..7 is selected (one layer at a time)
    struct AnalogColumn
    {
        juce::Label title;
        juce::ComboBox wave, lfoShape[2], lfoDest[2];
        juce::TextButton prev { "<" }, next { ">" };
        std::unique_ptr<juce::ComboBoxParameterAttachment> waveAtt, lfoShapeAtt[2], lfoDestAtt[2];
        std::vector<std::unique_ptr<Knob>> knobs;   // order: see kAnalogKnobs in the .cpp
    };
    AnalogColumn analogCols[Fm6Processor::kAnalogLayers];
    bool showAnalog = false;
    int analogSel = 0;                              // 0..3 = layer 4..7
    void openAnalog (int index);
    void closeAnalog();
    juce::Rectangle<int> waveArea() const;
    void chooseFile (bool save);
    void askName();

    // fixed layout (matches the reference screenshot): window size and height of the collapsible top section
    static constexpr int kW = 1948, kH = 627, kTopH = 184, kSide = 36, kFullW = kW + 2 * kSide;

    Fm6LookAndFeel lnf;   // declared first so it outlives every child component
    Fm6Processor& proc;
    Content content { *this };   // declared before the children so it outlives them
    float scale = 1.f;
    bool editMode = true;
    int selOp = 1, selSlot = 0, selSub = 0;
    juce::RangedAudioParameter* selParam = nullptr;
    juce::String lcd1, lcd2;

    juce::TextButton btnVoice { "VOICE SELECT" }, btnEdit { "EDIT" }, btnLoad { "LOAD .SYX" }, btnSave { "SAVE .SYX" },
                     btnMinus { "-1 / NO" }, btnPlus { "+1 / YES" };
    juce::TextButton opBtn[6], numBtn[32];
    juce::Slider dataSlider, masterSlider, bendWheel, modWheel;
    juce::Label dataLabel, masterLabel, bendLabel, modLabel;
    std::unique_ptr<juce::SliderParameterAttachment> masterAtt;
    OpColumn cols[6];
    std::vector<std::unique_ptr<Knob>> globalKnobs, extraKnobs;
    juce::ToggleButton oksBtn { "OSC KEY SYNC" }, lfoSyncBtn { "LFO KEY SYNC" };
    std::unique_ptr<juce::ButtonParameterAttachment> oksAtt, lfoSyncAtt;
    Fm6Keyboard keyboard;
    // effects module: replaces the six operator modules while EFFECTS is lit
    juce::TextButton btnFx { "EFFECTS" };
    bool showFx = false;
    std::vector<std::unique_ptr<Knob>> fxKnobs;
    juce::ToggleButton pingPongBtn { "PING-PONG" };
    std::unique_ptr<juce::ButtonParameterAttachment> pingPongAtt;
    void updateTopVisibility();
    // skins: CHANGE SKIN steps through them; the choice is stored with the plugin state
    juce::TextButton btnSkin { "CHANGE SKIN" };
    int skinIndex = 0;
    void applySkin (int index);
    juce::TextButton btnMixer { "MIXER" };
    bool showMixer = false;
    void setMixerVisible (bool);
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Fm6Editor)
};
