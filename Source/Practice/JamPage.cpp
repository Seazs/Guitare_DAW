#include "JamPage.h"
#include "../UiStyle.h"

namespace
{
    struct Example { const char* name; const char* grid; int style; double bpm; };
    constexpr Example examples[]
    {
        { "Pop, minor", "Am F C G", BackingBand::rock, 100.0 },
        { "Pop, major", "C G Am F", BackingBand::rock, 100.0 },
        { "Ballad", "G D/F# Em C", BackingBand::ballad, 72.0 },
        { "Blues in A", "A7 D7 A7 A7 D7 D7 A7 A7 E7 D7 A7 E7", BackingBand::shuffle, 90.0 },
        { "Minor blues", "Am7 Am7 Am7 Am7 Dm7 Dm7 Am7 Am7 E7 Dm7 Am7 E7", BackingBand::shuffle, 80.0 },
        { "Andalusian", "Am G F E", BackingBand::rock, 95.0 },
        { "Jazz II V I", "Dm7 | G7 | Cmaj7 | %", BackingBand::shuffle, 110.0 },
        { "Bossa", "Am7 | Dm7 G7 | Cmaj7 | Bm7b5 E7", BackingBand::bossa, 120.0 },
    };

    enum ScaleChoice { keyScaleId = 1, pentatonicId, chordOnlyId };
}

JamPage::JamPage(TempoClock& c, BackingBand& b) : clock(c), band(b)
{
    songBox.setTextWhenNothingSelected("Examples");
    for (int i = 0; i < (int) std::size(examples); ++i)
        songBox.addItem(examples[i].name, i + 1);
    songBox.setTooltip("Fills in a grid, a style and a tempo");
    songBox.onChange = [this]
    {
        const int index = songBox.getSelectedId() - 1;
        if (index < 0)
            return;
        keyBox.setSelectedId(1, juce::dontSendNotification);
        gridEditor.setText(examples[index].grid, false);
        styleBox.setSelectedId(examples[index].style + 1);
        if (!isTempoLocked || !isTempoLocked())
            clock.setBpm(examples[index].bpm);
        readGrid();
    };

    gridEditor.setFont(UiStyle::makeFont(16.0f));
    gridEditor.setIndents(8, 6);
    gridEditor.setTooltip("One chord per bar: Am F C G. For several chords in a bar, use bar lines: Am | F G | C. % repeats the last chord. E5@12 plays E5 at fret 12.");
    gridEditor.onTextChange = [this] { readGrid(); };
    gridEditor.onReturnKey = gridEditor.onEscapeKey = [this] { UiStyle::giveKeyboardBack(gridEditor); };
    addAndMakeVisible(gridEditor);

    for (const char* name : { "Rock", "Ballad", "Shuffle", "Bossa" })
        styleBox.addItem(name, styleBox.getNumItems() + 1);
    styleBox.onChange = [this] { band.style.store(styleBox.getSelectedId() - 1); };

    keyBox.onChange = [this] { updateKey(); };
    keyBox.setTooltip("The key is worked out from the chords. Choose another one if it is wrong.");
    scaleBox.addItem("Scale of the key", keyScaleId);
    scaleBox.addItem("Pentatonic", pentatonicId);
    scaleBox.addItem("Chord notes only", chordOnlyId);
    scaleBox.onChange = [this] { updateKey(); };
    positionBox.setTooltip("Stay in one hand position");
    positionBox.onChange = [this] { positionId = juce::jmax(1, positionBox.getSelectedId()); updateBoard(); };

    for (auto* box : { &songBox, &styleBox, &keyBox, &scaleBox, &positionBox })
    {
        box->setWantsKeyboardFocus(false);
        addAndMakeVisible(box);
    }

    placeBox.setTooltip("Where the band plays this chord: the fret of its lowest note on the low E string");
    placeBox.setWantsKeyboardFocus(false);
    placeBox.onChange = [this] { placeChosen(); };
    addAndMakeVisible(placeBox);

    for (int part = 0; part < BackingBand::numParts; ++part)
    {
        auto& button = partButtons[part];
        button.setClickingTogglesState(true);
        button.setWantsKeyboardFocus(false);
        button.onClick = [this, part] { band.partOn[(size_t) part].store(partButtons[part].getToggleState()); };
        addAndMakeVisible(button);
    }

    levelSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    levelSlider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    levelSlider.setRange(0.0, 1.0);
    levelSlider.setTooltip("Level of the band");
    levelSlider.setWantsKeyboardFocus(false);
    levelSlider.onValueChange = [this] { band.level.store((float) levelSlider.getValue()); };
    addAndMakeVisible(levelSlider);

    playButton.setWantsKeyboardFocus(false);
    playButton.setTooltip("Counts in, then plays the grid in a loop. The tempo is set at the top of the window. The looper does not record the band.");
    playButton.onClick = [this] { togglePlay(); };
    addAndMakeVisible(playButton);

    board.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(board);

    loadFrom(juce::XmlElement("PRACTICE"));
}

