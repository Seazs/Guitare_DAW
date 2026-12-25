#include "TracksWorkspace.h"
#include "../VST/VSTEffect.h"
#include "../UiStyle.h"
#include <algorithm>

using namespace UiStyle;

namespace
{
    constexpr int rowHeight = 112;
    constexpr int rowGap = 10;
    constexpr float minDb = -60.0f;

    // Combo box ids must be positive.
    int inputToId(int input) { return input + 10; }
    int idToInput(int id) { return id - 10; }

    void drawPower(juce::Graphics& g, juce::Rectangle<float> area, bool on)
    {
        g.setColour(on ? good : lampOff);
        if (on)
            g.fillEllipse(area);
        else
            g.drawEllipse(area.reduced(1.0f), 1.6f);
    }

    class PowerButton : public juce::Button
    {
    public:
        PowerButton() : juce::Button("power") { setClickingTogglesState(true); }

        void paintButton(juce::Graphics& g, bool, bool) override
        {
            drawPower(g, getLocalBounds().toFloat().withSizeKeepingCentre(16.0f, 16.0f), getToggleState());
        }
    };
}

//==============================================================================
// One effect in a chain
class TracksWorkspace::EffectChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    EffectChip(TracksWorkspace& w, TrackPtr t, EffectPtr e)
        : owner(w), track(std::move(t)), effect(std::move(e))
    {
        auto* vst = dynamic_cast<VSTEffect*>(effect.get());
        failed = vst != nullptr && !vst->isLoaded();
        setTooltip(failed ? juce::String("Plugin missing or failed to load")
                          : juce::String("Click: settings. Drag: move. Right-click: menu."));
    }

    int getPreferredWidth() const
    {
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText(makeFont(13.0f), effect->getName(), 0.0f, 0.0f);
        const int textWidth = juce::roundToInt(glyphs.getBoundingBox(0, -1, true).getWidth());
        return juce::jlimit(90, 230, textWidth + 64);
    }

    void paint(juce::Graphics& g) override
    {
        const bool selected = owner.selectedEffect == effect;
        auto area = getLocalBounds().toFloat().reduced(1.0f);

        g.setColour(effect->isEnabled() ? cardLight : cardOff);
        g.fillRoundedRectangle(area, 8.0f);
        g.setColour(failed ? bad : (selected ? track->colour : outline));
        g.drawRoundedRectangle(area, 8.0f, selected || failed ? 2.0f : 1.0f);

        drawPower(g, powerArea().withSizeKeepingCentre(11, 11).toFloat(), effect->isEnabled());

        g.setColour(failed ? bad : (effect->isEnabled() ? textBright : textDim));
        g.setFont(makeFont(13.0f));
        g.drawText(effect->getName(), getLocalBounds().withTrimmedLeft(28).withTrimmedRight(24),
                   juce::Justification::centredLeft, true);

        if (isMouseOver())
        {
            g.setColour(textDim);
            auto x = closeArea().withSizeKeepingCentre(8, 8).toFloat();
            g.drawLine({ x.getTopLeft(), x.getBottomRight() }, 1.6f);
            g.drawLine({ x.getBottomLeft(), x.getTopRight() }, 1.6f);
        }
    }

    void update()
    {
        if (shownEnabled != effect->isEnabled())
        {
            shownEnabled = effect->isEnabled();
            repaint();
        }
    }

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown() && e.getDistanceFromDragStart() > 6 && !owner.isDragAndDropActive())
            owner.startDragging("effect", this);
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (e.mouseWasDraggedSinceMouseDown() || !getLocalBounds().contains(e.getPosition()))
            return;

        if (e.mods.isPopupMenu())
        {
            showMenu();
            return;
        }

        if (powerArea().contains(e.getPosition()))
        {
            effect->setEnabled(!effect->isEnabled());
            repaint();
            return;
        }

        if (closeArea().contains(e.getPosition()))
            owner.deleteEffect(track, effect);
        else
            owner.selectEffect(track, effect, true);
    }

    const TrackPtr& getTrack() const { return track; }
    const EffectPtr& getEffect() const { return effect; }

private:
    juce::Rectangle<int> powerArea() const { return getLocalBounds().removeFromLeft(28); }
    juce::Rectangle<int> closeArea() const { return getLocalBounds().removeFromRight(24); }

    void showMenu()
    {
        juce::PopupMenu menu;
        menu.addItem(1, effect->isEnabled() ? juce::String("Disable") : juce::String("Enable"));
        menu.addItem(2, "Duplicate");
        menu.addSeparator();
        menu.addItem(3, "Remove");

        juce::Component::SafePointer<TracksWorkspace> safeOwner(&owner);
        auto t = track;
        auto e = effect;
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),
            [safeOwner, t, e](int result)
            {
                if (safeOwner == nullptr)
                    return;

                if (result == 1)
                    e->setEnabled(!e->isEnabled());
                else if (result == 2)
                {
                    if (auto copy = EffectFactory::createFromXml(*e->createStateXml(), safeOwner->pluginManager))
                    {
                        const auto position = std::find(t->effects.begin(), t->effects.end(), e);
                        safeOwner->engine.addEffect(t, copy, (int) (position - t->effects.begin()) + 1);
                    }
                }
                else if (result == 3)
                    safeOwner->deleteEffect(t, e);

                safeOwner->refresh();
            });
    }

    TracksWorkspace& owner;
    TrackPtr track;
    EffectPtr effect;
    bool failed = false;
    bool shownEnabled = true;
};

//==============================================================================
// The effects of one track, left to right
class TracksWorkspace::ChainView : public juce::Component, public juce::DragAndDropTarget
{
public:
    ChainView(TracksWorkspace& w, TrackPtr t) : owner(w), track(std::move(t))
    {
        for (const auto& effect : track->effects)
            addAndMakeVisible(chips.add(new EffectChip(owner, track, effect)));

        addButton.setTooltip("Add an effect");
        addButton.onClick = [this] { owner.showPicker(track, addButton); };
        addAndMakeVisible(addButton);

        int width = 44;
        for (auto* chip : chips)
            width += chip->getPreferredWidth() + arrowWidth;
        naturalWidth = width;
    }

