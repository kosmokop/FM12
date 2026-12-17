// FM12 Drums - panel artwork
#include "PanelArt.h"

#include "BinaryData.h"

#include <map>
#include <vector>

namespace fm12ui
{
//==============================================================================
juce::Colour drumColour (int drum)
{
    static const juce::uint32 c[] = { 0xffe8553b, 0xfff2a93b, 0xffe7d84a, 0xff3cc7a6, 0xff5b9bf0, 0xffb18cf0, 0xfff07fb2, 0xffd9d6cc };
    return juce::Colour (c[juce::jlimit (0, 7, drum)]);
}

juce::Colour drumTint (int drum)
{
    static const juce::uint32 c[] = { 0xfff28b72, 0xfff5b95e, 0xffede06e, 0xff5ed3b7, 0xff82b2f4, 0xffc3a6f4, 0xfff49cc4, 0xffece9e0 };
    return juce::Colour (c[juce::jlimit (0, 7, drum)]);
}

const char* drumLabel (int drum)
{
    static const char* names[] = { "KICK", "SNARE", "HATS", "TOMS", "PERC", "CYMBAL", "CLAP", "MASTER" };
    return names[juce::jlimit (0, 7, drum)];
}

float drumWear (int drum)
{
    static const float wear[] = { 0.95f, 0.85f, 0.6f, 0.3f, 0.2f, 0.15f, 0.45f, 0.1f };
    return wear[juce::jlimit (0, 7, drum)];
}

juce::Colour lcdBacklight (int index)
{
    static const juce::uint32 c[] = { 0xffa9bd52, 0xffe8a33d, 0xff7fb8e6 };
    return juce::Colour (c[juce::jlimit (0, 2, index)]);
}

const char* lcdBacklightName (int index)
{
    static const char* names[] = { "Green", "Amber", "Blue" };
    return names[juce::jlimit (0, 2, index)];
}

//==============================================================================
Fonts::Fonts()
{
    auto load = [] (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); };

    medium    = load (BinaryData::barlowcondensed_medium_ttf,   BinaryData::barlowcondensed_medium_ttfSize);
    semiBold  = load (BinaryData::barlowcondensed_semibold_ttf, BinaryData::barlowcondensed_semibold_ttfSize);
    bold      = load (BinaryData::barlowcondensed_bold_ttf,     BinaryData::barlowcondensed_bold_ttfSize);
    michroma  = load (BinaryData::michroma_ttf,                 BinaryData::michroma_ttfSize);
    vt323     = load (BinaryData::vt323_ttf,                    BinaryData::vt323_ttfSize);
    shareTech = load (BinaryData::sharetechmono_ttf,            BinaryData::sharetechmono_ttfSize);
}

const Fonts& Fonts::get()
{
    static const Fonts fonts;
    return fonts;
}

juce::Font Fonts::make (juce::Typeface::Ptr typeface, float px, float trackingPx)
{
    auto options = juce::FontOptions (typeface).withPointHeight (px);

    if (std::abs (trackingPx) > 1.0e-4f)
        options = options.withKerningFactor (trackingPx / (px * 1.2f));

    return juce::Font (options);
}

juce::Font Fonts::label (float px, float trackingPx, int weight) const
{
    return make (weight >= 700 ? bold : (weight >= 600 ? semiBold : medium), px, trackingPx);
}

juce::Font Fonts::logo (float px, float trackingPx) const { return make (michroma, px, trackingPx); }
juce::Font Fonts::lcd (float px) const                    { return make (vt323, px, 0.0f); }
juce::Font Fonts::mono (float px) const                   { return make (shareTech, px, 0.0f); }

