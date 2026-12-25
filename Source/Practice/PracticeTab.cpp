#include "PracticeTab.h"
#include "../UiStyle.h"

namespace
{
    constexpr int questionsPerQuiz = 20;
    constexpr int pollHz = 20;

    double nowSeconds() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

    juce::String utf8(const std::string& text) { return juce::String::fromUTF8(text.c_str()); }
}

PracticeTab::PracticeTab(const juce::File& file, TempoClock& tempoClock) : progressFile(file), clock(tempoClock)
{
    UiStyle::setupTitle(titleLabel, "Practice");
    addAndMakeVisible(titleLabel);
    hintLabel.setFont(UiStyle::makeFont(12.0f));
    UiStyle::setThemeColour(hintLabel, juce::Label::textColourId, UiStyle::textDim);
    addAndMakeVisible(hintLabel);

    for (auto* button : { &exploreButton, &quizButton, &chordButton, &jamButton })
    {
        button->setClickingTogglesState(true);
        button->setRadioGroupId(1003);
        button->setWantsKeyboardFocus(false);
        addAndMakeVisible(button);
    }
    exploreButton.onClick = [this] { if (exploreButton.getToggleState()) showMode(Mode::explore); };
    quizButton.onClick = [this] { if (quizButton.getToggleState()) showMode(Mode::quiz); };
    chordButton.onClick = [this] { if (chordButton.getToggleState()) showMode(Mode::chord); };
    chordButton.setTooltip("Play a chord to see its name");
    jamButton.onClick = [this] { if (jamButton.getToggleState()) showMode(Mode::jam); };
    jamButton.setTooltip("Improvise over a chord grid, with a band");

    namingBox.addItem("C D E", 1);
    namingBox.addItem(utf8("Do R\xc3\xa9 Mi"), 2);
    namingBox.setTooltip("Names of the notes");

    fretsBox.addItem("Frets 0-24", 1);
    fretsBox.addItem("Frets 0-12", 2);
    fretsBox.addItem("Frets 12-24", 3);
    fretsBox.setTooltip("Part of the neck to show");

    shapeBox.addSectionHeading("Learn the neck");
    shapeBox.addItem("All notes", allNotesId);
    shapeBox.addItem("Natural notes", naturalNotesId);
    for (const bool chords : { false, true })
    {
        shapeBox.addSectionHeading(chords ? "Chords" : "Scales");
        for (size_t i = 0; i < Theory::shapes().size(); ++i)
            if (Theory::shapes()[i].isChord == chords)
                shapeBox.addItem(Theory::shapes()[i].name, (int) i + 1);
    }

    labelBox.addItem("Show notes", 1);
    labelBox.addItem("Show intervals", 2);
    labelBox.setTooltip("Intervals are counted from the root: b3 is the minor third.");
    positionBox.setTooltip("The five hand positions of the CAGED system. Each one is built around an open chord shape.");

    directionBox.addItem("Find the note", 1);
    directionBox.addItem("Name the note", 2);
    directionBox.setTooltip("Find: the app gives a name, you play it. Name: the app shows a fret, you say which note it is.");
    notesBox.addItem("Natural notes", 1);
    notesBox.addItem("All 12 notes", 2);

    for (auto* box : { &namingBox, &fretsBox, &rootBox, &shapeBox, &positionBox, &labelBox, &directionBox, &notesBox })
    {
        box->setWantsKeyboardFocus(false);
        addAndMakeVisible(box);
    }

    for (int s = 0; s < Theory::numStrings; ++s)
    {
        auto* button = stringButtons.add(new juce::TextButton());
        button->setClickingTogglesState(true);
        button->setWantsKeyboardFocus(false);
        button->setTooltip("Ask about string " + juce::String(Theory::numStrings - s));
        button->onClick = [this, s, button]
        {
            quiz.stringsUsed[(size_t) s] = button->getToggleState();
            const auto& used = quiz.stringsUsed;
            if (std::none_of(used.begin(), used.end(), [](bool b) { return b; }))
            {
                quiz.stringsUsed[(size_t) s] = true;   // One string at least
                button->setToggleState(true, juce::dontSendNotification);
            }
            updateBoard();
        };
        addAndMakeVisible(button);
    }

    for (int pitch = 0; pitch < 12; ++pitch)
    {
        auto* button = nameButtons.add(new juce::TextButton());
        button->setWantsKeyboardFocus(false);
        button->onClick = [this, pitch] { answerName(pitch); };
        addChildComponent(button);
    }

    startButton.setWantsKeyboardFocus(false);
    startButton.onClick = [this] { if (quizRunning()) stopQuiz(); else startQuiz(); };
    addAndMakeVisible(startButton);
    showButton.setWantsKeyboardFocus(false);
    showButton.setTooltip("Shows the answer. It counts as a miss, so the note comes back more often.");
    showButton.onClick = [this] { if (quizState == QuizState::asking) finishQuestion(true); };
    addAndMakeVisible(showButton);

    board.onFretClicked = [this](int string, int fret) { fretClicked(string, fret); };
    addAndMakeVisible(board);
    addChildComponent(jam);
    addChildComponent(chordPage);
    chordPage.onUseInJam = [this](const juce::String& chords)
    {
        jam.setGrid(chords);
        showMode(Mode::jam);
    };

    // A minor pentatonic, until the saved choices are read
    namingBox.setSelectedId(1, juce::dontSendNotification);
    fretsBox.setSelectedId(1, juce::dontSendNotification);
    shapeBox.setSelectedId(1, juce::dontSendNotification);
    labelBox.setSelectedId(1, juce::dontSendNotification);
    directionBox.setSelectedId(1, juce::dontSendNotification);
    notesBox.setSelectedId(1, juce::dontSendNotification);
    for (int pitch = 0; pitch < 12; ++pitch)
        rootBox.addItem(nameOf(pitch), pitch + 1);
    rootBox.setSelectedId(10, juce::dontSendNotification);
    loadProgress();

    namingBox.onChange = directionBox.onChange = notesBox.onChange = rootBox.onChange = shapeBox.onChange = [this] { updateControls(); };
    fretsBox.onChange = [this] { updateShownFrets(); };
    labelBox.onChange = [this] { updateBoard(); };
    positionBox.onChange = [this] { positionId = juce::jmax(1, positionBox.getSelectedId()); updateBoard(); };

    updateControls();
    showMode(Mode::explore);
}

