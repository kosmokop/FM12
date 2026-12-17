// FM12 Drums - the edit tray
#include "Pages.h"

namespace fm12ui
{
//==============================================================================
namespace fmt
{
    juce::String hz (float v)
    {
        if (v >= 10000.0f)
            return juce::String (v / 1000.0f, 1) + "k";
        if (v >= 1000.0f)
        {
            auto s = juce::String (v / 1000.0f, 2); // "1.15k", "4.8k"
            return (s.endsWithChar ('0') ? s.dropLastCharacters (1) : s) + "k";
        }
        return juce::String (juce::roundToInt (v)) + "Hz";
    }

    juce::String ms (float v)
    {
        if (v >= 1000.0f)
            return juce::String (v / 1000.0f, 1) + "s";
        if (v < 10.0f)
            return juce::String (v, 1) + "ms";
        return juce::String (juce::roundToInt (v)) + "ms";
    }

    juce::String level99 (float v) { return juce::String (juce::roundToInt (v * 99.0f)).paddedLeft ('0', 2); }

    juce::String semis (float v)
    {
        const int s = juce::roundToInt (v);
        return (s > 0 ? "+" : "") + juce::String (s) + "st";
    }

    juce::String pan (float v)
    {
        const int p = juce::roundToInt (v * 100.0f);
        return p == 0 ? juce::String ("C") : (p < 0 ? "L" + juce::String (-p) : "R" + juce::String (p));
    }

    juce::String q (float v) { return juce::String (v, 2); }

    std::function<juce::String (float)> forParameter (const juce::String& id)
    {
        if (id.endsWith ("_tune") || id.endsWith ("_nfreq") || id.endsWith ("_tfreq") || id.endsWith ("_hz"))
            return hz;
        if (id.endsWith ("_pdecay") || id.endsWith ("_ndecay") || id.endsWith ("_attack") || id.endsWith ("_hold")
            || id.endsWith ("_decay") || id == "clap_spacing")
            return ms;
        if (id.endsWith ("_pitch") || id == "toms_spread")
            return semis;
        if (id.endsWith ("_pan"))
            return pan;
        if (id.endsWith ("_nq") || id.endsWith ("_tq"))
            return q;
        if (id == "hats_open")
            return [] (float v) { return "x" + juce::String (v, 1); };
        if (id == "master")
            return [] (float v) { return (v >= 0.0f ? "+" : "") + juce::String (v, 1) + "dB"; };
        if (id.endsWith ("_ratio"))
            return [] (float v) { return juce::String (v, 3); };
        if (id.endsWith ("_detune"))
            return [] (float v) { const int c = juce::roundToInt (v); return (c > 0 ? "+" : "") + juce::String (c) + " ct"; };
        if (id == "clap_bursts")
            return [] (float v) { return juce::String (juce::roundToInt (v)); };
        if (id.endsWith ("_level") || id.endsWith ("_noise") || id.endsWith ("_vel") || id.endsWith ("_fb")
            || id.endsWith ("_amt") || id == "drive")
            return level99;
        return {}; // choices: use the parameter's own text
    }
}

std::vector<int> operatorsFor (int algorithm, int drum)
{
    std::vector<int> ops;
    if (drum < 0 || drum >= fm12::kNumSlots)
        return ops;

    const int slot = effectiveSlot (algorithm, drum);
    const auto& alg = fm12::kAlgorithms[juce::jlimit (0, fm12::kNumAlgorithms - 1, algorithm)];
    for (int i = 0; i < fm12::kNumOps; ++i)
        if (alg.slotOf[i] == slot)
            ops.push_back (i);
    return ops;
}

int effectiveSlot (int algorithm, int drum)
{
    const auto& alg = fm12::kAlgorithms[juce::jlimit (0, fm12::kNumAlgorithms - 1, algorithm)];
    return (drum == fm12::kCymbal && alg.cymbalUsesHats) ? (int) fm12::kHats : drum;
}

namespace
{
    juce::String opId (int opIndex, const char* suffix) { return "op" + juce::String (opIndex + 1) + "_" + suffix; }