void JamPage::loadFrom(const juce::XmlElement& xml)
{
    gridEditor.setText(xml.getStringAttribute("grid", examples[0].grid), false);
    styleBox.setSelectedId(juce::jlimit(1, (int) BackingBand::numStyles, xml.getIntAttribute("style", 1)), juce::dontSendNotification);
    band.style.store(styleBox.getSelectedId() - 1);
    scaleBox.setSelectedId(juce::jlimit(1, 3, xml.getIntAttribute("jamScale", keyScaleId)), juce::dontSendNotification);
    positionId = juce::jlimit(1, 6, xml.getIntAttribute("jamPosition", 1));
    levelSlider.setValue(juce::jlimit(0.0, 1.0, xml.getDoubleAttribute("bandLevel", 0.4)), juce::dontSendNotification);
    band.level.store((float) levelSlider.getValue());

    const int parts = xml.getIntAttribute("bandParts", 7);
    for (int part = 0; part < BackingBand::numParts; ++part)
    {
        partButtons[part].setToggleState((parts & (1 << part)) != 0, juce::dontSendNotification);
        band.partOn[(size_t) part].store((parts & (1 << part)) != 0);
    }

    setNaming(naming);      // Fills the key box
    keyBox.setSelectedId(juce::jlimit(1, 25, xml.getIntAttribute("key", 1)), juce::dontSendNotification);
    readGrid();
}

void JamPage::saveTo(juce::XmlElement& xml) const
{
    xml.setAttribute("grid", gridEditor.getText());
    xml.setAttribute("style", styleBox.getSelectedId());
    xml.setAttribute("key", keyBox.getSelectedId());
    xml.setAttribute("jamScale", scaleBox.getSelectedId());
    xml.setAttribute("jamPosition", positionId);
    xml.setAttribute("bandLevel", levelSlider.getValue());
    int parts = 0;
    for (int part = 0; part < BackingBand::numParts; ++part)
        parts |= partButtons[part].getToggleState() ? 1 << part : 0;
    xml.setAttribute("bandParts", parts);
}

void JamPage::setNaming(Theory::Naming newNaming)
{
    naming = newNaming;
    board.setNaming(naming);

    const int id = juce::jmax(1, keyBox.getSelectedId());
    keyBox.clear(juce::dontSendNotification);
    keyBox.addItem("Key: auto", 1);
    for (const bool minor : { false, true })
        for (int pitch = 0; pitch < 12; ++pitch)
            keyBox.addItem(text(Theory::noteName(Theory::chooseRoot(pitch, Theory::shapeNamed(minor ? "Natural minor" : "Major")), naming))
                               + (minor ? " minor" : " major"), 2 + pitch + (minor ? 12 : 0));
    keyBox.setSelectedId(id, juce::dontSendNotification);
    updateKey();
}

