#pragma once

#include <JuceHeader.h>
#include "ChordFinder.h"
#include "FretboardView.h"
#include "../UiStyle.h"

// Names the chord played on the guitar, and keeps the list of chords to jam over them.
class ChordPage : public juce::Component
{
public:
    ChordPage();

    std::function<void(const juce::String& chords)> onUseInJam;

    void setNaming(Theory::Naming newNaming);
    void setShownFrets(int first, int last) { board.setShownFrets(first, last); }
    void startListening();                      // Forgets the sound heard before
    void listen(const std::vector<float>& samples, double sampleRate);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    static constexpr int maxChords = 16;

    void hear(std::vector<Theory::HeardNote> notes);
    void updateBoard();
    void listChanged();
    juce::Rectangle<int> chipArea(int index) const;
    juce::String whereText() const;
    juce::String text(const std::string& s) const { return juce::String::fromUTF8(s.c_str()); }

    juce::TextButton clearButton { "Clear" }, useButton { "Use in Jam" };
    FretboardView board;
    juce::Rectangle<int> listArea, chipsArea, boardArea, infoArea;

    Theory::Naming naming = Theory::Naming::letters;
    ChordDetector detector;
    std::vector<int> lastPitches;               // Heard at the last call
    int steadyCount = 0;
    int stroke = 0;
    bool named = false;                         // This stroke has its name: it no longer changes as the strings fade

    std::vector<Theory::HeardNote> heard;
    std::vector<Theory::Chord> names;           // The most likely first; empty when the notes make no known chord
    std::vector<Theory::Chord> list;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChordPage)
};