PracticeTab::~PracticeTab()
{
    listening.store(false);
    saveProgress();
}

const Theory::Shape& PracticeTab::shape() const
{
    return Theory::shapes()[(size_t) juce::jlimit(0, (int) Theory::shapes().size() - 1, shapeBox.getSelectedId() - 1)];
}

juce::String PracticeTab::stringName(int string) const
{
    const auto name = nameOf(Theory::openMidi[string]);
    return string == 0 ? "low " + name : (string == Theory::numStrings - 1 ? "high " + name : name);
}

//==============================================================================
// Rebuilds the texts that depend on the choices.
void PracticeTab::updateControls()
{
    naming = namingBox.getSelectedId() == 2 ? Theory::Naming::solfege : Theory::Naming::letters;
    quiz.naturalsOnly = notesBox.getSelectedId() != 2;
    quiz.direction = directionBox.getSelectedId() == 2 ? FretQuiz::nameNote : FretQuiz::findNote;
    for (int pitch = 0; pitch < 12; ++pitch)
        nameButtons[pitch]->setButtonText(nameOf(pitch));
    layoutNameButtons();
    board.setNaming(naming);
    jam.setNaming(naming);
    chordPage.setNaming(naming);

    // The box forgets its selection when the text of the selected item changes.
    const int root = rootPitch();
    for (int pitch = 0; pitch < 12; ++pitch)
        rootBox.changeItemText(pitch + 1, nameOf(pitch));
    rootBox.setSelectedId(root + 1, juce::dontSendNotification);

    positionBox.clear(juce::dontSendNotification);
    positionBox.addItem("Whole neck", 1);
    int id = 2;
    for (const auto& p : Theory::positions(rootPitch(), shape()))
        positionBox.addItem("Frets " + juce::String(p.firstFret) + "-" + juce::String(p.lastFret)
                                + " (" + juce::String::charToString((juce::juce_wchar) p.letter) + " shape)", id++);
    positionBox.setEnabled(!showsEveryNote());      // The positions belong to a scale
    positionBox.setSelectedId(positionId, juce::dontSendNotification);

    for (int s = 0; s < stringButtons.size(); ++s)
    {
        stringButtons[s]->setButtonText(nameOf(Theory::openMidi[s]));
        stringButtons[s]->setToggleState(quiz.stringsUsed[(size_t) s], juce::dontSendNotification);
    }
    updateBoard();
}

