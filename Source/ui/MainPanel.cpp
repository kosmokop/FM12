// FM12 Drums - the whole front panel
#include "MainPanel.h"

#include "../PluginProcessor.h"

#include <algorithm>

namespace fm12ui
{
namespace
{
    const juce::String emDash = juce::String::fromUTF8 ("\xe2\x80\x94");
    const juce::String enDash = juce::String::fromUTF8 ("\xe2\x80\x93");
    const juce::String midDot = juce::String::fromUTF8 ("\xc2\xb7");

    constexpr int lcdColumns = 40; // characters that fit on a line of the display

    juce::String algorithmLetter (int algorithm) { return juce::String::charToString ((juce::juce_wchar) ('A' + algorithm)); }

    juce::String opRange (const std::vector<int>& ops, const juce::String& dash)
    {
        if (ops.empty())
            return {};
        return juce::String (ops.front() + 1) + (ops.size() > 1 ? dash + juce::String (ops.back() + 1) : juce::String());
    }
}

//==============================================================================
MainPanel::MainPanel (FM12DrumsProcessor& p)
    : processor (p),
      apvts (p.apvts),
      algorithmView (p.apvts),
      clapCard (p.apvts),
      voicePanel (p.apvts, lookAndFeel),
      masterPage (p.apvts, lookAndFeel)
{
    setOpaque (true);

    addAndMakeVisible (lcd);
    addAndMakeVisible (kitReadout);
    addAndMakeVisible (algorithmButton);
    lcd.onBacklightChosen = [this] (int index)
    {
        apvts.state.setProperty ("lcd", index, nullptr);
        applyBacklight (index);
    };

    algorithmButton.setWear (0.3f);
    algorithmButton.onClick = [this]
    {
        if (auto* param = apvts.getParameter ("algorithm"))
        {
            const int next = (algorithm() + 1) % fm12::kNumAlgorithms;
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 ((float) next));
            param->endChangeGesture();
            rebuild();
        }
    };

    for (int i = 0; i < fm12::kNumOps; ++i)
    {
        addAndMakeVisible (cells[(size_t) i]);
        cells[(size_t) i].onClick = [this, i]
        {
            const int owner = fm12::kAlgorithms[algorithm()].slotOf[i];
            if (owner >= 0)
                selectDrum (owner, false);
        };
    }

    const char* modeNames[] = { "KIT SELECT", "SOUND SELECT", "KIT EDIT", "SOUND EDIT" };
    const float modeWear[] = { 0.45f, 0.2f, 0.25f, 0.8f };
    for (int m = 0; m < 4; ++m)
    {
        modeButtons[(size_t) m] = std::make_unique<PanelButton> (PanelButton::Style::Mode, modeNames[m]);
        modeButtons[(size_t) m]->setWear (modeWear[m]);
        modeButtons[(size_t) m]->onClick = [this, m] { setMode (m); };
        addAndMakeVisible (*modeButtons[(size_t) m]);
    }

    addAndMakeVisible (dataKnob);
    dataKnob.onStep = [this] (int delta) { stepValue (delta); };

    leftButton.setArrow (-1);
    rightButton.setArrow (1);
    leftButton.setTitle ("Previous parameter");
    rightButton.setTitle ("Next parameter");
    minusButton.setTitle ("Decrease value");
    plusButton.setTitle ("Increase value");
    minusButton.setWear (0.5f);
    plusButton.setWear (0.5f);
    leftButton.setWear (0.2f);
    rightButton.setWear (0.2f);
    minusButton.onClick = [this] { stepValue (-1); };
    plusButton.onClick = [this] { stepValue (1); };
    leftButton.onClick = [this] { moveCursor (-1); };
    rightButton.onClick = [this] { moveCursor (1); };
    for (auto* b : { &minusButton, &plusButton, &leftButton, &rightButton })
        addAndMakeVisible (b);

