#pragma once

#include "EffectBase.h"
#include "EffectDsp.h"
#include "../UiStyle.h"
#include <functional>

// Pictures shown next to the knobs of an effect. They redraw only when a setting
// or a live value changed, and are always destroyed before their effect.
class EffectVisual : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit EffectVisual(const EffectBase& e) : base(e) { startTimerHz(30); }

    void paint(juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(UiStyle::inset);
        g.fillRoundedRectangle(area, 6.0f);
        g.setColour(UiStyle::cardOutline);
        g.drawRoundedRectangle(area, 6.0f, 1.0f);

        g.reduceClipRegion(getLocalBounds().reduced(1));
        g.setFont(UiStyle::makeFont(11.0f));
        paintPlot(g, getLocalBounds().toFloat().reduced(6.0f, 5.0f));
    }

protected:
    virtual void paintPlot(juce::Graphics& g, juce::Rectangle<float> area) = 0;

    // Read the live values here. Return true when the picture must be redrawn.
    virtual bool updateLive() { return false; }

    // The falling peak used by every meter of the app
    static bool follow(PeakHold& source, float& shown)
    {
        const float next = juce::jmax(source.take(), shown * 0.82f);
        const bool changed = std::abs(next - shown) > 0.0002f;
        shown = changed || next > 0.0002f ? next : 0.0f;
        return changed;
    }

    juce::Colour curveColour() const { return base.isEnabled() ? UiStyle::accentText : UiStyle::lampOff; }

    static void strokeCurve(juce::Graphics& g, const juce::Path& path, float thickness = 2.0f)
    {
        g.strokePath(path, juce::PathStrokeType(thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const EffectBase& base;

private:
    void timerCallback() override
    {
        if (!isShowing())
            return;

        bool changed = updateLive();
        settings.resize(base.getParameters().size() + 1, -1.0e9f);
        for (size_t i = 0; i < settings.size(); ++i)
        {
            const float value = i == 0 ? (base.isEnabled() ? 1.0f : 0.0f) : base.getParameters()[i - 1]->get();
            changed = changed || value != settings[i];
            settings[i] = value;
        }
        if (changed)
            repaint();
    }

    std::vector<float> settings;
};

// How loud each frequency comes out, 20 Hz to 20 kHz
class FrequencyResponseView : public EffectVisual
{
public:
    struct Response { std::vector<BiquadCoefficients> filters; float gainDb = 0.0f; };

    // The curve is drawn for this rate, whatever the sound card uses: the difference is not visible.
    static constexpr float displayRate = 48000.0f;

    FrequencyResponseView(const EffectBase& e, float decibelRange, std::function<Response()> source)
        : EffectVisual(e), range(decibelRange), getResponse(std::move(source))
    {
        setTooltip("Level of each frequency, with the current settings");
    }

private:
    void paintPlot(juce::Graphics& g, juce::Rectangle<float> area) override
    {
        const auto labels = area.removeFromBottom(12.0f);
        const auto scale = area.removeFromLeft(24.0f);
        const auto toX = [&](float hz) { return area.getX() + area.getWidth() * std::log10(hz / 20.0f) / 3.0f; };
        const auto toY = [&](float db) { return juce::jmap(db, range, -range, area.getY(), area.getBottom()); };

        const std::pair<float, const char*> ticks[] = { { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" } };
        for (const auto& tick : ticks)
        {
            const float x = toX(tick.first);
            g.setColour(UiStyle::cardOutline.withAlpha(0.6f));
            g.fillRect(x, area.getY(), 1.0f, area.getHeight());
            g.setColour(UiStyle::textDim);
            g.drawText(tick.second, juce::Rectangle<float>(30.0f, labels.getHeight()).withCentre({ x, labels.getCentreY() }),
                       juce::Justification::centred);
        }

        const float half = range * 0.5f;
        for (const float db : { half, 0.0f, -half })
        {
            g.setColour(UiStyle::cardOutline.withAlpha(db == 0.0f ? 1.0f : 0.6f));
            g.fillRect(area.getX(), toY(db), area.getWidth(), 1.0f);
            g.setColour(UiStyle::textDim);
            g.drawText((db > 0.0f ? "+" : "") + juce::String(juce::roundToInt(db)),
                       scale.withHeight(12.0f).withCentre({ scale.getCentreX(), toY(db) }), juce::Justification::centredLeft);
        }

        const auto response = getResponse();
        juce::Path curve;
        for (float x = area.getX(); x <= area.getRight(); x += 1.0f)
        {
            const float hz = 20.0f * std::pow(1000.0f, (x - area.getX()) / area.getWidth());
            float db = response.gainDb;
            for (const auto& filter : response.filters)
                db += biquadDecibels(filter, hz, displayRate);

            const float y = toY(juce::jlimit(-range * 2.0f, range * 2.0f, db));
            if (x == area.getX())
                curve.startNewSubPath(x, y);
            else
                curve.lineTo(x, y);
        }
        g.reduceClipRegion(area.toNearestInt());
        g.setColour(curveColour());
        strokeCurve(g, curve);
    }

    float range;
    std::function<Response()> getResponse;
};

// What a clipping pedal does to the wave: input left to right, output bottom to top.
// The thick part is what the current playing level uses.
class ClippingCurveView : public EffectVisual
{
public:
    ClippingCurveView(const EffectBase& e, PeakHold& input, float highestOutput, std::function<float(float)> function)
        : EffectVisual(e), inputPeak(input), outputRange(highestOutput), shape(std::move(function))
    {
        inputPeak.take();
        setTooltip("Input (left to right) against output (up). The thick part is what you are playing now.");
    }

private:
    bool updateLive() override { return follow(inputPeak, shownPeak); }

    void paintPlot(juce::Graphics& g, juce::Rectangle<float> area) override
    {
        g.setColour(UiStyle::cardOutline);
        g.fillRect(area.getX(), area.getCentreY(), area.getWidth(), 1.0f);
        g.fillRect(area.getCentreX(), area.getY(), 1.0f, area.getHeight());
        g.setColour(UiStyle::textDim);
        g.drawText("In", area.withTrimmedTop(area.getHeight() * 0.5f + 2.0f).withHeight(12.0f), juce::Justification::centredRight);
        g.drawText("Out", area.withTrimmedLeft(area.getWidth() * 0.5f + 5.0f).withHeight(12.0f), juce::Justification::centredLeft);

        const auto makeCurve = [&](float limit)
        {
            juce::Path path;
            constexpr int steps = 256;
            for (int i = 0; i <= steps; ++i)
            {
                const float in = limit * (2.0f * (float) i / (float) steps - 1.0f);
                const float x = area.getCentreX() + in * area.getWidth() * 0.5f;
                const float y = area.getCentreY() - shape(in) / outputRange * area.getHeight() * 0.5f;
                if (i == 0)
                    path.startNewSubPath(x, y);
                else
                    path.lineTo(x, y);
            }
            return path;
        };

        g.setColour(curveColour());
        strokeCurve(g, makeCurve(1.0f), 1.5f);
        if (base.isEnabled() && shownPeak > 0.001f)
            strokeCurve(g, makeCurve(juce::jmin(1.0f, shownPeak)), 4.0f);
    }

    PeakHold& inputPeak;
    float outputRange;
    std::function<float(float)> shape;
    float shownPeak = 0.0f;
};