    void drawSmallCaps (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Colour colour,
                        float px = 12.0f, float tracking = 2.0f, int weight = 600)
    {
        g.setColour (colour);
        g.setFont (Fonts::get().label (px, tracking, weight));
        g.drawText (text, area, juce::Justification::centredLeft, false);
    }

    void drawChip (juce::Graphics& g, const juce::String& text, float right, float centreY, juce::Colour fill, juce::Colour ink)
    {
        const auto font = Fonts::get().label (12.0f, 1.5f, 700);
        const float w = juce::GlyphArrangement::getStringWidth (font, text) + 14.0f;
        const juce::Rectangle<float> chip (right - w, centreY - 9.0f, w, 18.0f);
        g.setColour (fill);
        g.fillRoundedRectangle (chip, 3.0f);
        g.setColour (ink);
        g.setFont (font);
        g.drawText (text, chip, juce::Justification::centred, false);
    }
}

//==============================================================================
AlgorithmView::AlgorithmView (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    setInterceptsMouseClicks (false, false);
}

void AlgorithmView::show (int algorithm, int drum)
{
    const auto& alg = fm12::kAlgorithms[juce::jlimit (0, fm12::kNumAlgorithms - 1, algorithm)];
    const auto ops = operatorsFor (algorithm, drum);

    shared = (drum == fm12::kCymbal && alg.cymbalUsesHats);
    owner = ops.empty() ? drum : alg.slotOf[ops.front()];
    shape = Shape::None;

    std::vector<int> carriers, modulators;
    for (int i : ops)
        (alg.carrier[i] ? carriers : modulators).push_back (i + 1);

    if (ops.empty())
        shape = drum == fm12::kClap ? Shape::Noise : Shape::None;
    else if (ops.size() == 2 && carriers.size() == 1)
    {
        shape = Shape::Pair;
        top = modulators.front();
        middle = carriers.front();
    }
    else if (ops.size() == 3 && carriers.size() == 2)
    {
        shape = Shape::Split;
        top = modulators.front();
        left = carriers[0];
        right = carriers[1];
    }
    else if (ops.size() == 3 && carriers.size() == 1)
    {
        shape = Shape::Stack;
        top = modulators.back();
        middle = modulators.front();
        left = carriers.front();
    }

    setTitle ("Algorithm for " + juce::String (drumLabel (drum)));
    repaint();
}

void AlgorithmView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawRecess (g, bounds, 6.0f, Palette::screen);
    drawSmallCaps (g, "ALGORITHM", { 15.0f, 12.0f, 160.0f, 15.0f }, Palette::textDim);

    const float ox = 15.0f, oy = 35.0f;
    const auto colour = drumColour (owner), fill = drumTint (owner);
    const auto& fonts = Fonts::get();

    auto line = [&] (float x, float y, float w, float h)
    {
        g.setColour (Palette::wire);
        g.fillRect (ox + x, oy + y, w, h);
    };

    auto box = [&] (float x, float y, int number, bool isCarrier)
    {
        const juce::Rectangle<float> r (ox + x, oy + y, 56.0f, 40.0f);
        g.setColour (isCarrier ? fill : juce::Colour (0xff26272b));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (colour);
        g.drawRoundedRectangle (r.reduced (1.0f), 5.0f, 2.0f);
        g.setColour (isCarrier ? juce::Colour (0xff17181a) : Palette::text);
        g.setFont (fonts.logo (16.0f));
        g.drawText (juce::String (number), r, juce::Justification::centred, false);
    };