    void update() { for (auto* chip : chips) chip->update(); }
    void fitTo(int visibleWidth, int height) { setSize(juce::jmax(naturalWidth, visibleWidth), height); }

    void resized() override
    {
        int x = 0;
        for (auto* chip : chips)
        {
            chip->setBounds(x, 3, chip->getPreferredWidth(), chipHeight);
            x = chip->getRight() + arrowWidth;
        }
        addButton.setBounds(x, 3, 36, chipHeight);
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(lampOff);
        for (auto* chip : chips)
        {
            const float y = (float) chip->getBounds().getCentreY();
            const float x = (float) chip->getRight();
            g.drawArrow({ x + 4.0f, y, x + arrowWidth - 4.0f, y }, 1.4f, 6.0f, 5.0f);
        }
    }

    void paintOverChildren(juce::Graphics& g) override
    {
        if (dropIndex < 0)
            return;

        const int x = dropIndex < chips.size() ? chips[dropIndex]->getX() - arrowWidth / 2
                                               : addButton.getX() - arrowWidth / 2;
        g.setColour(track->colour);
        g.fillRoundedRectangle((float) juce::jmax(0, x - 1), 2.0f, 4.0f, (float) chipHeight + 2.0f, 2.0f);
    }

    bool isInterestedInDragSource(const SourceDetails& details) override
    {
        return dynamic_cast<EffectChip*>(details.sourceComponent.get()) != nullptr;
    }

    void itemDragMove(const SourceDetails& details) override
    {
        dropIndex = chips.size();
        for (int i = 0; i < chips.size(); ++i)
        {
            if (details.localPosition.x < chips[i]->getBounds().getCentreX())
            {
                dropIndex = i;
                break;
            }
        }
        repaint();
    }

    void itemDragExit(const SourceDetails&) override
    {
        dropIndex = -1;
        repaint();
    }

    void itemDropped(const SourceDetails& details) override
    {
        const int index = dropIndex < 0 ? chips.size() : dropIndex;
        dropIndex = -1;

        if (auto* chip = dynamic_cast<EffectChip*>(details.sourceComponent.get()))
        {
            owner.engine.moveEffect(chip->getTrack(), chip->getEffect(), track, index);
            if (owner.selectedEffect == chip->getEffect())
                owner.selectedTrack = track;
            owner.refresh();
        }
    }

private:
    static constexpr int arrowWidth = 24;
    static constexpr int chipHeight = 38;

    TracksWorkspace& owner;
    TrackPtr track;
    juce::OwnedArray<EffectChip> chips;
    juce::TextButton addButton { "+" };
    int naturalWidth = 0;
    int dropIndex = -1;
};

//==============================================================================
class TracksWorkspace::TrackRow : public juce::Component
{
public:
    TrackRow(TracksWorkspace& w, TrackPtr t, int trackNumber)
        : owner(w), track(std::move(t)), number(trackNumber), chain(w, track)
    {
        power.setToggleState(track->active.load(), juce::dontSendNotification);
        power.setTooltip("Switch the track on or off (off uses no CPU)");
        power.onClick = [this] { track->active.store(power.getToggleState()); repaint(); };
        addAndMakeVisible(power);

        nameLabel.setText(track->name, juce::dontSendNotification);
        nameLabel.setFont(makeFont(15.0f, true));
        nameLabel.setEditable(false, true);
        nameLabel.setTooltip("Double-click to rename");
        UiStyle::setThemeColour(nameLabel, juce::Label::textColourId, UiStyle::textBright);
        nameLabel.onTextChange = [this]
        {
            if (nameLabel.getText().trim().isEmpty())
                nameLabel.setText(track->name, juce::dontSendNotification);
            track->name = nameLabel.getText().trim();
        };
        nameLabel.addMouseListener(this, false);
        addAndMakeVisible(nameLabel);

        fillInputBox();
        inputBox.onChange = [this]
        {
            track->input.store(idToInput(inputBox.getSelectedId()));
            owner.selectTrack(track);
        };
        addAndMakeVisible(inputBox);

        setupToggle(muteButton, track->muted, "Mute", UiStyle::warn, UiStyle::onWarn);
        setupToggle(soloButton, track->solo, "Solo: hear only this track", UiStyle::good, UiStyle::onGood);
        setupToggle(looperButton, track->toLooper, "Let the looper record this track", UiStyle::accent, UiStyle::onAccent);

        volume.setSliderStyle(juce::Slider::LinearHorizontal);
        volume.setTextBoxStyle(juce::Slider::TextBoxRight, false, 66, 22);
        volume.setRange(minDb, 12.0, 0.1);
        volume.setSkewFactorFromMidPoint(-12.0);
        volume.setDoubleClickReturnValue(true, 0.0);
        volume.textFromValueFunction = [](double v)
        {
            return v <= minDb ? juce::String("-inf") : juce::String(v, 1) + " dB";
        };
        volume.valueFromTextFunction = [](const juce::String& text)
        {
            return text.containsIgnoreCase("inf") ? (double) minDb : text.getDoubleValue();
        };
        volume.setValue(juce::Decibels::gainToDecibels(track->gain.load(), minDb), juce::dontSendNotification);
        volume.updateText();
        volume.onValueChange = [this]
        {
            track->gain.store(juce::Decibels::decibelsToGain((float) volume.getValue(), minDb));
        };
        addAndMakeVisible(volume);

        menuButton.setTooltip("Track menu");
        menuButton.onClick = [this] { owner.showTrackMenu(track, menuButton); };
        addAndMakeVisible(menuButton);

        midiButton.setTooltip("MIDI device that plays this track");
        midiButton.onClick = [this] { owner.showMidiMenu(track, midiButton); };
        addAndMakeVisible(midiButton);
        updateMidiText();

        chainViewport.setViewedComponent(&chain, false);
        chainViewport.setScrollBarsShown(false, true);
        chainViewport.setScrollBarThickness(6);
        addAndMakeVisible(chainViewport);
    }

