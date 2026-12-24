#pragma once

#include <JuceHeader.h>
#include "UiStyle.h"
#include <functional>

// Chooses the colour theme, and edits the user's own themes. Every change is seen at once
// in the whole app and saved.
class StylePage : public juce::Component, private juce::Timer
{
public:
    explicit StylePage(const juce::File& themesFile);
    ~StylePage() override;

    std::function<void(int)> onThemeChosen;     // Must apply the theme, then call refresh()

    void refresh();

    void paint(juce::Graphics& g) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseDown(const juce::MouseEvent&) override { UiStyle::giveKeyboardBack(nameEditor); }

private:
    class ThemeTile;
    class Swatch;

    void timerCallback() override;              // Saves a moment after the last change
    void themesChanged();
    void chooseTheme(int index) { if (onThemeChosen) onThemeChosen(index); }
    void copyTheme();
    void deleteTheme();
    void renameTheme();
    void pickColour(Swatch& swatch);
    void changeColour(const juce::String& themeName, int role, bool isMain, juce::Colour colour);
    void rebuildTiles();
    void layoutTiles();

    const juce::File themesFile;
    juce::Viewport tileView;
    juce::Component tileHolder;
    juce::OwnedArray<ThemeTile> tiles;
    juce::OwnedArray<Swatch> mainSwatches, swatches;
    juce::TextButton copyButton { "New theme from this one" }, deleteButton { "Delete" };
    UiStyle::ClickToTypeEditor nameEditor;
    juce::Label messageLabel, mainLabel, allLabel;
    juce::Rectangle<int> tileArea, editArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StylePage)
};
