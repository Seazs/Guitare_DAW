#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// Colours, fonts and shapes shared by every page.
// The colours change with the chosen theme, so read them when painting. To give one
// to a label or a button, use setThemeColour(): it stays correct when the theme changes.
// Message thread only.
namespace UiStyle
{
    inline juce::Colour background, sidebar, headerFill, card, cardLight, cardOff, cardSelected, cardRecording,
                        inset, listFill, cardOutline, outline, controlFill, controlOutline, lampOff,
                        textBright, textNormal, textDim, accent, accentText, primaryButton,
                        good, warn, bad;
    inline juce::Colour onAccent, onWarn, onGood;    // Text on these colours: worked out from them

    // What a theme defines, in the order of roles()
    enum class Role
    {
        background, sidebar, headerFill, card, cardLight, cardOff, cardSelected, cardRecording,
        inset, listFill, cardOutline, outline, controlFill, controlOutline, lampOff, textBright,
        textNormal, textDim, accent, accentText, primaryButton, good, warn, bad,
        count
    };
    constexpr int numRoles = (int) Role::count;

    struct RoleInfo { juce::Colour& colour; const char* key; const char* label; };

    inline const std::array<RoleInfo, (size_t) numRoles>& roles()
    {
        static const std::array<RoleInfo, (size_t) numRoles> all
        { {
            { background, "background", "Background" },
            { sidebar, "sidebar", "Side bar" },
            { headerFill, "headerFill", "Header" },
            { card, "card", "Panels" },
            { cardLight, "cardLight", "Raised panels" },
            { cardOff, "cardOff", "Panels switched off" },
            { cardSelected, "cardSelected", "Selected panel" },
            { cardRecording, "cardRecording", "Recording panel" },
            { inset, "inset", "Hollows, meters, neck" },
            { listFill, "listFill", "Lists, text fields" },
            { cardOutline, "cardOutline", "Panel edges" },
            { outline, "outline", "Strong edges" },
            { controlFill, "controlFill", "Buttons" },
            { controlOutline, "controlOutline", "Button edges" },
            { lampOff, "lampOff", "Lamps off, strings" },
            { textBright, "textBright", "Text, bright" },
            { textNormal, "textNormal", "Text, normal" },
            { textDim, "textDim", "Text, dim" },
            { accent, "accent", "Accent" },
            { accentText, "accentText", "Accent on text" },
            { primaryButton, "primaryButton", "Main buttons" },
            { good, "good", "Good, solo" },
            { warn, "warn", "Warning, mute" },
            { bad, "bad", "Error, clipping" },
        } };
        return all;
    }

    struct Theme
    {
        juce::String name;
        bool isOwn = false;         // Made by the user
        std::array<juce::uint32, (size_t) numRoles> values {};

        juce::Colour operator[](Role role) const { return juce::Colour(values[(size_t) role]); }
        void set(Role role, juce::Colour colour) { values[(size_t) role] = colour.getARGB(); }
    };