    ~TrackRow() override { nameLabel.removeMouseListener(this); }

    void mouseDown(const juce::MouseEvent&) override { owner.selectTrack(track); }

    void fillInputBox()
    {
        inputBox.clear(juce::dontSendNotification);
        inputBox.addItem("Auto (1 or 2)", inputToId(Track::inputAuto));

        const auto& names = owner.getInputNames();
        const int current = track->input.load();
        const int count = juce::jmax(2, names.size(), current + 1);
        for (int i = 0; i < count; ++i)
            inputBox.addItem(juce::String("Input ") + juce::String(i + 1)
                                 + (i >= names.size() ? juce::String(" (missing)") : juce::String()),
                             inputToId(i));

        inputBox.addItem(juce::String("Stereo 1+2"), inputToId(Track::inputStereo));
        inputBox.addItem("None", inputToId(Track::inputNone));
        inputBox.setSelectedId(inputToId(current), juce::dontSendNotification);
    }

    void paint(juce::Graphics& g) override
    {
        const bool selected = owner.selectedTrack == track;
        auto area = getLocalBounds().toFloat().reduced(0.5f);

        g.setColour(selected ? cardSelected : card);
        g.fillRoundedRectangle(area, 10.0f);
        g.setColour(selected ? track->colour.withAlpha(0.7f) : cardOutline);
        g.drawRoundedRectangle(area, 10.0f, 1.0f);

        g.setColour(track->colour.withAlpha(track->active.load() ? 1.0f : 0.35f));
        g.fillRoundedRectangle(6.0f, 10.0f, 4.0f, (float) getHeight() - 20.0f, 2.0f);

        if (number <= 9)
        {
            g.setColour(textDim);
            g.setFont(makeFont(12.0f));
            g.drawText(juce::String(number), 14, 12, 14, 30, juce::Justification::centred);
        }

        g.setColour(midiTicks > 0 ? good : cardOutline);
        g.fillEllipse(midiLight.toFloat());

        auto meter = meterArea.toFloat();
        g.setColour(inset);
        g.fillRoundedRectangle(meter, 3.0f);
        const float level = juce::jlimit(0.0f, 1.0f,
            juce::jmap(juce::Decibels::gainToDecibels(shownPeak, minDb), minDb, 0.0f, 0.0f, 1.0f));
        if (level > 0.0f)
        {
            g.setColour(shownPeak > 1.0f ? bad : (shownPeak > 0.7f ? warn : good));
            g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * level), 3.0f);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(14, 10);
        area.removeFromLeft(14);
        auto top = area.removeFromTop(34).reduced(0, 2);
        area.removeFromTop(6);

        power.setBounds(top.removeFromLeft(30));
        nameLabel.setBounds(top.removeFromLeft(juce::jlimit(80, 200, getWidth() / 6)));
        top.removeFromLeft(6);
        inputBox.setBounds(top.removeFromLeft(138));
        top.removeFromLeft(10);
        muteButton.setBounds(top.removeFromLeft(30));
        top.removeFromLeft(4);
        soloButton.setBounds(top.removeFromLeft(30));
        top.removeFromLeft(4);
        looperButton.setBounds(top.removeFromLeft(52));
        top.removeFromLeft(8);

        menuButton.setBounds(top.removeFromRight(34));
        top.removeFromRight(8);
        meterArea = top.removeFromRight(juce::jlimit(40, 140, getWidth() / 9)).withSizeKeepingCentre(
            juce::jlimit(40, 140, getWidth() / 9), 10);
        top.removeFromRight(8);
        volume.setBounds(top);

        midiButton.setBounds(area.removeFromRight(170).removeFromTop(34).withTrimmedLeft(8).withTrimmedRight(18));
        midiLight = juce::Rectangle<int>(midiButton.getRight() + 5, midiButton.getBounds().getCentreY() - 5, 10, 10);
        chainViewport.setBounds(area);
        chain.fitTo(area.getWidth(), area.getHeight() - 8);
    }

    void update()
    {
        const float peak = track->peak.exchange(0.0f);
        const float next = juce::jmax(peak, shownPeak * 0.82f);
        if (std::abs(next - shownPeak) > 0.0005f)
        {
            shownPeak = next;
            repaint(meterArea);
        }

        if (track->midiActivity.exchange(false))
            midiTicks = 5;
        else if (midiTicks > 0)
            --midiTicks;
        repaint(midiLight);

        const double db = juce::Decibels::gainToDecibels(track->gain.load(), minDb);
        if (!volume.isMouseButtonDown() && std::abs(db - volume.getValue()) > 0.1)
            volume.setValue(db, juce::dontSendNotification);

        chain.update();

        // The number keys change this behind our back.
        if (power.getToggleState() != track->active.load())
        {
            power.setToggleState(track->active.load(), juce::dontSendNotification);
            repaint();
        }
    }

private:
    void updateMidiText()
    {
        juce::String text("MIDI: ");
        const int channel = track->midiChannel.load();
        if (track->midiDevice.isEmpty())    text << "Off";
        else if (track->midiDevice == "*")  text << "All";
        else                                text << track->midiDeviceName;
        if (track->midiDevice.isNotEmpty() && channel > 0)
            text << " ch" << channel;
        midiButton.setButtonText(text);
    }

    void setupToggle(juce::TextButton& button, std::atomic<bool>& value, const char* tooltip,
                     const juce::Colour& fill, const juce::Colour& text)
    {
        button.setClickingTogglesState(true);
        button.setToggleState(value.load(), juce::dontSendNotification);
        button.setTooltip(tooltip);
        UiStyle::setOnColours(button, fill, text);
        button.onClick = [&button, &value] { value.store(button.getToggleState()); };
        addAndMakeVisible(button);
    }

    TracksWorkspace& owner;
    TrackPtr track;
    int number;
    PowerButton power;
    juce::Label nameLabel;
    juce::ComboBox inputBox;
    juce::TextButton muteButton { "M" }, soloButton { "S" }, looperButton { "Loop" }, menuButton { "..." }, midiButton;
    juce::Slider volume;
    ChainView chain;
    juce::Viewport chainViewport;
    juce::Rectangle<int> meterArea, midiLight;
    int midiTicks = 0;
    float shownPeak = 0.0f;
};

