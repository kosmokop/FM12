// FM12 Drums - the edit tray: algorithm drawing, operator cards, voice
// knobs, clap card and the master page.
#pragma once

#include "PanelControls.h"
#include "dsp/EngineParams.h"

#include <array>
#include <vector>

namespace fm12ui
{
//==============================================================================
// Value formatting shared by the knobs, fields and the display
namespace fmt
{
    juce::String hz (float v);       // "190Hz", "4.8k"
    juce::String ms (float v);       // "30ms", "1.8s"
    juce::String level99 (float v);  // 0..1 shown as 00..99
    juce::String semis (float v);    // "+9st"
    juce::String pan (float v);      // "L10", "C", "R15"
    juce::String q (float v);        // "0.55"
    std::function<juce::String (float)> forParameter (const juce::String& parameterId);
}

// Operators (0-based) a drum plays in an algorithm. In an algorithm where
// the cymbal has no operators of its own, it plays the hats' operators.
std::vector<int> operatorsFor (int algorithm, int drum);
int effectiveSlot (int algorithm, int drum);

//==============================================================================
class AlgorithmView : public juce::Component
{
public:
    explicit AlgorithmView (juce::AudioProcessorValueTreeState&);

    void show (int algorithm, int drum);
    void paint (juce::Graphics&) override;

private:
    enum class Shape { None, Pair, Split, Stack, Noise };

    juce::AudioProcessorValueTreeState& apvts;
    Shape shape = Shape::None;
    int top = 0, middle = 0, left = 0, right = 0; // operator numbers, 1-based
    int owner = 0;
    bool shared = false;
};

//==============================================================================
class OpCard : public juce::Component
{
public:
    explicit OpCard (juce::AudioProcessorValueTreeState&);

    void setOperator (int opIndex, int ownerDrum, bool isCarrier);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void bindFrequency();

    juce::AudioProcessorValueTreeState& apvts;
    int op = 0, owner = 0;
    bool carrier = true, fixedMode = false;

    PanelButton ratioButton { PanelButton::Style::Toggle, "RATIO" };
    PanelButton fixedButton { PanelButton::Style::Toggle, "FIXED" };
    std::unique_ptr<juce::ParameterAttachment> modeAttachment;

    ParamDrag frequency { ParamDrag::Style::LedReadout };
    ParamDrag level { ParamDrag::Style::Bar };
    ParamDrag attack { ParamDrag::Style::Inline }, hold { ParamDrag::Style::Inline }, decay { ParamDrag::Style::Inline };
    ParamDrag velocity { ParamDrag::Style::Inline }, feedback { ParamDrag::Style::Inline }, detune { ParamDrag::Style::Inline };
};

//==============================================================================
class ClapCard : public juce::Component
{
public:
    explicit ClapCard (juce::AudioProcessorValueTreeState&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    ParamDrag bursts { ParamDrag::Style::Inline }, spacing { ParamDrag::Style::Inline };
    ParamDrag tail { ParamDrag::Style::Inline }, filter { ParamDrag::Style::Inline };
};

//==============================================================================
class VoicePanel : public juce::Component
{
public:
    VoicePanel (juce::AudioProcessorValueTreeState&, PanelLookAndFeel&);

    void show (int slot, int drumForTitle);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::AudioProcessorValueTreeState& apvts;
    std::array<std::unique_ptr<KnobSlot>, 12> knobs;
    PanelButton noiseMode { PanelButton::Style::Field }, toneMode { PanelButton::Style::Field };
    std::unique_ptr<juce::ParameterAttachment> noiseAttachment, toneAttachment;
    juce::String title;
};

//==============================================================================
class AlgorithmChoice : public juce::Button
{
public:
    explicit AlgorithmChoice (int algorithmIndex);
    void setChosen (bool isChosen) { chosen = isChosen; repaint(); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    int index;
    bool chosen = false;
};

class MasterPage : public juce::Component
{
public:
    MasterPage (juce::AudioProcessorValueTreeState&, PanelLookAndFeel&);

    void setBacklight (juce::Colour);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::AudioProcessorValueTreeState& apvts;
    std::unique_ptr<juce::ParameterAttachment> algorithmAttachment;
    std::array<std::unique_ptr<AlgorithmChoice>, fm12::kNumAlgorithms> choices;
    std::array<std::unique_ptr<ParamDrag>, 6> crossMod;
    KnobSlot drive, master;
};

} // namespace fm12ui
