// FM12 Drums - JUCE plugin wrapper around fm12::FMDrumEngine
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::NormalisableRange<float> makeRange (const fm12::ParamSpec& spec)
{
    juce::NormalisableRange<float> range (spec.min, spec.max);

    if (spec.centre > spec.min && spec.centre < spec.max)
        range.setSkewForCentre (spec.centre);

    return range;
}

int decimalsFor (const fm12::ParamSpec& spec)
{
    const float span = spec.max - spec.min;
    if (span > 1000.0f) return 0;
    if (span > 100.0f)  return 1;
    if (span > 10.0f)   return 2;
    return 3;
}
} // namespace

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout FM12DrumsProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    auto defaults = fm12::makeKit (0);

    fm12::forEachParam (defaults, [&layout] (const fm12::ParamSpec& spec, float& value)
    {
        const juce::ParameterID id { juce::String (spec.id), 1 };
        const juce::String name (spec.name);
        const juce::String unit (spec.unit);

        switch (spec.kind)
        {
            case fm12::ParamKind::Choice:
            {
                juce::StringArray items;
                for (const auto& c : spec.choices)
                    items.add (juce::String (c));

                layout.add (std::make_unique<juce::AudioParameterChoice> (id, name, items, (int) std::lround (value)));
                break;
            }

            case fm12::ParamKind::Int:
                layout.add (std::make_unique<juce::AudioParameterInt> (id, name, (int) spec.min, (int) spec.max,
                                                                       (int) std::lround (value),
                                                                       juce::AudioParameterIntAttributes().withLabel (unit)));
                break;

            case fm12::ParamKind::Float:
            default:
            {
                const int decimals = decimalsFor (spec);
                auto attributes = juce::AudioParameterFloatAttributes()
                                      .withLabel (unit)
                                      .withStringFromValueFunction ([decimals] (float v, int) { return juce::String (v, decimals); });

                layout.add (std::make_unique<juce::AudioParameterFloat> (id, name, makeRange (spec), value, attributes));
                break;
            }
        }
    });

    return layout;
}

//==============================================================================
FM12DrumsProcessor::FM12DrumsProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FM12Drums", createParameterLayout())
{
    engineParams = fm12::makeKit (0);

    fm12::forEachParam (engineParams, [this] (const fm12::ParamSpec& spec, float& field)
    {
        const juce::String id (spec.id);
        rawValues.push_back (apvts.getRawParameterValue (id));
        parameters.push_back (apvts.getParameter (id));
        engineFields.push_back (&field);
        jassert (rawValues.back() != nullptr && parameters.back() != nullptr);
    });
}

//==============================================================================
void FM12DrumsProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto size = (size_t) juce::jmax (1, samplesPerBlock);
    scratchL.assign (size, 0.0f);
    scratchR.assign (size, 0.0f);

    engine.prepare (sampleRate);
    setLatencySamples (engine.getLatencySamples());
}

bool FM12DrumsProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void FM12DrumsProcessor::readParameters() noexcept
{
    for (size_t i = 0; i < rawValues.size(); ++i)
        *engineFields[i] = rawValues[i]->load (std::memory_order_relaxed);
}