//==============================================================================
// Searchable list shown by the "+" button
class TracksWorkspace::EffectPicker : public juce::Component, private juce::ListBoxModel
{
public:
    EffectPicker(TracksWorkspace& w, TrackPtr t) : owner(&w), track(std::move(t))
    {
        search.setTextToShowWhenEmpty("Search...", textDim);
        search.onTextChange = [this] { rebuild(); };
        search.onEscapeKey = [this] { dismiss(); };
        search.onReturnKey = [this]
        {
            for (int i = 0; i < (int) items.size(); ++i)
                if (!items[(size_t) i].header)
                    return choose(i);
        };
        addAndMakeVisible(search);

        list.setModel(this);
        list.setRowHeight(28);
        addAndMakeVisible(list);

        rescan.onClick = [this]
        {
            juce::MouseCursor::showWaitCursor();
            const auto failed = owner->pluginManager.rescan();
            juce::MouseCursor::hideWaitCursor();
            rebuild();
            if (!failed.isEmpty())
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Rescan plugins",
                    "These plugins stopped working while they were read, and were not added:\n\n"
                        + failed.joinIntoString("\n"));
        };
        rescan.setTooltip("Look for VST3 plugins (can take a while)");
        addAndMakeVisible(rescan);

        rebuild();
        setSize(330, 430);
    }

    ~EffectPicker() override { list.setModel(nullptr); }

    void parentHierarchyChanged() override
    {
        if (isShowing())
            search.grabKeyboardFocus();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(8);
        search.setBounds(area.removeFromTop(30));
        area.removeFromTop(6);
        rescan.setBounds(area.removeFromBottom(30));
        area.removeFromBottom(6);
        list.setBounds(area);
    }

private:
    struct Item
    {
        juce::String text;
        bool header = false;
        juce::String pedalType;
        juce::PluginDescription plugin;
    };

    int getNumRows() override { return (int) items.size(); }

    void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (row < 0 || row >= (int) items.size())
            return;

        const auto& item = items[(size_t) row];
        if (selected && !item.header)
        {
            g.setColour(accent.withAlpha(0.5f));
            g.fillRoundedRectangle(2.0f, 2.0f, (float) width - 4.0f, (float) height - 4.0f, 5.0f);
        }
        g.setColour(item.header ? accentText : textBright);
        g.setFont(makeFont(item.header ? 12.0f : 14.0f, item.header));
        g.drawText(item.text, item.header ? 8 : 18, 0, width - 24, height, juce::Justification::centredLeft, true);
    }

    void listBoxItemClicked(int row, const juce::MouseEvent&) override { choose(row); }
    void returnKeyPressed(int row) override { choose(row); }

    void rebuild()
    {
        items.clear();
        const auto filter = search.getText().trim();
        const auto matches = [&filter](const juce::String& name)
        {
            return filter.isEmpty() || name.containsIgnoreCase(filter);
        };

        const auto addSection = [this](const juce::String& title, std::vector<Item>& section)
        {
            if (section.empty())
                return;
            Item header;
            header.text = title;
            header.header = true;
            items.push_back(header);
            for (auto& item : section)
                items.push_back(item);
        };

        std::vector<Item> pedals, effects, instruments;
        for (const auto& pedal : EffectFactory::getPedals())
        {
            if (matches(pedal.name))
            {
                Item item;
                item.text = pedal.name;
                item.pedalType = pedal.type;
                pedals.push_back(item);
            }
        }

        for (const auto& type : owner->pluginManager.getKnownPlugins().getTypes())
        {
            if (matches(type.name) || matches(type.manufacturerName))
            {
                Item item;
                item.text = type.name;
                item.plugin = type;
                (type.isInstrument ? instruments : effects).push_back(item);
            }
        }

        const auto byName = [](const Item& a, const Item& b) { return a.text.compareIgnoreCase(b.text) < 0; };
        std::sort(effects.begin(), effects.end(), byName);
        std::sort(instruments.begin(), instruments.end(), byName);

        addSection(juce::String("PEDALS"), pedals);
        addSection("VST EFFECTS", effects);
        addSection("VST INSTRUMENTS", instruments);

        list.updateContent();
        list.deselectAllRows();
        list.repaint();
    }

    void choose(int row)
    {
        if (row < 0 || row >= (int) items.size() || items[(size_t) row].header || owner == nullptr)
            return;

        const auto item = items[(size_t) row];
        EffectPtr effect;
        if (item.pedalType.isNotEmpty())
            effect = EffectFactory::createPedal(item.pedalType);
        else
            effect = std::make_shared<VSTEffect>(owner->pluginManager, item.plugin);

        juce::MouseCursor::showWaitCursor();
        owner->engine.addEffect(track, effect);
        if (item.plugin.isInstrument && track->midiDevice.isEmpty())
            track->setMidi("*", {}, 0);
        juce::MouseCursor::hideWaitCursor();

        owner->selectEffect(track, effect, true);
        owner->refresh();
        dismiss();
    }

    void dismiss()
    {
        if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
            box->dismiss();
    }

    juce::Component::SafePointer<TracksWorkspace> owner;
    TrackPtr track;
    std::vector<Item> items;
    juce::TextEditor search;
    juce::ListBox list;
    juce::TextButton rescan { "Rescan plugins" };
};