void PracticeTab::showMode(Mode newMode)
{
    mode = newMode;
    exploreButton.setToggleState(mode == Mode::explore, juce::dontSendNotification);
    quizButton.setToggleState(mode == Mode::quiz, juce::dontSendNotification);
    chordButton.setToggleState(mode == Mode::chord, juce::dontSendNotification);
    jamButton.setToggleState(mode == Mode::jam, juce::dontSendNotification);
    if (mode != Mode::quiz && quizRunning())
        stopQuiz();

    for (auto* c : std::initializer_list<juce::Component*> { &rootBox, &shapeBox, &positionBox, &labelBox })
        c->setVisible(mode == Mode::explore);
    for (auto* c : std::initializer_list<juce::Component*> { &directionBox, &notesBox, &startButton, &showButton })
        c->setVisible(mode == Mode::quiz);
    for (auto* button : stringButtons)
        button->setVisible(mode == Mode::quiz);
    board.setVisible(mode == Mode::explore || mode == Mode::quiz);
    chordPage.setVisible(mode == Mode::chord);
    if (mode == Mode::chord)
        chordPage.startListening();
    jam.setVisible(mode == Mode::jam);
    jam.setPlayedMidi(shownMidi);

    updateShownFrets();
    updateBoard();
}

void PracticeTab::updateShownFrets()
{
    const int choice = fretsBox.getSelectedId();
    const int first = choice == 3 ? 12 : 0, last = choice == 2 ? 12 : Theory::numFrets;
    // The quiz asks about the frets below 12, so they must be on screen.
    if (mode == Mode::quiz && choice == 3)
        board.setShownFrets(0, 12);
    else
        board.setShownFrets(first, last);
    jam.setShownFrets(first, last);
    chordPage.setShownFrets(first, last);
}

void PracticeTab::updateBoard()
{
    std::vector<FretboardView::Mark> marks;
    using Style = FretboardView::Style;

    hintLabel.setText(mode == Mode::explore ? "Play a note to see it on the neck. Click a note to make it the root"
                    : mode == Mode::chord   ? "Play a chord and let it ring"
                    : mode == Mode::jam     ? "Type the chords, press Play and improvise"
                    : namingQuiz()          ? "The neck shows a fret. Choose the name of its note"
                                            : "Find the note on your guitar, or click it on the neck", juce::dontSendNotification);

    board.setHighlightedString(quizRunning() ? question.string : -1);
    board.setPlayedMidi(mode == Mode::explore ? shownMidi : -1);

    if (mode != Mode::quiz && showsEveryNote())
    {
        board.setPosition(nullptr);
        const bool intervals = labelBox.getSelectedId() == 2;
        for (int s = 0; s < Theory::numStrings; ++s)
            for (int f = 0; f <= Theory::numFrets; ++f)
            {
                const int midi = Theory::midiAt(s, f);
                const bool natural = Theory::isNatural(midi), root = Theory::mod12(midi) == rootPitch();
                if (natural || root || shapeBox.getSelectedId() == allNotesId)
                    marks.push_back({ s, f, root ? Style::root : natural ? Style::tone : Style::faint,
                                      intervals ? utf8(Theory::intervalName(midi - rootPitch())) : nameOf(midi) });
            }
    }
    else if (mode != Mode::quiz)
    {
        const auto& chosen = shape();
        const auto root = Theory::chooseRoot(rootPitch(), chosen);
        const bool intervals = labelBox.getSelectedId() == 2;
        Theory::Position position { ' ', 0, Theory::numFrets };
        if (positionId > 1)
            position = Theory::positions(rootPitch(), chosen)[(size_t) positionId - 2];
        board.setPosition(positionId > 1 ? &position : nullptr);

        for (int s = 0; s < Theory::numStrings; ++s)
            for (int f = 0; f <= Theory::numFrets; ++f)
            {
                const int degree = Theory::findDegree(chosen, rootPitch(), Theory::midiAt(s, f));
                if (degree < 0)
                    continue;
                const auto d = chosen.degrees[(size_t) degree];
                marks.push_back({ s, f, !position.contains(f) ? Style::faint : (d.semitones == 0 ? Style::root : Style::tone),
                                  utf8(intervals ? Theory::degreeName(d) : Theory::noteName(Theory::spell(root, d), naming)) });
            }
    }
    else
    {
        board.setPosition(nullptr);
        if (!quizRunning())
        {
            for (int s = 0; s < Theory::numStrings; ++s)
                for (int f = 0; f <= Theory::numFrets; ++f)
                {
                    // Every note is written, to study before starting
                    const int midi = Theory::midiAt(s, f);
                    const auto* cell = f < FretQuiz::frets ? &quiz.cells()[(size_t) s][(size_t) f] : nullptr;
                    if (cell != nullptr && cell->asked > 0)
                        marks.push_back({ s, f, Style::mastery, nameOf(midi), cell->mastery });
                    else if (!quiz.naturalsOnly || Theory::isNatural(midi))
                        marks.push_back({ s, f, Style::faint, nameOf(midi) });
                }
        }
        else
        {
            if (wrongString >= 0)
                marks.push_back({ wrongString, wrongFret, Style::bad, nameOf(Theory::midiAt(wrongString, wrongFret)) });
            if (quizState == QuizState::answered)
                marks.push_back({ question.string, question.fret, wasShown ? Style::root : Style::good, nameOf(question.midi()) });
            else if (namingQuiz())
                marks.push_back({ question.string, question.fret, Style::root, "?" });
        }
    }
    board.setMarks(std::move(marks));

    startButton.setButtonText(quizRunning() ? "Stop" : "Start");
    showButton.setEnabled(quizState == QuizState::asking);
    directionBox.setEnabled(!quizRunning());
    notesBox.setEnabled(!quizRunning());
    for (int pitch = 0; pitch < 12; ++pitch)
    {
        nameButtons[pitch]->setVisible(mode == Mode::quiz && quizRunning() && namingQuiz()
                                       && (!quiz.naturalsOnly || Theory::isNatural(pitch)));
        nameButtons[pitch]->setToggleState(quizState == QuizState::answered && pitch == Theory::mod12(question.midi()),
                                           juce::dontSendNotification);
    }
    for (auto* button : stringButtons)
        button->setEnabled(!quizRunning());
    repaint();
}

