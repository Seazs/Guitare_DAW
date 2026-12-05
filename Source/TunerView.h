#pragma once

#include <JuceHeader.h>
#include "TunerComponent.h"
#include <functional>

// The tuner over the whole window, readable from a few metres away.
class TunerView : public juce::Component, private juce::Timer
{
public:
    explicit TunerView(const TunerComponent& tuner);

    std::function<void()> onClose;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }

    const TunerComponent& tuner;
    juce::TextButton closeButton { "Close" };
    float shownCents = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TunerView)
};
