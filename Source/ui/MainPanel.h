// FM12 Drums - the whole front panel: rack face on top, edit tray below.
// Laid out at 1200 x 780 and scaled by the editor.
#pragma once

#include "Pages.h"

class FM12DrumsProcessor;

namespace fm12ui
{
class MainPanel : public juce::Component, private juce::Timer
{
public:
    enum Mode { KitSelect = 0, SoundSelect, KitEdit, SoundEdit };

    static constexpr int baseWidth = 1200, baseHeight = 780;

    explicit MainPanel (FM12DrumsProcessor&);
    ~MainPanel() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    // Used by the snapshot tool to put the panel in a given state
    void show (int drum, int mode);

private:
    void timerCallback() override;

    void selectDrum (int drum, bool audition);
    void setMode (int mode);
    void rebuild();
    void refreshDisplay();
    void moveCursor (int delta);
    void stepValue (int delta);
    void applyBacklight (int index);

    int algorithm() const;
    std::vector<juce::String> cursorParameters() const;
    juce::String cursorLine() const;
    juce::Rectangle<int> cellBounds (int op) const;

    // The metal, printing and grime are drawn once into images at the screen's
    // resolution (physical pixels per panel unit), and redrawn if that grows.
    void updateArtwork (float physicalScale);
    juce::Image buildBackground (float scale) const;
    juce::Image buildGrime (float scale) const;

    FM12DrumsProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;
    PanelLookAndFeel lookAndFeel;
    juce::Image background, grime;
    float artScale = 0.0f;
    int shownBacklight = -1;

    // rack face
    LcdDisplay lcd;
    LedReadout kitReadout;
    PanelButton algorithmButton { PanelButton::Style::Wide };
    std::array<OpCell, 12> cells;
    std::array<std::unique_ptr<PanelButton>, 4> modeButtons;
    DataKnob dataKnob;
    PanelButton minusButton { PanelButton::Style::Plain, "-1" }, plusButton { PanelButton::Style::Plain, "+1" };
    PanelButton leftButton { PanelButton::Style::Plain }, rightButton { PanelButton::Style::Plain };
    std::array<std::unique_ptr<PanelButton>, 8> drumKeys;

    // edit tray
    AlgorithmView algorithmView;
    std::array<std::unique_ptr<OpCard>, 3> cards;
    ClapCard clapCard;
    VoicePanel voicePanel;
    MasterPage masterPage;

    int drum = 1, mode = SoundEdit, cursor = 0, shownAlgorithm = -1, shownProgram = -1;
    std::vector<juce::String> cursorIds;
    std::array<juce::uint32, 7> seenHits {};
    std::array<double, 7> flashUntil {};
    std::array<float, 12> shownLevels {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
};

} // namespace fm12ui
