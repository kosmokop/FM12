// FM12 Drums - panel controls
#include "PanelControls.h"

namespace fm12ui
{
//==============================================================================
PanelButton::PanelButton (Style s, const juce::String& caption)
    : juce::Button (caption), style (s), label (caption)
{
    setTitle (caption);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PanelButton::setLed (bool on, float glow)
{
    if (on != ledOn || ! juce::approximatelyEqual (glow, ledGlow))
    {
        ledOn = on;
        ledGlow = glow;
        repaint();
    }
}

void PanelButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto& fonts = Fonts::get();
    auto r = getLocalBounds().toFloat();

    if (style == Style::Toggle || style == Style::Field)
    {
        r = r.reduced (0.5f);

        if (style == Style::Toggle)
        {
            g.setColour (selected ? Palette::text : juce::Colour (0xff2e3034));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (juce::Colour (0xff55585f));
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
            g.setColour (selected ? juce::Colour (0xff17181a) : Palette::textDim.withMultipliedBrightness (highlighted ? 1.15f : 1.0f));
            g.setFont (fonts.label (13.0f, 1.0f, 600));
            g.drawText (label, r, juce::Justification::centred, false);
        }
        else
        {
            g.setColour (Palette::screenSub.brighter (highlighted ? 0.08f : 0.0f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (Palette::text);
            g.setFont (fonts.label (fontSize, 0.5f, 600));
            g.drawText (label, r.withTrimmedLeft (8.0f).withTrimmedRight (22.0f), juce::Justification::centredLeft, true);

            juce::Path chevron; // this field cycles through choices
            const float cx = r.getRight() - 12.0f, cy = r.getCentreY();
            chevron.startNewSubPath (cx - 4.0f, cy - 2.0f);
            chevron.lineTo (cx, cy + 2.0f);
            chevron.lineTo (cx + 4.0f, cy - 2.0f);
            g.setColour (Palette::textDim);
            g.strokePath (chevron, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        return;
    }

    const float radius = style == Style::Key ? 5.0f : 4.0f;
    drawPlastic (g, r, radius, wear, selected, down);

    const auto body = down ? r.translated (0.0f, 1.0f) : r;
    const float fade = 1.0f - 0.32f * wear;

    if (style == Style::Key)
    {
        if (! stripe.isTransparent())
        {
            juce::Graphics::ScopedSaveState state (g);
            juce::Path clip;
            clip.addRoundedRectangle (body, radius);
            g.reduceClipRegion (clip);

            auto strip = body.withHeight (6.0f);
            if (stripeChipped) // paint worn through in places
            {
                const float w = strip.getWidth();
                const float cuts[][3] = { { 0.0f, 0.17f, 1.0f }, { 0.21f, 0.58f, 1.0f }, { 0.58f, 0.63f, 0.25f }, { 0.63f, 0.86f, 1.0f }, { 0.89f, 1.0f, 1.0f } };
                for (const auto& c : cuts)
                {
                    g.setColour (stripe.withMultipliedAlpha (c[2]));
                    g.fillRect (strip.getX() + w * c[0], strip.getY(), w * (c[1] - c[0]), strip.getHeight());
                }
            }
            else
            {
                g.setColour (stripe);
                g.fillRect (strip);
            }
        }

        if (! outline.isTransparent())
        {
            g.setColour (outline);
            g.drawRoundedRectangle (body.reduced (0.5f), radius, 1.0f);
        }

        g.setColour (Palette::text.withAlpha (fade));
        g.setFont (fonts.label (16.0f, 1.5f, 600));
        g.drawText (label, body.withTrimmedLeft (12.0f).withTrimmedBottom (9.0f).withTrimmedRight (30.0f),
                    juce::Justification::bottomLeft, false);
        drawLed (g, { body.getRight() - 17.0f, body.getBottom() - 16.0f }, 10.0f, ledOn, ledGlow);
    }
    else if (style == Style::Mode)
    {
        g.setColour (Palette::text.withAlpha (1.0f - 0.3f * wear));
        g.setFont (fonts.label (13.0f, 0.5f, 600));
        g.drawText (label, body.withTrimmedLeft (10.0f).withTrimmedRight (22.0f), juce::Justification::centredLeft, false);
        drawLed (g, { body.getRight() - 14.5f, body.getCentreY() }, 9.0f, ledOn, ledGlow);
    }
    else if (style == Style::Wide)
    {
        g.setColour (Palette::text.withAlpha (1.0f - 0.25f * wear));
        g.setFont (fonts.label (13.0f, 1.5f, 600));
        g.drawText (label, body, juce::Justification::centred, false);
    }
    else // Plain
    {
        g.setColour (Palette::text.withAlpha (1.0f - 0.25f * wear));
        if (arrow != 0)
        {
            juce::Path chevron;
            const float cx = body.getCentreX(), cy = body.getCentreY(), s = 5.0f * (float) arrow;
            chevron.startNewSubPath (cx - s * 0.5f, cy - 5.0f); // the tip points the way the arrow goes
            chevron.lineTo (cx + s * 0.5f, cy);
            chevron.lineTo (cx - s * 0.5f, cy + 5.0f);
            g.strokePath (chevron, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {
            g.setFont (fonts.label (15.0f, 0.0f, 600));
            g.drawText (label, body, juce::Justification::centred, false);
        }
    }
}

//==============================================================================
ParamDrag::ParamDrag (Style s) : style (s)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setWantsKeyboardFocus (false);
}

ParamDrag::~ParamDrag() = default;

void ParamDrag::bind (juce::RangedAudioParameter* p, std::function<juce::String (float)> formatter,
                      const juce::String& newPrefix, const juce::String& newUnit)
{
    attachment.reset();
    parameter = p;
    format = std::move (formatter);
    prefix = newPrefix;
    unit = newUnit;

    if (parameter != nullptr)
    {
        setTitle (parameter->getName (64));
        attachment = std::make_unique<juce::ParameterAttachment> (*parameter, [this] (float v)
        {
            value = v;
            repaint();
            if (onValueChange)
                onValueChange();
        });
        attachment->sendInitialUpdate();
    }

    repaint();
}

void ParamDrag::unbind()
{
    attachment.reset();
    parameter = nullptr;
    repaint();
}

juce::String ParamDrag::text() const
{
    if (parameter == nullptr)
        return "-";
    return format ? format (value) : parameter->getCurrentValueAsText();
}

void ParamDrag::paint (juce::Graphics& g)
{
    const auto& fonts = Fonts::get();
    const auto r = getLocalBounds().toFloat();

    switch (style)
    {
        case Style::LedReadout:
        {
            g.setColour (juce::Colour (0xff120707));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (juce::Colour (0xff050505));
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
            drawGlowText (g, text(), fonts.mono (fontSize), r.withTrimmedLeft (10.0f).withTrimmedRight (56.0f),
                          juce::Justification::centredLeft, Palette::digits, 8.0f);
            g.setColour (juce::Colour (0xffe89a90));
            g.setFont (fonts.label (12.0f, 1.0f, 600));
            g.drawText (unit, r.withTrimmedRight (10.0f), juce::Justification::centredRight, false);
            break;
        }

        case Style::Bar:
        {
            g.setColour (Palette::textDim);
            g.setFont (fonts.label (13.0f, 1.0f, 600));
            g.drawText (prefix, r.withWidth (40.0f), juce::Justification::centredLeft, false);

            const auto track = juce::Rectangle<float> (44.0f, r.getCentreY() - 4.0f, r.getWidth() - 72.0f, 8.0f);
            g.setColour (juce::Colour (0xff3a3c41));
            g.fillRoundedRectangle (track, 4.0f);

            const float n = parameter != nullptr ? parameter->convertTo0to1 (value) : 0.0f;
            if (n > 0.0f)
            {
                juce::Graphics::ScopedSaveState state (g);
                juce::Path clip;
                clip.addRoundedRectangle (track, 4.0f);
                g.reduceClipRegion (clip);
                g.setColour (accent);
                g.fillRect (track.withWidth (track.getWidth() * n));
            }

            g.setColour (Palette::text);
            g.setFont (fonts.mono (15.0f));
            g.drawText (text(), r.withTrimmedLeft (r.getWidth() - 24.0f), juce::Justification::centredRight, false);
            break;
        }

        case Style::Inline:
        {
            g.setFont (fonts.label (fontSize, 1.0f, 600));
            const auto prefixFont = fonts.label (fontSize, 1.0f, 600);
            const float prefixWidth = prefix.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (prefixFont, prefix + " ");
            g.setColour (Palette::textDim);
            g.drawText (prefix, r, juce::Justification::centredLeft, false);
            g.setColour (Palette::text);
            g.drawText (text() + (unit.isEmpty() ? juce::String() : " " + unit), r.withTrimmedLeft (prefixWidth),
                        juce::Justification::centredLeft, false);
            break;
        }

        case Style::Lcd:
        {
            g.setColour (backlight);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (juce::Colour (0xff050505));
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
            g.setColour (Palette::lcdInk);
            g.setFont (fonts.lcd (fontSize));
            g.drawText (text(), r, juce::Justification::centred, false);
            break;
        }

        case Style::PanelValue:
        {
            g.setColour (juce::Colour (0xff1a1b1e));
            g.setFont (fonts.mono (fontSize));
            g.drawText (text(), r, juce::Justification::centred, false);
            break;
        }
    }
}

void ParamDrag::mouseDown (const juce::MouseEvent&)
{
    if (attachment == nullptr)
        return;

    dragStart = parameter->convertTo0to1 (value);
    dragging = true;
    attachment->beginGesture();
}

void ParamDrag::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    const float sensitivity = e.mods.isShiftDown() ? 0.0008f : 0.005f;
    const float n = juce::jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() * sensitivity);
    attachment->setValueAsPartOfGesture (parameter->convertFrom0to1 (n));
}

void ParamDrag::mouseUp (const juce::MouseEvent&)
{
    if (dragging && attachment != nullptr)
        attachment->endGesture();
    dragging = false;
}

void ParamDrag::mouseDoubleClick (const juce::MouseEvent&)
{
    if (attachment != nullptr && dragging) // the second click of a double-click has opened a gesture
        attachment->setValueAsPartOfGesture (parameter->convertFrom0to1 (parameter->getDefaultValue()));
}

void ParamDrag::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (attachment == nullptr)
        return;

    const auto& range = parameter->getNormalisableRange();
    float v = value;

    if (range.interval >= 1.0f) // choices and whole numbers: one step per notch
        v = juce::jlimit (range.start, range.end, v + (wheel.deltaY > 0 ? range.interval : -range.interval));
    else
        v = parameter->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, parameter->convertTo0to1 (value)
                                                                    + wheel.deltaY * (e.mods.isShiftDown() ? 0.02f : 0.1f)));

    attachment->setValueAsCompleteGesture (v);
}

//==============================================================================
void LcdDisplay::setLines (const juce::String& first, const juce::String& second)
{
    if (first != line1 || second != line2)
    {
        line1 = first;
        line2 = second;
        setTitle (first.trim() + ". " + second.trim());
        repaint();
    }
}

void LcdDisplay::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    juce::Path glass;
    glass.addRoundedRectangle (r, 3.0f);

    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (glass);
    g.fillAll (backlight);