void JamPage::setGrid(const juce::String& chords)
{
    keyBox.setSelectedId(1, juce::dontSendNotification);
    gridEditor.setText(chords, false);
    span = 0;
    readGrid();
}

void JamPage::readGrid()
{
    // The box names the example in the text field, until the text is changed.
    int example = 0;
    for (int i = 0; i < (int) std::size(examples); ++i)
        if (gridEditor.getText().trim() == examples[i].grid)
            example = i + 1;
    songBox.setSelectedId(example, juce::dontSendNotification);

    auto parsed = Theory::parseGrid(gridEditor.getText().toStdString());
    error = text(parsed.error);
    updateEditorColours();
    if (error.isEmpty())        // Otherwise the last good grid goes on
    {
        grid = std::move(parsed);
        band.setGrid(grid);
        span = juce::jlimit(0, (int) grid.spans.size() - 1, span);
    }
    updateKey();
}

void JamPage::updateEditorColours()
{
    gridEditor.setColour(juce::TextEditor::outlineColourId, error.isEmpty() ? UiStyle::controlOutline : UiStyle::bad);
    gridEditor.applyColourToAllText(UiStyle::textBright);     // The text keeps the colour of the old theme otherwise
    gridEditor.repaint();
}

const Theory::Shape* JamPage::neckScale() const
{
    switch (scaleBox.getSelectedId())
    {
        case chordOnlyId:  return nullptr;
        case pentatonicId: return &Theory::keyPentatonic(key);
        default:           return &Theory::keyScale(key);
    }
}

void JamPage::updateKey()
{
    const int chosen = keyBox.getSelectedId() - 2;
    key = chosen < 0 ? Theory::findKey(grid) : Theory::makeKey(grid, chosen % 12, chosen >= 12);

    positionBox.clear(juce::dontSendNotification);
    positionBox.addItem("Whole neck", 1);
    int id = 2;
    for (const auto& p : Theory::positions(key.pitch(), Theory::keyScale(key)))
        positionBox.addItem("Frets " + juce::String(p.firstFret) + "-" + juce::String(p.lastFret), id++);
    positionBox.setSelectedId(positionId, juce::dontSendNotification);
    updateBoard();
}

void JamPage::updateBoard()
{
    std::vector<FretboardView::Mark> marks;
    using Style = FretboardView::Style;

    Theory::Position position { ' ', 0, Theory::numFrets };
    if (positionId > 1)
        position = Theory::positions(key.pitch(), Theory::keyScale(key))[(size_t) positionId - 2];
    board.setPosition(positionId > 1 ? &position : nullptr);

    if (juce::isPositiveAndBelow(span, (int) grid.spans.size()))
    {
        const auto notes = Theory::notesOver(grid.spans[(size_t) span].chord, key, neckScale());
        for (int s = 0; s < Theory::numStrings; ++s)
            for (int f = 0; f <= Theory::numFrets; ++f)
            {
                if (!position.contains(f))
                    continue;
                const auto& note = notes[(size_t) Theory::mod12(Theory::midiAt(s, f))];
                if (note.strength > 0)
                    marks.push_back({ s, f, note.strength == 3 ? Style::root : note.strength == 2 ? Style::chord : Style::faint,
                                      text(Theory::noteName(note.note, naming)) });
            }
    }
    board.setMarks(std::move(marks));
    updatePlaceBox();
    repaint();
}

void JamPage::updatePlaceBox()
{
    placeBox.clear(juce::dontSendNotification);
    placeBox.setVisible(!band.isPlaying() && error.isEmpty() && juce::isPositiveAndBelow(span, (int) grid.spans.size()));
    if (!placeBox.isVisible())
        return;
    const auto& chord = grid.spans[(size_t) span].chord;
    const auto lowString = " on low " + text(Theory::noteName({ 2, 0 }, naming));
    // Without a chosen place a power chord is played at the lowest one; the others are
    // arranged to follow each other smoothly.
    if (!chord.isPowerChord())
        placeBox.addItem("Place: auto", 1);
    for (int midi = chord.lowestMidi(); midi <= Theory::midiAt(0, Theory::numFrets); midi += 12)
        placeBox.addItem("Fret " + juce::String(midi - Theory::openMidi[0]) + lowString, midi);
    placeBox.setSelectedId(chord.low > 0 ? chord.low : chord.isPowerChord() ? chord.lowestMidi() : 1, juce::dontSendNotification);
}