void PracticeTab::fretClicked(int string, int fret)
{
    if (mode != Mode::quiz)
    {
        rootBox.setSelectedId(Theory::mod12(Theory::midiAt(string, fret)) + 1);
        return;
    }
    if (quizState != QuizState::asking || namingQuiz())
        return;

    wrongString = string;
    wrongFret = fret;
    answer(Theory::midiAt(string, fret), string);
}

//==============================================================================
void PracticeTab::updateListening()
{
    const bool show = isShowing();
    if (show == listening.load())
        return;

    if (show)
    {
        fifo.finishedRead(fifo.getNumReady());
        heardMidi = shownMidi = ignoredMidi = -1;
        heardCount = 0;
        chordPage.startListening();
        questionStart = nowSeconds();   // Time away from the page does not count
        startTimerHz(pollHz);
    }
    else
    {
        stopTimer();
        saveProgress();
    }
    listening.store(show);
}

void PracticeTab::pushSamples(const juce::AudioBuffer<float>& buffer, int numSamples)
{
    if (!listening.load() || buffer.getNumChannels() <= 0)
        return;

    const auto* source = buffer.getReadPointer(0);
    const auto scope = fifo.write(juce::jmin(numSamples, fifo.getFreeSpace()));
    std::copy_n(source, scope.blockSize1, fifoData.data() + scope.startIndex1);
    std::copy_n(source + scope.blockSize1, scope.blockSize2, fifoData.data() + scope.startIndex2);
}

void PracticeTab::renderBand(juce::AudioBuffer<float>& buffer, int numSamples)
{
    band.render(buffer.getWritePointer(0), buffer.getWritePointer(1), numSamples, inputRate.load(),
                clock.getPpq(), clock.getSamplesPerBeat(), clock.isRunning());
}

void PracticeTab::listen()
{
    detector.setSampleRate(inputRate.load());

    readBuffer.clear();
    {
        const auto scope = fifo.read(fifo.getNumReady());
        readBuffer.insert(readBuffer.end(), fifoData.data() + scope.startIndex1, fifoData.data() + scope.startIndex1 + scope.blockSize1);
        readBuffer.insert(readBuffer.end(), fifoData.data() + scope.startIndex2, fifoData.data() + scope.startIndex2 + scope.blockSize2);
    }

    if (mode == Mode::chord)
        chordPage.listen(readBuffer, inputRate.load());

    PitchDetector::Result result;
    if (!readBuffer.empty())   // Nothing arrives while the sound card is stopped
    {
        detector.push(readBuffer.data(), (int) readBuffer.size());
        result = detector.detect();
    }

    const int midi = result.midi();
    if (result.level > lastLevel * 1.8f)
        ignoredMidi = -1;             // A new pick stroke
    lastLevel = result.level;

    if (midi < 0)
    {
        if (++silentCount >= 4)
        {
            heardMidi = shownMidi = ignoredMidi = -1;
            heardCount = 0;
        }
        return;
    }

    silentCount = 0;
    heardCount = midi == heardMidi ? heardCount + 1 : 1;
    heardMidi = midi;
    if (heardCount >= 2)
        shownMidi = midi;
}