    // uneven, slightly aged backlight
    drawGrime (g, { r.getWidth() * 0.32f, r.getHeight() * 0.4f }, r.getWidth() * 0.7f, r.getHeight() * 0.9f,
               juce::Colour (0xffffffe6).withAlpha (0.16f));

    const auto edge = juce::Colour (0xff281e00).withAlpha (0.5f);
    const float depth = 24.0f;
    auto fade = [&] (float x1, float y1, float x2, float y2, juce::Rectangle<float> area)
    {
        juce::ColourGradient grad (edge, x1, y1, edge.withAlpha (0.0f), x2, y2, false);
        g.setGradientFill (grad);
        g.fillRect (area);
    };
    fade (0.0f, 0.0f, 0.0f, depth, r.withHeight (depth));
    fade (0.0f, r.getBottom(), 0.0f, r.getBottom() - depth, r.withTop (r.getBottom() - depth));
    fade (0.0f, 0.0f, depth, 0.0f, r.withWidth (depth));
    fade (r.getRight(), 0.0f, r.getRight() - depth, 0.0f, r.withLeft (r.getRight() - depth));

    g.setColour (Palette::lcdInk);
    g.setFont (Fonts::get().lcd (30.0f));
    g.drawText (line1, juce::Rectangle<float> (16.0f, 10.0f, r.getWidth() - 32.0f, 32.0f), juce::Justification::centredLeft, false);
    g.drawText (line2, juce::Rectangle<float> (16.0f, 42.0f, r.getWidth() - 32.0f, 32.0f), juce::Justification::centredLeft, false);
}

