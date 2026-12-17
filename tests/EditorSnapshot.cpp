// FM12 Drums - renders the panel in a few states to PNG files, so the editor
// can be checked against the design without opening a plugin host, then
// clicks and drags its controls and checks that they reach the plugin.
//
//   fm12_snapshot <output folder>
//
// Needs a display on Linux (xvfb-run works). Exit code 1 if a check fails.
#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <iostream>

namespace
{
int failures = 0;

void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << "\n";
    if (! ok)
        ++failures;
}

void settle (int ms = 60)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
}

// Finds a visible control by its accessible title
juce::Component* find (juce::Component& root, const juce::String& title, bool prefix = false)
{
    for (auto* child : root.getChildren())
    {
        if (! child->isVisible())
            continue;

        const auto t = child->getTitle();
        if (prefix ? t.startsWith (title) : t == title)
            return child;

        if (auto* inside = find (*child, title, prefix))
            return inside;
    }
    return nullptr;
}

template <typename T>
T* findType (juce::Component& root)
{
    for (auto* child : root.getChildren())
    {
        if (auto* match = dynamic_cast<T*> (child))
            return match;
        if (auto* inside = findType<T> (*child))
            return inside;
    }
    return nullptr;
}

bool click (juce::Component& root, const juce::String& title, bool prefix = false)
{
    auto* button = dynamic_cast<juce::Button*> (find (root, title, prefix));
    if (button == nullptr)
    {
        std::cout << "  (no button titled '" << title << "')\n";
        return false;
    }
    button->triggerClick();
    settle();
    return true;
}

juce::MouseEvent mouseEvent (juce::Component& c, juce::Point<float> pos, juce::Point<float> downPos, int clicks = 1)
{
    const auto now = juce::Time::getCurrentTime();
    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, juce::ModifierKeys(),
                             juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                             juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
                             juce::MouseInputSource::defaultTiltY, &c, &c, now, downPos, now, clicks, pos != downPos);
}

float valueOf (FM12DrumsProcessor& p, const juce::String& id)
{
    return p.apvts.getRawParameterValue (id)->load();
}

juce::String lcdText (juce::Component& root)
{
    auto* lcd = findType<fm12ui::LcdDisplay> (root);
    return lcd != nullptr ? lcd->getTitle() : juce::String();
}

