#include "TempoBar.h"
#include "UiStyle.h"

TempoBar::TempoBar(TempoClock& clockToControl) : clock(clockToControl)
{
    playButton.setTooltip("Start or stop the tempo clock. Plugins with patterns follow it. The looper has its own buttons.");
    playButton.onClick = [this] { clock.setPlaying(!clock.isPlaying()); };
    addAndMakeVisible(playButton);

    bpmSlider.setSliderStyle(juce::Slider::LinearBar);
    bpmSlider.setRange(TempoClock::minBpm, TempoClock::maxBpm, 0.1);
    bpmSlider.setNumDecimalPlacesToDisplay(1);
    bpmSlider.setTextValueSuffix(" BPM");
    bpmSlider.setSliderSnapsToMousePosition(false);
    bpmSlider.setMouseDragSensitivity(1200);
    bpmSlider.setColour(juce::Slider::trackColourId, juce::Colours::transparentBlack);     // a number, not a level
    bpmSlider.onValueChange = [this] { clock.setBpm(bpmSlider.getValue()); };
    addAndMakeVisible(bpmSlider);

    tapButton.setTooltip("Tap the beat to set the tempo");
    tapButton.setTriggeredOnMouseDown(true);
    tapButton.onClick = [this] { tap(); };
    addAndMakeVisible(tapButton);

    clickButton.setClickingTogglesState(true);
    clickButton.setTooltip("Metronome. The looper never records it.");
    clickButton.onClick = [this] { clock.metronome.store(clickButton.getToggleState()); };
    addAndMakeVisible(clickButton);

    startTimerHz(30);
    timerCallback();
}

void TempoBar::tap()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (!tapTimes.isEmpty() && now - tapTimes.getLast() > 2500.0)
        tapTimes.clear();
    tapTimes.add(now);
    if (tapTimes.size() > 6)
        tapTimes.remove(0);

    if (tapTimes.size() >= 2 && now > tapTimes.getFirst())
        clock.setBpm(std::round(600000.0 * (tapTimes.size() - 1) / (now - tapTimes.getFirst())) / 10.0);
}

void TempoBar::timerCallback()
{
    const bool locked = isTempoLocked && isTempoLocked();
    if (bpmSlider.isEnabled() == locked)
    {
        bpmSlider.setEnabled(!locked);
        tapButton.setEnabled(!locked);
    }
    bpmSlider.setTooltip(locked ? "The recorded loop fixes the tempo. Clear the looper to change it."
                                : "Drag, or double-click to type");
    if (!bpmSlider.isMouseButtonDown(true))
        bpmSlider.setValue(clock.getBpm(), juce::dontSendNotification);
    playButton.setButtonText(clock.isPlaying() ? "Stop" : "Play");
    clickButton.setToggleState(clock.metronome.load(), juce::dontSendNotification);

    const int beat = clock.isPlaying() ? clock.getDisplayBeat() : -1;
    if (beat != shownBeat)
    {
        shownBeat = beat;
        repaint(beatArea);
    }
}

void TempoBar::paint(juce::Graphics& g)
{
    const auto field = bpmSlider.getBounds().toFloat().reduced(0.5f);
    g.setColour(UiStyle::inset);
    g.fillRoundedRectangle(field, 6.0f);
    g.setColour(UiStyle::cardOutline);
    g.drawRoundedRectangle(field, 6.0f, 1.0f);

    auto area = beatArea.toFloat();
    const float width = area.getWidth() / (float) TempoClock::beatsPerBar;
    for (int beat = 0; beat < TempoClock::beatsPerBar; ++beat)
    {
        g.setColour(beat != shownBeat ? UiStyle::lampOff : beat == 0 ? UiStyle::warn : UiStyle::accent);
        g.fillRoundedRectangle(area.removeFromLeft(width).reduced(1.5f, 0.0f), 2.0f);
    }
}

void TempoBar::resized()
{
    auto area = getLocalBounds();
    beatArea = area.removeFromBottom(5);
    area.removeFromBottom(5);
    playButton.setBounds(area.removeFromLeft(54));
    area.removeFromLeft(6);
    clickButton.setBounds(area.removeFromRight(54));
    area.removeFromRight(6);
    tapButton.setBounds(area.removeFromRight(46));
    area.removeFromRight(6);
    bpmSlider.setBounds(area);
}