void PracticeTab::timerCallback()
{
    const int before = shownMidi;
    listen();

    if (mode != Mode::quiz)
    {
        if (shownMidi != before)
        {
            board.setPlayedMidi(shownMidi);
            jam.setPlayedMidi(shownMidi);
            repaint(infoArea);
        }
        return;
    }

    if (quizState == QuizState::asking)
    {
        // A wrong note must last longer, so sliding to the right fret is not a mistake.
        if (!namingQuiz() && heardMidi >= 0 && silentCount == 0 && heardMidi != ignoredMidi
            && heardCount >= (FretQuiz::accepts(question, heardMidi) ? 2 : 5))
        {
            ignoredMidi = heardMidi;
            wrongString = wrongFret = -1;
            answer(heardMidi, -1);
        }
        repaint(infoArea);
    }
    else if (quizState == QuizState::answered && nowSeconds() - answeredAt > (wasShown ? 2.5 : 1.0))
    {
        nextQuestion();
    }
}

//==============================================================================
void PracticeTab::startQuiz()
{
    questionNumber = answeredCount = correctCount = timedAnswers = 0;
    totalSeconds = 0.0;
    question = {};
    question.string = -1;
    nextQuestion();
}

void PracticeTab::stopQuiz()
{
    quizState = answeredCount > 0 ? QuizState::finished : QuizState::idle;
    saveProgress();
    updateBoard();
}

void PracticeTab::nextQuestion()
{
    if (questionNumber >= questionsPerQuiz)
    {
        stopQuiz();
        return;
    }
    question = quiz.next(question.string >= 0 ? question.midi() : -1);
    ++questionNumber;
    quizState = QuizState::asking;
    missedThisQuestion = wasShown = false;
    wrongString = wrongFret = -1;
    feedback.clear();
    for (auto* button : nameButtons)
        button->setEnabled(true);
    ignoredMidi = heardMidi;   // Whatever still rings is not an answer
    questionStart = nowSeconds();
    updateBoard();
}

// clickedString is -1 when the answer comes from the guitar.
void PracticeTab::answer(int midi, int clickedString)
{
    const bool samePitch = FretQuiz::accepts(question, midi);
    if (samePitch && (clickedString < 0 || clickedString == question.string))
    {
        wrongString = wrongFret = -1;
        finishQuestion(false);
        return;
    }

    missedThisQuestion = true;
    if (Theory::mod12(midi) == Theory::mod12(question.midi()))
        feedback = clickedString >= 0 ? "Right note, but on another string" : "Right note, but in another octave";
    else
        feedback = "That was " + nameWithOctave(midi) + ". Try again";
    updateBoard();
}

void PracticeTab::answerName(int pitch)
{
    if (quizState != QuizState::asking)
        return;
    if (pitch == Theory::mod12(question.midi()))
    {
        finishQuestion(false);
        return;
    }
    missedThisQuestion = true;
    feedback = "Not " + nameOf(pitch) + ". Try again";
    nameButtons[pitch]->setEnabled(false);
    updateBoard();
}

void PracticeTab::finishQuestion(bool shownByApp)
{
    const double seconds = nowSeconds() - questionStart;
    const bool correct = !shownByApp && !missedThisQuestion;
    quiz.record(question, correct, seconds);
    ++answeredCount;
    if (correct)
        ++correctCount;
    if (!shownByApp)
    {
        totalSeconds += seconds;
        ++timedAnswers;
    }
    wasShown = shownByApp;
    const auto solution = namingQuiz() ? nameOf(question.midi()) : "fret " + juce::String(question.fret);
    feedback = shownByApp ? "It is " + solution
                          : "Yes, " + solution + "  (" + juce::String(seconds, 1) + " s)";
    answeredAt = nowSeconds();
    quizState = QuizState::answered;
    updateBoard();
}

//==============================================================================
void PracticeTab::paint(juce::Graphics& g)
{
    g.fillAll(UiStyle::background);
    if (mode == Mode::jam || mode == Mode::chord)
        return;     // They draw their own cards
    UiStyle::drawCard(g, controlArea);
    UiStyle::drawCard(g, boardArea);
    UiStyle::drawCard(g, infoArea);

    const auto area = infoArea.reduced(20, 14);
    if (mode == Mode::quiz)
        paintQuiz(g, area);
    else
        paintExplore(g, area);
}

