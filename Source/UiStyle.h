#pragma once

#include <JuceHeader.h>

// Colours, fonts and shapes shared by every page.
// The colours change with the chosen theme, so read them when painting. To give one
// to a label or a button, use setThemeColour(): it stays correct when the theme changes.
// Message thread only.
namespace UiStyle
{
    struct ThemeColour { juce::Colour& colour; juce::uint32 values[5]; };

    inline const juce::StringArray& getThemeNames()
    {
        static const juce::StringArray names { "Dark", "Light", "Black", "Vintage", "Neon" };
        return names;
    }

    inline juce::Colour background, sidebar, headerFill, card, cardLight, cardOff, cardSelected, cardRecording,
                        inset, listFill, cardOutline, outline, controlFill, controlOutline, lampOff,
                        textBright, textNormal, textDim, accent, accentText, primaryButton,
                        good, warn, bad;
    inline juce::Colour onAccent { 0xffffffff };
    inline int currentTheme = -1;

    inline void selectTheme(int index)
    {
        // One column per theme, in the order of getThemeNames()
        const ThemeColour table[] =
        {
            //                Dark         Light        Black        Vintage      Neon
            { background,     { 0xff11151b, 0xffeef1f5, 0xff000000, 0xff1f1611, 0xff140b24 } },
            { sidebar,        { 0xff181d25, 0xffe3e8ee, 0xff080808, 0xff291d16, 0xff1a0f2e } },
            { headerFill,         { 0xff202735, 0xfffafbfd, 0xff121212, 0xff3a281c, 0xff2a1748 } },
            { card,           { 0xff202733, 0xffffffff, 0xff101010, 0xff33251b, 0xff24153d } },
            { cardLight,      { 0xff2b3543, 0xffe6ebf2, 0xff222222, 0xff4a3628, 0xff37205c } },
            { cardOff,        { 0xff1b222c, 0xfff4f6f9, 0xff0a0a0a, 0xff2a1e16, 0xff1d1133 } },
            { cardSelected,   { 0xff263040, 0xfff0f6ff, 0xff1a1a1a, 0xff3e2d21, 0xff2e1b4e } },
            { cardRecording,  { 0xff33252d, 0xfffde8e9, 0xff2a0f12, 0xff4a231a, 0xff451339 } },
            { inset,          { 0xff0f1319, 0xffdde3ea, 0xff000000, 0xff17100c, 0xff0e071a } },
            { listFill,           { 0xff171c24, 0xfff7f9fb, 0xff080808, 0xff241a13, 0xff180e2a } },
            { cardOutline,    { 0xff354252, 0xffcfd7e1, 0xff333333, 0xff5a4331, 0xff4b2e78 } },
            { outline,        { 0xff3c4858, 0xffbac5d2, 0xff3d3d3d, 0xff6b503a, 0xff5c3a90 } },
            { controlFill,        { 0xff252d38, 0xffe9edf3, 0xff1a1a1a, 0xff423023, 0xff2f1b50 } },
            { controlOutline, { 0xff4a586b, 0xffa9b6c6, 0xff4a4a4a, 0xff7a5c43, 0xff6b46a5 } },
            { lampOff,        { 0xff566273, 0xff98a5b5, 0xff5a5a5a, 0xff85674d, 0xff7553a8 } },
            { textBright,     { 0xffedf3fa, 0xff17202b, 0xffffffff, 0xfffbeedb, 0xfff8f0ff } },
            { textNormal,     { 0xffc5cfdb, 0xff364352, 0xffd0d0d0, 0xffe4d0b5, 0xffd8c6f2 } },
            { textDim,        { 0xff8e9aaa, 0xff5c6977, 0xff9a9a9a, 0xffb89d80, 0xffa58cc9 } },
            { accent,         { 0xff3b82f6, 0xff2563eb, 0xff7c5cff, 0xffb85f1f, 0xffd0258f } },
            { accentText,     { 0xff7fb2ff, 0xff1d55c9, 0xffa793ff, 0xfff0a95a, 0xff45e0ff } },
            { primaryButton,  { 0xff2f6fd0, 0xff2563eb, 0xff6545e8, 0xffb85f1f, 0xffd0258f } },
            { good,           { 0xff65d89b, 0xff16914f, 0xff5fe39c, 0xffa5c663, 0xff3df0b4 } },
            { warn,           { 0xffe8a33d, 0xffb86a00, 0xffffb13d, 0xfff0a53d, 0xffffc247 } },
            { bad,            { 0xffe0565b, 0xffcf3038, 0xffff5c63, 0xffe8604c, 0xffff4d6d } },
        };

        currentTheme = juce::jlimit(0, getThemeNames().size() - 1, index);
        for (auto& entry : table)
            entry.colour = juce::Colour(entry.values[currentTheme]);
    }

    inline const juce::Identifier& themeProperty()
    {
        static const juce::Identifier id("themeColours");
        return id;
    }

