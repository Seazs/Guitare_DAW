#pragma once

#include <JuceHeader.h>
#include "BackingBand.h"
#include "FretboardView.h"
#include "../TempoClock.h"

// A chord grid with a band to improvise over. The neck shows the notes of the chord being
// played and the notes of the key around them.
class JamPage : public juce::Component, private juce::Timer
{
public:
    JamPage(TempoClock& clock, BackingBand& band);

    std::function<bool()> isTempoLocked;        // A recorded loop fixes the tempo

    void setNaming(Theory::Naming newNaming);
    void setPlayedMidi(int midi);               // The note heard from the guitar, or -1

    void loadFrom(const juce::XmlElement& xml);
    void saveTo(juce::XmlElement& xml) const;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent& e) override;
    void visibilityChanged() override { updateTimer(); }
    void parentHierarchyChanged() override { updateTimer(); }
    void lookAndFeelChanged() override { updateEditorColours(); }

private:
    // Takes the keyboard only when clicked: opening the page must leave the space bar to the looper.
    struct GridEditor : juce::TextEditor
    {
        GridEditor() { setWantsKeyboardFocus(false); }
        void mouseDown(const juce::MouseEvent& e) override
        {
            setWantsKeyboardFocus(true);
            grabKeyboardFocus();
            juce::TextEditor::mouseDown(e);
        }
        void focusLost(FocusChangeType cause) override
        {
            juce::TextEditor::focusLost(cause);
            setWantsKeyboardFocus(false);
        }
    };

    void timerCallback() override;
    void updateTimer();
    void readGrid();
    void updateKey();
    void updateBoard();
    void leaveEditor();
    void updateEditorColours();
    void togglePlay();
    juce::Rectangle<int> barArea(int bar) const;
    const Theory::Shape* neckScale() const;     // Null for the chord notes only
    void paintGrid(juce::Graphics& g) const;
    void paintChord(juce::Graphics& g, juce::Rectangle<int> area) const;
    juce::String text(const std::string& s) const { return juce::String::fromUTF8(s.c_str()); }

    TempoClock& clock;
    BackingBand& band;

    juce::ComboBox songBox, styleBox, keyBox, scaleBox, positionBox;
    GridEditor gridEditor;
    juce::TextButton playButton { "Play" };
    juce::TextButton partButtons[BackingBand::numParts] { juce::TextButton("Drums"), juce::TextButton("Bass"), juce::TextButton("Chords") };
    juce::Slider levelSlider;
    FretboardView board;
    juce::Rectangle<int> controlArea, boardArea, infoArea, gridArea;

    Theory::Naming naming = Theory::Naming::letters;
    Theory::Grid grid;              // The last one that was understood
    juce::String error;
    Theory::Key key;
    int span = 0;                   // The chord shown
    int beat = BackingBand::stopped;
    int positionId = 1;             // 1 is the whole neck
    int playedMidi = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(JamPage)
};