void JamPage::placeChosen()
{
    if (!juce::isPositiveAndBelow(span, (int) grid.spans.size()))
        return;
    auto& chord = grid.spans[(size_t) span].chord;
    const int id = placeBox.getSelectedId();
    chord.low = id <= 1 || (chord.isPowerChord() && id == chord.lowestMidi()) ? 0 : id;
    gridEditor.setText(text(Theory::gridText(grid, naming)), false);
    readGrid();
}

void JamPage::setPlayedMidi(int midi)
{
    if (std::exchange(playedMidi, midi) == midi)
        return;
    board.setPlayedMidi(midi);
    repaint(infoArea);
}

void JamPage::togglePlay()
{
    UiStyle::giveKeyboardBack(gridEditor);
    if (band.isPlaying())
    {
        band.stop();
    }
    else
    {
        clock.setPlaying(true);
        band.start();
    }
    timerCallback();
}

//==============================================================================
void JamPage::updateTimer()
{
    if (isShowing())
        startTimerHz(30);
    else
        stopTimer();
}

void JamPage::timerCallback()
{
    playButton.setButtonText(band.isPlaying() ? "Stop" : "Play");
    playButton.setToggleState(band.isPlaying(), juce::dontSendNotification);

    if (placeBox.isVisible() == band.isPlaying())
        updatePlaceBox();       // The word "Next" takes its place

    const int now = band.isPlaying() ? band.getBeat() : (int) BackingBand::stopped;
    if (now == beat)
        return;
    beat = now;
    const int playing = beat == BackingBand::countingIn ? 0 : grid.spanAt(beat);
    if (playing >= 0 && playing != span)
    {
        span = playing;
        updateBoard();
    }
    repaint(infoArea);
}

void JamPage::mouseUp(const juce::MouseEvent& e)
{
    UiStyle::giveKeyboardBack(gridEditor);
    if (band.isPlaying())
        return;
    for (int bar = 0; bar < grid.bars; ++bar)
    {
        const auto area = barArea(bar);
        if (!area.contains(e.getPosition()))
            continue;
        const int clicked = grid.spanAt(bar * Theory::beatsPerBar
                                        + juce::jlimit(0, 3, (e.x - area.getX()) * Theory::beatsPerBar / juce::jmax(1, area.getWidth())));
        if (clicked >= 0)
        {
            span = clicked;
            updateBoard();
        }
        return;
    }
}

//==============================================================================
juce::Rectangle<int> JamPage::barArea(int bar) const
{
    const int perRow = grid.bars <= 16 ? 4 : 8;
    const int rows = juce::jmax(1, (grid.bars + perRow - 1) / perRow);
    const int height = juce::jmin(60, gridArea.getHeight() / rows), width = gridArea.getWidth() / perRow;
    return juce::Rectangle<int>(gridArea.getX() + (bar % perRow) * width, gridArea.getY() + (bar / perRow) * height, width, height)
        .withTrimmedRight(4).withTrimmedBottom(4);
}

void JamPage::paint(juce::Graphics& g)
{
    UiStyle::drawCard(g, controlArea);
    UiStyle::drawCard(g, boardArea);
    UiStyle::drawCard(g, infoArea);
    paintGrid(g);
    paintChord(g, infoArea.reduced(16, 12).withLeft(gridArea.getRight() + 16));
}