void LcdDisplay::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return;

    juce::PopupMenu menu;
    menu.addSectionHeader ("Display backlight");
    for (int i = 0; i < 3; ++i)
        menu.addItem (i + 1, lcdBacklightName (i));

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe = juce::Component::SafePointer<LcdDisplay> (this)] (int result)
    {
        if (result > 0 && safe != nullptr && safe->onBacklightChosen)
            safe->onBacklightChosen (result - 1);
    });
}

void LedReadout::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 4.0f);
    g.setColour (juce::Colour (0xff120707));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (juce::Colour (0xff050505));
    g.drawRoundedRectangle (r.reduced (1.0f), 4.0f, 2.0f);
    drawGlowText (g, text, Fonts::get().mono (38.0f), r, juce::Justification::centred, Palette::ledOn, 10.0f);
}

//==============================================================================
void OpCell::setInfo (int opNumber, int ownerDrum, bool isCarrier, bool isSelected)
{
    if (opNumber != number || ownerDrum != owner || isCarrier != carrier || isSelected != selected)
    {
        number = opNumber;
        owner = ownerDrum;
        carrier = isCarrier;
        selected = isSelected;
        setTitle ("Operator " + juce::String (number) + ", " + drumLabel (owner) + (carrier ? " carrier" : " modulator"));
        repaint();
    }
}