//==============================================================================
// Settings of the selected effect
class TracksWorkspace::EffectPanel : public juce::Component
{
public:
    explicit EffectPanel(TracksWorkspace& w) : owner(w)
    {
        title.setFont(makeFont(15.0f, true));
        UiStyle::setThemeColour(title, juce::Label::textColourId, UiStyle::textBright);
        addAndMakeVisible(title);

        UiStyle::setThemeColour(message, juce::Label::textColourId, UiStyle::textDim);
        message.setJustificationType(juce::Justification::centredLeft);
        addChildComponent(message);

        openButton.setButtonText(juce::String("Open editor"));
        openButton.onClick = [this]
        {
            if (auto* vst = dynamic_cast<VSTEffect*>(effect.get()))
                vst->showPluginEditor(vst->getName() + " - " + owner.selectedTrack->name);
        };
        addChildComponent(openButton);

        learnButton.setTooltip("Link a MIDI knob, pad or key to this effect");
        learnButton.onClick = [this] { owner.showLearnMenu(learnButton); };
        addChildComponent(learnButton);
    }

    void show(const TrackPtr& track, const EffectPtr& newEffect)
    {
        title.setText(newEffect != nullptr && track != nullptr
                          ? juce::String("Settings: ") + newEffect->getName() + " (" + track->name + ")"
                          : juce::String("Settings"),
                      juce::dontSendNotification);

        if (effect == newEffect && !firstTime)
            return;

        firstTime = false;
        controls.clear();
        extra.reset();          // before the effect it belongs to
        effect = newEffect;
        openButton.setVisible(false);
        learnButton.setVisible(effect != nullptr);
        message.setVisible(false);

        if (effect == nullptr)
        {
            message.setText(juce::String("Click an effect to edit it, or + to add one."),
                            juce::dontSendNotification);
            message.setVisible(true);
        }
        else if (auto* vst = dynamic_cast<VSTEffect*>(effect.get()))
        {
            openButton.setVisible(vst->isLoaded());
            if (!vst->isLoaded())
            {
                message.setText(juce::String("This plugin could not be loaded. Its settings are kept. ")
                                    + vst->getLoadError(),
                                juce::dontSendNotification);
                message.setVisible(true);
            }
        }
        else
        {
            for (auto& parameter : effect->getParameters())
                addControl(*parameter);

            extra = effect->createExtraEditor();
            if (extra != nullptr)
                addAndMakeVisible(extra.get());
        }

        resized();
    }

    // MIDI can move the controls.
    void update()
    {
        for (auto& control : controls)
        {
            const float value = control->parameter->get();
            if (control->slider != nullptr && !control->slider->isMouseButtonDown())
                control->slider->setValue(value, juce::dontSendNotification);
            if (control->box != nullptr)
                control->box->setSelectedId(juce::roundToInt(value) + 1, juce::dontSendNotification);
        }
    }

    void paint(juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(cardOff);
        g.fillRoundedRectangle(area, 10.0f);
        g.setColour(cardOutline);
        g.drawRoundedRectangle(area, 10.0f, 1.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(16, 10);
        auto titleRow = area.removeFromTop(26);
        learnButton.setBounds(titleRow.removeFromRight(110));
        title.setBounds(titleRow);
        area.removeFromTop(4);

        if (openButton.isVisible())
            openButton.setBounds(area.removeFromTop(34).removeFromLeft(170));
        if (message.isVisible())
            message.setBounds(area.removeFromTop(34));

        // Shrink the cells when many controls must share a narrow window.
        int wanted = 0;
        for (auto& control : controls)
            wanted += (control->slider != nullptr ? 116 : 220) + 12;
        const int extraWidth = extra != nullptr ? juce::jlimit(200, 290, area.getWidth() - wanted) : 0;
        const int available = area.getWidth() - extraWidth;
        const float fit = wanted > available ? (float) available / (float) wanted : 1.0f;

        for (auto& control : controls)
        {
            const bool isKnob = control->slider != nullptr;
            auto cell = area.removeFromLeft(juce::roundToInt((isKnob ? 116.0f : 220.0f) * juce::jmax(0.6f, fit)));
            control->label.setBounds(cell.removeFromTop(20));
            if (isKnob)
                control->slider->setBounds(cell.removeFromTop(juce::jmin(100, cell.getHeight())));
            else
                control->box->setBounds(cell.removeFromTop(30));
            area.removeFromLeft(juce::roundToInt(12.0f * fit));
        }

        if (extra != nullptr)
            extra->setBounds(area.removeFromLeft(extraWidth).withTrimmedTop(20));
    }

private:
    struct Control
    {
        EffectParameter* parameter = nullptr;
        juce::Label label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> box;
    };

    void addControl(EffectParameter& parameter)
    {
        auto control = std::make_unique<Control>();
        auto* p = &parameter;
        control->parameter = p;
        control->label.setText(p->name, juce::dontSendNotification);
        UiStyle::setThemeColour(control->label, juce::Label::textColourId, UiStyle::textDim);
        control->label.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(control->label);

        if (p->choices.isEmpty())
        {
            auto slider = std::make_unique<juce::Slider>(juce::Slider::RotaryVerticalDrag,
                                                         juce::Slider::TextBoxBelow);
            slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 84, 20);
            slider->setRange(p->minimum, p->maximum, p->step);
            slider->setTextValueSuffix(p->suffix);
            slider->setDoubleClickReturnValue(true, p->defaultValue);
            slider->setValue(p->get(), juce::dontSendNotification);
            slider->onValueChange = [p, raw = slider.get()] { p->set((float) raw->getValue()); };
            addAndMakeVisible(*slider);
            control->slider = std::move(slider);
        }
        else
        {
            auto box = std::make_unique<juce::ComboBox>();
            box->addItemList(p->choices, 1);
            box->setSelectedId(juce::roundToInt(p->get()) + 1, juce::dontSendNotification);
            box->onChange = [p, raw = box.get()] { p->set((float) raw->getSelectedId() - 1.0f); };
            addAndMakeVisible(*box);
            control->box = std::move(box);
            control->label.setJustificationType(juce::Justification::centredLeft);
        }

        controls.push_back(std::move(control));
    }

    TracksWorkspace& owner;
    EffectPtr effect;           // declared before the controls that point into it
    std::vector<std::unique_ptr<Control>> controls;
    std::unique_ptr<juce::Component> extra;
    juce::Label title, message;
    juce::TextButton openButton;
    juce::TextButton learnButton { "MIDI learn" };
    bool firstTime = true;
};