    for (int k = 0; k < 8; ++k)
    {
        drumKeys[(size_t) k] = std::make_unique<PanelButton> (PanelButton::Style::Key, drumLabel (k));
        drumKeys[(size_t) k]->setStripe (drumColour (k), drumWear (k) > 0.5f);
        drumKeys[(size_t) k]->setWear (drumWear (k));
        drumKeys[(size_t) k]->onClick = [this, k] { selectDrum (k, true); };
        addAndMakeVisible (*drumKeys[(size_t) k]);
    }

    addAndMakeVisible (algorithmView);
    for (auto& card : cards)
    {
        card = std::make_unique<OpCard> (apvts);
        addChildComponent (*card);
    }
    addChildComponent (clapCard);
    addAndMakeVisible (voicePanel);
    addChildComponent (masterPage);

    for (int s = 0; s < fm12::kNumSlots; ++s)
        seenHits[(size_t) s] = processor.getHitCount (s);

    drum = juce::jlimit (0, kMasterKey, processor.uiDrum);
    mode = juce::jlimit (0, 3, processor.uiMode);
    cursor = juce::jmax (0, processor.uiCursor);

    applyBacklight ((int) apvts.state.getProperty ("lcd", 0));
    resized();
    rebuild();
    startTimerHz (30);
}

MainPanel::~MainPanel()
{
    stopTimer();
}

//==============================================================================
juce::Rectangle<int> MainPanel::cellBounds (int op) const
{
    const float width = (560.0f - 66.0f) / 12.0f;
    const float x = 314.0f + (float) op * (width + 6.0f);
    return { juce::roundToInt (x), 170, juce::roundToInt (x + width) - juce::roundToInt (x), 48 };
}

void MainPanel::resized()
{
    lcd.setBounds (324, 32, 540, 84);
    kitReadout.setBounds (70, 190, 150, 58);

    for (int i = 0; i < fm12::kNumOps; ++i)
        cells[(size_t) i].setBounds (cellBounds (i));

    modeButtons[0]->setBounds (898, 45, 112, 44);
    modeButtons[1]->setBounds (1018, 45, 112, 44);
    modeButtons[2]->setBounds (898, 97, 112, 44);
    modeButtons[3]->setBounds (1018, 97, 112, 44);

    dataKnob.setBounds (898, 180, 48, 48);
    minusButton.setBounds (954, 185, 38, 38);
    plusButton.setBounds (1000, 185, 38, 38);
    leftButton.setBounds (1046, 185, 38, 38);
    rightButton.setBounds (1092, 185, 38, 38);

    for (int k = 0; k < 8; ++k)
    {
        const float x = 70.0f + (float) k * (1060.0f - 70.0f) / 8.0f + (float) k * 10.0f;
        const float w = (1060.0f - 70.0f) / 8.0f;
        drumKeys[(size_t) k]->setBounds (juce::roundToInt (x), 287, juce::roundToInt (x + w) - juce::roundToInt (x), 64);
    }

    algorithmView.setBounds (70, 430, 210, 332);
    for (size_t c = 0; c < cards.size(); ++c)
        cards[c]->setBounds (296 + (int) c * 208, 430, 196, 332);
    clapCard.setBounds (296, 430, 404, 332);
    voicePanel.setBounds (924, 430, 206, 332);
    masterPage.setBounds (70, 430, 1060, 332);
}

//==============================================================================
int MainPanel::algorithm() const
{
    if (auto* v = apvts.getRawParameterValue ("algorithm"))
        return juce::jlimit (0, fm12::kNumAlgorithms - 1, juce::roundToInt (v->load()));
    return 0;
}

void MainPanel::show (int newDrum, int newMode)
{
    drum = juce::jlimit (0, kMasterKey, newDrum);
    mode = drum == kMasterKey ? (int) KitEdit : juce::jlimit (0, 3, newMode);
    cursor = 0;
    rebuild();
}

void MainPanel::selectDrum (int newDrum, bool audition)
{
    drum = juce::jlimit (0, kMasterKey, newDrum);

    if (drum == kMasterKey)
        mode = KitEdit;
    else if (mode == KitEdit)
        mode = SoundEdit;

    if (audition && drum < kMasterKey)
        processor.requestPreview (drum);

    cursor = 0;
    processor.uiDrum = drum;
    processor.uiMode = mode;
    processor.uiCursor = cursor;
    rebuild();
}