    auto feedbackChip = [&] (float y, int number)
    {
        if (auto* p = apvts.getRawParameterValue (opId (number - 1, "fb")); p == nullptr || p->load() <= 0.0f)
            return;
        const juce::Rectangle<float> chip (ox + 126.0f, oy + y, 24.0f, 18.0f);
        g.setColour (Palette::wire);
        g.drawRoundedRectangle (chip.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (Palette::text);
        g.setFont (fonts.label (12.0f, 1.0f, 600));
        g.drawText ("FB", chip, juce::Justification::centred, false);
    };

    auto out = [&] (float y)
    {
        g.setColour (Palette::textDim);
        g.setFont (fonts.label (12.0f, 2.0f, 600));
        g.drawText ("OUT", juce::Rectangle<float> (ox + 66.0f, oy + y, 50.0f, 16.0f), juce::Justification::centred, false);
    };

    switch (shape)
    {
        case Shape::Pair:
            line (90.0f, 70.0f, 2.0f, 50.0f);
            line (90.0f, 160.0f, 2.0f, 26.0f);
            box (63.0f, 30.0f, top, false);
            box (63.0f, 120.0f, middle, true);
            feedbackChip (41.0f, top);
            out (190.0f);
            break;

        case Shape::Split:
            line (90.0f, 60.0f, 2.0f, 24.0f);
            line (34.0f, 84.0f, 112.0f, 2.0f);
            line (34.0f, 84.0f, 2.0f, 26.0f);
            line (144.0f, 84.0f, 2.0f, 26.0f);
            line (34.0f, 150.0f, 2.0f, 20.0f);
            line (144.0f, 150.0f, 2.0f, 20.0f);
            line (34.0f, 170.0f, 112.0f, 2.0f);
            line (90.0f, 170.0f, 2.0f, 20.0f);
            box (63.0f, 20.0f, top, false);
            box (7.0f, 110.0f, left, true);
            box (117.0f, 110.0f, right, true);
            feedbackChip (31.0f, top);
            out (194.0f);
            break;

        case Shape::Stack:
            line (90.0f, 40.0f, 2.0f, 24.0f);
            line (90.0f, 104.0f, 2.0f, 24.0f);
            line (90.0f, 168.0f, 2.0f, 22.0f);
            box (63.0f, 0.0f, top, false);
            box (63.0f, 64.0f, middle, false);
            box (63.0f, 128.0f, left, true);
            feedbackChip (11.0f, top);
            out (194.0f);
            break;

        case Shape::Noise:
        {
            const juce::Rectangle<float> r (ox, oy + 40.0f, 180.0f, 72.0f);
            const float dashes[] = { 6.0f, 4.0f };
            juce::Path outline, dashed;
            outline.addRoundedRectangle (r.reduced (1.0f), 6.0f);
            juce::PathStrokeType (2.0f).createDashedStroke (dashed, outline, dashes, 2);
            g.setColour (drumTint (fm12::kClap));
            g.fillPath (dashed);
            g.setFont (fonts.label (15.0f, 1.0f, 600));
            g.drawFittedText (juce::String::fromUTF8 ("NOISE GENERATOR\nBAND-PASS  \xc2\xb7  BURSTS"), r.toNearestInt(),
                              juce::Justification::centred, 2);
            line (90.0f, 120.0f, 2.0f, 66.0f);
            out (190.0f);
            break;
        }

        case Shape::None:
            break;
    }

    const juce::String note = shared ? "Borrowed from the hats: same operators,\nlong decay, and it cuts the hats off."
                            : (shape == Shape::Noise ? "No operators: filtered noise\nwith fast bursts."
                                                     : "Filled = carrier (heard)\nOutlined = modulator");
    g.setColour (Palette::textDim);
    g.setFont (fonts.label (12.0f, 0.0f, 500));
    g.drawFittedText (note, juce::Rectangle<int> (15, getHeight() - 44, getWidth() - 28, 32), juce::Justification::bottomLeft, 2);
}

//==============================================================================
OpCard::OpCard (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    for (auto* c : { (juce::Component*) &ratioButton, (juce::Component*) &fixedButton, (juce::Component*) &frequency,
                     (juce::Component*) &level, (juce::Component*) &attack, (juce::Component*) &hold, (juce::Component*) &decay,
                     (juce::Component*) &velocity, (juce::Component*) &feedback, (juce::Component*) &detune })
        addAndMakeVisible (c);

    ratioButton.onClick = [this] { if (modeAttachment != nullptr) modeAttachment->setValueAsCompleteGesture (0.0f); };
    fixedButton.onClick = [this] { if (modeAttachment != nullptr) modeAttachment->setValueAsCompleteGesture (1.0f); };

    for (auto* f : { &attack, &hold, &decay })
        f->onValueChange = [this] { repaint (12, 162, 172, 50); };

    frequency.setFontSize (28.0f);
}

void OpCard::setOperator (int opIndex, int ownerDrum, bool isCarrier)
{
    op = opIndex;
    owner = ownerDrum;
    carrier = isCarrier;

    auto* modeParam = apvts.getParameter (opId (op, "mode"));
    modeAttachment = std::make_unique<juce::ParameterAttachment> (*modeParam, [this] (float v)
    {
        fixedMode = v >= 0.5f;
        ratioButton.setSelected (! fixedMode);
        fixedButton.setSelected (fixedMode);
        bindFrequency();
    });
    modeAttachment->sendInitialUpdate();

    auto envelopeTime = [] (float v)
    {
        if (v >= 1000.0f) return juce::String (v / 1000.0f, 1) + "s";
        if (v < 0.05f) return juce::String ("0");
        if (v < 10.0f && std::abs (v - std::round (v)) >= 0.05f) return juce::String (v, 1); // "2.5"
        return juce::String (juce::roundToInt (v));
    };

    level.bind (apvts.getParameter (opId (op, "level")), fmt::level99, "LEVEL");
    level.setAccent (drumColour (owner));
    attack.bind (apvts.getParameter (opId (op, "attack")), envelopeTime, "A");
    hold.bind (apvts.getParameter (opId (op, "hold")), envelopeTime, "H");
    decay.bind (apvts.getParameter (opId (op, "decay")), envelopeTime, "D", "ms");
    velocity.bind (apvts.getParameter (opId (op, "vel")), fmt::level99, "VEL");
    feedback.bind (apvts.getParameter (opId (op, "fb")), fmt::level99, "FEEDBACK");
    detune.bind (apvts.getParameter (opId (op, "detune")), fmt::forParameter ("op1_detune"), "DETUNE");

    setTitle ("Operator " + juce::String (op + 1));
    repaint();
}

void OpCard::bindFrequency()
{
    if (fixedMode)
    {
        auto format = [] (float v)
        {
            return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) : juce::String (juce::roundToInt (v));
        };
        frequency.bind (apvts.getParameter (opId (op, "hz")), format);
        frequency.onValueChange = [this] { frequency.setUnit (frequency.getValue() >= 1000.0f ? "kHz" : "Hz"); };
        frequency.setUnit (frequency.getValue() >= 1000.0f ? "kHz" : "Hz");
    }
    else
    {
        frequency.onValueChange = nullptr;
        frequency.bind (apvts.getParameter (opId (op, "ratio")), [] (float v) { return juce::String (v, 3); });
        frequency.setUnit (juce::String::fromUTF8 ("\xc3\x97 TUNE"));
    }
}

