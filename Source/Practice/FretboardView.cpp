#include "FretboardView.h"
#include "../UiStyle.h"

namespace
{
    constexpr float nameWidth = 40.0f, numberHeight = 24.0f;
}

void FretboardView::setMarks(std::vector<Mark> newMarks)
{
    marks = std::move(newMarks);
    repaint();
}

void FretboardView::setPlayedMidi(int midi)
{
    if (std::exchange(playedMidi, midi) != midi)
        repaint();
}

void FretboardView::setHighlightedString(int string)
{
    if (std::exchange(highlightedString, string) != string)
        repaint();
}

void FretboardView::setPosition(const Theory::Position* newPosition)
{
    position = newPosition != nullptr ? std::optional<Theory::Position>(*newPosition) : std::nullopt;
    repaint();
}

void FretboardView::setShownFrets(int firstFret, int lastFret)
{
    firstShown = firstFret;
    lastShown = lastFret;
    repaint();
}

void FretboardView::setNaming(Theory::Naming newNaming)
{
    naming = newNaming;
    repaint();
}

juce::Rectangle<float> FretboardView::cell(int string, int fret) const
{
    const float w = ((float) getWidth() - nameWidth) / (float) (lastShown - firstShown + 1);
    const float h = ((float) getHeight() - numberHeight) / (float) Theory::numStrings;
    return { nameWidth + w * (float) (fret - firstShown), h * (float) (Theory::numStrings - 1 - string), w, h };
}

