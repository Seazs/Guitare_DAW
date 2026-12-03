#pragma once

#include <JuceHeader.h>

// Colours, fonts and shapes shared by every page
namespace UiStyle
{
    const juce::Colour background { 0xff11151b };
    const juce::Colour card { 0xff202733 };
    const juce::Colour cardLight { 0xff2b3543 };
    const juce::Colour cardOutline { 0xff354252 };
    const juce::Colour outline { 0xff3c4858 };
    const juce::Colour textBright { 0xffedf3fa };
    const juce::Colour textDim { 0xff8e9aaa };
    const juce::Colour primaryButton { 0xff2f6fd0 };

    inline juce::Font makeFont(float height, bool bold = false)
    {
        return juce::Font(juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain));
    }

    inline void drawCard(juce::Graphics& g, juce::Rectangle<int> bounds, juce::Colour fill = card)
    {
        const auto area = bounds.toFloat().reduced(0.5f);
        g.setColour(fill);
        g.fillRoundedRectangle(area, 10.0f);
        g.setColour(cardOutline);
        g.drawRoundedRectangle(area, 10.0f, 1.0f);
    }

    inline void setupTitle(juce::Label& label, const juce::String& text)
    {
        label.setText(text, juce::dontSendNotification);
        label.setFont(makeFont(22.0f, true));
        label.setColour(juce::Label::textColourId, textBright);
    }
}