void MainPanel::setMode (int newMode)
{
    mode = juce::jlimit (0, 3, newMode);

    if (mode == KitEdit)
        drum = kMasterKey;
    else if (drum == kMasterKey)
        drum = fm12::kSnare;

    cursor = 0;
    processor.uiDrum = drum;
    processor.uiMode = mode;
    processor.uiCursor = cursor;
    rebuild();
}

void MainPanel::applyBacklight (int index)
{
    shownBacklight = index;
    lcd.setBacklight (lcdBacklight (index));
    masterPage.setBacklight (lcdBacklight (index));
}

//==============================================================================
void MainPanel::rebuild()
{
    const int alg = algorithm();
    shownAlgorithm = alg;
    shownProgram = processor.getCurrentProgram();

    const auto& table = fm12::kAlgorithms[alg];
    const auto ops = drum < kMasterKey ? operatorsFor (alg, drum) : std::vector<int>();

    for (int i = 0; i < fm12::kNumOps; ++i)
        cells[(size_t) i].setInfo (i + 1, juce::jmax (0, table.slotOf[i]), table.carrier[i],
                                   std::find (ops.begin(), ops.end(), i) != ops.end());

    const juce::String name (table.name);
    const auto label = "ALGORITHM " + name.upToFirstOccurrenceOf (":", false, false) + " " + midDot + " "
                     + name.fromFirstOccurrenceOf (": ", false, false).toUpperCase().replace (" X ", juce::String::fromUTF8 (" \xc3\x97 "));
    algorithmButton.setLabel (label);
    const int width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (Fonts::get().label (13.0f, 1.5f, 600), label)) + 30;
    algorithmButton.setBounds (874 - width, 134, width, 28);

    for (int k = 0; k < 8; ++k)
    {
        drumKeys[(size_t) k]->setSelected (k == drum);
        drumKeys[(size_t) k]->setOutline (k == drum ? drumColour (k) : juce::Colours::transparentBlack);
    }

    for (int m = 0; m < 4; ++m)
    {
        modeButtons[(size_t) m]->setLed (m == mode, 0.7f);
        modeButtons[(size_t) m]->setSelected (m == mode);
    }

    const bool masterView = drum == kMasterKey;
    const bool clap = drum == fm12::kClap;
    masterPage.setVisible (masterView);
    algorithmView.setVisible (! masterView);
    voicePanel.setVisible (! masterView);
    clapCard.setVisible (! masterView && clap);

    for (size_t c = 0; c < cards.size(); ++c)
    {
        const bool used = ! masterView && ! clap && c < ops.size();
        cards[c]->setVisible (used);
        if (used)
            cards[c]->setOperator (ops[c], juce::jmax (0, table.slotOf[ops[c]]), table.carrier[ops[c]]);
    }

    if (! masterView)
    {
        algorithmView.show (alg, drum);
        voicePanel.show (effectiveSlot (alg, drum), drum);
    }

    cursorIds = cursorParameters();
    cursor = juce::jlimit (0, juce::jmax (0, (int) cursorIds.size() - 1), cursor);

    refreshDisplay();
    repaint();
}