//==============================================================================
juce::Image makeBrushedMetal (int width, int height, juce::Colour base, uint32_t seed, float sheen, float scale)
{
    juce::Image image (juce::Image::RGB, width, height, false);
    juce::Random rng ((juce::int64) seed);
    scale = juce::jmax (1.0f, scale);

    // Smoothing from one pixel row to the next, adjusted so the drift covers the
    // same distance on the panel at any resolution, with the same strength.
    auto smoothing = [scale] (float perUnit, float freshPerUnit, float& keep, float& fresh)
    {
        const float variance = freshPerUnit * freshPerUnit / (1.0f - perUnit * perUnit);
        keep = std::pow (perUnit, 1.0f / scale);
        fresh = std::sqrt (variance * (1.0f - keep * keep));
    };

    // Fine brushing: every row a little lighter or darker than the next
    float slowKeep = 0.0f, slowFresh = 0.0f;
    smoothing (0.7f, 0.6f, slowKeep, slowFresh);

    std::vector<float> rowOffset ((size_t) height);
    float slow = 0.0f;
    for (auto& v : rowOffset)
    {
        slow = slow * slowKeep + (rng.nextFloat() - 0.5f) * slowFresh;
        v = (rng.nextFloat() - 0.5f) * 13.0f + slow * 8.0f;
    }

    // Longer streaks: brightness that drifts along each row, a few rows tall
    float streakKeep = 0.0f, streakFresh = 0.0f;
    smoothing (0.72f, 0.28f, streakKeep, streakFresh);

    const int step = juce::jmax (8, juce::roundToInt (36.0f * scale));
    const int cols = width / step + 2;
    std::vector<float> streak ((size_t) (height * cols));
    for (int y = 0; y < height; ++y)
        for (int c = 0; c < cols; ++c)
        {
            const float fresh = (rng.nextFloat() - 0.5f) * 9.0f;
            const float above = y > 0 ? streak[(size_t) ((y - 1) * cols + c)] : fresh;
            streak[(size_t) (y * cols + c)] = above * streakKeep + fresh * streakFresh;
        }

    {
        juce::Image::BitmapData data (image, juce::Image::BitmapData::writeOnly);
        const float r0 = base.getRed(), g0 = base.getGreen(), b0 = base.getBlue();

        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                const int c = x / step;
                const float t = (float) (x % step) / (float) step;
                const float s = streak[(size_t) (y * cols + c)] * (1.0f - t) + streak[(size_t) (y * cols + c + 1)] * t;
                const float d = rowOffset[(size_t) y] + s + (rng.nextFloat() - 0.5f) * 3.0f;
                auto px = [d] (float v) { return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (v + d)); };
                data.setPixelColour (x, y, juce::Colour (px (r0), px (g0), px (b0)));
            }
        }
    }

    // Sheen: light falling from above, a soft diagonal highlight, darker toward the bottom
    juce::Graphics g (image);
    const auto w = (float) width, h = (float) height;

    juce::ColourGradient vertical (juce::Colours::white.withAlpha (0.36f * sheen), 0.0f, 0.0f,
                                   juce::Colours::black.withAlpha (0.16f), 0.0f, h, false);
    vertical.addColour (0.2, juce::Colours::white.withAlpha (0.05f * sheen));
    vertical.addColour (0.62, juce::Colours::transparentBlack);
    g.setGradientFill (vertical);
    g.fillAll();

    juce::ColourGradient diagonal (juce::Colours::transparentWhite, w * 0.15f, 0.0f,
                                   juce::Colours::transparentWhite, w * 0.95f, h * 0.35f, false);
    diagonal.addColour (0.3, juce::Colours::white.withAlpha (0.22f * sheen));
    diagonal.addColour (0.5, juce::Colours::transparentWhite);
    diagonal.addColour (0.78, juce::Colours::white.withAlpha (0.12f * sheen));
    g.setGradientFill (diagonal);
    g.fillAll();

    return image;
}

