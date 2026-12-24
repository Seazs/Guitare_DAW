#include "StylePage.h"

using UiStyle::Role;

class StylePage::ThemeTile : public juce::Button
{
public:
    explicit ThemeTile(int themeIndex) : juce::Button({}), index(themeIndex)
    {
        setWantsKeyboardFocus(false);
        setTooltip(UiStyle::themes()[(size_t) index].name);
    }

    // Drawn in the colours of its own theme
    void paintButton(juce::Graphics& g, bool highlighted, bool) override
    {
        if (!juce::isPositiveAndBelow(index, (int) UiStyle::themes().size()))
            return;
        const auto& theme = UiStyle::themes()[(size_t) index];
        const bool chosen = index == UiStyle::currentTheme;
        auto area = getLocalBounds().toFloat().reduced(1.5f);

        g.setColour(theme[Role::background]);
        g.fillRoundedRectangle(area, 7.0f);
        g.setColour(chosen ? UiStyle::accentText : highlighted ? UiStyle::controlOutline : UiStyle::cardOutline);
        g.drawRoundedRectangle(area, 7.0f, chosen ? 3.0f : 1.0f);

        area.reduce(8.0f, 8.0f);
        auto dots = area.removeFromRight(40.0f);
        for (auto role : { Role::card, Role::accent, Role::warn })
        {
            const auto dot = dots.removeFromLeft(13.0f).withSizeKeepingCentre(11.0f, 11.0f);
            g.setColour(theme[role]);
            g.fillEllipse(dot);
            g.setColour(theme[Role::outline]);
            g.drawEllipse(dot, 1.0f);
        }
        g.setColour(theme[Role::textBright]);
        g.setFont(UiStyle::makeFont(14.0f, chosen));
        g.drawFittedText(theme.name, area.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }

    const int index;
};

class StylePage::Swatch : public juce::Button
{
public:
    Swatch(Role roleToShow, const juce::String& text, bool changesOthers)
        : juce::Button(text), role(roleToShow), isMain(changesOthers)
    {
        setWantsKeyboardFocus(false);
    }