std::vector<juce::String> MainPanel::cursorParameters() const
{
    std::vector<juce::String> ids;

    if (mode == KitEdit || drum == kMasterKey)
    {
        for (auto* id : { "algorithm", "master", "drive", "xmod1_src", "xmod1_dst", "xmod1_amt", "xmod2_src", "xmod2_dst", "xmod2_amt" })
            ids.emplace_back (id);
        return ids;
    }

    if (mode != SoundEdit)
        return ids;

    const int alg = algorithm();
    const juce::String key = juce::String (fm12::slotKey (effectiveSlot (alg, drum))) + "_";

    for (auto* param : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (ranged->getParameterID().startsWith (key))
                ids.push_back (ranged->getParameterID());

    for (int op : operatorsFor (alg, drum))
        for (auto* suffix : { "mode", "ratio", "hz", "detune", "level", "attack", "hold", "decay", "vel", "fb" })
            ids.push_back ("op" + juce::String (op + 1) + "_" + suffix);

    return ids;
}

juce::String MainPanel::cursorLine() const
{
    if (cursorIds.empty())
        return {};

    const auto& id = cursorIds[(size_t) cursor];
    auto* param = apvts.getParameter (id);
    if (param == nullptr)
        return {};

    auto name = param->getName (40).toUpperCase();

    if (drum < kMasterKey)
    {
        const auto slotName = juce::String (fm12::slotName (effectiveSlot (algorithm(), drum))).toUpperCase() + " ";
        if (name.startsWith (slotName))
            name = name.substring (slotName.length());
    }

    name = name.replace ("OP ", "OP");
    if (name.startsWith ("KIT "))
        name = name.substring (4);

    const float v = param->convertFrom0to1 (param->getValue());
    const auto format = fmt::forParameter (id);
    const auto valueText = format ? format (v) : param->getCurrentValueAsText().toUpperCase();
    // values line up in one column; a long one moves left to fit on the line
    auto line = ">" + name;
    const int column = juce::jmin (19, lcdColumns - valueText.length());
    return line + juce::String::repeatedString (" ", juce::jmax (1, column - line.length())) + valueText;
}

void MainPanel::refreshDisplay()
{
    const int alg = algorithm();
    const int program = processor.getCurrentProgram();
    const auto programAlgorithm = juce::roundToInt (fm12::makeKit (program).algorithm);
    const auto kitCode = algorithmLetter (alg) + juce::String (program + 1).paddedLeft ('0', 2);
    const auto kitName = juce::String (fm12::kitName (program)).fromFirstOccurrenceOf (" - ", false, false).toUpperCase();
    const auto ops = drum < kMasterKey ? operatorsFor (alg, drum) : std::vector<int>();
    const auto range = opRange (ops, "-");
    const juce::String name (drumLabel (drum));

    juce::String line1, line2;

    switch (mode)
    {
        case KitSelect:
            line1 = juce::String ("KIT SELECT").paddedRight (' ', 24) + "ALG " + algorithmLetter (alg);
            line2 = ">" + algorithmLetter (programAlgorithm) + juce::String (program + 1).paddedLeft ('0', 2) + " " + kitName;
            break;

        case SoundSelect:
            line1 = juce::String ("SOUND SELECT").paddedRight (' ', 20) + name;
            if (drum == fm12::kClap || ops.empty())
                line2 = name + "  NOISE ONLY";
            else
            {
                const auto levelId = juce::String (fm12::slotKey (effectiveSlot (alg, drum))) + "_level";
                const auto* level = apvts.getRawParameterValue (levelId);
                line2 = name + "  OPS " + range + "  LVL " + fmt::level99 (level != nullptr ? level->load() : 0.0f);
            }
            break;

        case KitEdit:
            line1 = ("KIT EDIT " + kitCode).paddedRight (' ', 24) + "ALG " + algorithmLetter (alg);
            line2 = cursorLine();
            break;

        default:
            line1 = ("SOUND EDIT " + name).paddedRight (' ', 21) + (range.isNotEmpty() ? "OPS " + range : "NOISE ONLY");
            line2 = cursorLine();
            break;
    }

    lcd.setLines (line1.substring (0, lcdColumns), line2.substring (0, lcdColumns));
    kitReadout.setText (kitCode);
}

//==============================================================================
void MainPanel::moveCursor (int delta)
{
    if (mode == KitSelect || mode == SoundSelect)
    {
        stepValue (delta);
        return;
    }

    if (cursorIds.empty())
        return;

    const int n = (int) cursorIds.size();
    cursor = ((cursor + delta) % n + n) % n;
    processor.uiCursor = cursor;
    refreshDisplay();
}

void MainPanel::stepValue (int delta)
{
    if (mode == KitSelect)
    {
        const int next = juce::jlimit (0, processor.getNumPrograms() - 1, processor.getCurrentProgram() + delta);
        if (next != processor.getCurrentProgram())
        {
            processor.setCurrentProgram (next);
            processor.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withProgramChanged (true));
        }
        rebuild();
        return;
    }

    if (mode == SoundSelect)
    {
        selectDrum (((drum + delta) % fm12::kNumSlots + fm12::kNumSlots) % fm12::kNumSlots, true);
        return;
    }

    if (cursorIds.empty())
        return;

    auto* param = apvts.getParameter (cursorIds[(size_t) cursor]);
    if (param == nullptr)
        return;

    const auto& range = param->getNormalisableRange();
    float target;

    if (range.interval >= 1.0f)
        target = juce::jlimit (range.start, range.end, param->convertFrom0to1 (param->getValue()) + (float) delta * range.interval);
    else
        target = param->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param->getValue() + (float) delta * 0.01f));

    param->beginChangeGesture();
    param->setValueNotifyingHost (param->convertTo0to1 (target));
    param->endChangeGesture();

    if (cursorIds[(size_t) cursor] == "algorithm")
        rebuild();
    else
        refreshDisplay();
}

