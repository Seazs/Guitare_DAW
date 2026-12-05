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
    // Drawing shared by the whole app: the look of a pedal or amp panel.
    // Flat controls, knobs with a pointer, faders with a cap, square lamps for switches.
    class GuitarLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        GuitarLookAndFeel()
        {
            // Bahnschrift (Windows 10 and later) is a DIN face, close to the lettering on gear.
            if (juce::Font::findAllTypefaceNames().contains("Bahnschrift"))
                setDefaultSansSerifTypefaceName("Bahnschrift");
        }

        static void setNavigation(juce::Button& button) { button.getProperties().set("nav", true); }

        juce::Font getTextButtonFont(juce::TextButton& button, int height) override
        {
            if (button.getProperties()["nav"])
                return makeFont(15.0f, button.getToggleState());
            if (button.getProperties()["large"])
                return makeFont(juce::jmin(26.0f, (float) height * 0.36f), true);
            return makeFont(juce::jmin(14.0f, (float) height * 0.52f));
        }

        void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& fill,
                                  bool highlighted, bool down) override
        {
            auto area = button.getLocalBounds().toFloat().reduced(0.5f);

            if (button.getProperties()["nav"])
            {
                if (button.getToggleState())
                {
                    g.setColour(cardLight);
                    g.fillRoundedRectangle(area, 6.0f);
                    g.setColour(accent);
                    g.fillRoundedRectangle(area.removeFromLeft(4.0f).reduced(0.0f, 8.0f), 2.0f);
                }
                else if (highlighted)
                {
                    g.setColour(cardLight.withAlpha(0.5f));
                    g.fillRoundedRectangle(area, 6.0f);
                }
                return;
            }

            auto colour = fill;
            if (!button.isEnabled())
                colour = colour.withMultipliedAlpha(0.45f);
            else if (down)
                colour = colour.contrasting(0.12f);
            else if (highlighted)
                colour = colour.contrasting(0.06f);

            g.setColour(colour);
            g.fillRoundedRectangle(area, 6.0f);

            // Plain buttons get a fine edge; coloured ones stand on their fill.
            if (fill == controlFill && !button.getToggleState())
            {
                g.setColour(controlOutline.withAlpha(button.isEnabled() ? 0.7f : 0.3f));
                g.drawRoundedRectangle(area, 6.0f, 1.0f);
            }
        }

        void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool highlighted, bool down) override
        {
            if (!button.getProperties()["nav"])
            {
                juce::LookAndFeel_V4::drawButtonText(g, button, highlighted, down);
                return;
            }

            g.setFont(getTextButtonFont(button, button.getHeight()));
            g.setColour(button.getToggleState() ? textBright : textNormal);
            g.drawText(button.getButtonText(), button.getLocalBounds().withTrimmedLeft(18),
                       juce::Justification::centredLeft);
        }

        // A switch with a small square lamp
        void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button, bool highlighted, bool) override
        {
            const auto on = button.getToggleState();
            auto area = button.getLocalBounds();
            auto lamp = area.removeFromLeft(area.getHeight()).toFloat().withSizeKeepingCentre(14.0f, 14.0f);

            g.setColour(on ? accent : inset);
            g.fillRoundedRectangle(lamp, 3.0f);
            g.setColour(on ? accent.brighter(0.3f) : (highlighted ? controlOutline.brighter(0.2f) : controlOutline));
            g.drawRoundedRectangle(lamp.reduced(0.5f), 3.0f, 1.0f);
            if (on)
            {
                g.setColour(onAccent);
                g.fillRoundedRectangle(lamp.withSizeKeepingCentre(4.0f, 4.0f), 1.0f);
            }

            g.setColour(button.isEnabled() ? textNormal : textDim.withAlpha(0.6f));
            g.setFont(makeFont(13.5f));
            g.drawFittedText(button.getButtonText(), area.withTrimmedLeft(2), juce::Justification::centredLeft, 1);
        }

        // A fader: a slim slot, the filled part in the accent colour, and a cap
        void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float position,
                              float minPos, float maxPos, juce::Slider::SliderStyle style, juce::Slider& slider) override
        {
            if (style != juce::Slider::LinearHorizontal)
            {
                juce::LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, position, minPos, maxPos, style, slider);
                return;
            }

            const float centreY = (float) y + (float) height * 0.5f;
            auto slot = juce::Rectangle<float>((float) x, centreY - 2.0f, (float) width, 4.0f);
            g.setColour(inset);
            g.fillRoundedRectangle(slot, 2.0f);
            g.setColour(slider.isEnabled() ? accent : lampOff);
            g.fillRoundedRectangle(slot.withRight(position), 2.0f);

            auto cap = juce::Rectangle<float>(10.0f, 18.0f).withCentre({ position, centreY });
            g.setColour(textBright);
            g.fillRoundedRectangle(cap, 2.5f);
            g.setColour(inset);
            g.fillRect(cap.withSizeKeepingCentre(1.5f, 10.0f));
        }

        int getSliderThumbRadius(juce::Slider& slider) override
        {
            return slider.isHorizontal() ? 5 : juce::LookAndFeel_V4::getSliderThumbRadius(slider);
        }

        // An amp knob: the value as an arc around a knob with a pointer
        void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float position,
                              float startAngle, float endAngle, juce::Slider& slider) override
        {
            auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(4.0f);
            const float size = juce::jmin(bounds.getWidth(), bounds.getHeight());
            const auto centre = bounds.getCentre();
            const float arcRadius = size * 0.5f - 2.0f;
            const float angle = startAngle + position * (endAngle - startAngle);

            juce::Path back, value;
            back.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
            value.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
            const juce::PathStrokeType stroke(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
            g.setColour(inset);
            g.strokePath(back, stroke);
            g.setColour(slider.isEnabled() ? accent : lampOff);
            g.strokePath(value, stroke);

            const float knobRadius = arcRadius - 7.0f;
            g.setColour(cardLight);
            g.fillEllipse(juce::Rectangle<float>(knobRadius * 2.0f, knobRadius * 2.0f).withCentre(centre));
            g.setColour(cardOutline);
            g.drawEllipse(juce::Rectangle<float>(knobRadius * 2.0f, knobRadius * 2.0f).withCentre(centre), 1.0f);

            const auto tip = centre.getPointOnCircumference(knobRadius - 3.0f, angle);
            const auto base = centre.getPointOnCircumference(knobRadius * 0.35f, angle);
            g.setColour(textBright);
            g.drawLine({ base, tip }, 2.5f);
        }

        void drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
        {
            auto area = juce::Rectangle<int>(width, height).toFloat().reduced(0.5f);
            g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
            g.fillRoundedRectangle(area, 6.0f);
            g.setColour(box.hasKeyboardFocus(true) ? accent : controlOutline.withAlpha(0.7f));
            g.drawRoundedRectangle(area, 6.0f, 1.0f);

            juce::Path chevron;
            const float cx = (float) width - 14.0f, cy = (float) height * 0.5f;
            chevron.startNewSubPath(cx - 4.0f, cy - 2.0f);
            chevron.lineTo(cx, cy + 2.0f);
            chevron.lineTo(cx + 4.0f, cy - 2.0f);
            g.setColour(textDim);
            g.strokePath(chevron, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        juce::Font getComboBoxFont(juce::ComboBox& box) override
        {
            return makeFont(juce::jmin(14.0f, (float) box.getHeight() * 0.55f));
        }

        juce::Font getPopupMenuFont() override { return makeFont(14.5f); }

        void drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height) override
        {
            auto area = juce::Rectangle<int>(width, height).toFloat();
            g.setColour(cardLight);
            g.fillRoundedRectangle(area, 5.0f);
            g.setColour(outline);
            g.drawRoundedRectangle(area.reduced(0.5f), 5.0f, 1.0f);
            g.setColour(textBright);
            g.setFont(makeFont(13.0f));
            g.drawFittedText(text, juce::Rectangle<int>(width, height).reduced(8, 4), juce::Justification::centredLeft, 3);
        }
    };

    // The GuitarFX mark: a pick with sound bars, as in the app icon
    inline void drawLogo(juce::Graphics& g, juce::Rectangle<float> area)
    {
        const float s = juce::jmin(area.getWidth(), area.getHeight()) / 160.0f;
        const auto o = area.getCentre() - juce::Point<float>(80.0f * s, 80.0f * s);
        const auto p = [&](float px, float py) { return juce::Point<float>(o.x + px * s, o.y + py * s); };

        juce::Path pick;
        pick.startNewSubPath(p(80, 156));
        pick.cubicTo(p(56, 134), p(8, 78), p(8, 42));
        pick.cubicTo(p(8, 14), p(46, 4), p(80, 4));
        pick.cubicTo(p(114, 4), p(152, 14), p(152, 42));
        pick.cubicTo(p(152, 78), p(104, 134), p(80, 156));
        pick.closeSubPath();
        g.setColour(juce::Colour(0xffe8a33d));
        g.fillPath(pick);

        g.setColour(juce::Colour(0xff171c24));
        const float bars[][3] = { { 40, 46, 62 }, { 60, 34, 84 }, { 80, 44, 116 }, { 100, 30, 84 }, { 120, 46, 62 } };
        juce::Path lines;
        for (const auto& bar : bars)
        {
            lines.startNewSubPath(p(bar[0], bar[1]));
            lines.lineTo(p(bar[0], bar[2]));
        }
        g.strokePath(lines, juce::PathStrokeType(12.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}