void PracticeTab::paintExplore(juce::Graphics& g, juce::Rectangle<int> area) const
{
    if (showsEveryNote())
    {
        g.setColour(UiStyle::textBright);
        g.setFont(UiStyle::makeFont(20.0f, true));
        g.drawText("Every " + nameOf(rootPitch()) + " on the neck", area.removeFromTop(26), juce::Justification::centredLeft);
        g.setColour(UiStyle::textNormal);
        g.setFont(UiStyle::makeFont(14.0f));
        for (const char* tip : { "Click a note, or choose it above, to see all the places where it is found.",
                                 "There is no note between E and F, nor between B and C: they are one fret apart. The other natural notes are two frets apart.",
                                 "From fret 12 the notes start again, one octave higher. The two E strings have the same notes." })
        {
            auto line = juce::String(tip);
            if (naming == Theory::Naming::solfege)
                line = line.replace("E and F", "Mi and Fa").replace("B and C", "Si and Do").replace("two E strings", "two Mi strings");
            g.drawFittedText(line, area.removeFromTop(24), juce::Justification::centredLeft, 1, 0.7f);
        }
        area.removeFromTop(6);
        g.setColour(shownMidi >= 0 ? UiStyle::good : UiStyle::textDim);
        g.setFont(UiStyle::makeFont(15.0f));
        g.drawText(shownMidi >= 0 ? "You play " + nameWithOctave(shownMidi) : "Play one note at a time",
                   area.removeFromTop(24), juce::Justification::centredLeft);
        return;
    }

    const auto& chosen = shape();
    const auto root = Theory::chooseRoot(rootPitch(), chosen);

    g.setColour(UiStyle::textBright);
    g.setFont(UiStyle::makeFont(20.0f, true));
    g.drawText(utf8(Theory::noteName(root, naming)) + " - " + chosen.name, area.removeFromTop(26), juce::Justification::centredLeft);
    g.setColour(UiStyle::textNormal);
    g.setFont(UiStyle::makeFont(14.0f));
    g.drawFittedText(chosen.hint, area.removeFromTop(24), juce::Justification::centredLeft, 1);
    area.removeFromTop(6);

    const int played = shownMidi < 0 ? -1 : Theory::findDegree(chosen, rootPitch(), shownMidi);
    auto row = area.removeFromTop(juce::jmin(58, area.getHeight() - 24));
    for (size_t i = 0; i < chosen.degrees.size(); ++i)
    {
        const auto d = chosen.degrees[i];
        const auto box = row.removeFromLeft(72).withTrimmedRight(8).toFloat();
        g.setColour(d.semitones == 0 ? UiStyle::accent : UiStyle::cardLight);
        g.fillRoundedRectangle(box, 6.0f);
        if ((int) i == played)
        {
            g.setColour(UiStyle::warn);
            g.drawRoundedRectangle(box.reduced(1.5f), 6.0f, 3.0f);
        }
        const auto text = box.toNearestInt().reduced(2, 4);
        g.setColour(d.semitones == 0 ? UiStyle::onAccent : UiStyle::textBright);
        g.setFont(UiStyle::makeFont(18.0f, true));
        g.drawText(utf8(Theory::noteName(Theory::spell(root, d), naming)), text.withTrimmedBottom(text.getHeight() * 2 / 5), juce::Justification::centred);
        g.setColour(d.semitones == 0 ? UiStyle::onAccent : UiStyle::textDim);
        g.setFont(UiStyle::makeFont(13.0f));
        g.drawText(utf8(Theory::degreeName(d)), text.withTrimmedTop(text.getHeight() * 3 / 5), juce::Justification::centred);
    }

    area.removeFromTop(6);
    juce::String heard = "Play one note at a time";
    g.setColour(UiStyle::textDim);
    if (shownMidi >= 0)
    {
        g.setColour(played >= 0 ? UiStyle::good : UiStyle::warn);
        const auto interval = played >= 0 ? Theory::degreeName(chosen.degrees[(size_t) played])
                                          : Theory::intervalName(shownMidi - rootPitch());
        heard = "You play " + nameOf(shownMidi) + ", interval " + utf8(interval) + ": "
              + (played >= 0 ? "in the " : "not in the ") + (chosen.isChord ? "chord" : "scale");
    }
    g.setFont(UiStyle::makeFont(15.0f));
    g.drawText(heard, area.removeFromTop(24), juce::Justification::centredLeft);
}