//==============================================================================
void MainPanel::timerCallback()
{
    // the host may restore a saved state while the window is open
    if (const int backlight = (int) apvts.state.getProperty ("lcd", 0); backlight != shownBacklight)
        applyBacklight (backlight);

    if (algorithm() != shownAlgorithm)
        rebuild();
    else if (processor.getCurrentProgram() != shownProgram)
    {
        shownProgram = processor.getCurrentProgram();
        refreshDisplay();
    }

    const double now = juce::Time::getMillisecondCounterHiRes();

    for (int s = 0; s < fm12::kNumSlots; ++s)
    {
        const auto hits = processor.getHitCount (s);
        if (hits != seenHits[(size_t) s])
        {
            seenHits[(size_t) s] = hits;
            flashUntil[(size_t) s] = now + 110.0;
        }
    }

    for (int k = 0; k < 8; ++k)
    {
        const bool flash = k < fm12::kNumSlots && now < flashUntil[(size_t) k];
        drumKeys[(size_t) k]->setLed (k == drum || flash, flash ? 1.0f : 0.6f);
    }

    for (int i = 0; i < fm12::kNumOps; ++i)
    {
        auto& shown = shownLevels[(size_t) i];
        shown = std::max (processor.getOpLevel (i), shown * 0.8f);
        if (shown < 0.01f)
            shown = 0.0f;
        cells[(size_t) i].setLevel (shown);
    }

    refreshDisplay();
}

//==============================================================================
void MainPanel::updateArtwork (float physicalScale)
{
    // Steps of a quarter, so resizing the window doesn't redraw it every few pixels.
    // A bigger image is kept when the window shrinks a little.
    const float wanted = std::ceil (juce::jlimit (1.0f, 2.5f, physicalScale) * 4.0f - 0.01f) / 4.0f;

    if (! grime.isValid())
        grime = buildGrime (0.5f); // soft gradients only: a small image scales up invisibly

    if (background.isValid() && wanted <= artScale && wanted > artScale * 0.6f)
        return;

    artScale = wanted;
    background = buildBackground (artScale);
}