void OpCard::resized()
{
    ratioButton.setBounds (12, 43, 83, 30);
    fixedButton.setBounds (101, 43, 83, 30);
    frequency.setBounds (12, 82, 172, 46);
    level.setBounds (12, 137, 172, 16);
    attack.setBounds (20, 216, 48, 16);
    hold.setBounds (70, 216, 46, 16);
    decay.setBounds (118, 216, 64, 16);
    velocity.setBounds (12, 246, 78, 16);
    feedback.setBounds (96, 246, 88, 16);
    detune.setBounds (12, 270, 172, 16);
}

void OpCard::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawRecess (g, bounds, 6.0f, Palette::screen);

    const auto& fonts = Fonts::get();
    g.setColour (Palette::text);
    g.setFont (fonts.logo (15.0f));
    g.drawText ("OP " + juce::String (op + 1), juce::Rectangle<float> (12.0f, 12.0f, 100.0f, 22.0f), juce::Justification::centredLeft, false);
    drawChip (g, carrier ? "CARRIER" : "MODULATOR", bounds.getWidth() - 12.0f, 23.0f,
              carrier ? drumTint (owner) : juce::Colour (0xff3a3c41), carrier ? juce::Colour (0xff17181a) : drumTint (owner));

    // envelope: attack, hold, then a 60 dB exponential decay
    const juce::Rectangle<float> box (12.0f, 162.0f, 172.0f, 76.0f);
    g.setColour (Palette::screenSub);
    g.fillRoundedRectangle (box, 4.0f);

    const float a = attack.getValue(), h = hold.getValue(), d = juce::jmax (1.0f, decay.getValue());
    const juce::Rectangle<float> graph (20.0f, 168.0f, 156.0f, 44.0f);
    const float sx = graph.getWidth() / (a + h + d), bottom = graph.getBottom() - 4.0f, top = graph.getY() + 4.0f;

    juce::Path env;
    env.startNewSubPath (graph.getX(), bottom);
    env.lineTo (graph.getX() + a * sx, top);
    env.lineTo (graph.getX() + (a + h) * sx, top);
    for (int i = 1; i <= 24; ++i)
    {
        const float u = (float) i / 24.0f;
        env.lineTo (graph.getX() + (a + h + u * d) * sx, bottom - (bottom - top) * std::pow (10.0f, -3.0f * u));
    }
    g.setColour (drumColour (owner));
    g.strokePath (env, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
ClapCard::ClapCard (juce::AudioProcessorValueTreeState& apvts)
{
    bursts.bind (apvts.getParameter ("clap_bursts"), fmt::forParameter ("clap_bursts"), "BURSTS");
    spacing.bind (apvts.getParameter ("clap_spacing"), fmt::ms, "SPACING");
    tail.bind (apvts.getParameter ("clap_ndecay"), fmt::ms, "TAIL");
    filter.bind (apvts.getParameter ("clap_nfreq"), fmt::hz, "FILTER");

    for (auto* f : { &bursts, &spacing, &tail, &filter })
    {
        f->setFontSize (15.0f);
        f->onValueChange = [this] { repaint(); };
        addAndMakeVisible (f);
    }
}

void ClapCard::resized()
{
    bursts.setBounds (22, 188, 168, 24);
    spacing.setBounds (218, 188, 168, 24);
    tail.setBounds (22, 240, 168, 24);
    filter.setBounds (218, 240, 168, 24);
}

void ClapCard::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawRecess (g, bounds, 6.0f, Palette::screen);

    const auto& fonts = Fonts::get();
    g.setColour (Palette::text);
    g.setFont (fonts.logo (15.0f));
    g.drawText ("NOISE BURST", juce::Rectangle<float> (12.0f, 12.0f, 200.0f, 22.0f), juce::Justification::centredLeft, false);
    drawChip (g, "NO OPERATORS", bounds.getWidth() - 12.0f, 23.0f, juce::Colour (0xff3a3c41), drumTint (fm12::kClap));

    const juce::Rectangle<float> box (12.0f, 44.0f, bounds.getWidth() - 24.0f, 124.0f);
    g.setColour (Palette::screenSub);
    g.fillRoundedRectangle (box, 4.0f);

    // the envelope the engine will play, first 120 ms
    const int n = juce::jmax (1, juce::roundToInt (bursts.getValue()));
    const float spacingMs = juce::jmax (0.5f, spacing.getValue()), tailMs = juce::jmax (1.0f, tail.getValue());
    const juce::Rectangle<float> graph (20.0f, 52.0f, box.getWidth() - 16.0f, 92.0f);
    const float sx = graph.getWidth() / 120.0f;

    juce::Path p;
    p.startNewSubPath (graph.getX(), graph.getBottom());
    for (int k = 0; k < n; ++k)
    {
        const float t0 = spacingMs * (float) k;
        const float t1 = k < n - 1 ? spacingMs * (float) (k + 1) : 120.0f;
        const float t60 = k < n - 1 ? spacingMs * 2.5f : tailMs;
        if (t0 >= 120.0f)
            break;
        p.lineTo (graph.getX() + t0 * sx, graph.getY());
        for (float t = t0 + 0.5f; t <= juce::jmin (t1, 120.0f); t += 0.5f)
            p.lineTo (graph.getX() + t * sx, graph.getBottom() - graph.getHeight() * std::pow (10.0f, -3.0f * (t - t0) / t60));
    }

    g.setColour (drumColour (fm12::kClap));
    g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (Palette::textDim);
    g.setFont (fonts.label (12.0f, 0.5f, 500));
    g.drawText ("First 120 ms: the bursts, then the tail", juce::Rectangle<float> (20.0f, 146.0f, 300.0f, 18.0f),
                juce::Justification::centredLeft, false);

    for (auto r : { juce::Rectangle<float> (12.0f, 178.0f, 184.0f, 44.0f), juce::Rectangle<float> (208.0f, 178.0f, 184.0f, 44.0f),
                    juce::Rectangle<float> (12.0f, 230.0f, 184.0f, 44.0f), juce::Rectangle<float> (208.0f, 230.0f, 184.0f, 44.0f) })
    {
        g.setColour (Palette::screenSub);
        g.fillRoundedRectangle (r, 4.0f);
    }
}