void PracticeTab::paintQuiz(juce::Graphics& g, juce::Rectangle<int> area) const
{
    const bool showsNames = quizRunning() && namingQuiz();
    auto title = area.removeFromTop(showsNames ? 36 : juce::jlimit(30, 64, area.getHeight() / 2));
    auto message = area.removeFromTop(showsNames ? 26 : 30);
    if (showsNames)
        area.removeFromTop(nameButtons[0]->getHeight() + 8);
    const auto summary = [&]
    {
        return juce::String(correctCount) + " right the first time"
             + (timedAnswers > 0 ? ", " + juce::String(totalSeconds / timedAnswers, 1) + " s on average" : juce::String());
    };

    if (!quizRunning())
    {
        const bool finished = quizState == QuizState::finished;
        g.setColour(UiStyle::textBright);
        g.setFont(UiStyle::makeFont(22.0f, true));
        g.drawText(finished ? "Questions: " + juce::String(answeredCount) + ", " + summary()
                            : "Learn where every note is", title, juce::Justification::centredLeft);
        g.setColour(UiStyle::textNormal);
        g.setFont(UiStyle::makeFont(14.0f));
        const bool anyProgress = std::any_of(quiz.cells().begin(), quiz.cells().end(), [](const auto& row)
            { return std::any_of(row.begin(), row.end(), [](const FretQuiz::Cell& c) { return c.asked > 0; }); });
        g.drawFittedText(anyProgress ? "The neck shows what you know: green is known and fast, red needs work. Weak notes are asked more often."
                                     : juce::String(questionsPerQuiz) + " questions. Study the neck above, choose the strings and press Start. One or two strings are easier to begin with.",
                         message, juce::Justification::centredLeft, 2);
        g.setColour(UiStyle::textDim);
        g.setFont(UiStyle::makeFont(13.0f));
        g.drawFittedText(namingQuiz() ? "Finding and naming notes have separate results."
                                      : "The app hears which note you play, not on which string. Check the string yourself.",
                         area.removeFromTop(24), juce::Justification::centredLeft, 1);
        return;
    }

    g.setColour(UiStyle::textBright);
    g.setFont(UiStyle::makeFont((float) title.getHeight() * 0.62f, true));
    g.drawFittedText(namingQuiz() ? "Which note is this?" : nameOf(question.midi()) + "  on the " + stringName(question.string) + " string", title, juce::Justification::centred, 1);

    g.setColour(quizState == QuizState::asking ? (feedback.isEmpty() ? UiStyle::textDim : UiStyle::bad)
                                               : (wasShown ? UiStyle::accentText : UiStyle::good));
    g.setFont(UiStyle::makeFont(17.0f, true));
    g.drawText(feedback.isEmpty() ? (namingQuiz() ? "Choose its name" : "Play it") : feedback, message, juce::Justification::centred);

    g.setColour(UiStyle::textDim);
    g.setFont(UiStyle::makeFont(14.0f));
    g.drawText("Question " + juce::String(questionNumber) + " of " + juce::String(questionsPerQuiz) + "   |   " + summary(),
               area.removeFromTop(24), juce::Justification::centred);
}

void PracticeTab::resized()
{
    auto area = getLocalBounds().reduced(8, 4);
    auto header = area.removeFromTop(42);
    titleLabel.setBounds(header.removeFromLeft(105));
    namingBox.setBounds(header.removeFromRight(110).reduced(0, 6));
    header.removeFromRight(8);
    fretsBox.setBounds(header.removeFromRight(115).reduced(0, 6));
    header.removeFromRight(8);
    jamButton.setBounds(header.removeFromRight(60).reduced(0, 6));
    header.removeFromRight(6);
    chordButton.setBounds(header.removeFromRight(110).reduced(0, 6));
    header.removeFromRight(6);
    quizButton.setBounds(header.removeFromRight(120).reduced(0, 6));
    header.removeFromRight(6);
    exploreButton.setBounds(header.removeFromRight(140).reduced(0, 6));
    hintLabel.setBounds(header.withTrimmedRight(8));
    hintLabel.setMinimumHorizontalScale(0.7f);
    area.removeFromTop(4);
    jam.setBounds(area);
    chordPage.setBounds(area);

    controlArea = area.removeFromTop(54);
    area.removeFromTop(10);
    infoArea = area.removeFromBottom(juce::jlimit(170, 210, area.getHeight() / 3));
    area.removeFromBottom(10);
    boardArea = area.withHeight(juce::jmin(area.getHeight(), 420));
    infoArea.setY(boardArea.getBottom() + 10);
    board.setBounds(boardArea.reduced(10, 10));

    auto left = controlArea.reduced(14, 12), right = left;
    directionBox.setBounds(right.removeFromLeft(130));
    right.removeFromLeft(8);
    for (auto [box, width] : { std::pair<juce::ComboBox*, int> { &rootBox, 120 }, { &shapeBox, 190 }, { &positionBox, 200 }, { &labelBox, 140 } })
    {
        box->setBounds(left.removeFromLeft(width));
        left.removeFromLeft(8);
    }

    for (auto* button : stringButtons)
        button->setBounds(right.removeFromLeft(44).withTrimmedRight(5));
    right.removeFromLeft(4);
    notesBox.setBounds(right.removeFromLeft(124));
    startButton.setBounds(right.removeFromRight(80));
    right.removeFromRight(8);
    showButton.setBounds(right.removeFromRight(84));
    layoutNameButtons();
}