void FretboardView::paint(juce::Graphics& g)
{
    const auto top = cell(Theory::numStrings - 1, juce::jmax(1, firstShown));
    const auto bottom = cell(0, lastShown);
    const juce::Rectangle<float> wood(top.getX(), top.getY(), bottom.getRight() - top.getX(), bottom.getBottom() - top.getY());

    g.setColour(UiStyle::inset);
    g.fillRoundedRectangle(wood, 4.0f);

    if (position)
    {
        g.setColour(UiStyle::accent.withAlpha(0.14f));
        for (int fret = firstShown; fret <= lastShown; ++fret)
            if (position->contains(fret))
                g.fillRect(cell(0, fret).withTop(wood.getY()));
    }

    // Inlays
    g.setColour(UiStyle::cardLight);
    const auto dot = [&](int fret, float y)
    {
        if (fret >= firstShown && fret <= lastShown)
            g.fillEllipse(juce::Rectangle<float>(12.0f, 12.0f).withCentre({ cell(0, fret).getCentreX(), wood.getY() + wood.getHeight() * y }));
    };
    for (int fret : { 3, 5, 7, 9, 15, 17, 19, 21 })
        dot(fret, 0.5f);
    for (int fret : { 12, 24 })
        for (float y : { 1.0f / 3.0f, 2.0f / 3.0f })
            dot(fret, y);

    // Frets, the nut thicker, and their numbers
    g.setFont(UiStyle::makeFont(12.5f));
    for (int fret = firstShown; fret <= lastShown; ++fret)
    {
        const auto c = cell(0, fret);
        g.setColour(fret == 0 ? UiStyle::textNormal : UiStyle::controlOutline);
        g.fillRect(juce::Rectangle<float>(c.getRight() - (fret == 0 ? 4.0f : 1.0f), wood.getY(), fret == 0 ? 4.0f : 2.0f, wood.getHeight()));
        g.setColour(UiStyle::textDim);
        g.drawText(juce::String(fret), c.withY(wood.getBottom()).withHeight(numberHeight), juce::Justification::centred);
    }

    for (int s = 0; s < Theory::numStrings; ++s)
    {
        const auto c = cell(s, firstShown);
        const bool lit = s == highlightedString;
        const float thickness = 3.4f - 0.45f * (float) s + (lit ? 1.5f : 0.0f);
        g.setColour(lit ? UiStyle::warn : UiStyle::lampOff);
        g.fillRect(juce::Rectangle<float>(c.getX(), c.getCentreY() - thickness * 0.5f, wood.getRight() - c.getX(), thickness));
        g.setColour(lit ? UiStyle::warn : UiStyle::textNormal);
        g.setFont(UiStyle::makeFont(15.0f, true));
        g.drawText(juce::String::fromUTF8(Theory::pitchName(Theory::openMidi[s], naming).c_str()),
                   juce::Rectangle<float>(0.0f, c.getY(), nameWidth - 6.0f, c.getHeight()), juce::Justification::centred);
    }

    const auto markArea = [&](int string, int fret)
    {
        const auto c = cell(string, fret);
        return c.withSizeKeepingCentre(juce::jmin(c.getWidth() - (c.getWidth() < 46.0f ? 3.0f : 6.0f), 46.0f), juce::jmin(c.getHeight() - 6.0f, 30.0f));
    };

    for (const auto& mark : marks)
    {
        if (mark.fret < firstShown || mark.fret > lastShown)
            continue;
        const auto area = markArea(mark.string, mark.fret);
        const float corner = area.getHeight() * 0.5f;
        auto fill = UiStyle::cardLight, text = UiStyle::textBright;
        switch (mark.style)
        {
            case Style::root:    fill = UiStyle::accent; text = UiStyle::onAccent; break;
            case Style::chord:   fill = UiStyle::accentText; text = UiStyle::background; break;
            case Style::tone:    break;
            case Style::faint:   fill = UiStyle::card; text = UiStyle::textDim; break;
            case Style::good:    fill = UiStyle::good; text = UiStyle::background; break;
            case Style::bad:     fill = UiStyle::bad; text = UiStyle::onAccent; break;
            case Style::mastery:
                fill = mark.amount < 0.5f ? UiStyle::bad.interpolatedWith(UiStyle::warn, mark.amount * 2.0f)
                                          : UiStyle::warn.interpolatedWith(UiStyle::good, mark.amount * 2.0f - 1.0f);
                text = UiStyle::background;
                break;
        }
        g.setColour(fill);
        g.fillRoundedRectangle(area, corner);
        if (mark.style == Style::tone || mark.style == Style::faint)
        {
            g.setColour(mark.style == Style::tone ? UiStyle::accentText : UiStyle::cardOutline);
            g.drawRoundedRectangle(area.reduced(0.5f), corner, 1.0f);
        }
        g.setColour(text);
        g.setFont(UiStyle::makeFont(14.0f, mark.style != Style::faint));
        // On a narrow fret, the two names of a black key go one above the other.
        if (area.getWidth() < 46.0f && mark.text.contains(" / "))
        {
            const auto box = area.toNearestInt().reduced(1);
            g.setFont(UiStyle::makeFont(11.0f, mark.style != Style::faint));
            g.drawFittedText(mark.text.upToFirstOccurrenceOf(" / ", false, false), box.withTrimmedBottom(box.getHeight() / 2), juce::Justification::centred, 1, 0.7f);
            g.drawFittedText(mark.text.fromFirstOccurrenceOf(" / ", false, false), box.withTrimmedTop(box.getHeight() / 2), juce::Justification::centred, 1, 0.7f);
        }
        else
            g.drawFittedText(mark.text, area.toNearestInt().reduced(3, 0), juce::Justification::centred, 1, 0.6f);
    }

    if (playedMidi >= 0)
    {
        g.setColour(UiStyle::warn);
        for (int s = 0; s < Theory::numStrings; ++s)
        {
            const int fret = playedMidi - Theory::openMidi[s];
            if (fret >= firstShown && fret <= lastShown)
            {
                const auto area = markArea(s, fret).expanded(2.0f);
                g.drawRoundedRectangle(area, area.getHeight() * 0.5f, 3.0f);
            }
        }
    }
}

void FretboardView::mouseUp(const juce::MouseEvent& e)
{
    if (onFretClicked)
        for (int s = 0; s < Theory::numStrings; ++s)
            for (int f = firstShown; f <= lastShown; ++f)
                if (cell(s, f).contains(e.position))
                {
                    onFretClicked(s, f);
                    return;
                }
}