//==============================================================================
VoicePanel::VoicePanel (juce::AudioProcessorValueTreeState& state, PanelLookAndFeel& knobLook) : apvts (state)
{
    for (auto& k : knobs)
    {
        k = std::make_unique<KnobSlot> (apvts, knobLook, 36.0f);
        addAndMakeVisible (*k);
    }

    noiseMode.setFontSize (12.0f);
    toneMode.setFontSize (12.0f);
    addAndMakeVisible (noiseMode);
    addAndMakeVisible (toneMode);
}

void VoicePanel::show (int slot, int drumForTitle)
{
    const juce::String k = fm12::slotKey (slot);
    title = juce::String (drumLabel (drumForTitle)) + " VOICE";

    struct Knob { juce::String id, name; };
    std::vector<Knob> layout;

    if (slot == fm12::kClap)
        layout = { { "", "TUNE" }, { "", "PITCH" }, { "", "P.DEC" }, { k + "_level", "LEVEL" },
                   { k + "_pan", "PAN" }, { k + "_noise", "NOISE" }, { k + "_nfreq", "N.FREQ" }, { k + "_ndecay", "N.DEC" },
                   { k + "_nq", "N.Q" }, { "clap_spacing", "SPACE" }, { k + "_vel", "VEL" }, { "clap_bursts", "BURSTS" } };
    else
    {
        const juce::String extraId = slot == fm12::kHats ? "hats_open" : (slot == fm12::kToms ? "toms_spread" : k + "_vel");
        const juce::String extraName = slot == fm12::kHats ? "OPEN" : (slot == fm12::kToms ? "SPREAD" : "VEL");
        layout = { { k + "_tune", "TUNE" }, { k + "_pitch", "PITCH" }, { k + "_pdecay", "P.DEC" }, { k + "_level", "LEVEL" },
                   { k + "_pan", "PAN" }, { k + "_noise", "NOISE" }, { k + "_nfreq", "N.FREQ" }, { k + "_ndecay", "N.DEC" },
                   { k + "_nq", "N.Q" }, { k + "_tfreq", "TONE" }, { k + "_tq", "T.Q" }, { extraId, extraName } };
    }

    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i]->bind (layout[i].id, layout[i].name, fmt::forParameter (layout[i].id));

    auto cycleBinding = [this] (PanelButton& button, std::unique_ptr<juce::ParameterAttachment>& attachment,
                                const juce::String& id, const juce::String& prefix)
    {
        attachment.reset();
        auto* p = apvts.getParameter (id);
        button.setVisible (p != nullptr);
        if (p == nullptr)
            return;

        attachment = std::make_unique<juce::ParameterAttachment> (*p, [&button, p, prefix] (float v)
        {
            button.setLabel (prefix + p->getText (p->convertTo0to1 (v), 32).toUpperCase());
        });
        attachment->sendInitialUpdate();

        button.onClick = [&attachment, p]
        {
            if (attachment == nullptr)
                return;
            const auto& range = p->getNormalisableRange();
            const float current = p->convertFrom0to1 (p->getValue());
            attachment->setValueAsCompleteGesture (current + 1.0f > range.end ? range.start : current + 1.0f);
        };
    };

    cycleBinding (noiseMode, noiseAttachment, k + "_nmode", "NOISE  ");
    cycleBinding (toneMode, toneAttachment, k + "_tmode", "TONE  ");
    repaint();
}

