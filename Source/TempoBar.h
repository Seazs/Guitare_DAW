#pragma once

#include <JuceHeader.h>
#include "TempoClock.h"
#include <functional>

// Tempo controls of the header: start/stop, BPM, tap, metronome and the current beat.
class TempoBar : public juce::Component, private juce::Timer
{
public:
    explicit TempoBar(TempoClock& clockToControl);

    std::function<bool()> isTempoLocked;    // a recorded loop fixes the tempo

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void tap();

    TempoClock& clock;
    juce::TextButton playButton { "Stop" }, tapButton { "Tap" }, clickButton { "Click" };
    juce::Slider bpmSlider;
    juce::Rectangle<int> beatArea;
    int shownBeat = -1;
    juce::Array<double> tapTimes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TempoBar)
};
