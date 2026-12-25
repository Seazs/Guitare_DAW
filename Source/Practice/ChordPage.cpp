#include "ChordPage.h"

ChordPage::ChordPage()
{
    clearButton.onClick = [this] { list.clear(); listChanged(); };
    useButton.setTooltip("Opens Jam with these chords, one bar each. They replace the grid.");
    useButton.onClick = [this]
    {
        juce::StringArray chords;
        for (const auto& chord : list)
            chords.add(text(chord.typedName(naming)));
        if (onUseInJam)
            onUseInJam(chords.joinIntoString(" "));
    };
    for (auto* button : { &clearButton, &useButton })
    {
        button->setWantsKeyboardFocus(false);
        addAndMakeVisible(button);
    }
    board.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(board);
    listChanged();
}

void ChordPage::setNaming(Theory::Naming newNaming)
{
    naming = newNaming;
    board.setNaming(naming);
    updateBoard();
}

void ChordPage::startListening()
{
    detector.reset();
    lastPitches.clear();
    steadyCount = 0;
    named = false;
}

void ChordPage::listen(const std::vector<float>& samples, double sampleRate)
{
    detector.setSampleRate(sampleRate);
    if (samples.empty())
        return;     // The sound card is stopped
    detector.push(samples.data(), (int) samples.size());

    if (std::exchange(stroke, detector.getStrokes()) != detector.getStrokes())
    {
        named = false;
        steadyCount = 0;
        lastPitches.clear();
    }
    if (named)
        return;

    auto notes = detector.detect();
    if (!notes || notes->empty())
        return;     // The last chord stays on screen

    std::vector<int> pitches;
    for (const auto& note : *notes)
        pitches.push_back(note.midi);
    steadyCount = pitches == lastPitches ? steadyCount + 1 : 1;
    lastPitches = std::move(pitches);
    if (steadyCount == 3)
        hear(std::move(*notes));
}

void ChordPage::hear(std::vector<Theory::HeardNote> notes)
{
    names = Theory::nameHeard(notes);
    heard = std::move(notes);
    if (!names.empty())
    {
        named = true;
        auto chord = names.front();
        const int low = heard.front().midi;
        if (low > chord.lowestMidi() && low <= Theory::midiAt(0, Theory::numFrets))
            chord.low = low;        // Played higher than its first place: Jam plays it there too
        if ((int) list.size() < maxChords && (list.empty() || !Theory::sameChord(list.back(), chord)))
        {
            list.push_back(chord);
            listChanged();
        }
    }
    updateBoard();
}

void ChordPage::listChanged()
{
    clearButton.setEnabled(!list.empty());
    useButton.setEnabled(!list.empty());
    repaint();
}

void ChordPage::updateBoard()
{
    std::vector<FretboardView::Mark> marks;
    using Style = FretboardView::Style;
    for (int s = 0; s < Theory::numStrings; ++s)
        for (int f = 0; f <= Theory::numFrets; ++f)
        {
            const int midi = Theory::midiAt(s, f);
            if (!names.empty())
            {
                const auto& chord = names.front();
                const auto& shape = chord.kind().shape;
                const int degree = Theory::findDegree(shape, chord.pitch(), midi);
                if (degree >= 0)
                    marks.push_back({ s, f, degree == 0 ? Style::root : Style::chord,
                                      text(Theory::noteName(Theory::spell(chord.root, shape.degrees[(size_t) degree]), naming)) });
            }
            else if (std::any_of(heard.begin(), heard.end(), [midi](const auto& n) { return Theory::mod12(n.midi - midi) == 0; }))
                marks.push_back({ s, f, Style::chord, text(Theory::pitchName(midi, naming)) });
        }
    board.setMarks(std::move(marks));
    board.setPlayedMidi(names.empty() ? -1 : heard.front().midi);
    repaint();
}

void ChordPage::mouseUp(const juce::MouseEvent& e)
{
    for (int i = 0; i < (int) list.size(); ++i)
        if (chipArea(i).contains(e.getPosition()))
        {
            list.erase(list.begin() + i);
            listChanged();
            return;
        }
}

// E5 on the open string and at fret 12 have the same name: the lowest note tells them apart.
juce::String ChordPage::whereText() const
{
    juce::StringArray places;
    for (const auto& place : Theory::bassPlaces(heard))
        places.add("fret " + juce::String(place.fret) + " on " + (place.string == 0 ? "low " : place.string == Theory::numStrings - 1 ? "high " : "")
                   + text(Theory::pitchName(Theory::openMidi[place.string], naming)));
    const int midi = heard.front().midi;
    return "Lowest note, ringed: " + text(Theory::pitchName(midi, naming)) + ", octave " + juce::String(midi / 12 - 1)
         + (places.isEmpty() ? juce::String() : "\n" + places.joinIntoString(" or "));
}

//==============================================================================
juce::Rectangle<int> ChordPage::chipArea(int index) const
{
    constexpr int perRow = maxChords / 2;
    const int width = juce::jmin(110, chipsArea.getWidth() / perRow), height = chipsArea.getHeight() / 2;
    return juce::Rectangle<int>(chipsArea.getX() + index % perRow * width, chipsArea.getY() + index / perRow * height, width, height)
        .withTrimmedRight(6).withTrimmedBottom(6);
}