void FM12DrumsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();

    if ((int) scratchL.size() < numSamples) // host sent a bigger block than it promised
    {
        scratchL.resize ((size_t) numSamples);
        scratchR.resize ((size_t) numSamples);
    }

    readParameters();
    engine.setParams (engineParams);

    // Drums auditioned from the panel play at the start of the block
    if (const auto requests = previewRequests.exchange (0, std::memory_order_acq_rel))
    {
        for (int slot = 0; slot < fm12::kNumSlots; ++slot)
        {
            if ((requests & (1u << slot)) == 0)
                continue;

            engine.trigger (slot, slot == fm12::kToms ? 1 : 0, 0.85f);
            countHit (slot);
        }
    }

    float* left = scratchL.data();
    float* right = scratchR.data();
    int position = 0;

    // Sample-accurate triggering: render up to each event, then trigger it
    for (const auto metadata : midi)
    {
        const auto message = metadata.getMessage();
        const int eventPos = juce::jlimit (0, numSamples, metadata.samplePosition);

        if (eventPos > position)
        {
            engine.process (left + position, right + position, eventPos - position);
            position = eventPos;
        }

        if (message.isNoteOn())
        {
            int slot = 0, variant = 0;
            if (fm12::FMDrumEngine::mapNote (message.getNoteNumber(), slot, variant))
            {
                engine.trigger (slot, variant, message.getFloatVelocity());
                countHit (slot);
            }
        }
        else if (message.isAllSoundOff())
        {
            engine.reset();
        }
    }

    if (position < numSamples)
        engine.process (left + position, right + position, numSamples - position);

    for (int op = 0; op < fm12::kNumOps; ++op)
    {
        auto& meter = opLevels[(size_t) op];
        meter.store (std::max (meter.load (std::memory_order_relaxed), engine.takeOpMeter (op)), std::memory_order_relaxed);
    }

    const int numChannels = buffer.getNumChannels();

    if (numChannels >= 2)
    {
        buffer.copyFrom (0, 0, left, numSamples);
        buffer.copyFrom (1, 0, right, numSamples);

        for (int ch = 2; ch < numChannels; ++ch)
            buffer.clear (ch, 0, numSamples);
    }
    else if (numChannels == 1)
    {
        auto* out = buffer.getWritePointer (0);
        for (int i = 0; i < numSamples; ++i)
            out[i] = 0.5f * (left[i] + right[i]);
    }
}

//==============================================================================
juce::AudioProcessorEditor* FM12DrumsProcessor::createEditor()
{
    return new FM12DrumsEditor (*this);
}

//==============================================================================
void FM12DrumsProcessor::requestPreview (int slot) noexcept
{
    if (slot >= 0 && slot < fm12::kNumSlots)
        previewRequests.fetch_or (1u << slot, std::memory_order_acq_rel);
}

void FM12DrumsProcessor::countHit (int slot) noexcept
{
    if (slot >= 0 && slot < fm12::kNumSlots)
        hitCounts[(size_t) slot].fetch_add (1, std::memory_order_relaxed);
}

juce::uint32 FM12DrumsProcessor::getHitCount (int slot) const noexcept
{
    return slot >= 0 && slot < fm12::kNumSlots ? hitCounts[(size_t) slot].load (std::memory_order_relaxed) : 0;
}

float FM12DrumsProcessor::getOpLevel (int op) noexcept
{
    return op >= 0 && op < fm12::kNumOps ? opLevels[(size_t) op].exchange (0.0f, std::memory_order_relaxed) : 0.0f;
}

//==============================================================================
void FM12DrumsProcessor::setCurrentProgram (int index)
{
    // Some hosts call setCurrentProgram (0) when loading a project; ignoring
    // repeats keeps that from wiping the user's edits.
    if (index < 0 || index >= fm12::kNumKits || index == currentProgram)
        return;

    currentProgram = index;
    applyKit (index);
}

const juce::String FM12DrumsProcessor::getProgramName (int index)
{
    return fm12::kitName (index);
}

void FM12DrumsProcessor::applyKit (int index)
{
    auto kit = fm12::makeKit (index);
    size_t i = 0;

    fm12::forEachParam (kit, [this, &i] (const fm12::ParamSpec&, float& value)
    {
        if (auto* p = parameters[i++])
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    });
}

//==============================================================================
void FM12DrumsProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("uiWidth", uiWidth.load(), nullptr);
    state.setProperty ("lcd", uiBacklight.load(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void FM12DrumsProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, fm12::kNumKits - 1, (int) tree.getProperty ("program", 0));
            uiWidth = (int) tree.getProperty ("uiWidth", 0);
            uiBacklight = juce::jlimit (0, 2, (int) tree.getProperty ("lcd", 0));
            apvts.replaceState (tree);
        }
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FM12DrumsProcessor();
}