void JamPage::paintGrid(juce::Graphics& g) const
{
    auto title = infoArea.reduced(16, 12).removeFromTop(22);
    g.setFont(UiStyle::makeFont(15.0f, true));
    if (error.isNotEmpty())
    {
        g.setColour(UiStyle::bad);
        g.drawText(error, title, juce::Justification::centredLeft);
    }
    else
    {
        g.setColour(UiStyle::textBright);
        g.drawText("Key: " + text(Theory::noteName(key.root, naming)) + (key.blues ? " blues" : key.minor ? " minor" : " major"),
                   title, juce::Justification::centredLeft);
    }

    for (int bar = 0; bar < grid.bars; ++bar)
    {
        const auto area = barArea(bar);
        g.setColour(UiStyle::inset);
        g.fillRoundedRectangle(area.toFloat(), 5.0f);

        const int barStart = bar * Theory::beatsPerBar;
        for (size_t i = 0; i < grid.spans.size(); ++i)
        {
            const auto& s = grid.spans[i];
            if (s.start < barStart || s.start >= barStart + Theory::beatsPerBar)
                continue;
            const auto cell = area.withLeft(area.getX() + area.getWidth() * (s.start - barStart) / Theory::beatsPerBar)
                                  .withWidth(area.getWidth() * s.beats / Theory::beatsPerBar);
            const bool shown = (int) i == span;
            if (shown)
            {
                g.setColour(UiStyle::accent);
                g.fillRoundedRectangle(cell.toFloat(), 5.0f);
            }
            const bool twoLines = cell.getHeight() >= 34;
            auto words = cell.reduced(3, twoLines ? 4 : 0);
            if (twoLines)
            {
                g.setColour(shown ? UiStyle::onAccent : UiStyle::textDim);
                g.setFont(UiStyle::makeFont(12.0f));
                g.drawFittedText(text(Theory::romanNumeral(s.chord, key))
                                     + (s.chord.low > 0 ? "  fret " + juce::String(s.chord.low - Theory::openMidi[0]) : juce::String()), words.removeFromBottom(words.getHeight() * 2 / 5),
                                 juce::Justification::centred, 1, 0.6f);
            }
            g.setColour(shown ? UiStyle::onAccent : UiStyle::textBright);
            g.setFont(UiStyle::makeFont(juce::jmin(17.0f, (float) words.getHeight() * 0.9f), true));
            g.drawFittedText(text(s.chord.name(naming)), words, juce::Justification::centred, 1, 0.5f);
        }

        // Where the band is in the bar
        if (beat >= barStart && beat < barStart + Theory::beatsPerBar)
        {
            g.setColour(UiStyle::warn);
            const int width = area.getWidth() / Theory::beatsPerBar;
            g.fillRect(area.getX() + (beat - barStart) * width + 2, area.getBottom() - 3, width - 4, 3);
        }
    }
}