void OpCell::setLevel (float newLevel)
{
    if (std::abs (newLevel - level) > 0.02f || (newLevel <= 0.0f && level > 0.0f))
    {
        level = newLevel;
        repaint();
    }
}

void OpCell::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const auto colour = drumColour (owner);
    const bool hot = level > 0.03f;

    drawRecess (g, r, 4.0f, Palette::screen);

    {
        juce::Graphics::ScopedSaveState state (g);
        juce::Path clip;
        clip.addRoundedRectangle (r, 4.0f);
        g.reduceClipRegion (clip);

        g.setColour (selected || hot ? colour : colour.withAlpha (0.33f));
        g.fillRect (r.withHeight (5.0f));

        if (hot) // light spilling down from the cap while the operator sounds
        {
            juce::ColourGradient spill (colour.withAlpha (0.45f * level), 0.0f, 5.0f, colour.withAlpha (0.0f), 0.0f, 24.0f, false);
            g.setGradientFill (spill);
            g.fillRect (r.withTrimmedTop (5.0f).withHeight (19.0f));
        }
    }

    if (selected)
    {
        g.setColour (colour);
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    }

    const auto& fonts = Fonts::get();
    g.setColour (selected || hot ? Palette::text : Palette::wire);
    g.setFont (fonts.logo (14.0f));
    g.drawText (juce::String (number), r.withTrimmedTop (8.0f).withHeight (18.0f), juce::Justification::centred, false);
    g.setFont (fonts.label (11.0f, 1.0f, 600));
    g.drawText (carrier ? "CAR" : "MOD", r.withTrimmedTop (27.0f).withHeight (13.0f), juce::Justification::centred, false);

    if (level > 0.005f)
    {
        g.setColour (colour);
        g.fillRect (r.getX() + 4.0f, r.getBottom() - 4.0f, (r.getWidth() - 8.0f) * juce::jmin (1.0f, level), 2.0f);
    }
}