    void paintButton(juce::Graphics& g, bool highlighted, bool) override
    {
        auto area = getLocalBounds().toFloat().reduced(1.0f);
        const auto box = area.removeFromLeft(isMain ? 44.0f : 32.0f).reduced(0.0f, isMain ? 1.0f : 3.0f);
        g.setColour(UiStyle::themes()[(size_t) UiStyle::currentTheme][role]);
        g.fillRoundedRectangle(box, 5.0f);
        g.setColour(highlighted ? UiStyle::textBright : UiStyle::controlOutline);
        g.drawRoundedRectangle(box, 5.0f, 1.0f);
        g.setColour(highlighted ? UiStyle::textBright : UiStyle::textNormal);
        g.setFont(UiStyle::makeFont(isMain ? 15.0f : 13.0f, isMain));
        g.drawFittedText(getName(), area.withTrimmedLeft(7.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }

    const Role role;
    const bool isMain;
};

namespace
{
    // The colour chooser. It may outlive the page, so it only holds a callback.
    class Picker : public juce::ColourSelector, private juce::ChangeListener
    {
    public:
        Picker(juce::Colour start, std::function<void(juce::Colour)> callback)
            : juce::ColourSelector(showColourAtTop | editableColour | showSliders | showColourspace),
              onChange(std::move(callback))
        {
            setCurrentColour(start, juce::dontSendNotification);
            setSize(300, 340);
            addChangeListener(this);
        }

        ~Picker() override { removeChangeListener(this); }

    private:
        void changeListenerCallback(juce::ChangeBroadcaster*) override { onChange(getCurrentColour().withAlpha(1.0f)); }
        std::function<void(juce::Colour)> onChange;
    };
}

//==============================================================================
StylePage::StylePage(const juce::File& file) : themesFile(file)
{
    tileView.setViewedComponent(&tileHolder, false);
    tileView.setScrollBarsShown(true, false);
    addAndMakeVisible(tileView);

    const std::pair<Role, const char*> mainRoles[] = { { Role::background, "Background" }, { Role::card, "Panels" },
                                                       { Role::textBright, "Text" }, { Role::accent, "Accent" } };
    for (const auto& [role, name] : mainRoles)
        mainSwatches.add(new Swatch(role, name, true));
    for (int i = 0; i < UiStyle::numRoles; ++i)
        swatches.add(new Swatch((Role) i, UiStyle::roles()[(size_t) i].label, false));
    for (auto* list : { &mainSwatches, &swatches })
        for (auto* swatch : *list)
        {
            swatch->onClick = [this, swatch] { pickColour(*swatch); };
            addChildComponent(swatch);
        }

    for (auto* button : { &copyButton, &deleteButton })
        button->setWantsKeyboardFocus(false);
    copyButton.setTooltip("Makes a theme of your own, starting from the colours of the chosen theme");
    copyButton.onClick = [this] { copyTheme(); };
    addAndMakeVisible(copyButton);
    deleteButton.onClick = [this] { deleteTheme(); };
    addChildComponent(deleteButton);

    nameEditor.setFont(UiStyle::makeFont(16.0f));
    nameEditor.setIndents(8, 6);
    nameEditor.setInputRestrictions(24);
    nameEditor.setTooltip("Name of the theme");
    nameEditor.onTextChange = [this] { renameTheme(); };
    nameEditor.onReturnKey = nameEditor.onEscapeKey = [this] { UiStyle::giveKeyboardBack(nameEditor); };
    nameEditor.onFocusLost = [this] { nameEditor.setText(UiStyle::themes()[(size_t) UiStyle::currentTheme].name, false); };
    addChildComponent(nameEditor);

    for (auto* label : { &messageLabel, &mainLabel, &allLabel })
    {
        label->setFont(UiStyle::makeFont(13.0f));
        UiStyle::setThemeColour(*label, juce::Label::textColourId, UiStyle::textDim);
        addAndMakeVisible(label);
    }
    mainLabel.setText("Main colours: each one also adjusts the shades made from it", juce::dontSendNotification);
    allLabel.setText("Every colour, one by one", juce::dontSendNotification);

    refresh();
}

StylePage::~StylePage()
{
    if (isTimerRunning())
        timerCallback();
}

void StylePage::timerCallback()
{
    stopTimer();
    UiStyle::saveOwnThemes(themesFile);
}

void StylePage::themesChanged() { startTimer(600); }

void StylePage::refresh()
{
    UiStyle::giveKeyboardBack(nameEditor);
    if (tiles.size() != (int) UiStyle::themes().size())
        rebuildTiles();

    const auto& theme = UiStyle::themes()[(size_t) UiStyle::currentTheme];
    for (auto* component : std::initializer_list<juce::Component*> { &nameEditor, &deleteButton, &mainLabel, &allLabel })
        component->setVisible(theme.isOwn);
    for (auto* list : { &mainSwatches, &swatches })
        for (auto* swatch : *list)
            swatch->setVisible(theme.isOwn);

    if (!nameEditor.hasKeyboardFocus(true))
        nameEditor.setText(theme.name, false);

    if (!theme.isOwn)
        messageLabel.setText("This theme comes with the app. To choose your own colours, make a new theme from it.", juce::dontSendNotification);
    else if (UiStyle::contrast(theme[Role::textBright], theme[Role::card]) < 4.5f
             || UiStyle::contrast(theme[Role::textNormal], theme[Role::card]) < 4.5f)
        messageLabel.setText("The text is hard to read on the panels: make one lighter or the other darker.", juce::dontSendNotification);
    else
        messageLabel.setText("Click a colour to change it", juce::dontSendNotification);
    repaint();
}

void StylePage::rebuildTiles()
{
    tiles.clear();
    for (int i = 0; i < (int) UiStyle::themes().size(); ++i)
    {
        auto* tile = tiles.add(new ThemeTile(i));
        tile->onClick = [this, i] { chooseTheme(i); };
        tileHolder.addAndMakeVisible(tile);
    }
    layoutTiles();
}

void StylePage::copyTheme()
{
    auto copy = UiStyle::themes()[(size_t) UiStyle::currentTheme];
    copy.isOwn = true;
    copy.name = UiStyle::freeThemeName(copy.name.startsWith("My ") ? copy.name : "My " + copy.name);
    UiStyle::themes().push_back(copy);
    themesChanged();
    chooseTheme((int) UiStyle::themes().size() - 1);
    resized();
    tileView.setViewPosition(0, tileHolder.getHeight());
}

void StylePage::deleteTheme()
{
    const auto name = UiStyle::themes()[(size_t) UiStyle::currentTheme].name;
    juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "Delete theme", "Delete \"" + name + "\"?",
                                       "Delete", "Cancel", this,
        juce::ModalCallbackFunction::create([safe = juce::Component::SafePointer<StylePage>(this), name](int result)
        {
            auto& themes = UiStyle::themes();
            const auto found = std::find_if(themes.begin(), themes.end(), [&](const auto& t) { return t.isOwn && t.name == name; });
            if (result == 0 || safe == nullptr || found == themes.end())
                return;
            themes.erase(found);
            safe->themesChanged();
            safe->chooseTheme(0);
            safe->resized();
        }));
}

// While typing. A name already used gets a number.
void StylePage::renameTheme()
{
    auto& theme = UiStyle::themes()[(size_t) UiStyle::currentTheme];
    const auto name = nameEditor.getText().trim();
    if (!theme.isOwn || name.isEmpty() || name == theme.name)
        return;
    theme.name.clear();         // So that its own name counts as free
    theme.name = UiStyle::freeThemeName(name);
    tiles[UiStyle::currentTheme]->setTooltip(theme.name);
    themesChanged();
    tileHolder.repaint();
}

void StylePage::pickColour(Swatch& swatch)
{
    const auto& theme = UiStyle::themes()[(size_t) UiStyle::currentTheme];
    auto picker = std::make_unique<Picker>(theme[swatch.role],
        [safe = juce::Component::SafePointer<StylePage>(this), name = theme.name, role = (int) swatch.role, isMain = swatch.isMain](juce::Colour colour)
        {
            if (safe != nullptr)
                safe->changeColour(name, role, isMain, colour);
        });
    juce::CallOutBox::launchAsynchronously(std::move(picker), swatch.getScreenBounds(), nullptr);
}

void StylePage::changeColour(const juce::String& themeName, int role, bool isMain, juce::Colour colour)
{
    auto& theme = UiStyle::themes()[(size_t) UiStyle::currentTheme];
    if (!theme.isOwn || theme.name != themeName || theme[(Role) role] == colour)
        return;
    if (isMain)
        UiStyle::changeMainColour(theme, (Role) role, colour);
    else
        theme.set((Role) role, colour);
    themesChanged();
    chooseTheme(UiStyle::currentTheme);
}

void StylePage::lookAndFeelChanged()
{
    nameEditor.applyColourToAllText(UiStyle::textBright);
}

//==============================================================================
void StylePage::paint(juce::Graphics& g)
{
    UiStyle::drawCard(g, tileArea);
    UiStyle::drawCard(g, editArea);
}

void StylePage::layoutTiles()
{
    const int width = tileView.getWidth() - tileView.getScrollBarThickness();
    if (width <= 0)
        return;
    const int columns = juce::jmax(1, width / 145), tileWidth = width / columns;
    for (int i = 0; i < tiles.size(); ++i)
        tiles[i]->setBounds(juce::Rectangle<int>((i % columns) * tileWidth, (i / columns) * 44, tileWidth, 44).reduced(3));
    tileHolder.setSize(width, (tiles.size() + columns - 1) / columns * 44);
}

void StylePage::resized()
{
    auto area = getLocalBounds();
    const int columns = juce::jmax(1, (area.getWidth() - 24 - tileView.getScrollBarThickness()) / 145);
    const int rows = juce::jlimit(1, 4, ((int) UiStyle::themes().size() + columns - 1) / columns);
    tileArea = area.removeFromTop(rows * 44 + 20);
    tileView.setBounds(tileArea.reduced(12, 10));
    layoutTiles();

    area.removeFromTop(10);
    editArea = area.withHeight(juce::jmin(area.getHeight(), 350));
    auto inner = editArea.reduced(16, 12);

    auto top = inner.removeFromTop(32);
    copyButton.setBounds(top.removeFromRight(190));
    top.removeFromRight(8);
    deleteButton.setBounds(top.removeFromRight(80));
    top.removeFromRight(8);
    nameEditor.setBounds(top.removeFromLeft(juce::jmin(260, top.getWidth())));
    messageLabel.setBounds(inner.removeFromTop(26));

    mainLabel.setBounds(inner.removeFromTop(20));
    auto mains = inner.removeFromTop(34);
    for (auto* swatch : mainSwatches)
        swatch->setBounds(mains.removeFromLeft(juce::jmin(180, inner.getWidth() / 4)).withTrimmedRight(8));

    inner.removeFromTop(6);
    allLabel.setBounds(inner.removeFromTop(20));
    const int swatchColumns = juce::jmax(1, inner.getWidth() / 175);
    const int swatchRows = (swatches.size() + swatchColumns - 1) / swatchColumns;
    const int swatchWidth = inner.getWidth() / swatchColumns, swatchHeight = juce::jmin(30, inner.getHeight() / swatchRows);
    for (int i = 0; i < swatches.size(); ++i)
        swatches[i]->setBounds(juce::Rectangle<int>(inner.getX() + (i % swatchColumns) * swatchWidth, inner.getY() + (i / swatchColumns) * swatchHeight,
                                                    swatchWidth, swatchHeight).withTrimmedRight(8));
}
