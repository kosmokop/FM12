// FM12 Drums - plugin window: the panel, scaled to fit the window
#include "PluginEditor.h"

namespace
{
constexpr int panelWidth = fm12ui::MainPanel::baseWidth;
constexpr int panelHeight = fm12ui::MainPanel::baseHeight;

int heightFor (int width)
{
    return juce::roundToInt ((double) width * panelHeight / panelWidth);
}
} // namespace

FM12DrumsEditor::FM12DrumsEditor (FM12DrumsProcessor& p)
    : AudioProcessorEditor (p), processor (p), panel (p)
{
    // Read the saved width first: setting the size limits below resizes the
    // window, and every resize stores the width.
    int width = (int) processor.apvts.state.getProperty ("uiWidth", 0);
    if (width <= 0)
        width = defaultWidth();

    width = juce::jlimit (panelWidth / 2, panelWidth * 2, width);

    setOpaque (true);
    addAndMakeVisible (panel);

    setResizable (true, true);
    setResizeLimits (panelWidth / 2, heightFor (panelWidth / 2), panelWidth * 2, heightFor (panelWidth * 2));
    if (auto* limits = getConstrainer())
        limits->setFixedAspectRatio ((double) panelWidth / panelHeight);

    setSize (width, heightFor (width));
}

int FM12DrumsEditor::defaultWidth()
{
    // Full size when it fits, otherwise as big as the screen allows
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userArea;
        const double fit = std::min (area.getWidth() * 0.92, area.getHeight() * 0.85 * panelWidth / panelHeight);
        return juce::jlimit (panelWidth / 2, panelWidth, (int) fit);
    }

    return panelWidth;
}

void FM12DrumsEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0b0b0c));
}

void FM12DrumsEditor::resized()
{
    panel.setBounds (0, 0, panelWidth, panelHeight);
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) panelWidth,
                                                      (float) getHeight() / (float) panelHeight));
    processor.apvts.state.setProperty ("uiWidth", getWidth(), nullptr);
}