void OpCell::mouseUp (const juce::MouseEvent& e)
{
    if (onClick && getLocalBounds().contains (e.getPosition()))
        onClick();
}

//==============================================================================
DataKnob::DataKnob()
{
    setTitle ("Data entry");
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void DataKnob::paint (juce::Graphics& g)
{
    drawKnob (g, getLocalBounds().toFloat().reduced (1.0f), angle, true);
}

void DataKnob::mouseDown (const juce::MouseEvent&)
{
    lastDragSteps = 0;
}

void DataKnob::mouseDrag (const juce::MouseEvent& e)
{
    const int steps = -e.getDistanceFromDragStartY() / 8;
    if (steps != lastDragSteps)
    {
        step (steps - lastDragSteps);
        lastDragSteps = steps;
    }
}

void DataKnob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    wheelAccumulator += wheel.deltaY;
    while (std::abs (wheelAccumulator) >= 0.08f)
    {
        const int delta = wheelAccumulator > 0.0f ? 1 : -1;
        wheelAccumulator -= 0.08f * (float) delta;
        step (delta);
    }
}

void DataKnob::step (int delta)
{
    angle += 0.3f * (float) delta;
    repaint();
    if (onStep)
        onStep (delta);
}

//==============================================================================
KnobSlot::KnobSlot (juce::AudioProcessorValueTreeState& state, PanelLookAndFeel& knobLook, float knobDiameter)
    : apvts (state), diameter (knobDiameter)
{
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (220);
    slider.setLookAndFeel (&knobLook);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

KnobSlot::~KnobSlot()
{
    attachment.reset();
    slider.setLookAndFeel (nullptr);
}

void KnobSlot::bind (const juce::String& parameterId, const juce::String& displayName, std::function<juce::String (float)> formatter)
{
    attachment.reset();
    name = displayName;
    format = std::move (formatter);
    parameter = parameterId.isNotEmpty() ? apvts.getParameter (parameterId) : nullptr;

    if (parameter != nullptr)
    {
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, parameterId, slider);
        slider.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));
        slider.setEnabled (true);
        slider.setTitle (parameter->getName (64));
    }
    else
    {
        slider.setDoubleClickReturnValue (false, 0.0);
        slider.setRange (0.0, 1.0);
        slider.setValue (0.0, juce::dontSendNotification);
        slider.setEnabled (false);
        slider.setTitle (displayName + " (not used)");
    }

    repaint();
}

void KnobSlot::resized()
{
    const int size = juce::roundToInt (diameter) + 4;
    slider.setBounds ((getWidth() - size) / 2, 0, size, size);
}

void KnobSlot::paint (juce::Graphics& g)
{
    const auto& fonts = Fonts::get();
    const float top = diameter + 6.0f;

    g.setColour (Palette::inkTray);
    g.setFont (fonts.label (12.0f, 0.5f, 700));
    g.drawText (name, juce::Rectangle<float> (0.0f, top, (float) getWidth(), 14.0f), juce::Justification::centred, false);

    juce::String valueText = "-";
    if (parameter != nullptr)
    {
        const float v = parameter->convertFrom0to1 (parameter->getValue());
        valueText = format ? format (v) : parameter->getCurrentValueAsText();
    }

    g.setColour (parameter != nullptr ? juce::Colour (0xff1a1b1e) : juce::Colour (0xff3c3f44));
    g.setFont (fonts.mono (12.0f));
    g.drawText (valueText, juce::Rectangle<float> (0.0f, top + 14.0f, (float) getWidth(), 14.0f), juce::Justification::centred, false);
}

} // namespace fm12ui