void PracticeTab::layoutNameButtons()
{
    const auto area = infoArea.reduced(20, 14);
    auto row = area.withTrimmedTop(36 + 26).withHeight(40);
    const int count = quiz.naturalsOnly ? 7 : 12;
    const int width = juce::jmin(90, row.getWidth() / count);
    row = row.withSizeKeepingCentre(width * count, row.getHeight());
    for (int pitch = 0; pitch < 12; ++pitch)
        nameButtons[pitch]->setBounds(quiz.naturalsOnly && !Theory::isNatural(pitch) ? row.withWidth(0)
                                                                                     : row.removeFromLeft(width).reduced(3, 0));
}

//==============================================================================
// Kept in its own file: the settings of the rest of the app do not depend on it.
void PracticeTab::loadProgress()
{
    const auto xml = juce::XmlDocument::parse(progressFile);
    if (xml == nullptr || !xml->hasTagName("PRACTICE"))
        return;

    const auto restore = [&](juce::ComboBox& box, const char* name)
    {
        const int id = xml->getIntAttribute(name);
        if (box.indexOfItemId(id) >= 0)
            box.setSelectedId(id, juce::dontSendNotification);
    };
    restore(namingBox, "naming");
    restore(fretsBox, "frets");
    restore(rootBox, "root");
    restore(shapeBox, "shape");
    restore(labelBox, "labels");
    restore(directionBox, "direction");
    restore(notesBox, "notes");
    positionId = juce::jlimit(1, 6, xml->getIntAttribute("position", 1));

    jam.loadFrom(*xml);

    const int strings = xml->getIntAttribute("strings", 63) & 63;
    for (int s = 0; s < Theory::numStrings; ++s)
        quiz.stringsUsed[(size_t) s] = strings == 0 || (strings & (1 << s)) != 0;

    for (auto* fret : xml->getChildWithTagNameIterator("FRET"))
    {
        const int s = fret->getIntAttribute("string", -1), f = fret->getIntAttribute("fret", -1);
        if (s < 0 || s >= Theory::numStrings || f < 0 || f >= FretQuiz::frets)
            continue;
        auto& cell = quiz.results[fret->getBoolAttribute("named") ? 1 : 0][(size_t) s][(size_t) f];
        cell.mastery = juce::jlimit(0.0f, 1.0f, (float) fret->getDoubleAttribute("mastery"));
        cell.asked = juce::jmax(0, fret->getIntAttribute("asked"));
        cell.missed = juce::jmax(0, fret->getIntAttribute("missed"));
    }
}

void PracticeTab::saveProgress() const
{
    juce::XmlElement xml("PRACTICE");
    xml.setAttribute("naming", namingBox.getSelectedId());
    xml.setAttribute("frets", fretsBox.getSelectedId());
    xml.setAttribute("root", rootBox.getSelectedId());
    xml.setAttribute("shape", shapeBox.getSelectedId());
    xml.setAttribute("labels", labelBox.getSelectedId());
    xml.setAttribute("direction", directionBox.getSelectedId());
    xml.setAttribute("notes", notesBox.getSelectedId());
    xml.setAttribute("position", positionId);
    jam.saveTo(xml);

    int strings = 0;
    for (int s = 0; s < Theory::numStrings; ++s)
    {
        if (quiz.stringsUsed[(size_t) s])
            strings |= 1 << s;
        for (int i = 0; i < 2 * FretQuiz::frets; ++i)
        {
            const bool named = i >= FretQuiz::frets;
            const int f = i % FretQuiz::frets;
            const auto& cell = quiz.results[named ? 1 : 0][(size_t) s][(size_t) f];
            if (cell.asked == 0)
                continue;
            auto* fret = xml.createNewChildElement("FRET");
            fret->setAttribute("string", s);
            fret->setAttribute("fret", f);
            if (named)
                fret->setAttribute("named", 1);
            fret->setAttribute("mastery", cell.mastery);
            fret->setAttribute("asked", cell.asked);
            fret->setAttribute("missed", cell.missed);
        }
    }
    xml.setAttribute("strings", strings);

    progressFile.getParentDirectory().createDirectory();
    if (!xml.writeTo(progressFile))
        juce::Logger::writeToLog("Failed to write " + progressFile.getFullPathName());
}