void drawScratches (juce::Graphics& g, juce::Rectangle<float> area, uint32_t seed, int count)
{
    juce::Random rng ((juce::int64) seed);
    juce::Path light, dark, deep;

    const float ox = area.getX(), oy = area.getY(), w = area.getWidth(), h = area.getHeight();

    auto segment = [] (juce::Path& p, float x, float y, float x2, float y2, float bend)
    {
        p.startNewSubPath (x, y);
        p.quadraticTo ((x + x2) * 0.5f + bend, (y + y2) * 0.5f + bend * 0.4f, x2, y2);
    };

    // Long scuffs along the top and bottom edges, from sliding in and out of racks
    for (int i = 0; i < 8; ++i)
    {
        const float y = (i % 2) ? h - 3.0f - rng.nextFloat() * 10.0f : 2.0f + rng.nextFloat() * 10.0f;
        const float x = rng.nextFloat() * w * 0.8f;
        const float len = 120.0f + rng.nextFloat() * 260.0f;
        segment (light, ox + x, oy + y, ox + juce::jmin (w, x + len), oy + y + (rng.nextFloat() - 0.5f) * 3.0f,
                 (rng.nextFloat() - 0.5f) * 2.0f);
    }

    for (int i = 0; i < count; ++i)
    {
        const float x = rng.nextFloat() * w, y = rng.nextFloat() * h;
        const bool along = rng.nextFloat() < 0.6f;
        const float len = along ? 24.0f + rng.nextFloat() * 110.0f : 6.0f + rng.nextFloat() * 30.0f;
        const float angle = along ? (rng.nextFloat() - 0.5f) * 0.14f : rng.nextFloat() * juce::MathConstants<float>::pi;
        const float x2 = x + std::cos (angle) * len, y2 = y + std::sin (angle) * len;
        const float bend = (rng.nextFloat() - 0.5f) * 6.0f;
        const float pick = rng.nextFloat();
        segment (pick < 0.58f ? light : (pick < 0.9f ? dark : deep), ox + x, oy + y, ox + x2, oy + y2, bend);
    }

    const juce::PathStrokeType thin (0.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.strokePath (light, thin);
    g.setColour (juce::Colour (0xff1c1a18).withAlpha (0.26f));
    g.strokePath (dark, thin);
    g.setColour (juce::Colour (0xff1c1a18).withAlpha (0.34f));
    g.strokePath (deep, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void drawGrime (juce::Graphics& g, juce::Point<float> centre, float radiusX, float radiusY, juce::Colour colour)
{
    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::scale (1.0f, radiusY / radiusX, centre.x, centre.y));

    juce::ColourGradient blob (colour, centre.x, centre.y, colour.withAlpha (0.0f), centre.x + radiusX, centre.y, true);
    blob.addColour (0.7, colour.withAlpha (0.0f));
    g.setGradientFill (blob);
    g.fillEllipse (centre.x - radiusX, centre.y - radiusX, radiusX * 2.0f, radiusX * 2.0f);
}

void drawScrew (juce::Graphics& g, juce::Point<float> c, float rotationDegrees)
{
    const float r = 10.0f;

    g.setColour (juce::Colour (0xff2d2820).withAlpha (0.24f)); // dirt ring around the head
    g.fillEllipse (c.x - r - 4.0f, c.y - r - 4.0f, (r + 4.0f) * 2.0f, (r + 4.0f) * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (c.x - r, c.y - r + 1.0f, r * 2.0f, r * 2.0f);

    juce::ColourGradient head (juce::Colour (0xfff2f3f5), c.x - r * 0.3f, c.y - r * 0.4f,
                               juce::Colour (0xff6e7278), c.x + r, c.y + r, true);
    head.addColour (0.6, juce::Colour (0xffa7abb1));
    g.setGradientFill (head);
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

    juce::Path cross;
    cross.addRectangle (-6.0f, -1.0f, 12.0f, 2.0f);
    cross.addRectangle (-1.0f, -6.0f, 2.0f, 12.0f);
    g.setColour (juce::Colour (0xff3b3e43));
    g.fillPath (cross, juce::AffineTransform::rotation (juce::degreesToRadians (rotationDegrees)).translated (c));
}

juce::Image knobImage (int diameter)
{
    static std::map<int, juce::Image> cache;
    if (auto it = cache.find (diameter); it != cache.end())
        return it->second;

    const int scale = 2;
    const float d = (float) (diameter * scale);
    const int size = diameter * scale + 4 * scale * 2;
    juce::Image image (juce::Image::ARGB, size, size, true);
    juce::Graphics g (image);

    const float cx = (float) size * 0.5f, cy = (float) size * 0.5f - (float) scale, r = d * 0.5f;

    // shadow onto the panel
    g.setColour (juce::Colours::black.withAlpha (0.32f));
    g.fillEllipse (cx - r, cy - r + 3.0f * (float) scale, r * 2.0f, r * 2.0f);

    // spun finish: thin wedges following a conic pattern
    const juce::Colour stops[] = { juce::Colour (0xffdadde1), juce::Colour (0xff9ea2a8), juce::Colour (0xffe9ebee),
                                   juce::Colour (0xffa4a8ae), juce::Colour (0xffe0e3e6), juce::Colour (0xff999da3),
                                   juce::Colour (0xffe7e9ec), juce::Colour (0xffa3a7ad), juce::Colour (0xffdadde1) };
    const float pos[] = { 0.0f, 0.12f, 0.25f, 0.38f, 0.5f, 0.63f, 0.75f, 0.88f, 1.0f };
    const int wedges = 180;
    const float offset = juce::degreesToRadians (20.0f);

    for (int i = 0; i < wedges; ++i)
    {
        const float t = ((float) i + 0.5f) / (float) wedges;
        int k = 0;
        while (k < 7 && t > pos[k + 1])
            ++k;
        const float u = (t - pos[k]) / (pos[k + 1] - pos[k]);
        g.setColour (stops[k].interpolatedWith (stops[k + 1], u));

        const float a0 = offset + juce::MathConstants<float>::twoPi * (float) i / (float) wedges;
        const float a1 = offset + juce::MathConstants<float>::twoPi * (float) (i + 1) / (float) wedges + 0.004f;
        juce::Path wedge;
        wedge.addPieSegment (cx - r, cy - r, r * 2.0f, r * 2.0f, a0, a1, 0.0f);
        g.fillPath (wedge);
    }

    // machined step, rim and top highlight
    g.setColour (juce::Colours::black.withAlpha (0.2f));
    g.drawEllipse (cx - r * 0.58f, cy - r * 0.58f, r * 1.16f, r * 1.16f, r * 0.05f);
    g.setColour (juce::Colour (0xff232427));
    g.drawEllipse (cx - r + (float) scale, cy - r + (float) scale, r * 2.0f - 2.0f * (float) scale, r * 2.0f - 2.0f * (float) scale,
                   2.0f * (float) scale);

    juce::Path rim;
    rim.addCentredArc (cx, cy, r - 2.5f * (float) scale, r - 2.5f * (float) scale, 0.0f, -1.1f, 1.1f, true);
    g.setColour (juce::Colours::white.withAlpha (0.65f));
    g.strokePath (rim, juce::PathStrokeType (1.0f * (float) scale));

    cache[diameter] = image;
    return image;
}

//==============================================================================
void drawRecess (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour fill)
{
    g.setColour (juce::Colours::white.withAlpha (0.35f)); // lip catching the light
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), radius);
    g.setColour (fill);
    g.fillRoundedRectangle (r, radius);

    {
        juce::Graphics::ScopedSaveState state (g);
        juce::Path clip;
        clip.addRoundedRectangle (r, radius);
        g.reduceClipRegion (clip);

        juce::ColourGradient top (juce::Colours::black.withAlpha (0.85f), 0.0f, r.getY(),
                                  juce::Colours::transparentBlack, 0.0f, r.getY() + 9.0f, false);
        g.setGradientFill (top);
        g.fillRect (r.withHeight (9.0f));

        juce::ColourGradient left (juce::Colours::black.withAlpha (0.45f), r.getX(), 0.0f,
                                   juce::Colours::transparentBlack, r.getX() + 5.0f, 0.0f, false);
        g.setGradientFill (left);
        g.fillRect (r.withWidth (5.0f));

        juce::ColourGradient right (juce::Colours::black.withAlpha (0.45f), r.getRight(), 0.0f,
                                    juce::Colours::transparentBlack, r.getRight() - 5.0f, 0.0f, false);
        g.setGradientFill (right);
        g.fillRect (r.withLeft (r.getRight() - 5.0f));
    }

    g.setColour (juce::Colour (0xff070708));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

void drawPlastic (juce::Graphics& g, juce::Rectangle<float> r, float radius, float wear, bool lit, bool pressed)
{
    g.setColour (juce::Colours::black.withAlpha (0.28f));
    g.fillRoundedRectangle (r.translated (0.0f, 2.0f).expanded (0.5f), radius);
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), radius);

    const auto body = pressed ? r.translated (0.0f, 1.0f) : r;
    auto topColour = lit ? juce::Colour (0xff4b4d54) : juce::Colour (0xff3e4046);
    auto bottomColour = lit ? juce::Colour (0xff383a40) : juce::Colour (0xff2c2e33);

    if (pressed)
    {
        topColour = topColour.darker (0.25f);
        bottomColour = bottomColour.darker (0.1f);
    }

    juce::ColourGradient grad (topColour, 0.0f, body.getY(), bottomColour, 0.0f, body.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (body, radius);

    if (wear > 0.01f) // shiny patch where fingers land
    {
        juce::Graphics::ScopedSaveState state (g);
        juce::Path clip;
        clip.addRoundedRectangle (body, radius);
        g.reduceClipRegion (clip);
        drawGrime (g, { body.getCentreX(), body.getY() + body.getHeight() * 0.58f },
                   body.getWidth() * 0.62f, body.getHeight() * 0.46f, juce::Colours::white.withAlpha (0.14f * wear));
    }

    g.setColour (juce::Colour (0xff17181a));
    g.drawRoundedRectangle (body.reduced (0.5f), radius, 1.0f);
}

void drawLed (juce::Graphics& g, juce::Point<float> c, float diameter, bool on, float glow)
{
    if (on && glow > 0.0f)
    {
        const float halo = diameter * 1.7f;
        juce::ColourGradient grad (Palette::ledOn.withAlpha (0.6f * juce::jmin (1.0f, glow)), c.x, c.y,
                                   Palette::ledOn.withAlpha (0.0f), c.x + halo, c.y, true);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - halo, c.y - halo, halo * 2.0f, halo * 2.0f);
    }

    g.setColour (on ? Palette::ledOn : Palette::ledOff);
    g.fillEllipse (c.x - diameter * 0.5f, c.y - diameter * 0.5f, diameter, diameter);

    if (on)
    {
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.fillEllipse (c.x - diameter * 0.25f, c.y - diameter * 0.32f, diameter * 0.32f, diameter * 0.24f);
    }
}