//==============================================================================
TracksWorkspace::TracksWorkspace(TrackEngine& e, VSTPluginManager& m, const juce::File& folder)
    : engine(e), pluginManager(m), presetFolder(folder)
{
    titleLabel.setText("Tracks", juce::dontSendNotification);
    titleLabel.setFont(makeFont(22.0f, true));
    UiStyle::setThemeColour(titleLabel, juce::Label::textColourId, UiStyle::textBright);
    addAndMakeVisible(titleLabel);

    hintLabel.setText("Keys 1-9: switch sound", juce::dontSendNotification);
    hintLabel.setFont(makeFont(12.0f));
    UiStyle::setThemeColour(hintLabel, juce::Label::textColourId, UiStyle::textDim);
    addAndMakeVisible(hintLabel);

    addTrackButton.setButtonText("+ Track");
    UiStyle::setThemeColour(addTrackButton, juce::TextButton::buttonColourId, UiStyle::primaryButton);
    UiStyle::setThemeColour(addTrackButton, juce::TextButton::textColourOffId, UiStyle::onAccent);
    addTrackButton.onClick = [this] { showAddTrackMenu(); };
    addAndMakeVisible(addTrackButton);

    viewport.setViewedComponent(&rowContainer, false);
    viewport.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport);

    panel = std::make_unique<EffectPanel>(*this);
    addAndMakeVisible(*panel);

    engine.onMidiLearned = [this] { refresh(); };
    startTimerHz(30);
    handleAsyncUpdate();
}

TracksWorkspace::~TracksWorkspace()
{
    engine.onMidiLearned = nullptr;
    stopTimer();
    cancelPendingUpdate();
}

void TracksWorkspace::paint(juce::Graphics& g)
{
    g.fillAll(background);

    if (rows.empty())
    {
        g.setColour(textDim);
        g.setFont(makeFont(15.0f));
        g.drawText("No tracks. Click \"+ Track\" to start.", viewport.getBounds(),
                   juce::Justification::centred);
    }
}

void TracksWorkspace::resized()
{
    auto area = getLocalBounds().reduced(8, 4);
    auto header = area.removeFromTop(42);
    addTrackButton.setBounds(header.removeFromRight(110).reduced(0, 4));
    titleLabel.setBounds(header.removeFromLeft(100));
    hintLabel.setBounds(header);
    area.removeFromTop(4);

    panel->setBounds(area.removeFromBottom(176));
    area.removeFromBottom(10);
    viewport.setBounds(area);
    layoutRows();
}

void TracksWorkspace::layoutRows()
{
    const int count = (int) rows.size();
    const int height = count * (rowHeight + rowGap);
    const int width = viewport.getWidth() - (height > viewport.getHeight() ? viewport.getScrollBarThickness() + 4 : 0);
    rowContainer.setSize(juce::jmax(1, width), juce::jmax(1, height));

    for (int i = 0; i < count; ++i)
        rows[(size_t) i]->setBounds(0, i * (rowHeight + rowGap), rowContainer.getWidth(), rowHeight);
}

void TracksWorkspace::handleAsyncUpdate()
{
    const auto& tracks = engine.getTracks();

    if (std::find(tracks.begin(), tracks.end(), selectedTrack) == tracks.end())
        selectedTrack = tracks.empty() ? nullptr : tracks.front();

    if (selectedTrack == nullptr
        || std::find(selectedTrack->effects.begin(), selectedTrack->effects.end(), selectedEffect)
               == selectedTrack->effects.end())
        selectedEffect = nullptr;

    const auto scroll = viewport.getViewPosition();
    rows.clear();
    for (size_t i = 0; i < tracks.size(); ++i)
    {
        rows.push_back(std::make_unique<TrackRow>(*this, tracks[i], (int) i + 1));
        rowContainer.addAndMakeVisible(*rows.back());
    }
    layoutRows();
    viewport.setViewPosition(scroll);

    panel->show(selectedTrack, selectedEffect);
    engine.tunerInput.store(selectedTrack != nullptr && selectedTrack->input.load() != Track::inputNone
                                ? selectedTrack->input.load() : (int) Track::inputAuto);
    repaint();
}

void TracksWorkspace::timerCallback()
{
    for (auto& row : rows)
        row->update();
    panel->update();


    const auto last = engine.getLastMidiText();
    hintLabel.setColour(juce::Label::textColourId, engine.isLearningMidi() ? warn : textDim);
    hintLabel.setText(engine.isLearningMidi()
                          ? juce::String("MIDI learn: move a knob or press a pad now (20 s)")
                          : "Keys 1-9: switch sound" + (last.isEmpty() ? juce::String() : "   |   Last MIDI: " + last),
                      juce::dontSendNotification);
}

void TracksWorkspace::setInputNames(const juce::StringArray& names)
{
    if (inputNames == names)
        return;

    inputNames = names;
    refresh();
}

bool TracksWorkspace::handleKeyPress(const juce::KeyPress& key)
{
    if (key.getModifiers().isAnyModifierKeyDown())
        return false;

    const int code = key.getKeyCode();
    int index = -1;
    if (code >= '1' && code <= '9')
        index = code - '1';
    else if (code >= juce::KeyPress::numberPad1 && code <= juce::KeyPress::numberPad9)
        index = code - juce::KeyPress::numberPad1;

    if (index < 0 || index >= (int) engine.getTracks().size())
        return false;

    engine.selectTrackByNumber(index);
    selectTrack(engine.getTracks()[(size_t) index]);
    return true;
}

//==============================================================================
void TracksWorkspace::selectTrack(const TrackPtr& track)
{
    const int input = track->input.load();
    engine.tunerInput.store(input == Track::inputNone ? (int) Track::inputAuto : input);

    if (selectedTrack != track)
    {
        selectedTrack = track;
        selectedEffect = nullptr;
        panel->show(selectedTrack, selectedEffect);
    }
    rowContainer.repaint();
}