void ChordPage::paint(juce::Graphics& g)
{
    for (const auto& area : { listArea, boardArea, infoArea })
        UiStyle::drawCard(g, area);

    if (list.empty())
    {
        g.setColour(UiStyle::textDim);
        g.setFont(UiStyle::makeFont(14.0f));
        g.drawFittedText("The chords you play are listed here, to jam over them.", chipsArea, juce::Justification::centredLeft, 2);
    }
    for (int i = 0; i < (int) list.size(); ++i)
    {
        const auto chip = chipArea(i);
        g.setColour(UiStyle::inset);
        g.fillRoundedRectangle(chip.toFloat(), 5.0f);
        g.setColour(UiStyle::textBright);
        g.setFont(UiStyle::makeFont(15.0f, true));
        g.drawFittedText(text(list[(size_t) i].typedName(naming)), chip.reduced(4, 0), juce::Justification::centred, 1, 0.6f);
    }

    auto area = infoArea.reduced(20, 14);
    auto title = area.removeFromTop(52);
    auto line = area.removeFromTop(24);
    juce::String name, detail;
    if (heard.empty())
    {
        name = "Play a chord";
        detail = "Strum once and let it ring. The guitar must be in tune.";
    }
    else if (!names.empty())
    {
        name = text(names.front().name(naming));
        juce::StringArray others;
        for (size_t i = 1; i < juce::jmin<size_t>(4, names.size()); ++i)
            others.add(text(names[i].name(naming)));
        detail = names.front().kind().shape.degrees.size() == 2 ? "Power chord: neither major nor minor." : "";
        if (!others.isEmpty())
            detail << (detail.isEmpty() ? "" : " ") << "Other names: " << others.joinIntoString(", ");
    }
    else
    {
        juce::StringArray notes;
        for (const auto& note : heard)
            notes.addIfNotAlreadyThere(text(Theory::pitchName(note.midi, naming)));
        name = notes.joinIntoString("   ");
        detail = notes.size() == 1 ? "One note only. A chord needs at least two." : "These notes make no chord that I know. Strum again to be sure.";
    }
    g.setColour(heard.empty() ? UiStyle::textDim : UiStyle::textBright);
    g.setFont(UiStyle::makeFont(names.empty() ? 26.0f : 42.0f, true));
    g.drawFittedText(name, title, juce::Justification::centredLeft, 1, 0.6f);
    g.setColour(UiStyle::textNormal);
    g.setFont(UiStyle::makeFont(14.0f));
    g.drawFittedText(detail, line, juce::Justification::centredLeft, 1, 0.7f);
    if (names.empty())
        return;

    area.removeFromTop(8);
    auto row = area.removeFromTop(juce::jmin(50, area.getHeight()));
    const auto& chord = names.front();
    for (const auto& degree : chord.kind().shape.degrees)
    {
        const auto box = row.removeFromLeft(72).withTrimmedRight(8);
        const bool isRoot = degree.semitones == 0;
        const bool played = std::any_of(heard.begin(), heard.end(), [&](const auto& n)
            { return Theory::mod12(n.midi - chord.pitch() - degree.semitones) == 0; });
        g.setColour(isRoot ? UiStyle::accent : UiStyle::cardLight);
        g.fillRoundedRectangle(box.toFloat(), 6.0f);
        g.setColour(isRoot ? UiStyle::onAccent : played ? UiStyle::textBright : UiStyle::textDim);
        g.setFont(UiStyle::makeFont(17.0f, true));
        g.drawText(text(Theory::noteName(Theory::spell(chord.root, degree), naming)), box.withTrimmedBottom(box.getHeight() * 2 / 5),
                   juce::Justification::centred);
        g.setColour(isRoot ? UiStyle::onAccent : UiStyle::textDim);
        g.setFont(UiStyle::makeFont(12.0f));
        g.drawText(text(Theory::degreeName(degree)) + (played ? "" : " not heard"), box.withTrimmedTop(box.getHeight() * 3 / 5),
                   juce::Justification::centred);
    }

    g.setColour(UiStyle::textNormal);
    g.setFont(UiStyle::makeFont(14.0f));
    g.drawFittedText(whereText(), row.withTrimmedLeft(12), juce::Justification::centredLeft, 2, 0.7f);
}

void ChordPage::resized()
{
    auto area = getLocalBounds();
    listArea = area.removeFromTop(90);
    area.removeFromTop(10);
    infoArea = area.removeFromBottom(juce::jlimit(170, 210, area.getHeight() / 3));
    area.removeFromBottom(10);
    boardArea = area.withHeight(juce::jmin(area.getHeight(), 420));
    infoArea.setY(boardArea.getBottom() + 10);
    board.setBounds(boardArea.reduced(10, 10));

    chipsArea = listArea.reduced(14, 10);
    auto buttons = chipsArea.removeFromRight(110).withTrimmedLeft(10);
    useButton.setBounds(buttons.removeFromTop(31));
    buttons.removeFromTop(8);
    clearButton.setBounds(buttons.removeFromTop(31));
}
