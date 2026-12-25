#pragma once

#include <JuceHeader.h>
#include "ChordPage.h"
#include "FretboardView.h"
#include "FretQuiz.h"
#include "JamPage.h"
#include "PitchDetector.h"
#include <atomic>

// The Practice page: scales and chords on the neck, a quiz to learn the notes, the name
// of the chord being played, and a chord grid with a band to improvise over.
// It listens to the guitar only while it is on screen.
class PracticeTab : public juce::Component, private juce::Timer
{
public:
    PracticeTab(const juce::File& progressFile, TempoClock& clock);
    ~PracticeTab() override;

    void prepareToPlay(double sampleRate) { inputRate.store(sampleRate); }
    void pushSamples(const juce::AudioBuffer<float>& buffer, int numSamples);   // Audio thread
    void renderBand(juce::AudioBuffer<float>& buffer, int numSamples);          // Audio thread. Goes on when the page is hidden

    void setTempoLockCheck(std::function<bool()> check) { jam.isTempoLocked = std::move(check); }

    void paint(juce::Graphics& g) override;
    void resized() override;
    void visibilityChanged() override { updateListening(); }
    void parentHierarchyChanged() override { updateListening(); }

private:
    // Beside the scales and chords in the list: the whole neck, to study it
    static constexpr int allNotesId = 101, naturalNotesId = 102;

    enum class Mode { explore, quiz, chord, jam };
    enum class QuizState { idle, asking, answered, finished };

    void timerCallback() override;
    void updateListening();
    void listen();
    void showMode(Mode newMode);
    void updateControls();
    void updateBoard();
    void updateShownFrets();
    void fretClicked(int string, int fret);

    void startQuiz();
    void stopQuiz();
    void nextQuestion();
    void answer(int midi, int clickedString);
    void answerName(int pitch);
    void layoutNameButtons();
    bool namingQuiz() const { return quiz.direction == FretQuiz::nameNote; }
    void finishQuestion(bool shownByApp);
    bool quizRunning() const { return quizState == QuizState::asking || quizState == QuizState::answered; }

    void paintExplore(juce::Graphics& g, juce::Rectangle<int> area) const;
    void paintQuiz(juce::Graphics& g, juce::Rectangle<int> area) const;

    juce::String nameOf(int pitch) const { return juce::String::fromUTF8(Theory::pitchName(pitch, naming).c_str()); }
    juce::String nameWithOctave(int midi) const { return nameOf(midi) + " (octave " + juce::String(midi / 12 - 1) + ")"; }
    juce::String stringName(int string) const;
    const Theory::Shape& shape() const;
    bool showsEveryNote() const { return shapeBox.getSelectedId() >= allNotesId; }
    int rootPitch() const { return juce::jmax(0, rootBox.getSelectedId() - 1); }

    void loadProgress();
    void saveProgress() const;

    const juce::File progressFile;
    TempoClock& clock;
    BackingBand band;
    JamPage jam { clock, band };
    ChordPage chordPage;

    juce::Label titleLabel, hintLabel;
    juce::TextButton exploreButton { "Scales and chords" }, quizButton { "Fretboard quiz" }, chordButton { "Name a chord" }, jamButton { "Jam" };
    juce::ComboBox namingBox, fretsBox, rootBox, shapeBox, positionBox, labelBox;
    juce::OwnedArray<juce::TextButton> stringButtons;
    juce::ComboBox directionBox, notesBox;
    juce::OwnedArray<juce::TextButton> nameButtons;     // The answers when naming notes, by pitch
    juce::TextButton startButton { "Start" }, showButton { "Show me" };
    FretboardView board;
    juce::Rectangle<int> controlArea, boardArea, infoArea;

    Theory::Naming naming = Theory::Naming::letters;
    Mode mode = Mode::explore;
    int positionId = 1;       // 1 is the whole neck

    // Listening
    juce::AbstractFifo fifo { 32768 };
    std::vector<float> fifoData = std::vector<float>(32768);
    std::vector<float> readBuffer;
    std::atomic<bool> listening { false };
    std::atomic<double> inputRate { 0.0 };
    PitchDetector detector;
    int heardMidi = -1, heardCount = 0, silentCount = 0;
    int shownMidi = -1;       // The steady note, or -1
    int ignoredMidi = -1;     // Already judged, still ringing
    float lastLevel = 0.0f;

    // Quiz
    FretQuiz quiz;
    QuizState quizState = QuizState::idle;
    FretQuiz::Question question;
    int questionNumber = 0, answeredCount = 0, correctCount = 0;
    double questionStart = 0.0, answeredAt = 0.0, totalSeconds = 0.0;
    int timedAnswers = 0;
    bool missedThisQuestion = false, wasShown = false;
    int wrongString = -1, wrongFret = -1;
    juce::String feedback;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PracticeTab)
};
