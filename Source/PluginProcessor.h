// FM12 Drums - JUCE plugin wrapper around fm12::FMDrumEngine
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "dsp/FMDrumEngine.h"

#include <array>
#include <atomic>
#include <vector>

class FM12DrumsProcessor final : public juce::AudioProcessor
{
public:
    FM12DrumsProcessor();
    ~FM12DrumsProcessor() override = default;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //==============================================================================
    // Factory kits are exposed as programs
    int getNumPrograms() override { return fm12::kNumKits; }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    //==============================================================================
    // For the panel (message thread)
    void requestPreview (int slot) noexcept;                // plays the drum at the next block
    juce::uint32 getHitCount (int slot) const noexcept;     // goes up each time the drum plays
    float getOpLevel (int op) noexcept;                     // highest level since the last call

    // Which page the panel shows, kept while the editor is closed
    int uiDrum = fm12::kSnare, uiMode = 3, uiCursor = 0;

    // Window width (0 = not chosen yet) and display backlight, saved with the
    // plugin state. Atomic because hosts may save from another thread.
    std::atomic<int> uiWidth { 0 }, uiBacklight { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void readParameters() noexcept;
    void applyKit (int index);
    void countHit (int slot) noexcept;

    fm12::FMDrumEngine engine;
    fm12::EngineParams engineParams;

    // Built once, in fm12::forEachParam order, so the audio thread can copy
    // parameter values into engineParams without allocating.
    std::vector<std::atomic<float>*> rawValues;
    std::vector<float*> engineFields;
    std::vector<juce::RangedAudioParameter*> parameters;

    std::vector<float> scratchL, scratchR;
    int currentProgram = 0;

    std::atomic<juce::uint32> previewRequests { 0 };
    std::array<std::atomic<juce::uint32>, fm12::kNumSlots> hitCounts {};
    std::array<std::atomic<float>, fm12::kNumOps> opLevels {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FM12DrumsProcessor)
};
