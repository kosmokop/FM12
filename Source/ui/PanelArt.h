// FM12 Drums - panel artwork: colours, fonts and the drawing helpers behind
// the brushed-aluminium, well-used look.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace fm12ui
{
namespace Palette
{
    inline const juce::Colour metal      { 0xffb9bcc1 };
    inline const juce::Colour metalDark  { 0xffa2a5aa };
    inline const juce::Colour ink        { 0xff141517 }; // panel printing
    inline const juce::Colour inkSoft    { 0xff2b2c30 };
    inline const juce::Colour inkTray    { 0xff232427 };
    inline const juce::Colour screen     { 0xff141517 }; // recessed black displays
    inline const juce::Colour screenSub  { 0xff1c1d20 };
    inline const juce::Colour text       { 0xffece9e0 };
    inline const juce::Colour textDim    { 0xffa8a59c };
    inline const juce::Colour wire       { 0xff8e8b83 };
    inline const juce::Colour ledOn      { 0xffff4a3d };
    inline const juce::Colour ledOff     { 0xff4c1e1a };
    inline const juce::Colour digits     { 0xffff5a47 };
    inline const juce::Colour lcdInk     { 0xff1c2806 };
}

// Drums: 0..6 follow the engine's slots, 7 is MASTER
constexpr int kMasterKey = 7;
juce::Colour drumColour (int drum);   // stripes, lines, fills
juce::Colour drumTint (int drum);     // lighter fills that carry dark text
const char* drumLabel (int drum);     // "KICK"...
float drumWear (int drum);            // how worn its key is, 0..1

// LCD backlight choices
juce::Colour lcdBacklight (int index); // 0 green, 1 amber, 2 blue
const char* lcdBacklightName (int index);

//==============================================================================
class Fonts
{
public:
    static const Fonts& get();

    // Barlow Condensed, weight 500 / 600 / 700. trackingPx = letter spacing in px.
    juce::Font label (float px, float trackingPx = 0.0f, int weight = 600) const;
    juce::Font logo (float px, float trackingPx = 0.0f) const;  // Michroma
    juce::Font lcd (float px) const;                            // VT323
    juce::Font mono (float px) const;                           // Share Tech Mono

private:
    Fonts();
    static juce::Font make (juce::Typeface::Ptr, float px, float trackingPx);
    juce::Typeface::Ptr medium, semiBold, bold, michroma, vt323, shareTech;
};

//==============================================================================
// Artwork that is drawn once into images.
// makeBrushedMetal: width and height in physical pixels, scale = physical pixels per panel unit.
juce::Image makeBrushedMetal (int width, int height, juce::Colour base, uint32_t seed, float sheen, float scale = 1.0f);
void drawScratches (juce::Graphics&, juce::Rectangle<float> area, uint32_t seed, int count);
void drawGrime (juce::Graphics&, juce::Point<float> centre, float radiusX, float radiusY, juce::Colour);
void drawScrew (juce::Graphics&, juce::Point<float> centre, float rotationDegrees);
juce::Image knobImage (int diameter); // spun aluminium cap, drawn at 2x and cached

//==============================================================================
// Pieces drawn on every paint
void drawRecess (juce::Graphics&, juce::Rectangle<float>, float cornerRadius, juce::Colour fill);
void drawPlastic (juce::Graphics&, juce::Rectangle<float>, float cornerRadius, float wear, bool lit, bool pressed);
void drawLed (juce::Graphics&, juce::Point<float> centre, float diameter, bool on, float glow);
void drawGlowText (juce::Graphics&, const juce::String&, const juce::Font&, juce::Rectangle<float>,
                   juce::Justification, juce::Colour, float glowRadius);
void drawKnob (juce::Graphics&, juce::Rectangle<float> area, float angleRadians, bool enabled);
void drawFadedText (juce::Graphics&, const juce::String&, const juce::Font&, juce::Rectangle<float>,
                    juce::Justification, juce::Colour); // printing rubbed away in the middle

//==============================================================================
// Knob drawing for juce::Slider
class PanelLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
};

} // namespace fm12ui
