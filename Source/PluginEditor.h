// FM12 Drums - plugin window: the panel, scaled to fit the window
#pragma once

#include "PluginProcessor.h"
#include "ui/MainPanel.h"

class FM12DrumsEditor final : public juce::AudioProcessorEditor
{
public:
    explicit FM12DrumsEditor (FM12DrumsProcessor&);
    ~FM12DrumsEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    fm12ui::MainPanel& getPanel() noexcept { return panel; }

private:
    static int defaultWidth();

    FM12DrumsProcessor& processor;
    fm12ui::MainPanel panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FM12DrumsEditor)
};