void MainPanel::paint (juce::Graphics& g)
{
    updateArtwork (g.getInternalContext().getPhysicalPixelScaleFactor());
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (background, getLocalBounds().toFloat());

    const auto& fonts = Fonts::get();
    const int alg = algorithm();
    const auto& table = fm12::kAlgorithms[alg];

    // operator groups under the strip
    int start = 0;
    for (int i = 1; i <= fm12::kNumOps; ++i)
    {
        if (i < fm12::kNumOps && table.slotOf[i] == table.slotOf[start])
            continue;

        const int slot = juce::jmax (0, table.slotOf[start]);
        const float fade = 1.0f - 0.25f * drumWear (slot);
        const auto r = cellBounds (start).getUnion (cellBounds (i - 1)).toFloat().withY (226.0f).withHeight (18.0f);
        g.setColour (drumTint (slot).withAlpha (fade));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (Palette::ink.withAlpha (fade));
        g.setFont (fonts.label (12.0f, 1.5f, 700));
        g.drawText (drumLabel (slot), r, juce::Justification::centred, false);
        start = i;
    }

    // tray heading
    const bool masterView = drum == kMasterKey;
    const auto ops = masterView ? std::vector<int>() : operatorsFor (alg, drum);
    const bool shared = drum == fm12::kCymbal && table.cymbalUsesHats;
    const auto algText = "ALGORITHM " + algorithmLetter (alg);
    const auto program = processor.getCurrentProgram();

    juce::String heading, sub;
    if (masterView)
    {
        heading = "KIT EDIT " + emDash + " MASTER";
        sub = algorithmLetter (alg) + juce::String (program + 1).paddedLeft ('0', 2) + " "
            + juce::String (fm12::kitName (program)).fromFirstOccurrenceOf (" - ", false, false).toUpperCase() + " " + midDot + " " + algText;
    }
    else
    {
        heading = "SOUND EDIT " + emDash + " " + drumLabel (drum);
        if (ops.empty())
            sub = "NOISE ONLY " + midDot + " " + algText;
        else
            sub = (shared ? "SHARES HAT OPERATORS " : "OPERATORS ") + opRange (ops, enDash) + " " + midDot + " " + algText;
    }

    g.setColour (Palette::ink);
    g.setFont (fonts.label (20.0f, 2.0f, 700));
    g.drawText (heading, juce::Rectangle<float> (70.0f, 392.0f, 640.0f, 26.0f), juce::Justification::centredLeft, false);
    g.setColour (juce::Colour (0xff2a2c30));
    g.setFont (fonts.label (13.0f, 1.5f, 600));
    g.drawText (sub, juce::Rectangle<float> (630.0f, 392.0f, 500.0f, 26.0f), juce::Justification::centredRight, false);
}

void MainPanel::paintOverChildren (juce::Graphics& g)
{
    if (grime.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (grime, getLocalBounds().toFloat());
    }
}