void TracksWorkspace::selectEffect(const TrackPtr& track, const EffectPtr& effect, bool openEditor)
{
    selectTrack(track);
    selectedEffect = effect;
    panel->show(track, effect);
    rowContainer.repaint();

    if (openEditor)
        if (auto* vst = dynamic_cast<VSTEffect*>(effect.get()))
            vst->showPluginEditor(vst->getName() + " - " + track->name);
}

void TracksWorkspace::deleteEffect(const TrackPtr& track, const EffectPtr& effect)
{
    const EffectPtr keepAlive = effect;
    if (selectedEffect == keepAlive)
    {
        selectedEffect = nullptr;
        panel->show(selectedTrack, nullptr);
    }
    engine.removeEffect(track, keepAlive);
    refresh();
}

void TracksWorkspace::showPicker(const TrackPtr& track, juce::Component& anchor)
{
    selectTrack(track);
    auto* top = getTopLevelComponent();
    juce::CallOutBox::launchAsynchronously(std::make_unique<EffectPicker>(*this, track),
                                           top->getLocalArea(&anchor, anchor.getLocalBounds()), top);
}

juce::Array<juce::File> TracksWorkspace::findPresets() const
{
    auto files = presetFolder.findChildFiles(juce::File::findFiles, false, "*.xml");
    files.sort();
    return files;
}

void TracksWorkspace::showMidiMenu(const TrackPtr& track, juce::Component& anchor)
{
    selectTrack(track);
    juce::PopupMenu menu;
    menu.addItem(1, "Off", true, track->midiDevice.isEmpty());
    menu.addItem(2, "All devices", true, track->midiDevice == "*");
    menu.addSeparator();

    const auto devices = midiDevices;
    bool found = false;
    for (int i = 0; i < devices.size(); ++i)
    {
        const bool ticked = track->midiDevice == devices[i].identifier;
        found = found || ticked;
        menu.addItem(100 + i, devices[i].name, true, ticked);
    }
    if (!found && track->midiDevice.isNotEmpty() && track->midiDevice != "*")
        menu.addItem(3, track->midiDeviceName + " (missing)", false, true);

    juce::PopupMenu channels;
    channels.addItem(10, "All channels", true, track->midiChannel.load() == 0);
    for (int i = 1; i <= 16; ++i)
        channels.addItem(10 + i, "Channel " + juce::String(i), true, track->midiChannel.load() == i);
    menu.addSeparator();
    menu.addSubMenu("Channel", channels, track->midiDevice.isNotEmpty());

    juce::Component::SafePointer<TracksWorkspace> safe(this);
    auto t = track;
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(anchor),
        [safe, t, devices](int result)
        {
            if (safe == nullptr || result == 0)
                return;
            const int channel = t->midiChannel.load();
            if (result == 1)        t->setMidi({}, {}, channel);
            else if (result == 2)   t->setMidi("*", {}, channel);
            else if (result >= 100) t->setMidi(devices[result - 100].identifier, devices[result - 100].name, channel);
            else if (result >= 10)  t->setMidi(t->midiDevice, t->midiDeviceName, result - 10);
            safe->refresh();
        });
}

juce::String TracksWorkspace::bindingText(const MidiBindings& bindings, const juce::String& key)
{
    const auto* binding = bindings.find(key);
    return binding == nullptr ? juce::String() : "  (" + binding->describe() + ")";
}

void TracksWorkspace::learn(const TrackPtr& track, const EffectPtr& effect, const juce::String& key)
{
    engine.startMidiLearn(track, effect, key);
}

void TracksWorkspace::showLearnMenu(juce::Component& anchor)
{
    auto track = selectedTrack;
    auto effect = selectedEffect;
    if (track == nullptr || effect == nullptr)
        return;

    juce::StringArray keys { "enabled" }, names { "On / off" };
    for (const auto& p : effect->getParameters())
    {
        keys.add(p->id);
        names.add(p->name);
    }

    auto* vst = dynamic_cast<VSTEffect*>(effect.get());
    if (vst != nullptr)
    {
        for (const auto& binding : effect->midiBindings.list)
        {
            if (!keys.contains(binding.key))
            {
                keys.add(binding.key);
                names.add(vst->getControlName(binding.key));
            }
        }

        const auto last = vst->getLastMovedKey();
        if (last.isNotEmpty() && !keys.contains(last))
        {
            keys.add(last);
            names.add("Last moved: " + vst->getControlName(last));
        }
    }

    juce::PopupMenu menu, clearMenu;
    menu.addSectionHeader("Choose what to control");
    for (int i = 0; i < keys.size(); ++i)
    {
        const auto text = names[i] + bindingText(effect->midiBindings, keys[i]);
        menu.addItem(1000 + i, text);
        if (effect->midiBindings.find(keys[i]) != nullptr)
            clearMenu.addItem(5000 + i, text);
    }
    if (vst != nullptr && vst->getLastMovedKey().isEmpty())
        menu.addItem(1, "Move a control in the plugin window to see it here", false);
    menu.addSeparator();
    menu.addSubMenu("Remove a link", clearMenu, clearMenu.getNumItems() > 0);

    juce::Component::SafePointer<TracksWorkspace> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(anchor),
        [safe, track, effect, keys](int result)
        {
            if (safe == nullptr || result < 1000)
                return;
            if (result >= 5000)
                effect->midiBindings.remove(keys[result - 5000]);
            else
                safe->learn(track, effect, keys[result - 1000]);
        });
}

void TracksWorkspace::showAddTrackMenu()
{
    const auto presets = findPresets();

    juce::PopupMenu menu;
    menu.addItem(1, juce::String("Guitar track (Auto input)"));
    menu.addItem(2, juce::String("Instrument track (no input)"));

    juce::PopupMenu presetMenu;
    for (int i = 0; i < presets.size(); ++i)
        presetMenu.addItem(100 + i, presets[i].getFileNameWithoutExtension());
    menu.addSeparator();
    menu.addSubMenu("From a preset", presetMenu, !presets.isEmpty());

    juce::Component::SafePointer<TracksWorkspace> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(addTrackButton),
        [safe, presets](int result)
        {
            if (safe == nullptr || result == 0)
                return;

            auto& eng = safe->engine;
            const auto number = juce::String((int) eng.getTracks().size() + 1);

            if (result == 1)
                safe->selectedTrack = eng.addTrack("Track " + number, Track::inputAuto);
            else if (result == 2)
                safe->selectedTrack = eng.addTrack("Instrument " + number, Track::inputNone);
            else if (auto xml = juce::parseXML(presets[result - 100]))
            {
                safe->selectedTrack = eng.addTrackFromXml(*xml);
                safe->selectedTrack->name = presets[result - 100].getFileNameWithoutExtension();
            }
            safe->refresh();
        });
}

