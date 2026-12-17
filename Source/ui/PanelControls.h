// FM12 Drums - panel controls: worn plastic buttons, LED and LCD readouts,
// drag-to-edit values bound to plugin parameters, aluminium knobs.
#pragma once

#include "PanelArt.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

namespace fm12ui
{
//==============================================================================
// Hardware-style button: dark plastic cap on the metal, optional LED,
// colour stripe along the top and wear.
class PanelButton : public juce::Button
{
public:
    enum class Style
    {
        Key,       // drum keys: stripe, big label, LED bottom right
        Mode,      // mode buttons: label left, LED right
        Plain,     // small square buttons (-1, +1, arrows)
        Wide,      // plastic bar with a centred caption, no LED
        Toggle,    // RATIO / FIXED: light when selected
        Field      // flat label button on a screen (filter mode)
    };

    explicit PanelButton (Style style, const juce::String& label = {});

    void setLabel (const juce::String& newLabel) { label = newLabel; setTitle (newLabel); repaint(); }
    void setLed (bool on, float glow = 0.6f);
    void setStripe (juce::Colour colour, bool chipped) { stripe = colour; stripeChipped = chipped; repaint(); }
    void setWear (float amount) { wear = amount; repaint(); }
    void setSelected (bool shouldBeSelected) { selected = shouldBeSelected; repaint(); }
    void setOutline (juce::Colour colour) { outline = colour; repaint(); }
    void setArrow (int direction) { arrow = direction; repaint(); } // -1 left, 1 right
    void setFontSize (float px) { fontSize = px; repaint(); }

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    Style style;
    juce::String label;
    juce::Colour stripe = juce::Colours::transparentBlack, outline = juce::Colours::transparentBlack;
    bool stripeChipped = false, ledOn = false, selected = false;
    float ledGlow = 0.6f, wear = 0.0f, fontSize = 13.0f;
    int arrow = 0;
};

//==============================================================================
// Shows a parameter's value and changes it by dragging up and down (shift
// for fine steps), the mouse wheel, or double-click to reset.
class ParamDrag : public juce::Component
{
public:
    enum class Style
    {
        LedReadout, // red digits on a dark window, unit on the right
        Bar,        // "LEVEL" bar with 0-99 value
        Inline,     // dim prefix then bright value, on a screen
        Lcd,        // backlit field
        PanelValue  // printed value on the metal
    };

    explicit ParamDrag (Style style);
    ~ParamDrag() override;

    void bind (juce::RangedAudioParameter* parameter,
               std::function<juce::String (float)> formatter,
               const juce::String& prefix = {},
               const juce::String& unit = {});
    void unbind();

    float getValue() const noexcept { return value; }
    bool isBound() const noexcept { return parameter != nullptr; }

    void setAccent (juce::Colour colour) { accent = colour; repaint(); }
    void setBacklight (juce::Colour colour) { backlight = colour; repaint(); }
    void setUnit (const juce::String& newUnit) { unit = newUnit; repaint(); }
    void setFontSize (float px) { fontSize = px; repaint(); }

    std::function<void()> onValueChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    juce::String text() const;

    Style style;
    juce::RangedAudioParameter* parameter = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    std::function<juce::String (float)> format;
    juce::String prefix, unit;
    juce::Colour accent { 0xfff2a93b }, backlight { 0xffa9bd52 };
    float value = 0.0f, dragStart = 0.0f, fontSize = 13.0f;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamDrag)
};

//==============================================================================
// Two-line backlit character display. Right-click to change the backlight.
class LcdDisplay : public juce::Component
{
public:
    void setLines (const juce::String& first, const juce::String& second);
    void setBacklight (juce::Colour colour) { backlight = colour; repaint(); }

    std::function<void (int)> onBacklightChosen;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::String line1, line2;
    juce::Colour backlight { 0xffa9bd52 };
};

// Red LED readout behind a dark window (the kit number)
class LedReadout : public juce::Component
{
public:
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    void paint (juce::Graphics&) override;

private:
    juce::String text;
};

//==============================================================================
// One of the 12 operator windows: colour cap of the drum that owns it,
// number, carrier/modulator, and its live envelope level.
class OpCell : public juce::Component
{
public:
    void setInfo (int opNumber, int ownerDrum, bool isCarrier, bool isSelected);
    void setLevel (float newLevel);

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    int number = 1, owner = 0;
    bool carrier = true, selected = false;
    float level = 0.0f;
};

//==============================================================================
// Endless data-entry encoder: drag or scroll to step.
class DataKnob : public juce::Component
{
public:
    DataKnob();

    std::function<void (int)> onStep;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void step (int delta);

    float angle = 0.7f, wheelAccumulator = 0.0f;
    int lastDragSteps = 0;
};

//==============================================================================
// Aluminium knob with its printed name and value underneath.
class KnobSlot : public juce::Component
{
public:
    KnobSlot (juce::AudioProcessorValueTreeState& state, PanelLookAndFeel& lookAndFeel, float knobDiameter);
    ~KnobSlot() override;

    // Empty id = no parameter for this drum: the knob is shown greyed with a dash
    void bind (const juce::String& parameterId, const juce::String& name, std::function<juce::String (float)> formatter);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::RangedAudioParameter* parameter = nullptr;
    std::function<juce::String (float)> format;
    juce::String name;
    float diameter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobSlot)
};

} // namespace fm12ui
