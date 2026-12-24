#pragma once

#include <JuceHeader.h>
#include "MusicTheory.h"
#include <functional>
#include <vector>

// The guitar neck, high E at the top as in tablature, with coloured marks on the frets.
class FretboardView : public juce::Component
{
public:
    enum class Style { root, chord, tone, faint, good, bad, mastery };

    struct Mark
    {
        int string = 0;
        int fret = 0;
        Style style = Style::tone;
        juce::String text;
        float amount = 0.0f;   // For mastery: 0 weak, 1 known
    };

    std::function<void(int string, int fret)> onFretClicked;

    void setMarks(std::vector<Mark> newMarks);
    void setPlayedMidi(int midi);                        // Rings every place that gives this note; -1 for none
    void setHighlightedString(int string);               // -1 for none
    void setFretRange(int firstFret, int lastFret);      // Shades the hand position; -1 for none
    void setNaming(Theory::Naming newNaming);

    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    juce::Rectangle<float> cell(int string, int fret) const;

    std::vector<Mark> marks;
    int playedMidi = -1, highlightedString = -1, rangeFirst = -1, rangeLast = -1;
    Theory::Naming naming = Theory::Naming::letters;
};
