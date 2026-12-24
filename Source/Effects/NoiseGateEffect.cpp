#include "NoiseGateEffect.h"
#include "EffectVisuals.h"
#include <cmath>

namespace
{
    // The last seconds of the input level: green where the gate was open.
    class GateHistoryView : public EffectVisual
    {
    public:
        GateHistoryView(const EffectBase& e, const EffectParameter& t, PeakHold& input, PeakHold& open)
            : EffectVisual(e), threshold(t), inputPeak(input), openAmount(open)
        {
            inputPeak.take();
            openAmount.take();
            setTooltip("Input level over the last seconds. The gate opens above the threshold line.");
        }

    private:
        struct Moment { float level = 0.0f; bool open = false; };

        bool updateLive() override
        {
            follow(inputPeak, level);
            follow(openAmount, open);
            history[next] = { level, open > 0.5f };
            next = (next + 1) % history.size();

            // Keep scrolling until the last sound has left the picture.
            quietTicks = level > 0.0f ? 0 : juce::jmin(quietTicks + 1, (int) history.size() + 1);
            return quietTicks <= (int) history.size();
        }

        void paintPlot(juce::Graphics& g, juce::Rectangle<float> area) override
        {
            const auto header = area.removeFromTop(14.0f);
            const bool isOpen = base.isEnabled() && open > 0.5f;
            g.setColour(isOpen ? UiStyle::good : UiStyle::lampOff);
            g.fillEllipse(juce::Rectangle<float>(8.0f, 8.0f).withCentre({ header.getX() + 5.0f, header.getCentreY() }));
            g.setColour(UiStyle::textNormal);
            g.drawText(!base.isEnabled() ? "Off" : (isOpen ? "Open" : "Closed"),
                       header.withTrimmedLeft(14.0f), juce::Justification::centredLeft);

            const auto toY = [&](float db) { return juce::jmap(db, 0.0f, -90.0f, area.getY(), area.getBottom()); };
            const float width = area.getWidth() / (float) history.size();
            for (size_t i = 0; i < history.size(); ++i)
            {
                const auto& moment = history[(next + i) % history.size()];
                const float db = juce::Decibels::gainToDecibels(moment.level, -90.0f);
                if (db <= -90.0f)
                    continue;
                const float y = toY(juce::jmin(0.0f, db));
                g.setColour(moment.open ? UiStyle::good : UiStyle::lampOff);
                // Whole pixels, so neighbours touch without a seam
                const float left = std::round(area.getX() + width * (float) i);
                const float right = std::round(area.getX() + width * (float) (i + 1));
                g.fillRect(left, y, right - left, area.getBottom() - y);
            }

            const float y = toY(threshold.get());
            g.setColour(UiStyle::textBright);
            g.fillRect(area.getX(), juce::jmin(y, area.getBottom() - 1.0f), area.getWidth(), 1.5f);
        }

        const EffectParameter& threshold;
        PeakHold& inputPeak;
        PeakHold& openAmount;
        std::array<Moment, 120> history;
        size_t next = 0;
        float level = 0.0f, open = 0.0f;
        int quietTicks = 0;
    };
}

std::unique_ptr<juce::Component> NoiseGateEffect::createExtraEditor()
{
    return std::make_unique<GateHistoryView>(*this, threshold, inputPeak, openAmount);
}

void NoiseGateEffect::prepareToPlay(double sampleRate, int /*blockSize*/)
{
    currentSampleRate = sampleRate;
    reset();
}

void NoiseGateEffect::reset()
{
    envelope = 0.0f;
    gain = 0.0f;
}

void NoiseGateEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled())
        return;

    const float openLevel = juce::Decibels::decibelsToGain(threshold.get(), -100.0f);
    const auto coefficient = [this](float milliseconds)
    {
        return (float) std::exp(-1.0 / (milliseconds * 0.001 * currentSampleRate));
    };
    const float envelopeFall = coefficient(20.0f);
    const float openCoefficient = coefficient(1.0f);
    const float closeCoefficient = coefficient(release.get());

    inputPeak.push(buffer.getMagnitude(startSample, numSamples));
    float highestGain = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        float level = 0.0f;
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            level = juce::jmax(level, std::abs(buffer.getSample(channel, startSample + i)));

        envelope = juce::jmax(level, envelope * envelopeFall);

        const float target = envelope >= openLevel ? 1.0f : 0.0f;
        gain = target + (gain - target) * (target > gain ? openCoefficient : closeCoefficient);
        highestGain = juce::jmax(highestGain, gain);

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.getWritePointer(channel, startSample)[i] *= gain;
    }

    openAmount.push(highestGain);
}

void NoiseGateEffect::releaseResources()
{
}