    // How easily one colour is read on another, from 1 to 21. Text needs 4.5.
    inline float contrast(juce::Colour a, juce::Colour b)
    {
        const auto luminance = [](juce::Colour c)
        {
            const auto linear = [](float v) { return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
            return 0.2126f * linear(c.getFloatRed()) + 0.7152f * linear(c.getFloatGreen()) + 0.0722f * linear(c.getFloatBlue());
        };
        const float la = luminance(a), lb = luminance(b);
        return (juce::jmax(la, lb) + 0.05f) / (juce::jmin(la, lb) + 0.05f);
    }

    // Works out the shades that come from the background, panel, text and accent colours.
    // "changed" limits it to the shades made from that colour; Role::count means all of them.
    inline void deriveShades(Theme& theme, Role changed = Role::count)
    {
        const auto back = theme[Role::background], panel = theme[Role::card], text = theme[Role::textBright], accentColour = theme[Role::accent];
        const bool dark = back.getPerceivedBrightness() < 0.5f;
        const auto shade = [&](Role role, Role from, juce::Colour a, Role to, juce::Colour b, float amount)
        {
            if (changed == Role::count || changed == from || changed == to)
                theme.set(role, a.interpolatedWith(b, amount));
        };
        constexpr auto B = Role::background, P = Role::card, T = Role::textBright, A = Role::accent;

        shade(Role::sidebar, B, back, P, panel, 0.4f);
        shade(Role::cardOff, B, back, P, panel, 0.55f);
        shade(Role::listFill, B, back, P, panel, 0.45f);
        shade(Role::inset, B, back, B, dark ? juce::Colours::black : text, dark ? 0.3f : 0.08f);
        shade(Role::headerFill, P, panel, T, text, 0.03f);
        shade(Role::cardLight, P, panel, T, text, 0.10f);
        shade(Role::controlFill, P, panel, T, text, 0.06f);
        shade(Role::cardOutline, P, panel, T, text, 0.17f);
        shade(Role::outline, P, panel, T, text, 0.25f);
        shade(Role::controlOutline, P, panel, T, text, 0.32f);
        shade(Role::lampOff, P, panel, T, text, 0.40f);
        shade(Role::textNormal, T, text, P, panel, 0.18f);
        shade(Role::textDim, T, text, P, panel, 0.36f);
        shade(Role::cardSelected, P, panel, A, accentColour, 0.12f);
        shade(Role::cardRecording, P, panel, P, theme[Role::bad], 0.16f);
        shade(Role::accentText, A, accentColour, A, dark ? juce::Colours::white : juce::Colours::black, dark ? 0.4f : 0.2f);
        shade(Role::primaryButton, A, accentColour, A, juce::Colours::black, 0.08f);
    }

    inline void changeMainColour(Theme& theme, Role role, juce::Colour colour)
    {
        theme.set(role, colour);
        deriveShades(theme, role);
    }

    // The themes of the app, then those of the user. Message thread only.
    inline std::vector<Theme>& themes()
    {
        static std::vector<Theme> all = []
        {
            std::vector<Theme> list;
            // In the order of roles()
            list.push_back({ "Dark", false, { 0xff11151b, 0xff181d25, 0xff202735, 0xff202733, 0xff2b3543, 0xff1b222c, 0xff263040, 0xff33252d,
                0xff0f1319, 0xff171c24, 0xff354252, 0xff3c4858, 0xff252d38, 0xff4a586b, 0xff566273, 0xffedf3fa,
                0xffc5cfdb, 0xff8e9aaa, 0xff3b82f6, 0xff7fb2ff, 0xff2f6fd0, 0xff65d89b, 0xffe8a33d, 0xffe0565b } });
            list.push_back({ "Light", false, { 0xffeef1f5, 0xffe3e8ee, 0xfffafbfd, 0xffffffff, 0xffe6ebf2, 0xfff4f6f9, 0xfff0f6ff, 0xfffde8e9,
                0xffdde3ea, 0xfff7f9fb, 0xffcfd7e1, 0xffbac5d2, 0xffe9edf3, 0xffa9b6c6, 0xff98a5b5, 0xff17202b,
                0xff364352, 0xff5c6977, 0xff2563eb, 0xff1d55c9, 0xff2563eb, 0xff16914f, 0xffb86a00, 0xffcf3038 } });
            list.push_back({ "Black", false, { 0xff000000, 0xff080808, 0xff121212, 0xff101010, 0xff222222, 0xff0a0a0a, 0xff1a1a1a, 0xff2a0f12,
                0xff000000, 0xff080808, 0xff333333, 0xff3d3d3d, 0xff1a1a1a, 0xff4a4a4a, 0xff5a5a5a, 0xffffffff,
                0xffd0d0d0, 0xff9a9a9a, 0xff7c5cff, 0xffa793ff, 0xff6545e8, 0xff5fe39c, 0xffffb13d, 0xffff5c63 } });
            list.push_back({ "Vintage", false, { 0xff1f1611, 0xff291d16, 0xff3a281c, 0xff33251b, 0xff4a3628, 0xff2a1e16, 0xff3e2d21, 0xff4a231a,
                0xff17100c, 0xff241a13, 0xff5a4331, 0xff6b503a, 0xff423023, 0xff7a5c43, 0xff85674d, 0xfffbeedb,
                0xffe4d0b5, 0xffb89d80, 0xffb85f1f, 0xfff0a95a, 0xffb85f1f, 0xffa5c663, 0xfff0a53d, 0xffe8604c } });
            list.push_back({ "Neon", false, { 0xff140b24, 0xff1a0f2e, 0xff2a1748, 0xff24153d, 0xff37205c, 0xff1d1133, 0xff2e1b4e, 0xff451339,
                0xff0e071a, 0xff180e2a, 0xff4b2e78, 0xff5c3a90, 0xff2f1b50, 0xff6b46a5, 0xff7553a8, 0xfff8f0ff,
                0xffd8c6f2, 0xffa58cc9, 0xffd0258f, 0xff45e0ff, 0xffd0258f, 0xff3df0b4, 0xffffc247, 0xffff4d6d } });

            const auto add = [&list](const char* name, juce::uint32 back, juce::uint32 panel, juce::uint32 text, juce::uint32 accentColour,
                                     juce::uint32 goodColour, juce::uint32 warnColour, juce::uint32 badColour)
            {
                Theme theme;
                theme.name = name;
                const std::pair<Role, juce::uint32> given[] = { { Role::background, back }, { Role::card, panel }, { Role::textBright, text },
                    { Role::accent, accentColour }, { Role::good, goodColour }, { Role::warn, warnColour }, { Role::bad, badColour } };
                for (const auto& [role, value] : given)
                    theme.set(role, juce::Colour(value));
                deriveShades(theme);
                list.push_back(theme);
            };
            //              Background  Panels      Text        Accent      Good        Warning     Error
            add("Ocean",    0xff0a1a26, 0xff12303f, 0xffe8f7fb, 0xff12839a, 0xff5fe0a8, 0xffffc05a, 0xffff6b6b);
            add("Forest",   0xff111914, 0xff1f2d23, 0xffeef6ea, 0xff3f8a4a, 0xff9be36a, 0xfff0b445, 0xffec6a5c);
            add("Arctic",   0xff262c37, 0xff353d4c, 0xfff0f4f9, 0xff4a7fa8, 0xffa9d18e, 0xffebcb8b, 0xffef7f88);
            add("Sunset",   0xff21121b, 0xff3a1f2c, 0xffffefe5, 0xffcf4f2a, 0xff8fdc8a, 0xffffb648, 0xffff6480);
            add("Crimson",  0xff130b0c, 0xff261517, 0xfffaeeee, 0xffc02a3b, 0xff6fd796, 0xffffb14a, 0xffff6f61);
            add("Steel",    0xff1a1b1d, 0xff2b2d30, 0xfff4f2ec, 0xffe09a2b, 0xff7fd58c, 0xffffd24d, 0xffff6b5e);
            add("Paper",    0xfff1e9da, 0xfffffaf0, 0xff2d2318, 0xffa04f1a, 0xff3f7d2c, 0xff9a5b00, 0xffb8302a);
            add("Mint",     0xffe2f0ea, 0xffffffff, 0xff12302a, 0xff0f7a63, 0xff1a8048, 0xffa35f00, 0xffc4303c);
            return list;
        }();
        return all;
    }

    inline int currentTheme = -1;

    inline int findTheme(const juce::String& name)
    {
        for (size_t i = 0; i < themes().size(); ++i)
            if (themes()[i].name == name)
                return (int) i;
        return 0;
    }

    inline void selectTheme(int index)
    {
        currentTheme = juce::jlimit(0, (int) themes().size() - 1, index);
        const auto& theme = themes()[(size_t) currentTheme];
        for (int i = 0; i < numRoles; ++i)
            roles()[(size_t) i].colour = theme[(Role) i];
        const auto textOn = [](juce::Colour fill)
        {
            return contrast(juce::Colours::white, fill) >= 2.6f ? juce::Colours::white : juce::Colour(0xff101418);
        };
        onAccent = textOn(accent);
        onWarn = textOn(warn);
        onGood = textOn(good);
    }

    inline juce::String freeThemeName(const juce::String& wanted)
    {
        const auto taken = [](const juce::String& name)
        {
            return std::any_of(themes().begin(), themes().end(), [&](const Theme& t) { return t.name.equalsIgnoreCase(name); });
        };
        auto name = wanted;
        for (int i = 2; taken(name); ++i)
            name = wanted + " " + juce::String(i);
        return name;
    }

    // Call once, before a theme is chosen.
    inline void loadOwnThemes(const juce::File& file)
    {
        if (!file.existsAsFile())
            return;
        const auto xml = juce::XmlDocument::parse(file);
        if (xml == nullptr || !xml->hasTagName("THEMES"))
        {
            file.copyFileTo(file.getSiblingFile("themes-unreadable.xml"));
            return;
        }
        for (auto* entry : xml->getChildWithTagNameIterator("THEME"))
        {
            Theme theme = themes().front();     // For any colour that is missing
            theme.isOwn = true;
            theme.name = freeThemeName(entry->getStringAttribute("name", "My theme"));
            for (int i = 0; i < numRoles; ++i)
            {
                const auto text = entry->getStringAttribute(roles()[(size_t) i].key).trim();
                if (text.length() == 6 && text.containsOnly("0123456789abcdefABCDEF"))
                    theme.values[(size_t) i] = 0xff000000u | (juce::uint32) text.getHexValue32();
            }
            themes().push_back(theme);
        }
    }

    inline void saveOwnThemes(const juce::File& file)
    {
        juce::XmlElement xml("THEMES");
        for (const auto& theme : themes())
        {
            if (!theme.isOwn)
                continue;
            auto* entry = xml.createNewChildElement("THEME");
            entry->setAttribute("name", theme.name);
            for (int i = 0; i < numRoles; ++i)
                entry->setAttribute(roles()[(size_t) i].key, juce::String::toHexString((int) (theme.values[(size_t) i] & 0xffffff)).paddedLeft('0', 6));
        }
        file.getParentDirectory().createDirectory();
        if (!xml.writeTo(file))
            juce::Logger::writeToLog("Failed to write " + file.getFullPathName());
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

    // The colours of a toggle button while it is on
    inline void setOnColours(juce::TextButton& button, const juce::Colour& fill, const juce::Colour& text)
    {
        setThemeColour(button, juce::TextButton::buttonOnColourId, fill);
        setThemeColour(button, juce::TextButton::textColourOnId, text);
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

    // A text field that takes the keyboard only when clicked: opening a page must leave the
    // space bar to the looper.
    struct ClickToTypeEditor : juce::TextEditor
    {
        ClickToTypeEditor() { setWantsKeyboardFocus(false); }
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

    // The keys of the app (space, digits...) work again once the text field is left.
    inline void giveKeyboardBack(juce::TextEditor& editor)
    {
        if (!editor.hasKeyboardFocus(true))
            return;
        for (auto* parent = editor.getParentComponent(); parent != nullptr; parent = parent->getParentComponent())
            if (parent->getWantsKeyboardFocus())
            {
                parent->grabKeyboardFocus();
                return;
            }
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