void runChecks (FM12DrumsProcessor& processor, FM12DrumsEditor& editor)
{
    auto& panel = editor.getPanel();
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;

    std::cout << "panel checks\n";
    processor.setCurrentProgram (0);
    panel.show (fm12::kSnare, 3);
    settle();

    // drum keys audition and select
    const auto hatsBefore = processor.getHitCount (fm12::kHats);
    check (click (panel, "HATS"), "HATS key found");
    processor.processBlock (buffer, midi);
    check (processor.uiDrum == fm12::kHats, "HATS key selects the hats");
    check (processor.getHitCount (fm12::kHats) == hatsBefore + 1, "HATS key plays the hats once");
    check (buffer.getMagnitude (0, buffer.getNumSamples()) > 0.001f, "the audition is heard");
    check (lcdText (panel).startsWith ("SOUND EDIT HATS"), "display shows the hats: " + lcdText (panel));

    // kit select steps programs
    check (click (panel, "KIT SELECT"), "KIT SELECT found");
    check (click (panel, "Increase value"), "+1 found");
    check (processor.getCurrentProgram() == 1, "+1 in Kit Select loads kit B");
    settle (80);
    check (juce::roundToInt (valueOf (processor, "algorithm")) == 1, "kit B switches to algorithm B");
    check (lcdText (panel).contains ("B02 EVEN + CYMBAL"), "display shows kit B: " + lcdText (panel));
    check (click (panel, "Decrease value"), "-1 found");
    check (processor.getCurrentProgram() == 0, "-1 goes back to kit A");
    settle (80);

    // sound edit: cursor and value steps
    check (click (panel, "SOUND EDIT"), "SOUND EDIT found");
    check (lcdText (panel).contains (">TUNE"), "cursor starts on TUNE: " + lcdText (panel));
    check (click (panel, "Next parameter"), "next-parameter arrow found");
    check (lcdText (panel).contains (">PITCH ENV"), "arrow moves the cursor: " + lcdText (panel));
    const float pitchBefore = valueOf (processor, "hats_pitch");
    check (click (panel, "Increase value"), "+1 found");
    check (valueOf (processor, "hats_pitch") > pitchBefore, "+1 raises the hats' pitch envelope");
    check (click (panel, "Previous parameter"), "previous-parameter arrow found");
    check (lcdText (panel).contains (">TUNE"), "arrow moves back: " + lcdText (panel));

    // drag an operator's frequency readout, then double-click to reset
    if (auto* readout = find (panel, "Op 6 Fixed Freq"))
    {
        auto* param = processor.apvts.getParameter ("op6_hz");
        const float before = param->getValue();
        const juce::Point<float> start (50.0f, 20.0f);
        readout->mouseDown (mouseEvent (*readout, start, start));
        readout->mouseDrag (mouseEvent (*readout, start.translated (0.0f, 40.0f), start));
        readout->mouseUp (mouseEvent (*readout, start.translated (0.0f, 40.0f), start));
        check (std::abs (param->getValue() - (before - 0.2f)) < 0.01f, "dragging down 40px lowers op 6 by a fifth of its range");

        readout->mouseDown (mouseEvent (*readout, start, start, 2));
        readout->mouseDoubleClick (mouseEvent (*readout, start, start, 2));
        readout->mouseUp (mouseEvent (*readout, start, start, 2));
        check (std::abs (param->getValue() - param->getDefaultValue()) < 1.0e-4f, "double-click resets op 6 to its default");
    }
    else
    {
        check (false, "op 6 frequency readout found");
    }

    // the algorithm button reroutes, the panel follows
    check (click (panel, "ALGORITHM A", true), "algorithm button found");
    settle (80);
    check (juce::roundToInt (valueOf (processor, "algorithm")) == 1, "algorithm button switches to B");
    check (lcdText (panel).contains ("OPS 5-6"), "hats use ops 5-6 in B: " + lcdText (panel));
    check (click (panel, "ALGORITHM B", true), "algorithm button found again");
    settle (80);
    check (juce::roundToInt (valueOf (processor, "algorithm")) == 0, "and back to A");

    // operator cells select their drum without playing it
    if (auto* cell = find (panel, "Operator 1, KICK carrier"))
    {
        const auto kicks = processor.getHitCount (fm12::kKick);
        const juce::Point<float> p (10.0f, 10.0f);
        cell->mouseUp (mouseEvent (*cell, p, p));
        processor.processBlock (buffer, midi);
        check (processor.uiDrum == fm12::kKick, "clicking op 1 selects the kick");
        check (processor.getHitCount (fm12::kKick) == kicks, "and does not play it");
    }
    else
    {
        check (false, "operator 1 cell found");
    }

    // master key opens the kit page
    check (click (panel, "MASTER"), "MASTER key found");
    check (processor.uiMode == 2, "MASTER opens Kit Edit");
    check (find (panel, "Kit algorithm B", true) != nullptr, "the kit page is showing");
    check (lcdText (panel).startsWith ("KIT EDIT A01"), "display shows Kit Edit: " + lcdText (panel));

    // MIDI notes light the keys
    const auto snares = processor.getHitCount (fm12::kSnare);
    midi.addEvent (juce::MidiMessage::noteOn (10, 38, (juce::uint8) 100), 10);
    processor.processBlock (buffer, midi);
    midi.clear();
    check (processor.getHitCount (fm12::kSnare) == snares + 1, "MIDI note 38 counts as a snare hit");

    // the window keeps its size
    editor.setSize (900, 585);
    check (std::abs (panel.getTransform().mat00 - 0.75f) < 1.0e-4f, "panel scales with the window");
    check (processor.uiWidth.load() == 900, "window width is kept by the plugin");

    // window size and backlight come back with a saved project
    processor.uiBacklight = 1;
    juce::MemoryBlock saved;
    processor.getStateInformation (saved);
    FM12DrumsProcessor restored;
    restored.setStateInformation (saved.getData(), (int) saved.getSize());
    check (restored.uiWidth.load() == 900 && restored.uiBacklight.load() == 1, "window size and backlight survive save/restore");
    processor.uiBacklight = 0;

    editor.setSize (fm12ui::MainPanel::baseWidth, fm12ui::MainPanel::baseHeight);
}
struct Shot
{
    const char* file;
    int program, drum, mode;
    float scale;
    std::vector<int> playing; // drums to hit just before the picture
};