void TracksWorkspace::showTrackMenu(const TrackPtr& track, juce::Component& anchor)
{
    selectTrack(track);
    const auto presets = findPresets();
    const juce::Array<juce::Colour> colours { juce::Colour(0xff3b82f6), juce::Colour(0xffe0565b),
                                              juce::Colour(0xff42b883), juce::Colour(0xffe8a33d),
                                              juce::Colour(0xffa277e8), juce::Colour(0xff35b8c9),
                                              juce::Colour(0xffe274b0), juce::Colour(0xff9aa8b8) };
    const juce::StringArray colourNames { "Blue", "Red", "Green", "Orange", "Purple", "Turquoise", "Pink", "Grey" };

    juce::PopupMenu colourMenu;
    for (int i = 0; i < colours.size(); ++i)
        colourMenu.addColouredItem(50 + i, colourNames[i], colours[i], true, track->colour == colours[i]);

    juce::PopupMenu presetMenu;
    for (int i = 0; i < presets.size(); ++i)
        presetMenu.addItem(100 + i, presets[i].getFileNameWithoutExtension());

    const auto& tracks = engine.getTracks();
    juce::PopupMenu menu;
    menu.addItem(1, "Duplicate track");
    menu.addItem(2, "Move up", track != tracks.front());
    menu.addItem(3, "Move down", track != tracks.back());
    menu.addSubMenu("Colour", colourMenu);
    menu.addSeparator();
    juce::PopupMenu learnMenu;
    learnMenu.addItem(30, "Volume" + bindingText(track->midiBindings, "volume"));
    learnMenu.addItem(31, "Play this track" + bindingText(track->midiBindings, "play"));
    learnMenu.addSeparator();
    learnMenu.addItem(32, "Remove both links", !track->midiBindings.list.empty());
    menu.addSubMenu("MIDI learn", learnMenu);
    menu.addSeparator();
    menu.addItem(4, "Save as preset...");
    menu.addSubMenu(juce::String("Load a preset (replaces the effects)"), presetMenu, !presets.isEmpty());
    menu.addSeparator();
    menu.addItem(5, "Delete track");

    juce::Component::SafePointer<TracksWorkspace> safe(this);
    auto t = track;
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(anchor),
        [safe, t, presets, colours](int result)
        {
            if (safe == nullptr || result == 0)
                return;

            auto& eng = safe->engine;
            if (result == 1)       safe->selectedTrack = eng.duplicateTrack(t);
            else if (result == 2)  eng.moveTrack(t, -1);
            else if (result == 3)  eng.moveTrack(t, 1);
            else if (result == 4)  safe->askPresetName(t);
            else if (result == 5)  safe->confirmRemoveTrack(t);
            else if (result == 30) safe->learn(t, nullptr, "volume");
            else if (result == 31) safe->learn(t, nullptr, "play");
            else if (result == 32) t->midiBindings.list.clear();
            else if (result >= 100)
            {
                if (auto xml = juce::parseXML(presets[result - 100]))
                    eng.replaceChain(t, *xml);
            }
            else if (result >= 50)
                t->colour = colours[result - 50];

            safe->refresh();
        });
}

void TracksWorkspace::confirmRemoveTrack(const TrackPtr& track)
{
    juce::Component::SafePointer<TracksWorkspace> safe(this);
    auto t = track;
    const auto remove = [safe, t]
    {
        if (safe != nullptr)
        {
            safe->engine.removeTrack(t);
            safe->refresh();
        }
    };

    if (track->effects.empty())
        return remove();

    juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon,
        "Delete track?",
        juce::String("The effects and settings of \"") + track->name + "\" will be lost.",
        "Delete", "Cancel", this,
        juce::ModalCallbackFunction::create([remove](int result) { if (result == 1) remove(); }));
}

void TracksWorkspace::askPresetName(const TrackPtr& track)
{
    nameWindow = std::make_unique<juce::AlertWindow>("Save as preset",
        juce::String("The track's effects and their settings will be saved."),
        juce::MessageBoxIconType::NoIcon, this);
    nameWindow->addTextEditor("name", track->name, "Name");
    nameWindow->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    nameWindow->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));

    juce::Component::SafePointer<TracksWorkspace> safe(this);
    auto t = track;
    nameWindow->enterModalState(true, juce::ModalCallbackFunction::create([safe, t](int result)
    {
        if (safe == nullptr || safe->nameWindow == nullptr)
            return;

        const auto name = juce::File::createLegalFileName(safe->nameWindow->getTextEditorContents("name").trim());
        safe->nameWindow->setVisible(false);
        if (result != 1 || name.isEmpty())
            return;

        const auto file = safe->presetFolder.getChildFile(name + ".xml");
        if (!file.existsAsFile())
            return safe->writePreset(t, file);

        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon,
            "Replace preset?", juce::String("\"") + name + juce::String("\" already exists."),
            "Replace", "Cancel", safe.getComponent(),
            juce::ModalCallbackFunction::create([safe, t, file](int answer)
            {
                if (answer == 1 && safe != nullptr)
                    safe->writePreset(t, file);
            }));
    }), false);
}

void TracksWorkspace::writePreset(const TrackPtr& track, const juce::File& file)
{
    const bool saved = file.getParentDirectory().createDirectory().wasOk()
                       && engine.createTrackXml(*track)->writeTo(file);
    if (!saved)
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Preset",
            juce::String("Could not save this preset."), "OK", this);
}