//==============================================================================
juce::Image MainPanel::buildBackground (float scale) const
{
    const int width = juce::roundToInt ((float) baseWidth * scale);
    const int height = juce::roundToInt ((float) baseHeight * scale);
    const int faceHeight = juce::roundToInt (372.0f * scale);
    const int trayTop = juce::roundToInt (376.0f * scale);

    juce::Image image (juce::Image::RGB, width, height, false);
    juce::Graphics g (image);

    // the metal is generated in physical pixels, everything after in panel units
    g.drawImageAt (makeBrushedMetal (width, faceHeight, Palette::metal, 1987, 1.0f, scale), 0, 0);
    g.setColour (juce::Colour (0xff0b0b0c));
    g.fillRect (0, faceHeight, width, trayTop - faceHeight);
    g.drawImageAt (makeBrushedMetal (width, height - trayTop, Palette::metalDark, 802, 0.6f, scale), 0, trayTop);
    g.addTransform (juce::AffineTransform::scale (scale));

    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.fillRect (0, 0, baseWidth, 1);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRect (0, 370, baseWidth, 2);
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.fillRect (0, 376, baseWidth, 1);

    // scratches in the bare metal; the controls are drawn over them
    drawScratches (g, { 0.0f, 0.0f, (float) baseWidth, 372.0f }, 1987, 110);
    drawScratches (g, { 0.0f, 376.0f, (float) baseWidth, 404.0f }, 802, 60);

    // rack ears
    for (float x : { 44.0f, 1156.0f })
    {
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRect (x, 0.0f, 1.0f, 372.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.fillRect (x + 1.0f, 0.0f, 1.0f, 372.0f);
    }
    drawScrew (g, { 22.0f, 44.0f }, 17.0f);
    drawScrew (g, { 22.0f, 328.0f }, -31.0f);
    drawScrew (g, { 1178.0f, 44.0f }, 52.0f);
    drawScrew (g, { 1178.0f, 328.0f }, 8.0f);

    // printing
    const auto& fonts = Fonts::get();
    g.setColour (Palette::inkSoft);
    g.setFont (fonts.label (13.0f, 3.0f, 700));
    g.drawText ("ALIEN ENTERPRISE", juce::Rectangle<float> (70.0f, 22.0f, 220.0f, 16.0f), juce::Justification::centredLeft, false);
    g.setColour (Palette::ink);
    g.setFont (fonts.logo (46.0f));
    g.drawText ("FM12", juce::Rectangle<float> (68.0f, 44.0f, 222.0f, 54.0f), juce::Justification::centredLeft, false);
    g.setColour (Palette::inkSoft);
    g.setFont (fonts.label (13.0f, 1.5f, 600));
    g.drawFittedText ("12-OPERATOR FM DRUM SYNTHESIZER", juce::Rectangle<int> (70, 104, 222, 36), juce::Justification::topLeft, 2);

    g.setFont (fonts.label (12.0f, 2.0f, 700));
    g.drawText ("KIT", juce::Rectangle<float> (70.0f, 170.0f, 100.0f, 15.0f), juce::Justification::centredLeft, false);
    g.drawText ("OPERATORS 1" + enDash + "12", juce::Rectangle<float> (314.0f, 134.0f, 240.0f, 28.0f), juce::Justification::centredLeft, false);
    g.drawText ("DATA ENTRY", juce::Rectangle<float> (898.0f, 157.0f, 200.0f, 15.0f), juce::Justification::centredLeft, false);
    drawFadedText (g, "MODE", fonts.label (12.0f, 2.0f, 700), { 898.0f, 22.0f, 200.0f, 15.0f }, juce::Justification::centredLeft, Palette::inkSoft);
    drawFadedText (g, "DRUM SELECT", fonts.label (12.0f, 2.0f, 700), { 70.0f, 266.0f, 300.0f, 15.0f }, juce::Justification::centredLeft, Palette::inkSoft);

    // display bezel
    drawRecess (g, { 314.0f, 22.0f, 560.0f, 104.0f }, 6.0f, juce::Colour (0xff111214));

    return image;
}

juce::Image MainPanel::buildGrime (float scale) const
{
    juce::Image image (juce::Image::ARGB, juce::roundToInt ((float) baseWidth * scale),
                       juce::roundToInt ((float) baseHeight * scale), true);
    juce::Graphics g (image);
    g.addTransform (juce::AffineTransform::scale (scale));

    const juce::Colour soot (0xff30281c), oily (0xff3e3222);
    drawGrime (g, { 0.0f, 372.0f }, 150.0f, 120.0f, soot.withAlpha (0.30f));
    drawGrime (g, { 1200.0f, 372.0f }, 150.0f, 120.0f, soot.withAlpha (0.26f));
    drawGrime (g, { 0.0f, 0.0f }, 120.0f, 70.0f, soot.withAlpha (0.18f));
    drawGrime (g, { 288.0f, 327.0f }, 280.0f, 46.0f, oily.withAlpha (0.20f));
    drawGrime (g, { 696.0f, 339.0f }, 200.0f, 40.0f, oily.withAlpha (0.15f));
    drawGrime (g, { 1056.0f, 193.0f }, 100.0f, 80.0f, oily.withAlpha (0.17f));
    drawGrime (g, { 564.0f, 26.0f }, 80.0f, 50.0f, juce::Colours::white.withAlpha (0.14f));
    drawGrime (g, { 0.0f, 780.0f }, 160.0f, 120.0f, soot.withAlpha (0.28f));
    drawGrime (g, { 1200.0f, 780.0f }, 160.0f, 120.0f, soot.withAlpha (0.24f));
    drawGrime (g, { 1104.0f, 497.0f }, 90.0f, 70.0f, oily.withAlpha (0.14f));

    return image;
}

} // namespace fm12ui