void JamPage::paintChord(juce::Graphics& g, juce::Rectangle<int> area) const
{
    if (!juce::isPositiveAndBelow(span, (int) grid.spans.size()))
        return;
    const auto& shown = grid.spans[(size_t) span];
    const auto notes = Theory::notesOver(shown.chord, key, neckScale());

    auto title = area.removeFromTop(30);
    g.setColour(UiStyle::textBright);
    g.setFont(UiStyle::makeFont(24.0f, true));
    g.drawFittedText(text(shown.chord.name(naming)), title.removeFromLeft(title.getWidth() / 2), juce::Justification::centredLeft, 1);

    juce::String next;
    if (beat == BackingBand::countingIn)
        next = "Get ready";
    else if (beat >= 0)
        next = "Next: " + text(grid.spans[((size_t) span + 1) % grid.spans.size()].chord.name(naming))
             + " in " + juce::String(shown.start + shown.beats - beat);
    g.setColour(UiStyle::warn);
    g.setFont(UiStyle::makeFont(16.0f, true));
    g.drawFittedText(next, title, juce::Justification::centredRight, 1);

    area.removeFromTop(6);
    auto row = area.removeFromTop(44);
    const auto& degrees = shown.chord.kind().shape.degrees;
    const int width = juce::jmin(62, row.getWidth() / (int) degrees.size());
    for (const auto& degree : degrees)
    {
        const auto box = row.removeFromLeft(width).withTrimmedRight(6);
        const bool isRoot = degree.semitones == 0;
        g.setColour(isRoot ? UiStyle::accent : UiStyle::accentText);
        g.fillRoundedRectangle(box.toFloat(), 6.0f);
        if (playedMidi >= 0 && Theory::mod12(playedMidi - shown.chord.pitch() - degree.semitones) == 0)
        {
            g.setColour(UiStyle::warn);
            g.drawRoundedRectangle(box.toFloat().reduced(1.5f), 6.0f, 3.0f);
        }
        g.setColour(isRoot ? UiStyle::onAccent : UiStyle::background);
        g.setFont(UiStyle::makeFont(16.0f, true));
        g.drawFittedText(text(Theory::noteName(Theory::spell(shown.chord.root, degree), naming)), box.withTrimmedBottom(18).translated(0, 3),
                         juce::Justification::centred, 1, 0.6f);
        g.setFont(UiStyle::makeFont(12.0f));
        g.drawText(text(Theory::degreeName(degree)), box.withTrimmedTop(26), juce::Justification::centred);
    }

    area.removeFromTop(6);
    const auto& kind = shown.chord.kind();
    juce::String line = "Land on the bright notes when the chord changes.";
    if (kind.has(3) || kind.has(4))
        line << " The 3 is the strongest.";
    g.setColour(UiStyle::textDim);
    if (playedMidi >= 0)
    {
        const auto& note = notes[(size_t) Theory::mod12(playedMidi)];
        const auto name = note.strength > 0 ? Theory::noteName(note.note, naming) : Theory::pitchName(playedMidi, naming);
        g.setColour(note.strength >= 2 ? UiStyle::good : note.strength == 1 ? UiStyle::textNormal : UiStyle::warn);
        line = "You play " + text(name) + ": " + (note.strength >= 2 ? "in the chord" : note.strength == 1 ? "in the scale, passing note"
                                                                                                            : "outside");
    }
    g.setFont(UiStyle::makeFont(14.0f));
    g.drawFittedText(line, area.removeFromTop(36), juce::Justification::topLeft, 2, 0.8f);
}

void JamPage::resized()
{
    auto area = getLocalBounds();
    controlArea = area.removeFromTop(90);
    area.removeFromTop(10);
    infoArea = area.removeFromBottom(juce::jlimit(150, 220, area.getHeight() * 2 / 5));
    area.removeFromBottom(10);
    boardArea = area.withHeight(juce::jmin(area.getHeight(), 420));
    infoArea.setY(boardArea.getBottom() + 10);
    board.setBounds(boardArea.reduced(10, 10));

    gridArea = infoArea.reduced(16, 12).withTrimmedTop(26);
    gridArea.setWidth(gridArea.getWidth() * 58 / 100);
    placeBox.setBounds(infoArea.reduced(16, 12).removeFromTop(28).removeFromRight(170));

    auto rows = controlArea.reduced(14, 10);
    auto top = rows.removeFromTop(31);
    rows.removeFromTop(8);
    songBox.setBounds(top.removeFromLeft(130));
    top.removeFromLeft(8);
    playButton.setBounds(top.removeFromRight(90));
    top.removeFromRight(8);
    styleBox.setBounds(top.removeFromRight(100));
    top.removeFromRight(8);
    gridEditor.setBounds(top);

    for (auto& button : partButtons)
        button.setBounds(rows.removeFromLeft(64).withTrimmedRight(6));
    levelSlider.setBounds(rows.removeFromLeft(100));
    rows.removeFromLeft(8);
    const int width = juce::jmin(170, (rows.getWidth() - 16) / 3);
    for (auto* box : { &keyBox, &scaleBox, &positionBox })
    {
        box->setBounds(rows.removeFromLeft(width));
        rows.removeFromLeft(8);
    }
}