void playDrums (FM12DrumsProcessor& processor, const std::vector<int>& drums)
{
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;

    for (int drum : drums)
        processor.requestPreview (drum);

    processor.processBlock (buffer, midi);
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;

    const auto outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                 : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    FM12DrumsProcessor processor;
    processor.setPlayConfigDetails (0, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* fmEditor = dynamic_cast<FM12DrumsEditor*> (editor.get());
    if (fmEditor == nullptr)
    {
        std::cerr << "createEditor() did not return the FM12 panel\n";
        return 1;
    }

    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        std::cout << "screen " << display->userArea.toString() << " at scale " << display->scale << ": window opens at "
                  << fmEditor->getWidth() << "x" << fmEditor->getHeight() << "\n";

    fmEditor->setSize (fm12ui::MainPanel::baseWidth, fm12ui::MainPanel::baseHeight);
    auto& panel = fmEditor->getPanel();

    const std::vector<Shot> shots {
        { "sound_edit_snare.png",   0, fm12::kSnare,  3, 1.0f, { fm12::kSnare, fm12::kKick } },
        { "sound_edit_hats.png",    0, fm12::kHats,   3, 1.0f, { fm12::kHats } },
        { "sound_edit_cymbal_a.png",0, fm12::kCymbal, 3, 1.0f, {} },
        { "sound_edit_clap.png",    0, fm12::kClap,   3, 1.0f, { fm12::kClap } },
        { "sound_edit_kick_b.png",  1, fm12::kKick,   3, 1.0f, {} },
        { "sound_edit_cymbal_b.png",1, fm12::kCymbal, 3, 1.0f, { fm12::kCymbal } },
        { "kit_edit_master.png",    0, fm12ui::kMasterKey, 2, 1.0f, {} },
        { "kit_select.png",         1, fm12::kToms,   0, 1.0f, {} },
        { "sound_select.png",       0, fm12::kPerc,   1, 1.0f, {} },
        { "sound_edit_snare_2x.png",0, fm12::kSnare,  3, 2.0f, {} },
    };

    for (const auto& shot : shots)
    {
        processor.setCurrentProgram (shot.program);
        panel.show (shot.drum, shot.mode);

        // let the panel's timer pick up the program, the hits and the meters
        juce::MessageManager::getInstance()->runDispatchLoopUntil (80);

        if (! shot.playing.empty())
        {
            playDrums (processor, shot.playing);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (45);
        }

        const auto start = juce::Time::getMillisecondCounterHiRes();
        const auto image = fmEditor->createComponentSnapshot (fmEditor->getLocalBounds(), true, shot.scale);
        const auto took = juce::Time::getMillisecondCounterHiRes() - start;

        const auto file = outDir.getChildFile (shot.file);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat png;

        if (! stream.openedOk() || ! png.writeImageToStream (image, stream))
        {
            std::cerr << "could not write " << file.getFullPathName() << "\n";
            return 1;
        }

        std::cout << shot.file << "  " << image.getWidth() << "x" << image.getHeight()
                  << "  " << juce::String (took, 1) << " ms\n";
    }

    runChecks (processor, *fmEditor);

    editor.reset();
    std::cout << (failures == 0 ? "all panel checks passed\n" : juce::String (failures) + " panel check(s) failed\n");
    return failures == 0 ? 0 : 1;
}