void VoicePanel::resized()
{
    const float cellW = (float) (getWidth() - 8) / 4.0f;
    for (int i = 0; i < 12; ++i)
    {
        const int row = i / 4, col = i % 4;
        knobs[(size_t) i]->setBounds (juce::roundToInt (4.0f + cellW * (float) col), 35 + row * 78, juce::roundToInt (cellW), 70);
    }

    noiseMode.setBounds (4, 270, getWidth() - 8, 26);
    toneMode.setBounds (4, 302, getWidth() - 8, 26);
}

void VoicePanel::paint (juce::Graphics& g)
{
    drawSmallCaps (g, title, { 4.0f, 10.0f, (float) getWidth() - 8.0f, 15.0f }, Palette::inkTray, 12.0f, 2.0f, 700);

    for (auto* b : { &noiseMode, &toneMode }) // the fields sit in a small recessed screen
        if (b->isVisible())
            drawRecess (g, b->getBounds().toFloat(), 4.0f, Palette::screen);
}

//==============================================================================
AlgorithmChoice::AlgorithmChoice (int algorithmIndex)
    : juce::Button (fm12::kAlgorithms[algorithmIndex].name), index (algorithmIndex)
{
    setTitle ("Kit algorithm " + juce::String (fm12::kAlgorithms[algorithmIndex].name));
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void AlgorithmChoice::paintButton (juce::Graphics& g, bool, bool down)
{
    const auto& alg = fm12::kAlgorithms[index];
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    drawPlastic (g, r, 6.0f, index == 0 ? 0.5f : 0.2f, chosen, down);

    if (chosen)
    {
        g.setColour (Palette::text);
        g.drawRoundedRectangle (r.reduced (1.0f), 6.0f, 2.0f);
    }

    const auto& fonts = Fonts::get();
    const juce::String name (alg.name);
    g.setColour (Palette::text);
    g.setFont (fonts.logo (22.0f));
    g.drawText (name.upToFirstOccurrenceOf (":", false, false), juce::Rectangle<float> (14.0f, 10.0f, 40.0f, 30.0f),
                juce::Justification::centredLeft, false);
    g.setFont (fonts.label (15.0f, 1.5f, 600));
    g.drawText (name.fromFirstOccurrenceOf (": ", false, false).toUpperCase().replace (" X ", juce::String::fromUTF8 (" \xc3\x97 ")),
                juce::Rectangle<float> (52.0f, 10.0f, r.getWidth() - 60.0f, 30.0f), juce::Justification::centredLeft, false);

    const float gap = 3.0f, x0 = 14.0f, w = (r.getWidth() - 26.0f - gap * 11.0f) / 12.0f;
    for (int i = 0; i < fm12::kNumOps; ++i)
    {
        const juce::Rectangle<float> cell (x0 + (w + gap) * (float) i, 50.0f, w, 26.0f);
        g.setColour (drumTint (juce::jmax (0, alg.slotOf[i])));
        g.fillRoundedRectangle (cell, 3.0f);
        g.setColour (juce::Colour (0xff17181a));
        g.setFont (fonts.label (12.0f, 0.0f, 700));
        g.drawText (juce::String (i + 1), cell, juce::Justification::centred, false);
    }
}

MasterPage::MasterPage (juce::AudioProcessorValueTreeState& state, PanelLookAndFeel& knobLook)
    : apvts (state), drive (state, knobLook, 56.0f), master (state, knobLook, 56.0f)
{
    for (int i = 0; i < fm12::kNumAlgorithms; ++i)
    {
        choices[(size_t) i] = std::make_unique<AlgorithmChoice> (i);
        choices[(size_t) i]->onClick = [this, i]
        {
            if (algorithmAttachment != nullptr)
                algorithmAttachment->setValueAsCompleteGesture ((float) i);
        };
        addAndMakeVisible (*choices[(size_t) i]);
    }

    algorithmAttachment = std::make_unique<juce::ParameterAttachment> (*apvts.getParameter ("algorithm"), [this] (float v)
    {
        for (int i = 0; i < fm12::kNumAlgorithms; ++i)
            choices[(size_t) i]->setChosen (juce::roundToInt (v) == i);
    });
    algorithmAttachment->sendInitialUpdate();

    const char* suffixes[] = { "_src", "_dst", "_amt" };
    for (int x = 0; x < 2; ++x)
        for (int f = 0; f < 3; ++f)
        {
            const juce::String id = "xmod" + juce::String (x + 1) + suffixes[f];
            auto field = std::make_unique<ParamDrag> (ParamDrag::Style::Lcd);
            field->setFontSize (24.0f);
            std::function<juce::String (float)> format = fmt::level99;
            if (f < 2)
                format = [this, id] (float)
                {
                    auto* p = apvts.getParameter (id);
                    return p != nullptr ? p->getCurrentValueAsText().toUpperCase() : juce::String();
                };
            field->bind (apvts.getParameter (id), format);
            addAndMakeVisible (*field);
            crossMod[(size_t) (x * 3 + f)] = std::move (field);
        }

    drive.bind ("drive", "DRIVE", fmt::level99);
    master.bind ("master", "MASTER", fmt::forParameter ("master"));
    addAndMakeVisible (drive);
    addAndMakeVisible (master);
}

void MasterPage::setBacklight (juce::Colour colour)
{
    for (auto& f : crossMod)
        f->setBacklight (colour);
}

void MasterPage::resized()
{
    for (int i = 0; i < fm12::kNumAlgorithms; ++i)
        choices[(size_t) i]->setBounds (4, 35 + i * 106, 412, 96);

    for (int x = 0; x < 2; ++x)
        for (int f = 0; f < 3; ++f)
            crossMod[(size_t) (x * 3 + f)]->setBounds (532 + f * 94, 59 + x * 68, 84, 36);

    // output column: x 858-1060, the two knobs spread evenly
    drive.setBounds (866, 38, 90, 100);
    master.setBounds (963, 38, 90, 100);
}

void MasterPage::paint (juce::Graphics& g)
{
    const auto& fonts = Fonts::get();
    drawSmallCaps (g, "KIT ALGORITHM", { 4.0f, 10.0f, 300.0f, 15.0f }, Palette::inkTray, 12.0f, 2.0f, 700);

    g.setColour (Palette::inkTray);
    g.setFont (fonts.label (13.0f, 0.0f, 500));
    g.drawFittedText ("Changing the algorithm reroutes the operators and keeps their settings, as on a DX. Each factory kit sets both.",
                      juce::Rectangle<int> (4, 252, 412, 40), juce::Justification::topLeft, 2);

    // cross-mod screen
    const juce::Rectangle<float> screen (436.0f, 0.0f, 406.0f, (float) getHeight());
    drawRecess (g, screen, 6.0f, Palette::screen);
    drawSmallCaps (g, "CROSS-MOD", { 450.0f, 12.0f, 200.0f, 15.0f }, Palette::textDim);

    const char* headings[] = { "FROM", "TO", "AMOUNT" };
    for (int x = 0; x < 2; ++x)
    {
        g.setColour (Palette::text);
        g.setFont (fonts.label (15.0f, 1.0f, 600));
        g.drawText ("X-MOD " + juce::String (x + 1), juce::Rectangle<float> (450.0f, 59.0f + (float) x * 68.0f, 72.0f, 36.0f),
                    juce::Justification::centredLeft, false);
        for (int f = 0; f < 3; ++f)
            drawSmallCaps (g, headings[f], { 532.0f + (float) f * 94.0f, 41.0f + (float) x * 68.0f, 84.0f, 15.0f },
                           Palette::textDim, 12.0f, 1.5f, 600);
    }

    g.setColour (Palette::textDim);
    g.setFont (fonts.label (12.0f, 0.0f, 500));
    g.drawFittedText ("Any operator can modulate any other, even across drums, like the kick bending the snare. "
                      "You only hear it while both drums are ringing. Drag a field up or down to change it.",
                      juce::Rectangle<int> (450, getHeight() - 60, 378, 48), juce::Justification::bottomLeft, 3);

    drawSmallCaps (g, "OUTPUT", { 862.0f, 10.0f, 120.0f, 15.0f }, Palette::inkTray, 12.0f, 2.0f, 700);
    g.setColour (Palette::inkTray);
    g.setFont (fonts.label (13.0f, 0.0f, 500));
    g.drawFittedText ("Stereo out. Separate outputs per drum come later.", juce::Rectangle<int> (862, getHeight() - 44, 194, 36),
                      juce::Justification::bottomLeft, 2);
}

} // namespace fm12ui
