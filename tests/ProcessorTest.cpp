// FM12 Drums - headless checks for the plugin processor
// Build with -DFM12_BUILD_TESTS=ON, run fm12_tests. Exits non-zero on failure.
#include "PluginProcessor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
int failures = 0;

void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (! ok)
        ++failures;
}

struct RenderResult
{
    float peak = 0.0f;
    bool finite = true;
};

RenderResult renderNotes (FM12DrumsProcessor& proc, double sampleRate, int blockSize, double seconds,
                          std::initializer_list<int> notes)
{
    proc.setPlayConfigDetails (0, 2, sampleRate, blockSize);
    proc.prepareToPlay (sampleRate, blockSize);

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    RenderResult result;

    const int totalBlocks = (int) (seconds * sampleRate / blockSize);
    int noteIndex = 0;

    for (int b = 0; b < totalBlocks; ++b)
    {
        midi.clear();

        // one note every 8 blocks, at an offset inside the block
        if (b % 8 == 0 && noteIndex < (int) notes.size())
            midi.addEvent (juce::MidiMessage::noteOn (10, *(notes.begin() + noteIndex++), (juce::uint8) 110), blockSize / 3);

        buffer.clear();
        proc.processBlock (buffer, midi);

        for (int ch = 0; ch < 2; ++ch)
        {
            const float* d = buffer.getReadPointer (ch);
            for (int i = 0; i < blockSize; ++i)
            {
                if (! std::isfinite (d[i]))
                    result.finite = false;
                result.peak = std::max (result.peak, std::abs (d[i]));
            }
        }
    }

    proc.releaseResources();
    return result;
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    // Parameter table and plugin parameters line up
    {
        FM12DrumsProcessor proc;
        int count = 0;
        auto p = fm12::makeKit (0);
        fm12::forEachParam (p, [&count] (const fm12::ParamSpec&, float&) { ++count; });
        check (proc.getParameters().size() == count, "plugin has one parameter per engine parameter");
        std::printf ("      %d parameters\n", count);
        check (fm12::validateAlgorithms(), "kit algorithms follow the routing rules");
    }

    // Plays sound at common rates and block sizes
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        for (int bs : { 32, 256, 1024 })
        {
            FM12DrumsProcessor proc;
            auto r = renderNotes (proc, sr, bs, 1.2, { 36, 38, 42, 46, 49, 39 });
            char msg[128];
            std::snprintf (msg, sizeof (msg), "%.0f Hz / %d samples: audible (peak %.2f), finite", sr, bs, (double) r.peak);
            check (r.finite && r.peak > 0.05f && r.peak < 4.0f, msg);
        }
    }

    // Unmapped notes stay silent
    {
        FM12DrumsProcessor proc;
        auto r = renderNotes (proc, 48000.0, 256, 0.5, { 60, 72, 20 });
        check (r.peak < 1.0e-9f, "unmapped notes are silent");
    }

    // Programs change the parameters
    {
        FM12DrumsProcessor proc;
        auto* alg = proc.apvts.getRawParameterValue ("algorithm");
        check (std::lround (alg->load()) == 0, "starts on kit A (algorithm A)");
        proc.setCurrentProgram (1);
        check (std::lround (alg->load()) == 1 && proc.getCurrentProgram() == 1, "kit B switches to algorithm B");
        auto r = renderNotes (proc, 48000.0, 512, 1.0, { 49, 36 });
        check (r.finite && r.peak > 0.05f, "kit B plays (cymbal on its own operators)");
    }

    // State save / restore round-trips
    {
        FM12DrumsProcessor a;
        a.setCurrentProgram (1);
        if (auto* p = a.apvts.getParameter ("kick_tune"))
            p->setValueNotifyingHost (p->convertTo0to1 (63.0f));

        juce::MemoryBlock state;
        a.getStateInformation (state);

        FM12DrumsProcessor b;
        b.setStateInformation (state.getData(), (int) state.getSize());

        const float tune = b.apvts.getRawParameterValue ("kick_tune")->load();
        check (std::abs (tune - 63.0f) < 0.05f, "kick tune survives save/restore");
        check (b.getCurrentProgram() == 1 && std::lround (b.apvts.getRawParameterValue ("algorithm")->load()) == 1,
               "program and algorithm survive save/restore");

        b.setCurrentProgram (1); // a host re-selecting the same program must not wipe edits
        check (std::abs (b.apvts.getRawParameterValue ("kick_tune")->load() - 63.0f) < 0.05f,
               "re-selecting the current program keeps edits");
    }

    // Latency is reported
    {
        FM12DrumsProcessor proc;
        proc.prepareToPlay (48000.0, 256);
        check (proc.getLatencySamples() > 0 && proc.getLatencySamples() < 64, "latency reported to the host");
    }

    std::printf (failures == 0 ? "\nall checks passed\n" : "\n%d check(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}