    // "role" must be one of the colours above.
    inline void setThemeColour(juce::Component& component, int colourId, const juce::Colour& role)
    {
        auto& properties = component.getProperties();
        auto entry = properties[themeProperty()];
        if (entry.getDynamicObject() == nullptr)
        {
            entry = juce::var(new juce::DynamicObject());
            properties.set(themeProperty(), entry);
        }
        entry.getDynamicObject()->setProperty("c" + juce::String(colourId),
                                              (juce::int64) reinterpret_cast<juce::pointer_sized_int>(&role));
        component.setColour(colourId, role);
    }

    // Gives a component and everything inside it the colours of the current theme.
    inline void refreshTheme(juce::Component& component)
    {
        if (auto* entry = component.getProperties()[themeProperty()].getDynamicObject())
            for (const auto& item : entry->getProperties())
                component.setColour(item.name.toString().substring(1).getIntValue(),
                    *reinterpret_cast<const juce::Colour*>((juce::pointer_sized_int) (juce::int64) item.value));

        for (auto* child : component.getChildren())
            refreshTheme(*child);
        component.repaint();
    }

    inline void setupLookAndFeel(juce::LookAndFeel_V4& look)
    {
        look.setColourScheme({ background, controlFill, card, controlOutline, textBright,
                               accent, onAccent, accent, textBright });

        const std::pair<int, juce::Colour> colours[] =
        {
            { juce::ResizableWindow::backgroundColourId, background },
            { juce::TextButton::buttonColourId, controlFill },
            { juce::TextButton::buttonOnColourId, accent },
            { juce::TextButton::textColourOffId, textNormal },
            { juce::TextButton::textColourOnId, onAccent },
            { juce::ToggleButton::textColourId, textNormal },
            { juce::ToggleButton::tickColourId, textBright },
            { juce::ToggleButton::tickDisabledColourId, textDim },
            { juce::Label::textColourId, textNormal },
            { juce::Slider::trackColourId, accent },
            { juce::Slider::thumbColourId, accentText },
            { juce::Slider::backgroundColourId, cardOutline },
            { juce::Slider::rotarySliderFillColourId, accent },
            { juce::Slider::rotarySliderOutlineColourId, cardOutline },
            { juce::Slider::textBoxTextColourId, textBright },
            { juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack },
            { juce::ComboBox::backgroundColourId, controlFill },
            { juce::ComboBox::textColourId, textBright },
            { juce::ComboBox::outlineColourId, controlOutline },
            { juce::ComboBox::arrowColourId, textNormal },
            { juce::ListBox::backgroundColourId, listFill },
            { juce::ListBox::textColourId, textBright },
            { juce::ListBox::outlineColourId, outline },
            { juce::GroupComponent::outlineColourId, cardOutline },
            { juce::GroupComponent::textColourId, textBright },
            { juce::PopupMenu::backgroundColourId, card },
            { juce::PopupMenu::textColourId, textBright },
            { juce::PopupMenu::headerTextColourId, accentText },
            { juce::PopupMenu::highlightedBackgroundColourId, accent },
            { juce::PopupMenu::highlightedTextColourId, onAccent },
            { juce::TextEditor::backgroundColourId, listFill },
            { juce::TextEditor::textColourId, textBright },
            { juce::TextEditor::outlineColourId, controlOutline },
            { juce::TextEditor::focusedOutlineColourId, accent },
            { juce::TextEditor::highlightColourId, accent.withAlpha(0.4f) },
            { juce::TextEditor::highlightedTextColourId, textBright },
            { juce::CaretComponent::caretColourId, accentText },
            { juce::AlertWindow::backgroundColourId, card },
            { juce::AlertWindow::textColourId, textBright },
            { juce::AlertWindow::outlineColourId, outline },
            { juce::TooltipWindow::backgroundColourId, cardLight },
            { juce::TooltipWindow::textColourId, textBright },
            { juce::TooltipWindow::outlineColourId, outline },
            { juce::ScrollBar::thumbColourId, controlOutline },
        };
        for (const auto& c : colours)
            look.setColour(c.first, c.second);
    }

    inline juce::Font makeFont(float height, bool bold = false)
    {
        return juce::Font(juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain));
    }

    inline void drawCard(juce::Graphics& g, juce::Rectangle<int> bounds, juce::Colour fill)
    {
        const auto area = bounds.toFloat().reduced(0.5f);
        g.setColour(fill);
        g.fillRoundedRectangle(area, 10.0f);
        g.setColour(cardOutline);
        g.drawRoundedRectangle(area, 10.0f, 1.0f);
    }

    inline void drawCard(juce::Graphics& g, juce::Rectangle<int> bounds) { drawCard(g, bounds, card); }

    inline void setupTitle(juce::Label& label, const juce::String& text)
    {
        label.setText(text, juce::dontSendNotification);
        label.setFont(makeFont(22.0f, true));
        setThemeColour(label, juce::Label::textColourId, textBright);
    }
}
