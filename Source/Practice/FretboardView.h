#pragma once

#include <JuceHeader.h>
#include "MusicTheory.h"
#include <functional>
#include <optional>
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
    void setPosition(const Theory::Position* newPosition);   // Shades the hand position; null for none
    void setShownFrets(int firstFret, int lastFret);
    void setNaming(Theory::Naming newNaming);

    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    juce::Rectangle<float> cell(int string, int fret) const;

    std::vector<Mark> marks;
    int playedMidi = -1, highlightedString = -1;
    int firstShown = 0, lastShown = Theory::numFrets;
    std::optional<Theory::Position> position;
    Theory::Naming naming = Theory::Naming::letters;
};
