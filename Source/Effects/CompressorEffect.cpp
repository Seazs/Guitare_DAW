#include "CompressorEffect.h"
#include "EffectVisuals.h"
#include <cmath>

namespace
{
    // Left: input level against output level, with a dot at the current level.
    // Right: how much the compressor turns down now.
    class CompressorView : public EffectVisual
    {
    public:
        explicit CompressorView(CompressorEffect& e) : EffectVisual(e), effect(e)
        {
            effect.inputPeak.take();
            effect.reductionPeak.take();
            setTooltip("Input level (left to right) against output level (up). The bar shows how much is turned down now.");
        }

    private:
        static constexpr float lowest = -60.0f, highestOutput = 12.0f, meterRange = 24.0f;

        bool updateLive() override
        {
            const bool inputMoved = follow(effect.inputPeak, input);
            return follow(effect.reductionPeak, reduction) || inputMoved;
        }

        void paintPlot(juce::Graphics& g, juce::Rectangle<float> area) override
        {
            paintMeter(g, area.removeFromRight(58.0f));
            area.removeFromRight(6.0f);

            const auto toPoint = [&](float in, float out)
            {
                return juce::Point<float>(juce::jmap(in, lowest, 0.0f, area.getX(), area.getRight()),
                                          juce::jmap(out, lowest, highestOutput, area.getBottom(), area.getY()));
            };

            g.setColour(UiStyle::cardOutline.withAlpha(0.6f));
            for (const float db : { -40.0f, -20.0f, 0.0f })
            {
                g.fillRect(area.getX(), toPoint(db, db).y, area.getWidth(), 1.0f);
                if (db < 0.0f)
                    g.fillRect(toPoint(db, db).x, area.getY(), 1.0f, area.getHeight());
            }
            g.setColour(UiStyle::textDim);
            g.drawText("0 dB", juce::Rectangle<float>(area.getX(), toPoint(0.0f, 0.0f).y, 40.0f, 12.0f),
                       juce::Justification::centredLeft);
            g.drawLine({ toPoint(lowest, lowest), toPoint(0.0f, 0.0f) }, 1.0f);     // no compression

            g.reduceClipRegion(area.expanded(4.0f).toNearestInt());
            juce::Path curve;
            for (float in = lowest; in <= 0.0f; in += 0.5f)
            {
                const auto point = toPoint(in, effect.getOutputLevel(in));
                if (in == lowest)
                    curve.startNewSubPath(point);
                else
                    curve.lineTo(point);
            }
            g.setColour(curveColour());
            strokeCurve(g, curve);

            const float inputDb = juce::Decibels::gainToDecibels(input, -120.0f);
            if (effect.isEnabled() && inputDb > lowest)
            {
                const float in = juce::jmin(0.0f, inputDb);
                const auto dot = juce::Rectangle<float>(8.0f, 8.0f).withCentre(
                    toPoint(in, juce::jmin(highestOutput, effect.applyReduction(in, reduction))));
                g.setColour(UiStyle::inset);
                g.fillEllipse(dot.expanded(2.0f));
                g.setColour(UiStyle::textBright);
                g.fillEllipse(dot);
            }
        }

        void paintMeter(juce::Graphics& g, juce::Rectangle<float> area)
        {
            g.setColour(UiStyle::textDim);
            g.drawText("Reduction", area.removeFromTop(13.0f), juce::Justification::centred);
            const float shown = effect.isEnabled() ? reduction : 0.0f;
            g.setColour(UiStyle::textNormal);
            g.drawText(juce::String(shown < 0.05f ? 0.0f : -shown, 1) + " dB", area.removeFromBottom(13.0f),
                       juce::Justification::centred);

            const auto bar = area.reduced(0.0f, 3.0f).withSizeKeepingCentre(12.0f, area.getHeight() - 6.0f);
            g.setColour(UiStyle::cardLight);
            g.fillRoundedRectangle(bar, 3.0f);
            const float height = bar.getHeight() * juce::jlimit(0.0f, 1.0f, shown / meterRange);
            if (height >= 1.0f)
            {
                g.setColour(UiStyle::accentText);
                g.fillRoundedRectangle(bar.withHeight(height), juce::jmin(3.0f, height * 0.5f));
            }
        }

        CompressorEffect& effect;
        float input = 0.0f, reduction = 0.0f;
    };
}

std::unique_ptr<juce::Component> CompressorEffect::createExtraEditor()
{
    return std::make_unique<CompressorView>(*this);
}

float CompressorEffect::getTargetReduction(float over, float slope)
{
    constexpr float knee = 6.0f;
    if (over > knee * 0.5f)
        return slope * over;
    if (over > -knee * 0.5f)
        return slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
    return 0.0f;
}

float CompressorEffect::getOutputLevel(float inputDb) const
{
    const float slope = 1.0f - 1.0f / juce::jmax(1.0f, ratio.get());
    return applyReduction(inputDb, getTargetReduction(inputDb - threshold.get(), slope));
}

float CompressorEffect::applyReduction(float inputDb, float reduction) const
{
    const float wet = mix.get() / 100.0f;
    const float gain = juce::Decibels::decibelsToGain(makeup.get() - reduction);
    return inputDb + juce::Decibels::gainToDecibels(1.0f - wet + wet * gain);
}

void CompressorEffect::prepareToPlay(double newSampleRate, int)
{
    sampleRate = newSampleRate;
    reset();
}

void CompressorEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled())
        return;

    const int channels = juce::jmin(2, buffer.getNumChannels());
    const float thresholdDb = threshold.get();
    const float slope = 1.0f - 1.0f / juce::jmax(1.0f, ratio.get());
    const float attackCoefficient = std::exp(-1.0f / (0.001f * attack.get() * (float) sampleRate));
    const float releaseCoefficient = std::exp(-1.0f / (0.001f * release.get() * (float) sampleRate));
    const float makeupGain = juce::Decibels::decibelsToGain(makeup.get());
    const float wet = mix.get() / 100.0f;
    inputPeak.push(buffer.getMagnitude(startSample, numSamples));
    float highestReduction = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        // Both channels share one detector, so the stereo image does not move.
        float peak = 0.0f;
        for (int c = 0; c < channels; ++c)
            peak = juce::jmax(peak, std::abs(buffer.getSample(c, startSample + i)));

        const float levelDb = juce::Decibels::gainToDecibels(peak, -120.0f);
        const float target = getTargetReduction(levelDb - thresholdDb, slope);

        const float coefficient = target > reductionDb ? attackCoefficient : releaseCoefficient;
        reductionDb = target + coefficient * (reductionDb - target);
        highestReduction = juce::jmax(highestReduction, reductionDb);

        const float gain = juce::Decibels::decibelsToGain(-reductionDb) * makeupGain;
        for (int c = 0; c < channels; ++c)
        {
            auto* data = buffer.getWritePointer(c, startSample);
            data[i] = data[i] * (1.0f - wet) + data[i] * gain * wet;
        }
    }

    reductionPeak.push(highestReduction);
}