void drawGlowText (juce::Graphics& g, const juce::String& text, const juce::Font& font, juce::Rectangle<float> area,
                   juce::Justification justification, juce::Colour colour, float glowRadius)
{
    juce::GlyphArrangement glyphs;
    glyphs.addFittedText (font, text, area.getX(), area.getY(), area.getWidth(), area.getHeight(), justification, 1);
    juce::Path path;
    glyphs.createPath (path);

    if (glowRadius > 0.0f)
        juce::DropShadow (colour.withAlpha (0.65f), juce::roundToInt (glowRadius), {}).drawForPath (g, path);

    g.setColour (colour);
    g.fillPath (path);
}

void drawKnob (juce::Graphics& g, juce::Rectangle<float> area, float angle, bool enabled)
{
    const float d = juce::jmin (area.getWidth(), area.getHeight());
    const auto centre = area.getCentre();
    const auto image = knobImage (juce::roundToInt (d));
    const float pad = 4.0f; // knobImage margin at 1x

    g.setOpacity (enabled ? 1.0f : 0.5f);
    g.drawImage (image, { centre.x - d * 0.5f - pad, centre.y - d * 0.5f - pad + 1.0f, d + pad * 2.0f, d + pad * 2.0f },
                 juce::RectanglePlacement::stretchToFit);
    g.setOpacity (1.0f);

    const float r = d * 0.5f;
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.0f, -(r - 3.0f), 2.0f, r * 0.62f, 1.0f);
    g.setColour (enabled ? juce::Colour (0xff151618) : juce::Colour (0x80151618));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void drawFadedText (juce::Graphics& g, const juce::String& text, const juce::Font& font, juce::Rectangle<float> area,
                    juce::Justification justification, juce::Colour colour)
{
    const float textWidth = juce::GlyphArrangement::getStringWidth (font, text);
    const float x0 = justification.testFlags (juce::Justification::left) ? area.getX() : area.getCentreX() - textWidth * 0.5f;

    juce::ColourGradient worn (colour, x0, 0.0f, colour, x0 + textWidth, 0.0f, false);
    worn.addColour (0.28, colour);
    worn.addColour (0.42, colour.withMultipliedAlpha (0.4f));
    worn.addColour (0.58, colour);
    g.setGradientFill (worn);
    g.setFont (font);
    g.drawText (text, area, justification, false);
}

//==============================================================================
void PanelLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float rotaryStartAngle, float rotaryEndAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    drawKnob (g, bounds, angle, slider.isEnabled());
}

} // namespace fm12ui
