#include "TunerView.h"
#include "UiStyle.h"
#include <cmath>

namespace
{
    // Standard tuning, low to high
    struct GuitarString { const char* note; int octave; };
    constexpr GuitarString standardTuning[] = { { "E", 2 }, { "A", 2 }, { "D", 3 }, { "G", 3 }, { "B", 3 }, { "E", 4 } };

    juce::String tuneAdvice(const TunerComponent::Reading& r)
    {
        if (!r.hasPitch)
            return "Play one string";
        if (std::abs(r.cents) <= 5)
            return "In tune";
        return r.cents < 0 ? "Tune up" : "Tune down";
    }

    juce::Colour tuneColour(const TunerComponent::Reading& r)
    {
        if (!r.hasPitch)
            return UiStyle::textDim;
        return std::abs(r.cents) <= 5 ? UiStyle::good : (std::abs(r.cents) <= 20 ? UiStyle::warn : UiStyle::bad);
    }

    // A strip from -50 to +50 cents with a needle
    void drawCentsStrip(juce::Graphics& g, juce::Rectangle<float> area, float cents, bool active)
    {
        g.setColour(UiStyle::inset);
        g.fillRoundedRectangle(area, area.getHeight() * 0.25f);

        const auto xFor = [&](float c) { return area.getX() + area.getWidth() * (0.5f + c / 100.0f); };
        g.setColour(UiStyle::good.withAlpha(0.25f));
        g.fillRect(juce::Rectangle<float>(xFor(-5.0f), area.getY(), xFor(5.0f) - xFor(-5.0f), area.getHeight()));

        g.setColour(UiStyle::textDim);
        for (int c = -50; c <= 50; c += 10)
        {
            const float tick = c == 0 ? area.getHeight() * 0.6f : area.getHeight() * 0.25f;
            g.fillRect(juce::Rectangle<float>(xFor((float) c) - 0.75f, area.getBottom() - tick, 1.5f, tick));
        }

        if (!active)
            return;

        const float x = xFor(juce::jlimit(-50.0f, 50.0f, cents));
        g.setColour(std::abs(cents) <= 5.0f ? UiStyle::good : UiStyle::textBright);
        g.fillRoundedRectangle(juce::Rectangle<float>(x - 3.0f, area.getY() - 6.0f, 6.0f, area.getHeight() + 12.0f), 3.0f);
    }

    void setupBigButton(juce::TextButton& button)
    {
        button.setWantsKeyboardFocus(false);
        button.getProperties().set("large", true);
    }
}

//==============================================================================
TunerView::TunerView(const TunerComponent& t) : tuner(t)
{
    setupBigButton(closeButton);
    closeButton.setTooltip("Esc or T");
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible(closeButton);
    startTimerHz(30);
}

void TunerView::resized()
{
    closeButton.setBounds(getLocalBounds().removeFromTop(64).removeFromRight(140).reduced(16, 12));
}

void TunerView::mouseUp(const juce::MouseEvent&)
{
    if (onClose)
        onClose();
}

void TunerView::paint(juce::Graphics& g)
{
    g.fillAll(UiStyle::background);

    const auto& r = tuner.getReading();
    if (r.hasPitch)
        shownCents += 0.35f * ((float) r.cents - shownCents);

    auto area = getLocalBounds().reduced(40, 24);
    area.removeFromTop(40);
    const int h = area.getHeight();

    // The note, as large as the window allows
    auto noteArea = area.removeFromTop((int) (h * 0.46f));
    const auto colour = tuneColour(r);
    g.setColour(r.hasPitch ? UiStyle::textBright : UiStyle::textDim);
    g.setFont(UiStyle::makeFont((float) noteArea.getHeight() * 0.9f, true));
    const juce::String note = r.hasPitch ? r.note : "-";
    g.drawText(note, noteArea, juce::Justification::centred);
    if (r.hasPitch)
    {
        const int noteWidth = juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), note);
        g.setFont(UiStyle::makeFont((float) noteArea.getHeight() * 0.25f));
        g.setColour(UiStyle::textDim);
        g.drawText(juce::String(r.octave), noteArea.getCentreX() + noteWidth / 2 + 6, noteArea.getBottom() - (int) (noteArea.getHeight() * 0.45f),
                   200, (int) (noteArea.getHeight() * 0.3f), juce::Justification::centredLeft);
    }

    // What to do
    auto adviceArea = area.removeFromTop((int) (h * 0.12f));
    g.setColour(colour);
    g.setFont(UiStyle::makeFont((float) adviceArea.getHeight() * 0.75f, true));
    g.drawText(tuneAdvice(r), adviceArea, juce::Justification::centred);

    area.removeFromTop((int) (h * 0.04f));
    const int stripWidth = juce::jmin(area.getWidth(), 900);
    auto strip = area.removeFromTop(juce::jmax(28, (int) (h * 0.07f))).withSizeKeepingCentre(stripWidth, juce::jmax(28, (int) (h * 0.07f)));
    drawCentsStrip(g, strip.toFloat(), shownCents, r.hasPitch);

    auto numbers = area.removeFromTop(30).withSizeKeepingCentre(stripWidth, 30);
    g.setColour(UiStyle::textDim);
    g.setFont(UiStyle::makeFont(16.0f));
    g.drawText("-50", numbers, juce::Justification::centredLeft);
    g.drawText(r.hasPitch ? (r.cents > 0 ? "+" : "") + juce::String(r.cents) + " cents   " + juce::String(r.frequency, 1) + " Hz" : juce::String(),
               numbers, juce::Justification::centred);
    g.drawText("+50", numbers, juce::Justification::centredRight);

    // The six strings, the one being tuned lit
    area.removeFromTop((int) (h * 0.05f));
    auto strings = area.removeFromTop(juce::jmin(64, area.getHeight())).withSizeKeepingCentre(juce::jmin(stripWidth, 6 * 96), juce::jmin(64, area.getHeight()));
    const int cell = strings.getWidth() / 6;
    for (const auto& s : standardTuning)
    {
        auto box = strings.removeFromLeft(cell).reduced(6, 0).toFloat();
        const bool lit = r.hasPitch && r.note == s.note && r.octave == s.octave;
        g.setColour(lit ? colour : UiStyle::card);
        g.fillRoundedRectangle(box, 8.0f);
        g.setColour(lit ? colour : UiStyle::cardOutline);
        g.drawRoundedRectangle(box.reduced(0.5f), 8.0f, 1.0f);
        g.setColour(lit ? UiStyle::background : UiStyle::textNormal);
        g.setFont(UiStyle::makeFont(box.getHeight() * 0.42f, true));
        g.drawText(juce::String(s.note) + juce::String(s.octave), box, juce::Justification::centred);
    }
}
