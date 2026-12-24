#include "LooperTab.h"
#include "../UiStyle.h"
#include "../Tracks/TrackEngine.h"

namespace
{
    constexpr float trimThreshold = 0.0125f;
    constexpr int laneHeight = 156;
    constexpr int laneSpacing = 10;
    constexpr int manualLengthId = 1000;
    constexpr int toolbarHeight = 150;
    constexpr double reservedFirstLoopSeconds = 90.0;
}

// The loop position as a ring: the looper's state at a glance.
class LooperTabComponent::LoopClock : public juce::Component, private juce::Timer
{
public:
    explicit LoopClock(LooperTabComponent& ownerIn) : owner(ownerIn)
    {
        setInterceptsMouseClicks(false, false);
        startTimerHz(30);
    }

    void paint(juce::Graphics& g) override
    {
        const auto mode = static_cast<TransportMode>(owner.transportMode.load());
        const bool recording = owner.recordingTrackIndex.load() >= 0;
        const bool armed = owner.armedTrackIndex.load() >= 0;
        const int loopLength = owner.masterLoopLengthSamples.load();
        const double rate = juce::jmax(1.0, owner.currentSampleRate);

        auto area = getLocalBounds().toFloat().reduced(4.0f);
        const float size = juce::jmin(area.getWidth(), area.getHeight());
        auto ring = area.withSizeKeepingCentre(size, size);
        const float thickness = juce::jmax(4.0f, size * 0.09f);
        const auto colour = recording ? UiStyle::bad
                          : armed ? UiStyle::warn
                          : mode == TransportMode::Playing ? UiStyle::accent : UiStyle::lampOff;

        juce::Path track;
        track.addCentredArc(ring.getCentreX(), ring.getCentreY(), size * 0.5f - thickness, size * 0.5f - thickness,
                            0.0f, 0.0f, juce::MathConstants<float>::twoPi, true);
        g.setColour(UiStyle::inset);
        g.strokePath(track, juce::PathStrokeType(thickness));

        float progress = 0.0f;
        juce::String big, small;
        if (mode == TransportMode::FirstRecording)
        {
            const int recorded = owner.tracks[0].recordPosition;
            const double seconds = recorded / rate;
            const double bar = owner.gridBarSamples.load();
            const int target = owner.gridTargetSamples.load();
            if (owner.gridLoop.load() && bar > 0.0)
            {
                progress = target > 0 ? (float) recorded / (float) target : (float) std::fmod(recorded / bar, 1.0);
                big = juce::String((int) (recorded / bar) + 1);
                if (target > 0)
                    big << "/" << juce::roundToInt(target / bar);
            }
            else
            {
                progress = (float) std::fmod(seconds / 4.0, 1.0);
                big = juce::String(seconds, 1);
            }
            small = "rec";
        }
        else if (mode == TransportMode::CountIn)
        {
            const int beat = owner.engine->clock.getDisplayBeat();
            big = beat < 0 ? juce::String("-") : juce::String(beat + 1);
            small = "count-in";
        }
        else if (loopLength > 0)
        {
            const int position = owner.masterTimelinePosition.load();
            progress = mode == TransportMode::Playing ? (float) position / (float) loopLength : 0.0f;
            big = juce::String((mode == TransportMode::Playing ? position : loopLength) / rate, 1);
            small = recording ? "rec" : armed ? "armed" : mode == TransportMode::Playing ? "play" : "stopped";
        }
        else
        {
            big = "-";
            small = "empty";
        }

        if (progress > 0.0f)
        {
            juce::Path arc;
            arc.addCentredArc(ring.getCentreX(), ring.getCentreY(), size * 0.5f - thickness, size * 0.5f - thickness,
                              0.0f, 0.0f, juce::MathConstants<float>::twoPi * progress, true);
            g.setColour(colour);
            g.strokePath(arc, juce::PathStrokeType(thickness, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
        }

        g.setColour(UiStyle::textBright);
        g.setFont(UiStyle::makeFont(size * 0.26f, true));
        g.drawText(big, ring.withTrimmedBottom(size * 0.16f), juce::Justification::centred);
        g.setColour(colour == UiStyle::lampOff ? UiStyle::textDim : colour);
        g.setFont(UiStyle::makeFont(juce::jmax(11.0f, size * 0.14f)));
        g.drawText(small, ring.withTrimmedTop(size * 0.42f), juce::Justification::centred);
    }

private:
    void timerCallback() override
    {
        if (isShowing())
            repaint();
    }

    LooperTabComponent& owner;
};

class LooperTabComponent::LaneComponent : public juce::Component
{
public:
    LaneComponent(LooperTabComponent& ownerIn, int laneIndexIn)
        : owner(ownerIn), laneIndex(laneIndexIn)
    {
        titleLabel.setFont(UiStyle::makeFont(15.0f, true));
        UiStyle::setThemeColour(titleLabel, juce::Label::textColourId, UiStyle::textBright);
        addAndMakeVisible(titleLabel);

        statusLabel.setFont(UiStyle::makeFont(12.0f));
        UiStyle::setThemeColour(statusLabel, juce::Label::textColourId, UiStyle::textDim);
        addAndMakeVisible(statusLabel);

        muteButton.setClickingTogglesState(true);
        muteButton.setTooltip("Mute");
        muteButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffc2833a));
        levelSlider.setTooltip("Level");
        levelSlider.setDoubleClickReturnValue(true, 1.0);
        levelSlider.setRange(0.0, 2.0, 0.01);
        levelSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 72, 22);
        levelSlider.onValueChange = [this]
        {
            owner.setTrackLevel(laneIndex, static_cast<float>(levelSlider.getValue()));
        };
        addAndMakeVisible(levelSlider);

        autoTrimButton.onClick = [this]
        {
            owner.autoTrimTrack(laneIndex);
        };
        addAndMakeVisible(autoTrimButton);

        clearButton.onClick = [this]
        {
            owner.pendingLaneClearCommands[laneIndex].fetch_add(1);
        };
        clearButton.setTooltip("Delete the recording and keep the lane");
        addAndMakeVisible(clearButton);

        removeButton.setTooltip("Remove this lane");
        removeButton.onClick = [this] { owner.askRemoveTrack(laneIndex); };
        addAndMakeVisible(removeButton);

        muteButton.onClick = [this]
        {
            owner.tracks[laneIndex].muted.store(muteButton.getToggleState());
        };
        addAndMakeVisible(muteButton);

        setMouseCursor(juce::MouseCursor::NormalCursor);
    }

    void refresh()
    {
        const auto& track = owner.tracks[laneIndex];
        titleLabel.setText("Lane " + juce::String(laneIndex + 1), juce::dontSendNotification);
        statusLabel.setText(owner.getTrackStatusText(laneIndex), juce::dontSendNotification);

        levelSlider.setValue(track.level.load(), juce::dontSendNotification);
        muteButton.setToggleState(track.muted.load(), juce::dontSendNotification);

        const bool ready = track.ready.load();
        levelSlider.setEnabled(true);
        const bool isFirstLoop = laneIndex == owner.masterTrackIndex.load();
        const bool onGrid = owner.gridLoop.load();
        autoTrimButton.setEnabled(ready && isFirstLoop && !onGrid);
        autoTrimButton.setTooltip(onGrid ? "This loop lasts whole bars: trimming would move it off the tempo"
            : isFirstLoop || !ready
            ? "Cut the silence at both ends"
            : "Only the first loop can be trimmed: trimming a layer would move it out of time");
        clearButton.setEnabled(ready || track.recording.load());
        muteButton.setEnabled(ready);
        removeButton.setEnabled(owner.currentTrackCount > 1 && owner.recordingTrackIndex.load() < 0);
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const bool ready = owner.tracks[laneIndex].ready.load();
        const bool recording = owner.tracks[laneIndex].recording.load();

        const auto accent = recording ? UiStyle::bad
                                      : ready ? UiStyle::accent : UiStyle::lampOff;

        UiStyle::drawCard(g, getLocalBounds(), recording ? UiStyle::cardRecording : UiStyle::card);
        g.setColour(accent);
        g.fillRoundedRectangle(6.0f, 10.0f, 4.0f, (float) getHeight() - 20.0f, 2.0f);

        auto waveformArea = getWaveformArea().toFloat();
        g.setColour(UiStyle::inset);
        g.fillRoundedRectangle(waveformArea, 8.0f);

        g.setColour(UiStyle::cardOutline);
        g.drawRoundedRectangle(waveformArea, 8.0f, 1.0f);

        drawGrid(g, waveformArea);
        drawWaveform(g, waveformArea);
        drawTrimOverlay(g, waveformArea);
        drawPlayhead(g, waveformArea);
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (!owner.tracks[laneIndex].ready.load())
            return;

        auto waveformArea = getWaveformArea();
        const auto startHandle = getTrimHandleRect(waveformArea, true);
        const auto endHandle = getTrimHandleRect(waveformArea, false);

        if (startHandle.contains(event.getPosition()))
        {
            draggingStartHandle = true;
            draggingEndHandle = false;
        }
        else if (endHandle.contains(event.getPosition()))
        {
            draggingStartHandle = false;
            draggingEndHandle = true;
        }
        else if (waveformArea.contains(event.getPosition()))
        {
            const int leftDistance = std::abs(event.x - startHandle.getCentreX());
            const int rightDistance = std::abs(event.x - endHandle.getCentreX());
            draggingStartHandle = leftDistance <= rightDistance;
            draggingEndHandle = !draggingStartHandle;
        }
    }

    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (!owner.tracks[laneIndex].ready.load())
            return;

        auto waveformArea = getWaveformArea();
        const float percent = positionToPercent(event.x, waveformArea);

        if (draggingStartHandle)
        {
            owner.setTrackTrimPercent(laneIndex, true, percent);
            refresh();
        }
        else if (draggingEndHandle)
        {
            const float endPercent = juce::jlimit(0.0f, 100.0f, 100.0f - percent);
            owner.setTrackTrimPercent(laneIndex, false, endPercent);
            refresh();
        }
    }

    void mouseMove(const juce::MouseEvent& event) override
    {
        if (!owner.tracks[laneIndex].ready.load())
            return;

        auto waveformArea = getWaveformArea();
        const auto startHandle = getTrimHandleRect(waveformArea, true);
        const auto endHandle = getTrimHandleRect(waveformArea, false);

        if (startHandle.contains(event.getPosition()) || endHandle.contains(event.getPosition()))
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
        else if (waveformArea.contains(event.getPosition()))
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        else
            setMouseCursor(juce::MouseCursor::NormalCursor);
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        draggingStartHandle = false;
        draggingEndHandle = false;
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(14, 10);
        area.removeFromLeft(8);

        auto top = area.removeFromTop(30);
        area.removeFromTop(10);
        waveformArea = area.reduced(8, 4);

        titleLabel.setBounds(top.removeFromLeft(74));
        removeButton.setBounds(top.removeFromRight(76));
        top.removeFromRight(6);
        clearButton.setBounds(top.removeFromRight(64));
        top.removeFromRight(6);
        autoTrimButton.setBounds(top.removeFromRight(92));
        top.removeFromRight(12);
        levelSlider.setBounds(top.removeFromRight(juce::jmin(260, top.getWidth() / 2)));
        top.removeFromRight(8);
        muteButton.setBounds(top.removeFromRight(30));
        top.removeFromRight(8);
        statusLabel.setBounds(top);
    }

private:
    juce::Rectangle<int> getWaveformArea() const
    {
        return waveformArea;
    }

    juce::Rectangle<int> getTrimHandleRect(const juce::Rectangle<int>& waveformBounds, bool startHandle) const
    {
        const auto& track = owner.tracks[laneIndex];
        const float percent = startHandle ? track.trimStartPercent.load() : 100.0f - track.trimEndPercent.load();
        const int x = waveformBounds.getX() + juce::roundToInt(waveformBounds.getWidth() * (percent / 100.0f));
        return { x - 7, waveformBounds.getY() - 4, 14, waveformBounds.getHeight() + 8 };
    }

    float positionToPercent(int x, const juce::Rectangle<int>& waveformBounds) const
    {
        if (waveformBounds.getWidth() <= 0)
            return 0.0f;

        return juce::jlimit(0.0f, 100.0f,
                            100.0f * static_cast<float>(x - waveformBounds.getX()) /
                                static_cast<float>(waveformBounds.getWidth()));
    }

    void drawGrid(juce::Graphics& g, const juce::Rectangle<float>& waveformBounds)
    {
        g.setColour(UiStyle::cardOutline);
        for (int i = 1; i < 4; ++i)
        {
            const float x = waveformBounds.getX() + waveformBounds.getWidth() * (static_cast<float>(i) / 4.0f);
            g.drawVerticalLine(juce::roundToInt(x), waveformBounds.getY(), waveformBounds.getBottom());
        }
    }

    void drawWaveform(juce::Graphics& g, const juce::Rectangle<float>& waveformBounds)
    {
        const juce::ScopedLock lock(owner.trackBufferLock);
        const auto& track = owner.tracks[laneIndex];
        const int totalSamples = track.recordedSamples.load();

        if (!track.ready.load() || totalSamples <= 0 || track.buffer.getNumSamples() <= 0)
        {
            g.setColour(UiStyle::textDim);
            g.drawFittedText("Empty lane", waveformBounds.toNearestInt(), juce::Justification::centred, 1);
            return;
        }

        const int channelCount = juce::jmax(1, track.buffer.getNumChannels());
        const auto usable = waveformBounds.reduced(4.0f);
        const int pixelWidth = juce::jmax(1, static_cast<int>(usable.getWidth()));

        juce::Path waveformPath;
        waveformPath.preallocateSpace(pixelWidth * 6);

        const float centreY = usable.getCentreY();
        const float halfHeight = juce::jmax(3.0f, usable.getHeight() * 0.44f);

        for (int x = 0; x < pixelWidth; ++x)
        {
            const int sampleStart = juce::jlimit(0, totalSamples - 1, juce::roundToInt((static_cast<float>(x) / pixelWidth) * totalSamples));
            const int sampleEnd = juce::jlimit(sampleStart + 1, totalSamples, juce::roundToInt((static_cast<float>(x + 1) / pixelWidth) * totalSamples));

            float peak = 0.0f;
            for (int sampleIndex = sampleStart; sampleIndex < sampleEnd; ++sampleIndex)
            {
                float localPeak = 0.0f;
                for (int channel = 0; channel < channelCount; ++channel)
                    localPeak = juce::jmax(localPeak, std::abs(track.buffer.getSample(channel, sampleIndex)));
                peak = juce::jmax(peak, localPeak);
            }

            const float yOffset = juce::jlimit(1.0f, halfHeight, peak * halfHeight);
            const float xPos = usable.getX() + static_cast<float>(x);

            waveformPath.startNewSubPath(xPos, centreY - yOffset);
            waveformPath.lineTo(xPos, centreY + yOffset);
        }

        g.setColour(track.recording.load() ? UiStyle::bad : UiStyle::accentText);
        g.strokePath(waveformPath, juce::PathStrokeType(1.4f));
    }

    void drawTrimOverlay(juce::Graphics& g, const juce::Rectangle<float>& waveformBounds)
    {
        const auto& track = owner.tracks[laneIndex];
        if (!track.ready.load())
            return;

        const float startPercent = track.trimStartPercent.load();
        const float endPercent = track.trimEndPercent.load();

        const float trimStartX = waveformBounds.getX() + waveformBounds.getWidth() * (startPercent / 100.0f);
        const float trimEndX = waveformBounds.getRight() - waveformBounds.getWidth() * (endPercent / 100.0f);

        g.setColour(UiStyle::card.withAlpha(0.82f));
        g.fillRect(waveformBounds.getX(), waveformBounds.getY(), trimStartX - waveformBounds.getX(), waveformBounds.getHeight());
        g.fillRect(trimEndX, waveformBounds.getY(), waveformBounds.getRight() - trimEndX, waveformBounds.getHeight());

        if (owner.seamAuditionEnabled.load()
            && laneIndex == owner.masterTrackIndex.load())
        {
            const int playbackLength = owner.getPlaybackLengthSamples(track);
            const int previewSamples = juce::jmin(
                playbackLength,
                juce::jmax(1, static_cast<int>(std::round(
                    owner.currentSampleRate * owner.seamPreviewLengthMs.load() / 1000.0))));
            const float previewWidth = waveformBounds.getWidth()
                * static_cast<float>(previewSamples) / static_cast<float>(juce::jmax(1, playbackLength));

            g.setColour(UiStyle::accentText.withAlpha(0.20f));
            g.fillRect(trimStartX, waveformBounds.getY(), previewWidth, waveformBounds.getHeight());
            g.fillRect(trimEndX - previewWidth, waveformBounds.getY(), previewWidth, waveformBounds.getHeight());
        }

        g.setColour(UiStyle::accentText);
        g.drawLine(trimStartX, waveformBounds.getY(), trimStartX, waveformBounds.getBottom(), 2.0f);
        g.drawLine(trimEndX, waveformBounds.getY(), trimEndX, waveformBounds.getBottom(), 2.0f);

        const auto startHandle = getTrimHandleRect(waveformBounds.toNearestInt(), true).toFloat();
        const auto endHandle = getTrimHandleRect(waveformBounds.toNearestInt(), false).toFloat();

        g.setColour(UiStyle::accentText);
        g.fillRoundedRectangle(startHandle.reduced(1.0f), 3.0f);
        g.fillRoundedRectangle(endHandle.reduced(1.0f), 3.0f);

        g.setColour(UiStyle::inset);
        g.fillRect(startHandle.getCentreX() - 1.0f, startHandle.getY() + 4.0f, 2.0f, startHandle.getHeight() - 8.0f);
        g.fillRect(endHandle.getCentreX() - 1.0f, endHandle.getY() + 4.0f, 2.0f, endHandle.getHeight() - 8.0f);

        g.setFont(UiStyle::makeFont(11.0f, true));
        g.setColour(UiStyle::textBright);
        g.drawText("in", juce::Rectangle<int>(juce::roundToInt(trimStartX) + 5, waveformBounds.getY() - 2, 18, 14), juce::Justification::centredLeft);
        g.drawText("out", juce::Rectangle<int>(juce::roundToInt(trimEndX) - 23, waveformBounds.getY() - 2, 24, 14), juce::Justification::centredRight);
    }

    void drawPlayhead(juce::Graphics& g, const juce::Rectangle<float>& waveformBounds)
    {
        const auto& track = owner.tracks[laneIndex];
        if (!track.ready.load())
            return;

        if (owner.seamAuditionEnabled.load() && laneIndex == owner.masterTrackIndex.load())
        {
            const int playbackLength = owner.getPlaybackLengthSamples(track);
            const int previewLength = juce::jmin(
                playbackLength,
                juce::jmax(1, static_cast<int>(std::round(
                    owner.currentSampleRate * owner.seamPreviewLengthMs.load() / 1000.0))));
            const int cycleLength = previewLength * 2;
            const int cyclePosition = owner.seamPreviewPosition.load() % juce::jmax(1, cycleLength);
            const int playbackPosition = cyclePosition < previewLength
                ? playbackLength - previewLength + cyclePosition
                : cyclePosition - previewLength;

            const float startX = waveformBounds.getX()
                + waveformBounds.getWidth() * (track.trimStartPercent.load() / 100.0f);
            const float endX = waveformBounds.getRight()
                - waveformBounds.getWidth() * (track.trimEndPercent.load() / 100.0f);
            const float x = startX + (endX - startX)
                * static_cast<float>(playbackPosition) / static_cast<float>(juce::jmax(1, playbackLength));

            g.setColour(UiStyle::textNormal);
            g.fillRect(x - 2.0f, waveformBounds.getY(), 4.0f, waveformBounds.getHeight());
            return;
        }

        if (owner.masterLoopLengthSamples.load() <= 0 || !owner.isTransportPlaying())
            return;

        const int loopLength = juce::jmax(1, owner.masterLoopLengthSamples.load());
        const int playheadSample = juce::jlimit(0, loopLength - 1, owner.masterTimelinePosition.load() % loopLength);

        const float startX = waveformBounds.getX() + waveformBounds.getWidth() * (track.trimStartPercent.load() / 100.0f);
        const float endX = waveformBounds.getRight() - waveformBounds.getWidth() * (track.trimEndPercent.load() / 100.0f);
        const float spanWidth = juce::jmax(1.0f, endX - startX);
        const float x = startX + spanWidth * (static_cast<float>(playheadSample) / static_cast<float>(loopLength));

        g.setColour(UiStyle::good);
        g.drawLine(x, waveformBounds.getY(), x, waveformBounds.getBottom(), 2.0f);
    }

    LooperTabComponent& owner;
    int laneIndex = 0;
    bool draggingStartHandle = false;
    bool draggingEndHandle = false;
    juce::Rectangle<int> waveformArea;

    juce::Label titleLabel;
    juce::Label statusLabel;
    juce::Slider levelSlider;
    juce::TextButton muteButton { "M" };
    juce::TextButton autoTrimButton { "Trim" };
    juce::TextButton clearButton { "Clear" };
    juce::TextButton removeButton { "Remove" };
    
};

LooperTabComponent::LooperTabComponent()
{
    defaultLoopDirectory = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("NewProject") // Original app name: keeps existing settings and loops.
        .getChildFile("Loops");

    UiStyle::setupTitle(headerLabel, "Looper");
    addAndMakeVisible(headerLabel);

    transportLabel.setFont(UiStyle::makeFont(12.0f));
    UiStyle::setThemeColour(transportLabel, juce::Label::textColourId, UiStyle::textDim);
    addAndMakeVisible(transportLabel);

    loopClock = std::make_unique<LoopClock>(*this);
    addAndMakeVisible(*loopClock);

    recordArmButton.setTooltip("Space");
    UiStyle::setThemeColour(recordArmButton, juce::TextButton::buttonColourId, UiStyle::primaryButton);
    UiStyle::setThemeColour(recordArmButton, juce::TextButton::textColourOffId, UiStyle::onAccent);
    recordArmButton.onClick = [this] { pressRecord(); };
    addAndMakeVisible(recordArmButton);

    stopButton.setTooltip("Esc");
    stopButton.onClick = [this] { pendingStopCommands.fetch_add(1); };
    addAndMakeVisible(stopButton);

    undoButton.setTooltip("Delete the last layer you recorded (Ctrl+Z)");
    undoButton.onClick = [this] { undoLastLayer(); };
    addAndMakeVisible(undoButton);

    clearButton.setTooltip("Delete every recording (Delete)");
    clearButton.onClick = [this] { askClearAll(); };
    addAndMakeVisible(clearButton);

    midiButton.setTooltip("Control the looper from a MIDI pad, key or footswitch");
    midiButton.onClick = [this] { showMidiMenu(); };
    addAndMakeVisible(midiButton);

    autoTrimCapturedToggle.setToggleState(true, juce::dontSendNotification);
    autoTrimCapturedToggle.onClick = [this]
    {
        autoTrimCapturedEnabled.store(autoTrimCapturedToggle.getToggleState());
    };
    addAndMakeVisible(autoTrimCapturedToggle);

    seamAuditionToggle.setToggleState(false, juce::dontSendNotification);
    seamAuditionToggle.onClick = [this]
    {
        seamAuditionEnabled.store(seamAuditionToggle.getToggleState());
        seamPreviewPosition.store(0);
    };
    addAndMakeVisible(seamAuditionToggle);

    seamPreviewLengthBox.setTooltip("Seam preview length");

    seamPreviewLengthBox.addItem("250 ms", 1);
    seamPreviewLengthBox.addItem("500 ms", 2);
    seamPreviewLengthBox.addItem("1 sec", 3);
    seamPreviewLengthBox.addItem("2 sec", 4);
    seamPreviewLengthBox.setSelectedId(3, juce::dontSendNotification);
    seamPreviewLengthBox.onChange = [this]
    {
        const int lengthMs = seamPreviewLengthBox.getSelectedId() == 1 ? 250
            : seamPreviewLengthBox.getSelectedId() == 2 ? 500
            : seamPreviewLengthBox.getSelectedId() == 4 ? 2000
                                                        : 1000;
        seamPreviewLengthMs.store(lengthMs);
        seamPreviewPosition.store(0);
    };
    addAndMakeVisible(seamPreviewLengthBox);

    tempoModeLabel.setText("Tempo", juce::dontSendNotification);
    tempoModeLabel.setFont(UiStyle::makeFont(13.0f));
    UiStyle::setThemeColour(tempoModeLabel, juce::Label::textColourId, UiStyle::textDim);
    addAndMakeVisible(tempoModeLabel);

    tempoModeBox.addItem("Free: loop sets the tempo", 1);
    tempoModeBox.addItem("Grid: tempo sets the loop", 2);
    tempoModeBox.setSelectedId(1, juce::dontSendNotification);
    tempoModeBox.setTooltip("Free: record any length, the BPM follows.\n"
                            "Grid: four clicks, then plugins that follow the tempo and the recording start together. The loop lasts whole bars.\n"
                            "Clear the looper to change this.");
    tempoModeBox.onChange = [this] { gridMode.store(tempoModeBox.getSelectedId() == 2); };
    addAndMakeVisible(tempoModeBox);

    for (const int beats : { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 20, 24, 28, 32,
                             40, 48, 56, 64, 80, 96, 112, 128, 256, 512, 1024 })
        loopBeatsBox.addItem(juce::String(beats) + (beats == 1 ? " beat" : " beats"), beats);
    loopBeatsBox.setTextWhenNothingSelected("Beats");
    loopBeatsBox.setTooltip("How many beats the first loop lasts. Change it if the BPM was guessed wrong.");
    loopBeatsBox.onChange = [this]
    {
        if (loopBeatsBox.getSelectedId() > 0)
            requestedBeats.store(loopBeatsBox.getSelectedId());
    };
    addAndMakeVisible(loopBeatsBox);

    gridBarsBox.addItem("Manual", manualLengthId);
    for (const int bars : { 1, 2, 4, 8, 12, 16, 32 })
        gridBarsBox.addItem(juce::String(bars) + (bars == 1 ? " bar" : " bars"), bars);
    gridBarsBox.setSelectedId(manualLengthId, juce::dontSendNotification);
    gridBarsBox.setTooltip("Length of the first loop. The recording stops by itself.\n"
                           "Manual: press Record again to finish.");
    gridBarsBox.onChange = [this]
    {
        gridBars.store(gridBarsBox.getSelectedId() == manualLengthId ? 0 : gridBarsBox.getSelectedId());
    };
    addChildComponent(gridBarsBox);

    saveLoopButton.onClick = [this] { saveCurrentLoopSet(); };
    addAndMakeVisible(saveLoopButton);

    saveLoopAsButton.setTooltip("Save under a new name");
    saveLoopAsButton.onClick = [this] { saveNamedLoopSet(); };
    addAndMakeVisible(saveLoopAsButton);

    loadLoopButton.onClick = [this] { showLoadLoopSetDialog(); };
    addAndMakeVisible(loadLoopButton);

    loadAutosaveButton.onClick = [this]
    {
        // Autosave.old only exists if the app stopped while swapping in a new copy.
        const auto autosaveDirectory = getAutosaveDirectory();
        if (loadLoopSet(autosaveDirectory) || loadLoopSet(autosaveDirectory.getSiblingFile("Autosave.old")))
        {
            currentLoopSet = juce::File();      // it can come from any set: ask for a name
            markAutosaveUpToDate();
        }
        else
            juce::Logger::writeToLog("No valid loop autosave was found.");
    };
    addAndMakeVisible(loadAutosaveButton);

    chooseLoopDirectoryButton.onClick = [this] { chooseLoopDirectory(); };
    addAndMakeVisible(chooseLoopDirectoryButton);

    loopDirectoryLabel.setFont(UiStyle::makeFont(12.0f));
    UiStyle::setThemeColour(loopDirectoryLabel, juce::Label::textColourId, UiStyle::textDim);
    addAndMakeVisible(loopDirectoryLabel);
    updateLoopDirectoryLabel();

    lanesContainer = std::make_unique<juce::Component>();
    lanesViewport.setViewedComponent(lanesContainer.get(), false);
    lanesViewport.setScrollBarsShown(true, false);
    addAndMakeVisible(lanesViewport);

    AddLaneButton.setButtonText("+ Lane");
    UiStyle::setThemeColour(AddLaneButton, juce::TextButton::buttonColourId, UiStyle::primaryButton);
    UiStyle::setThemeColour(AddLaneButton, juce::TextButton::textColourOffId, UiStyle::onAccent);
    AddLaneButton.onClick = [this]
    {
        setTrackCount(currentTrackCount + 1);
    };
    addAndMakeVisible(AddLaneButton);

    // for (int laneIndex = 0; laneIndex < maxTracks-2; ++laneIndex)
    // {
    //     laneUi[laneIndex] = std::make_unique<LaneComponent>(*this, laneIndex);
    //     lanesContainer->addAndMakeVisible(laneUi[laneIndex].get());
    // }
    ensureLaneUiExists(0);

    startTimerHz(15);
}

LooperTabComponent::~LooperTabComponent()
{
    // Audio has stopped by now: write anything not saved yet before closing.
    stopTimer();
    autosave(true);
}

void LooperTabComponent::prepareToPlay(double sampleRate, int blockSize)
{
    currentSampleRate = sampleRate;
    currentBlockSize = blockSize;
    masterTimelinePosition.store(0);
}

void LooperTabComponent::releaseResources()
{
    transportMode.store(static_cast<int>(TransportMode::Stopped));
    recordingTrackIndex.store(-1);
    armedTrackIndex.store(-1);
}

std::unique_ptr<juce::XmlElement> LooperTabComponent::createStateXml() const
{
    auto stateXml = std::make_unique<juce::XmlElement>("LOOPER_STATE");
    stateXml->setAttribute("trackCount", currentTrackCount);
    stateXml->setAttribute("autoTrimCapturedEnabled", autoTrimCapturedEnabled.load());
    stateXml->setAttribute("gridMode", gridMode.load());
    stateXml->setAttribute("gridBars", gridBars.load());
    stateXml->setAttribute("loopDirectory", defaultLoopDirectory.getFullPathName());

    for (int laneIndex = 0; laneIndex < currentTrackCount; ++laneIndex)
    {
        auto trackXml = std::make_unique<juce::XmlElement>("TRACK");
        trackXml->setAttribute("index", laneIndex);
        trackXml->setAttribute("level", tracks[laneIndex].level.load());
        stateXml->addChildElement(trackXml.release());
    }

    return stateXml;
}

juce::File LooperTabComponent::getAutosaveDirectory() const
{
    return defaultLoopDirectory.getChildFile("Autosave");
}

void LooperTabComponent::updateLoopDirectoryLabel()
{
    loopDirectoryLabel.setText("Save folder: " + defaultLoopDirectory.getFullPathName(),
                               juce::dontSendNotification);
    chooseLoopDirectoryButton.setTooltip("Choose where sets are saved. Now: " + defaultLoopDirectory.getFullPathName());
}

void LooperTabComponent::chooseLoopDirectory()
{
    loopFileChooser = std::make_unique<juce::FileChooser>("Choose loop save folder");
    loopFileChooser->launchAsync(juce::FileBrowserComponent::openMode
                                     | juce::FileBrowserComponent::canSelectDirectories,
                                 [this](const juce::FileChooser& chooser)
                                 {
                                     if (chooser.getResult().isDirectory())
                                     {
                                         defaultLoopDirectory = chooser.getResult();
                                         defaultLoopDirectory.createDirectory();
                                         updateLoopDirectoryLabel();
                                     }
                                     loopFileChooser.reset();
                                 });
}

bool LooperTabComponent::openLoopSet(const juce::File& directory)
{
    if (!loadLoopSet(directory))
        return false;
    // The recovery copies are listed too, but saving a song must not replace them.
    currentLoopSet = directory.getFileName().startsWith("Autosave") ? juce::File() : directory;
    loopSetSavedAt = 0;
    return true;
}

// Everything is written to a temporary folder first, so that a full disk or a crash
// cannot damage the set that is replaced. Other files in the folder are kept.
bool LooperTabComponent::overwriteLoopSet(const juce::File& directory)
{
    const auto temp = directory.getSiblingFile(directory.getFileName() + ".saving");
    temp.deleteRecursively();
    if (!saveLoopSet(temp) || !directory.createDirectory())
    {
        temp.deleteRecursively();
        return false;
    }

    // state.xml goes last. On failure the temporary folder stays: it is a complete set.
    for (int lane = 1; lane <= maxTracks; ++lane)
    {
        const auto name = "track" + juce::String(lane) + ".wav";
        const auto written = temp.getChildFile(name);
        const auto target = directory.getChildFile(name);
        if (written.existsAsFile() ? !written.moveFileTo(target) : !target.deleteFile())
            return false;
    }
    if (!temp.getChildFile("state.xml").moveFileTo(directory.getChildFile("state.xml")))
        return false;

    temp.deleteRecursively();
    currentLoopSet = directory;
    loopSetSavedAt = juce::Time::getMillisecondCounter();
    return true;
}

void LooperTabComponent::saveLoopSetTo(const juce::File& directory)
{
    if (!overwriteLoopSet(directory))
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Save set",
            "Could not save \"" + directory.getFileName() + "\". Check that the disk is not full and that "
            "no other program uses its files.\n\n" + directory.getFullPathName(), {}, this);
}

void LooperTabComponent::saveCurrentLoopSet()
{
    if (!saveLoopButton.isEnabled())
        return;
    if (currentLoopSet == juce::File())
        saveNamedLoopSet();
    else
        saveLoopSetTo(currentLoopSet);
}

void LooperTabComponent::saveNamedLoopSet()
{
    defaultLoopDirectory.createDirectory();
    const auto suggested = currentLoopSet == juce::File() ? juce::String("New Song") : currentLoopSet.getFileName();
    loopFileChooser = std::make_unique<juce::FileChooser>(
        "Name loop set", defaultLoopDirectory.getChildFile(suggested + ".loop"), "*.loop");
    loopFileChooser->launchAsync(juce::FileBrowserComponent::saveMode
                                     | juce::FileBrowserComponent::canSelectFiles,
                                 [this](const juce::FileChooser& chooser)
                                 {
                                     const auto selectedFile = chooser.getResult();
                                     if (selectedFile != juce::File())
                                     {
                                         auto songName = selectedFile.getFileNameWithoutExtension();
                                         if (songName.isNotEmpty())
                                         {
                                             const auto songDirectory = defaultLoopDirectory.getChildFile(songName);
                                             if (songDirectory == currentLoopSet
                                                 || !songDirectory.getChildFile("state.xml").existsAsFile())
                                             {
                                                 saveLoopSetTo(songDirectory);
                                             }
                                             else
                                             {
                                                 juce::Component::SafePointer<LooperTabComponent> safeThis(this);
                                                 juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon,
                                                     "Save set", "\"" + songName + "\" already exists. Replace it?",
                                                     "Replace", "Cancel", this,
                                                     juce::ModalCallbackFunction::create([safeThis, songDirectory](int result)
                                                     {
                                                         if (result != 0 && safeThis != nullptr)
                                                             safeThis->saveLoopSetTo(songDirectory);
                                                     }));
                                             }
                                         }
                                     }
                                     loopFileChooser.reset();
                                 });
}

void LooperTabComponent::showLoadLoopSetDialog()
{
    juce::Array<juce::File> songDirectories;
    juce::StringArray songNames;
    for (const auto& entry : juce::RangedDirectoryIterator(defaultLoopDirectory, false, "*", juce::File::findDirectories))
    {
        if (entry.getFile().getChildFile("state.xml").existsAsFile())
        {
            songDirectories.add(entry.getFile());
            songNames.add(entry.getFile().getFileName());
        }
    }

    if (songDirectories.isEmpty())
    {
        juce::Logger::writeToLog("No saved loop sets found in " + defaultLoopDirectory.getFullPathName());
        return;
    }

    loopLoadWindow = std::make_unique<juce::AlertWindow>(
        "Load Loop Set", "Choose a saved song:", juce::AlertWindow::NoIcon);

    for (int index = 0; index < songNames.size(); ++index)
        loopLoadWindow->addButton(songNames[index], index + 1);

    loopLoadWindow->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    loopLoadWindow->enterModalState(true,
        juce::ModalCallbackFunction::create([this, songDirectories](int result)
        {
            if (result > 0 && result <= songDirectories.size()
                && !openLoopSet(songDirectories[result - 1]))
                juce::Logger::writeToLog("Failed to load loop set: " + songDirectories[result - 1].getFullPathName());

            loopLoadWindow.reset();
        }));
    loopLoadWindow->setVisible(true);
}

juce::String LooperTabComponent::getAutosaveParameterSignature() const
{
    juce::String signature;
    signature << currentTrackCount << '|' << (int) autoTrimCapturedEnabled.load()
              << '|' << loopBeats.load() << '|' << (int) gridLoop.load();
    for (int laneIndex = 0; laneIndex < currentTrackCount; ++laneIndex)
    {
        const auto& track = tracks[laneIndex];
        signature << '|' << track.level.load() << ',' << (int) track.muted.load()
                  << ',' << track.trimStartPercent.load() << ',' << track.trimEndPercent.load()
                  << ',' << track.latencyOffset.load();
    }
    return signature;
}

void LooperTabComponent::markAutosaveUpToDate()
{
    savedAudioRevision = pendingAudioRevision = audioRevision.load();
    savedParameterSignature = pendingParameterSignature = getAutosaveParameterSignature();
}

// Writes the audio into a temporary folder and swaps it in, so a valid copy exists at
// every moment. The first write of a run keeps the previous session as "Autosave.previous".
bool LooperTabComponent::writeAutosaveAudio()
{
    const auto target = getAutosaveDirectory();
    const auto temp = target.getSiblingFile("Autosave.tmp");
    const auto old = target.getSiblingFile(autosaveRotatedThisRun ? "Autosave.old" : "Autosave.previous");

    temp.deleteRecursively();
    if (!saveLoopSet(temp))
    {
        temp.deleteRecursively();
        return false;
    }

    old.deleteRecursively();
    if (target.exists() && !target.moveFileTo(old))
    {
        temp.deleteRecursively();
        return false;
    }

    if (!temp.moveFileTo(target))
    {
        old.moveFileTo(target);
        return false;
    }

    if (autosaveRotatedThisRun)
        old.deleteRecursively();
    autosaveRotatedThisRun = true;
    return true;
}

// Message thread. Saves whenever the loops or their settings changed, once they have
// been stable for a second (a dragged slider is written once, not 15 times a second).
void LooperTabComponent::autosave(bool force)
{
    if (!force && recordingTrackIndex.load() >= 0)
        return;

    const auto revision = audioRevision.load();
    const auto parameters = getAutosaveParameterSignature();
    const bool audioChanged = revision != savedAudioRevision;
    if (!audioChanged && parameters == savedParameterSignature)
        return;

    if (!force)
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (revision != pendingAudioRevision || parameters != pendingParameterSignature)
        {
            pendingAudioRevision = revision;
            pendingParameterSignature = parameters;
            pendingChangeSeenAt = now;
            return;
        }

        if (now - pendingChangeSeenAt < 1000)
            return;
    }

    // Nothing recorded (after "Clear all", for instance): the last copy is kept.
    if (getTrackCountReady() > 0)
    {
        const bool needsAudio = audioChanged || !getAutosaveDirectory().getChildFile("state.xml").existsAsFile();
        const bool saved = needsAudio ? writeAutosaveAudio() : saveLoopSet(getAutosaveDirectory(), false);
        if (!saved)
        {
            juce::Logger::writeToLog("Failed to update loop autosave.");
            return;   // tried again at the next timer tick
        }
    }

    savedAudioRevision = pendingAudioRevision = revision;
    savedParameterSignature = pendingParameterSignature = parameters;
}

bool LooperTabComponent::writeTrackAudio(const juce::File& file,
                                         const juce::AudioBuffer<float>& buffer,
                                         int numSamples) const
{
    if (numSamples <= 0 || buffer.getNumChannels() <= 0)
        return false;

    file.getParentDirectory().createDirectory();

    juce::WavAudioFormat wavFormat;
    auto fileOutputStream = file.createOutputStream();
    if (fileOutputStream == nullptr)
        return false;
    std::unique_ptr<juce::OutputStream> outputStream(fileOutputStream.release());

    auto options = juce::AudioFormatWriterOptions()
        .withSampleRate(currentSampleRate)
        .withNumChannels(buffer.getNumChannels())
        .withBitsPerSample(32)
        .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    auto writer = wavFormat.createWriterFor(outputStream, options);

    if (writer == nullptr)
        return false;

    return writer->writeFromAudioSampleBuffer(buffer, 0, numSamples);
}

bool LooperTabComponent::readTrackAudio(const juce::File& file, juce::AudioBuffer<float>& buffer) const
{
    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->numChannels <= 0)
        return false;

    const int numChannels = static_cast<int>(reader->numChannels);
    const int sourceSamples = static_cast<int>(reader->lengthInSamples);

    // Same rate: an exact copy, so that loading and saving again never changes a loop.
    if (juce::approximatelyEqual(reader->sampleRate, currentSampleRate))
    {
        buffer.setSize(numChannels, sourceSamples);
        return reader->read(&buffer, 0, sourceSamples, 0, true, true);
    }

    constexpr int padding = 16;     // the interpolator reads a little past the end
    juce::AudioBuffer<float> sourceBuffer(numChannels, sourceSamples + padding);
    sourceBuffer.clear();
    if (!reader->read(&sourceBuffer, 0, sourceSamples, 0, true, true))
        return false;

    const int targetSamples = juce::jmax(1, juce::roundToInt(
        sourceSamples * currentSampleRate / reader->sampleRate));
    buffer.setSize(numChannels, targetSamples);

    for (int channel = 0; channel < numChannels; ++channel)
    {
        juce::LagrangeInterpolator interpolator;
        interpolator.reset();

        // Fed in advance, so that the result does not come out late.
        constexpr int latency = 2;
        float unused[latency];
        const float* source = sourceBuffer.getReadPointer(channel);
        const int consumed = interpolator.process(1.0, source, unused, latency);
        interpolator.process(
            reader->sampleRate / currentSampleRate,
            source + consumed,
            buffer.getWritePointer(channel),
            targetSamples);
    }

    return true;
}

// Only finished lanes are written: a lane that is still recording is left out.
// With writeAudio false only state.xml is rewritten (the WAV files must be current).
bool LooperTabComponent::saveLoopSet(const juce::File& directory, bool writeAudio)
{
    if (!directory.createDirectory())
        return false;

    std::array<juce::AudioBuffer<float>, maxTracks> snapshots;
    std::array<int, maxTracks> sampleCounts {};
    auto stateXml = std::make_unique<juce::XmlElement>("LOOP_SET");
    stateXml->setAttribute("sampleRate", currentSampleRate);
    stateXml->setAttribute("trackCount", currentTrackCount);
    stateXml->setAttribute("autoTrimCapturedEnabled", autoTrimCapturedEnabled.load());
    stateXml->setAttribute("loopBeats", loopBeats.load());
    stateXml->setAttribute("gridLoop", gridLoop.load());

    {
        const juce::ScopedLock lock(trackBufferLock);
        for (int laneIndex = 0; laneIndex < currentTrackCount; ++laneIndex)
        {
            const auto& track = tracks[laneIndex];
            const int sampleCount = track.ready.load() ? juce::jmax(0, track.recordedSamples.load()) : 0;
            sampleCounts[laneIndex] = sampleCount;

            auto trackXml = std::make_unique<juce::XmlElement>("TRACK");
            trackXml->setAttribute("index", laneIndex);
            trackXml->setAttribute("samples", sampleCount);
            trackXml->setAttribute("level", track.level.load());
            trackXml->setAttribute("muted", track.muted.load());
            trackXml->setAttribute("trimStart", track.trimStartPercent.load());
            trackXml->setAttribute("trimEnd", track.trimEndPercent.load());
            trackXml->setAttribute("latencyMs", 1000.0 * track.latencyOffset.load() / currentSampleRate);
            stateXml->addChildElement(trackXml.release());

            if (writeAudio && sampleCount > 0 && track.buffer.getNumChannels() > 0)
            {
                snapshots[laneIndex].setSize(track.buffer.getNumChannels(), sampleCount);
                snapshots[laneIndex].clear();
                const int copiedSamples = juce::jmin(sampleCount, track.buffer.getNumSamples());
                for (int channel = 0; channel < track.buffer.getNumChannels(); ++channel)
                    snapshots[laneIndex].copyFrom(channel, 0, track.buffer, channel, 0, copiedSamples);
            }
        }
    }

    if (!writeAudio)
        return directory.getChildFile("state.xml").replaceWithText(stateXml->toString());

    for (int laneIndex = 0; laneIndex < currentTrackCount; ++laneIndex)
    {
        if (sampleCounts[laneIndex] <= 0)
            continue;

        if (!writeTrackAudio(directory.getChildFile("track" + juce::String(laneIndex + 1) + ".wav"),
                             snapshots[laneIndex], sampleCounts[laneIndex]))
            return false;
    }

    for (const auto& entry : juce::RangedDirectoryIterator(directory, false, "track*.wav", juce::File::findFiles))
    {
        const auto fileName = entry.getFile().getFileNameWithoutExtension();
        const int laneIndex = fileName.substring(5).getIntValue() - 1;
        if (laneIndex >= currentTrackCount || laneIndex < 0 || sampleCounts[laneIndex] <= 0)
            entry.getFile().deleteFile();
    }

    return directory.getChildFile("state.xml").replaceWithText(stateXml->toString());
}

bool LooperTabComponent::loadLoopSet(const juce::File& directory)
{
    const auto stateFile = directory.getChildFile("state.xml");
    if (!stateFile.existsAsFile())
        return false;

    auto stateXml = juce::XmlDocument::parse(stateFile);
    if (stateXml == nullptr || !stateXml->hasTagName("LOOP_SET"))
        return false;

    const int desiredTrackCount = juce::jlimit(0, maxTracks,
        stateXml->getIntAttribute("trackCount", currentTrackCount));
    const double savedRate = stateXml->getDoubleAttribute("sampleRate", currentSampleRate);
    const double rateRatio = savedRate > 0.0 ? currentSampleRate / savedRate : 1.0;
    std::array<juce::AudioBuffer<float>, maxTracks> loadedBuffers;
    std::array<int, maxTracks> sampleCounts {};
    std::array<float, maxTracks> levels {};
    std::array<float, maxTracks> trimStarts {};
    std::array<float, maxTracks> trimEnds {};
    std::array<bool, maxTracks> muted {};
    std::array<int, maxTracks> latencies {};

    for (auto* trackXml = stateXml->getFirstChildElement(); trackXml != nullptr; trackXml = trackXml->getNextElement())
    {
        if (!trackXml->hasTagName("TRACK"))
            continue;

        const int laneIndex = trackXml->getIntAttribute("index", -1);
        if (laneIndex < 0 || laneIndex >= desiredTrackCount)
            continue;

        const auto audioFile = directory.getChildFile("track" + juce::String(laneIndex + 1) + ".wav");
        if (!audioFile.existsAsFile() || !readTrackAudio(audioFile, loadedBuffers[laneIndex]))
            continue;

        // The audio was converted to the current sample rate, so its length is too.
        const int loadedSamples = loadedBuffers[laneIndex].getNumSamples();
        const int savedSamples = trackXml->getIntAttribute("samples", 0);
        sampleCounts[laneIndex] = savedSamples <= 0 ? loadedSamples
            : juce::jmin(loadedSamples, juce::roundToInt(savedSamples * rateRatio));
        levels[laneIndex] = static_cast<float>(trackXml->getDoubleAttribute("level", 1.0));
        trimStarts[laneIndex] = static_cast<float>(trackXml->getDoubleAttribute("trimStart", 0.0));
        trimEnds[laneIndex] = static_cast<float>(trackXml->getDoubleAttribute("trimEnd", 0.0));
        muted[laneIndex] = trackXml->getBoolAttribute("muted", false);
        latencies[laneIndex] = juce::roundToInt(trackXml->getDoubleAttribute("latencyMs", 0.0) * currentSampleRate / 1000.0);
    }

    setTrackCount(desiredTrackCount);
    {
        const juce::ScopedLock lock(trackBufferLock);
        for (int laneIndex = 0; laneIndex < maxTracks; ++laneIndex)
        {
            auto& track = tracks[laneIndex];
            track.buffer.setSize(0, 0);
            track.recordedSamples.store(0);
            track.ready.store(false);
            track.recording.store(false);
            track.recordPosition = 0;
            track.playbackPosition = 0;

            if (laneIndex >= desiredTrackCount || sampleCounts[laneIndex] <= 0)
                continue;

            track.buffer.makeCopyOf(loadedBuffers[laneIndex]);
            track.recordedSamples.store(sampleCounts[laneIndex]);
            track.trimStartPercent.store(juce::jlimit(0.0f, 99.0f, trimStarts[laneIndex]));
            track.trimEndPercent.store(juce::jlimit(0.0f, 99.0f, trimEnds[laneIndex]));
            track.level.store(juce::jlimit(0.0f, 2.0f, levels[laneIndex]));
            track.muted.store(muted[laneIndex]);
            track.latencyOffset.store(juce::jlimit(0, juce::jmax(0, sampleCounts[laneIndex] - 1), latencies[laneIndex]));
            track.ready.store(true);
        }
    }

    {
        const juce::ScopedLock processGuard(processLock);
        transportMode.store(static_cast<int>(TransportMode::Stopped));
        recordingTrackIndex.store(-1);
        armedTrackIndex.store(-1);
        lastLayerIndex.store(-1);
        recalculateMasterLoop();
        gridLoop.store(stateXml->getBoolAttribute("gridLoop", false));
        requestedBeats.store(juce::jmax(0, stateXml->getIntAttribute("loopBeats", 0)));
    }
    refreshLaneUi();
    audioRevision.fetch_add(1);
    return true;
}

void LooperTabComponent::restoreStateFromXml(const juce::XmlElement& stateXml)
{
    auto desiredTrackCount = juce::jlimit(0, maxTracks, stateXml.getIntAttribute("trackCount", currentTrackCount));
    setTrackCount(desiredTrackCount);

    auto autoTrimState = stateXml.getBoolAttribute("autoTrimCapturedEnabled", true);
    autoTrimCapturedEnabled.store(autoTrimState);
    autoTrimCapturedToggle.setToggleState(autoTrimState, juce::dontSendNotification);

    const bool grid = stateXml.getBoolAttribute("gridMode", false);
    gridMode.store(grid);
    tempoModeBox.setSelectedId(grid ? 2 : 1, juce::dontSendNotification);
    const int bars = stateXml.getIntAttribute("gridBars", 0);
    const bool knownLength = bars > 0 && gridBarsBox.indexOfItemId(bars) >= 0;
    gridBars.store(knownLength ? bars : 0);
    gridBarsBox.setSelectedId(knownLength ? bars : manualLengthId, juce::dontSendNotification);

    const auto savedDirectory = stateXml.getStringAttribute("loopDirectory");
    if (savedDirectory.isNotEmpty())
    {
        defaultLoopDirectory = juce::File(savedDirectory);
        updateLoopDirectoryLabel();
    }

    for (auto* trackXml = stateXml.getFirstChildElement(); trackXml != nullptr; trackXml = trackXml->getNextElement())
    {
        if (!trackXml->hasTagName("TRACK"))
            continue;

        const auto trackIndex = trackXml->getIntAttribute("index", -1);
        if (trackIndex < 0 || trackIndex >= currentTrackCount)
            continue;

        setTrackLevel(trackIndex, trackXml->getDoubleAttribute("level", 1.0));
    }

    refreshLaneUi();
}

void LooperTabComponent::setTrackCount(int trackCount)
{
    const auto clampedCount = juce::jlimit(0, maxTracks, trackCount);

    for (int laneIndex = currentTrackCount; laneIndex < clampedCount; ++laneIndex)
        ensureLaneUiExists(laneIndex);

    currentTrackCount = clampedCount;

    for (int laneIndex = 0; laneIndex < maxTracks; ++laneIndex)
        if (laneUi[laneIndex] != nullptr)
            laneUi[laneIndex]->setVisible(laneIndex < currentTrackCount);

    resized();
    refreshLaneUi();
}

void LooperTabComponent::setTrackLevel(int trackIndex, float level)
{
    if (trackIndex < 0 || trackIndex >= currentTrackCount)
        return;

    tracks[trackIndex].level.store(juce::jlimit(0.0f, 2.0f, level));

    if (laneUi[trackIndex] != nullptr)
        laneUi[trackIndex]->refresh();
}

float LooperTabComponent::getTrackLevel(int trackIndex) const
{
    if (trackIndex < 0 || trackIndex >= currentTrackCount)
        return 1.0f;

    return tracks[trackIndex].level.load();
}

void LooperTabComponent::ensureLaneUiExists(int laneIndex)
{
    if (laneIndex < 0 || laneIndex >= maxTracks)
        return;

    if (laneUi[laneIndex] == nullptr)
        laneUi[laneIndex] = std::make_unique<LaneComponent>(*this, laneIndex);

    lanesContainer->addAndMakeVisible(laneUi[laneIndex].get());
}

bool LooperTabComponent::handleKeyPress(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey)
    {
        pressRecord();
        return true;
    }

    if (key == juce::KeyPress('s', juce::ModifierKeys::ctrlModifier, 0) && isShowing())
    {
        saveCurrentLoopSet();
        return true;
    }

    if (key == juce::KeyPress('z', juce::ModifierKeys::ctrlModifier, 0) && isShowing())
    {
        undoLastLayer();
        return true;
    }

    if (key == juce::KeyPress::escapeKey)
    {
        pendingStopCommands.fetch_add(1);
        return true;
    }

    if ((key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) && isShowing())
    {
        askClearAll();
        return true;
    }

    return false;
}

void LooperTabComponent::paint(juce::Graphics& g)
{
    g.fillAll(UiStyle::background);
    UiStyle::drawCard(g, toolbarArea);
}

void LooperTabComponent::resized()
{
    auto area = getLocalBounds().reduced(8, 4);
    auto header = area.removeFromTop(42);
    AddLaneButton.setBounds(header.removeFromRight(96).reduced(0, 4));
    header.removeFromRight(8);
    midiButton.setBounds(header.removeFromRight(72).reduced(0, 4));
    headerLabel.setBounds(header.removeFromLeft(100));
    transportLabel.setBounds(header);
    area.removeFromTop(4);

    // Narrow window: the switches get a row of their own.
    const bool roomy = area.getWidth() >= 1000;
    toolbarArea = area.removeFromTop(toolbarHeight + (roomy ? 0 : 38));
    auto toolbar = toolbarArea.reduced(12, 10);
    loopClock->setBounds(toolbar.removeFromLeft(toolbar.getHeight()));
    toolbar.removeFromLeft(14);

    const auto place = [](juce::Rectangle<int>& row, juce::Component& component, int width)
    {
        component.setBounds(row.removeFromLeft(width));
        row.removeFromLeft(8);
    };

    auto transportRow = toolbar.removeFromTop(40);
    place(transportRow, recordArmButton, 124);
    place(transportRow, stopButton, 76);
    place(transportRow, undoButton, 96);
    place(transportRow, clearButton, 86);
    transportRow.removeFromLeft(8);
    auto switchRow = roomy ? transportRow : juce::Rectangle<int>();
    if (!roomy)
    {
        toolbar.removeFromTop(8);
        switchRow = toolbar.removeFromTop(30);
    }
    place(switchRow, autoTrimCapturedToggle, 160);
    place(switchRow, seamAuditionToggle, 124);
    seamPreviewLengthBox.setBounds(switchRow.removeFromLeft(84).reduced(0, roomy ? 5 : 1));

    toolbar.removeFromTop(8);
    auto tempoRow = toolbar.removeFromTop(30);
    place(tempoRow, tempoModeLabel, 52);
    place(tempoRow, tempoModeBox, 220);
    gridBarsBox.setBounds(tempoRow.withWidth(110));     // one or the other is shown
    place(tempoRow, loopBeatsBox, 110);

    toolbar.removeFromTop(10);
    auto fileRow = toolbar.removeFromTop(30);
    place(fileRow, saveLoopButton, 84);
    place(fileRow, saveLoopAsButton, 78);
    place(fileRow, loadLoopButton, 84);
    place(fileRow, loadAutosaveButton, 116);
    place(fileRow, chooseLoopDirectoryButton, 110);
    loopDirectoryLabel.setBounds(fileRow);
    loopDirectoryLabel.setVisible(fileRow.getWidth() >= 150);     // otherwise see the tooltip

    area.removeFromTop(10);
    lanesViewport.setBounds(area);

    if (lanesContainer == nullptr)
        return;

    const int height = currentTrackCount * (laneHeight + laneSpacing);
    const bool scrolls = height > lanesViewport.getHeight();
    const int width = lanesViewport.getWidth() - (scrolls ? lanesViewport.getScrollBarThickness() + 4 : 0);
    lanesContainer->setSize(juce::jmax(1, width), juce::jmax(1, height));

    for (int laneIndex = 0; laneIndex < currentTrackCount; ++laneIndex)
        laneUi[laneIndex]->setBounds(0, laneIndex * (laneHeight + laneSpacing), lanesContainer->getWidth(), laneHeight);
}

void LooperTabComponent::timerCallback()
{
    autosave(false);
    refreshLaneUi();
    const bool masterReady = masterTrackIndex.load() >= 0
        && tracks[masterTrackIndex.load()].ready.load();
    seamAuditionToggle.setEnabled(masterReady && recordingTrackIndex.load() < 0);
    if (!masterReady && seamAuditionEnabled.load())
    {
        seamAuditionEnabled.store(false);
        seamAuditionToggle.setToggleState(false, juce::dontSendNotification);
    }
    recordArmButton.setButtonText(getRecordButtonText());
    refreshTempoControls();

    // Once everything is cleared the next loop is a new song: it must not replace the old one.
    const bool idle = recordingTrackIndex.load() < 0;
    if (getTrackCountReady() == 0 && idle)
        currentLoopSet = juce::File();
    saveLoopButton.setEnabled(getTrackCountReady() > 0 && idle);
    saveLoopAsButton.setEnabled(saveLoopButton.isEnabled());
    saveLoopButton.setTooltip(currentLoopSet == juce::File() ? juce::String("Save under a name (Ctrl+S)")
        : "Save over \"" + currentLoopSet.getFileName() + "\" (Ctrl+S)");
    undoButton.setEnabled(lastLayerIndex.load() >= 0 || recordingTrackIndex.load() > 0);
    clearButton.setEnabled(getTrackCountReady() > 0 || recordingTrackIndex.load() >= 0);

    const bool learning = engine != nullptr && engine->isLearningLooperMidi();
    const bool clearPending = midiClearPressedAt != 0 && juce::Time::getMillisecondCounter() - midiClearPressedAt < 2000;
    UiStyle::setThemeColour(transportLabel, juce::Label::textColourId,
                            learning || clearPending ? UiStyle::warn : UiStyle::textDim);
    transportLabel.setText(learning ? juce::String("MIDI learn: press a pad, key or footswitch now (20 s)")
                         : clearPending ? juce::String("Press again to clear every lane")
                         : getTransportStatusText(),
                           juce::dontSendNotification);
}

juce::String LooperTabComponent::getRecordButtonText() const
{
    const auto mode = static_cast<TransportMode>(transportMode.load());
    if (mode == TransportMode::FirstRecording)
        return "Finish loop";
    if (mode == TransportMode::CountIn)
        return "Count-in...";
    if (mode == TransportMode::Stopped)
        return getTrackCountReady() == 0 ? "Record" : "Play";
    if (recordingTrackIndex.load() >= 0 || armedTrackIndex.load() >= 0)
        return "Recording...";
    return "Add layer";
}

void LooperTabComponent::setEngine(TrackEngine* engineToUse)
{
    engine = engineToUse;
}

// Message thread. Memory for the coming recording is reserved here, so the audio
// thread does not have to allocate while it records.
void LooperTabComponent::prepareRecordingMemory()
{
    const juce::ScopedLock lock(trackBufferLock);
    if (recordingTrackIndex.load() >= 0)
        return;

    int lane = -1, samples = 0;
    if (getTrackCountReady() == 0)
    {
        lane = 0;
        samples = (int) (reservedFirstLoopSeconds * currentSampleRate);
        if (gridMode.load() && engine != nullptr)
            samples = juce::jmax(samples, (int) (gridBars.load() * TempoClock::beatsPerBar * 60.0
                                                 / engine->clock.getBpm() * currentSampleRate) + 2);
    }
    else if (masterLoopLengthSamples.load() > 0)
    {
        lane = getNextFreeTrackIndex();
        samples = masterLoopLengthSamples.load();
    }

    if (lane < 0 || samples <= 0)
        return;

    auto& track = tracks[lane];
    if (track.ready.load() || track.recording.load())
        return;

    if (track.buffer.getNumChannels() != currentChannelCount || track.buffer.getNumSamples() < samples)
        track.buffer.setSize(currentChannelCount, samples, false, false, true);
}

void LooperTabComponent::pressRecord()
{
    prepareRecordingMemory();
    pendingSpaceCommands.fetch_add(1);
}

void LooperTabComponent::undoLastLayer()
{
    const int recording = recordingTrackIndex.load();
    if (recording > 0)
    {
        pendingLaneClearCommands[recording].fetch_add(1);
        return;
    }

    const int lane = lastLayerIndex.exchange(-1);
    if (lane >= 0 && lane < currentTrackCount)
        pendingLaneClearCommands[lane].fetch_add(1);
}

void LooperTabComponent::askClearAll()
{
    if (clearDialogOpen)
        return;

    if (getTrackCountReady() == 0)
    {
        pendingClearCommands.fetch_add(1);
        return;
    }

    clearDialogOpen = true;
    juce::Component::SafePointer<LooperTabComponent> safeThis(this);
    juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, "Clear all lanes",
        "Delete every recording in the looper? The autosave keeps the last saved copy.",
        "Clear all", "Cancel", this,
        juce::ModalCallbackFunction::create([safeThis](int result)
        {
            if (safeThis == nullptr)
                return;
            safeThis->clearDialogOpen = false;
            if (result != 0)
                safeThis->pendingClearCommands.fetch_add(1);
        }));
}

void LooperTabComponent::handleMidiAction(const juce::String& key)
{
    if (key == "record")
        pressRecord();
    else if (key == "stop")
        pendingStopCommands.fetch_add(1);
    else if (key == "undo")
        undoLastLayer();
    else if (key == "clear")
    {
        // A footswitch cannot answer a dialog, so clearing takes two presses.
        const auto now = juce::Time::getMillisecondCounter();
        if (midiClearPressedAt != 0 && now - midiClearPressedAt < 2000)
        {
            midiClearPressedAt = 0;
            pendingClearCommands.fetch_add(1);
        }
        else
        {
            midiClearPressedAt = now;
        }
    }
    else if (key.startsWith("mute"))
    {
        const int lane = key.substring(4).getIntValue() - 1;
        if (lane >= 0 && lane < currentTrackCount)
        {
            tracks[lane].muted.store(!tracks[lane].muted.load());
            refreshLaneUi();
        }
    }
}

void LooperTabComponent::showMidiMenu()
{
    if (engine == nullptr)
        return;

    struct Action { const char* key; const char* name; };
    static const Action actions[] = { { "record", "Record / play / add layer" }, { "stop", "Stop" },
                                      { "undo", "Undo layer" }, { "clear", "Clear all (press twice)" } };

    const auto text = [this](const juce::String& key, const juce::String& name)
    {
        const auto* binding = engine->looperBindings.find(key);
        return binding == nullptr ? name : name + "  (" + binding->describe() + ")";
    };

    juce::PopupMenu menu, muteMenu, removeMenu;
    menu.addSectionHeader("Choose a control, then press a pad");
    for (int i = 0; i < 4; ++i)
        menu.addItem(i + 1, text(actions[i].key, actions[i].name));
    for (int lane = 1; lane <= maxTracks; ++lane)
        muteMenu.addItem(100 + lane, text("mute" + juce::String(lane), "Lane " + juce::String(lane)));
    menu.addSubMenu("Mute or unmute a lane", muteMenu);

    juce::StringArray bound;
    for (const auto& binding : engine->looperBindings.list)
        bound.add(binding.key);
    for (int i = 0; i < bound.size(); ++i)
        removeMenu.addItem(200 + i, bound[i] + "  (" + engine->looperBindings.find(bound[i])->describe() + ")");
    menu.addSeparator();
    menu.addSubMenu("Remove a link", removeMenu, !bound.isEmpty());
    if (engine->isLearningLooperMidi())
        menu.addItem(300, "Cancel MIDI learn");

    juce::Component::SafePointer<LooperTabComponent> safeThis(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&midiButton),
        [safeThis, bound](int result)
        {
            if (safeThis == nullptr || safeThis->engine == nullptr || result == 0)
                return;
            auto& e = *safeThis->engine;
            if (result >= 1 && result <= 4)
                e.startLooperMidiLearn(actions[result - 1].key);
            else if (result > 100 && result <= 100 + maxTracks)
                e.startLooperMidiLearn("mute" + juce::String(result - 100));
            else if (result >= 200 && result < 200 + bound.size())
                e.looperBindings.remove(bound[result - 200]);
            else if (result == 300)
                e.cancelMidiLearn();
        });
}

void LooperTabComponent::handlePendingCommands()
{
    while (pendingClearCommands.exchange(0) > 0)
        handleClearCommand();

    while (pendingStopCommands.exchange(0) > 0)
        handleStopCommand();

    while (pendingSpaceCommands.exchange(0) > 0)
        handleSpaceCommand();

    for (int laneIndex = 0; laneIndex < currentTrackCount; ++laneIndex)
    {
        while (pendingLaneClearCommands[laneIndex].exchange(0) > 0)
            clearTrack(laneIndex);
    }
}

void LooperTabComponent::handleSpaceCommand()
{
    const auto mode = static_cast<TransportMode>(transportMode.load());
    const int activeRecordTrack = recordingTrackIndex.load();

    if (mode == TransportMode::Stopped)
    {
        if (getTrackCountReady() > 0)
        {
            transportMode.store(static_cast<int>(TransportMode::Playing));
            restartLoopPhase(0.0);
        }
        else if (gridMode.load() && engine != nullptr)
            startCountIn();
        else
            startFirstRecording(false);

        masterTimelinePosition.store(0);
        return;
    }

    if (activeRecordTrack >= 0)
    {
        if (mode == TransportMode::FirstRecording && gridLoop.load())
        {
            finishOnGrid();
        }
        else if (mode == TransportMode::FirstRecording)
        {
            finalizeRecordingTrack(activeRecordTrack);
            restartLoopPhase(0.0);
            transportMode.store(static_cast<int>(TransportMode::Playing));
        }

        return;
    }

    // The loop just closed by itself: this press was meant to finish it, not to add a layer.
    if (gridClosedByItself && loopsPlayed == 0
        && masterTimelinePosition.load() < gridBarSamples.load() * 0.5)
    {
        gridClosedByItself = false;
        return;
    }

    if (mode == TransportMode::Playing && armedTrackIndex.load() < 0)
        armNextRecording();
}

void LooperTabComponent::handleStopCommand()
{
    stopTransport();
}

void LooperTabComponent::handleClearCommand()
{
    clearAllTracks();
}

void LooperTabComponent::startFirstRecording(bool onGrid)
{
    clearTrack(0);
    gridLoop.store(onGrid);
    gridTargetSamples = 0;
    gridFinishPressed = false;
    if (onGrid)
    {
        gridBarSamples = engine->clock.getSamplesPerBeat() * TempoClock::beatsPerBar;
        gridTargetSamples = juce::roundToInt(gridBars.load() * gridBarSamples.load());
    }
    transportMode.store(static_cast<int>(TransportMode::FirstRecording));
    masterTrackIndex.store(0);
    masterTimelinePosition.store(0);
    beginRecordingTrack(0, 0, true);
}

void LooperTabComponent::armNextRecording()
{
    if (masterLoopLengthSamples.load() <= 0)
        return;

    const int nextTrackIndex = getNextFreeTrackIndex();

    if (nextTrackIndex < 0)
        return;

    armedTrackIndex.store(nextTrackIndex);
}

void LooperTabComponent::beginRecordingTrack(int trackIndex, int targetLengthSamples, bool firstRecording)
{
    if (trackIndex < 0 || trackIndex >= maxTracks)
        return;

    const int initialSamples = targetLengthSamples > 0
        ? targetLengthSamples
        : juce::jmax(currentBlockSize * 4, 2048);

    auto& track = tracks[trackIndex];
    ensureRecordingCapacity(track, initialSamples, currentChannelCount, targetLengthSamples > 0);

    {
        const juce::ScopedLock lock(trackBufferLock);
        track.recordPosition = 0;
        track.playbackPosition = 0;
        track.recordedSamples.store(0);
        track.recording.store(true);
        track.ready.store(false);
        track.muted.store(false);
        // A layer is played against the loop, so it arrives late by the round trip of the sound card.
        track.latencyOffset.store(firstRecording ? 0 : roundTripLatency.load() % juce::jmax(1, targetLengthSamples));
    }

    recordingTrackIndex.store(trackIndex);

    if (!firstRecording)
        armedTrackIndex.store(-1);
}

void LooperTabComponent::finalizeRecordingTrack(int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= maxTracks)
        return;

    auto& track = tracks[trackIndex];
    int capturedSamples = juce::jmax(0, track.recordPosition);

    track.recording.store(false);
    track.ready.store(capturedSamples > 0);
    track.recordedSamples.store(capturedSamples);
    track.playbackPosition = 0;

    // Only the first loop: trimming a layer would move it out of time with the loop.
    const bool firstLoop = trackIndex == masterTrackIndex.load() || masterTrackIndex.load() < 0;
    if (autoTrimCapturedEnabled.load() && firstLoop && !gridLoop.load())
        autoTrimTrack(trackIndex);
    if (capturedSamples > 0 && !firstLoop)
        lastLayerIndex.store(trackIndex);

    if (trackIndex == masterTrackIndex.load())
    {
        masterLoopLengthSamples.store(getPlaybackLengthSamples(track));
        masterTimelinePosition.store(0);
    }

    audioRevision.fetch_add(1);
    recordingTrackIndex.store(-1);
    armedTrackIndex.store(-1);

    if (capturedSamples > 0 && masterTrackIndex.load() < 0)
    {
        masterTrackIndex.store(trackIndex);
        masterLoopLengthSamples.store(getPlaybackLengthSamples(track));
        masterTimelinePosition.store(0);
    }
}

void LooperTabComponent::stopTransport()
{
    const int activeRecordTrack = recordingTrackIndex.load();

    if (activeRecordTrack == 0 && gridLoop.load()
        && transportMode.load() == static_cast<int>(TransportMode::FirstRecording))
    {
        // Under half a bar is a false start. Otherwise the last bar is completed with silence.
        auto& track = tracks[0];
        const int recorded = track.recordPosition;
        const int length = getGridLength(recorded);
        if (recorded < gridBarSamples * 0.5)
        {
            clearTrack(0);
        }
        else
        {
            if (recorded < length)
            {
                ensureRecordingCapacity(track, length, currentChannelCount, true);
                const juce::ScopedLock lock(trackBufferLock);
                track.buffer.clear(recorded, length - recorded);
            }
            completeGridLoop(length, 0);
        }
    }
    else if (activeRecordTrack >= 0)
        finalizeRecordingTrack(activeRecordTrack);

    armedTrackIndex.store(-1);
    transportMode.store(static_cast<int>(TransportMode::Stopped));
    masterTimelinePosition.store(0);
}

void LooperTabComponent::clearAllTracks()
{
    for (int laneIndex = 0; laneIndex < currentTrackCount; ++laneIndex)
        clearTrack(laneIndex);

    transportMode.store(static_cast<int>(TransportMode::Stopped));
    masterLoopLengthSamples.store(0);
    masterTimelinePosition.store(0);
    masterTrackIndex.store(-1);
    recordingTrackIndex.store(-1);
    armedTrackIndex.store(-1);
}

void LooperTabComponent::clearTrack(int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= maxTracks)
        return;

    const juce::ScopedLock lock(trackBufferLock);
    auto& track = tracks[trackIndex];
    const bool wasMaster = (masterTrackIndex.load() == trackIndex);
    if (track.ready.load() || track.recordedSamples.load() > 0)
        audioRevision.fetch_add(1);

    // The buffer keeps its memory: this can run on the audio thread, which must not free it.
    track.recordedSamples.store(0);
    track.latencyOffset.store(0);
    track.trimStartPercent.store(0.0f);
    track.trimEndPercent.store(0.0f);
    track.ready.store(false);
    track.recording.store(false);
    track.muted.store(false);
    track.recordPosition = 0;
    track.playbackPosition = 0;

    if (recordingTrackIndex.load() == trackIndex)
        recordingTrackIndex.store(-1);

    if (lastLayerIndex.load() == trackIndex)
        lastLayerIndex.store(-1);

    if (armedTrackIndex.load() == trackIndex)
        armedTrackIndex.store(-1);

    if (wasMaster)
        recalculateMasterLoop();

    if (getTrackCountReady() == 0)
        transportMode.store(static_cast<int>(TransportMode::Stopped));
}

void LooperTabComponent::askRemoveTrack(int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= currentTrackCount)
        return;

    if (!tracks[trackIndex].ready.load())
    {
        removeTrack(trackIndex);
        return;
    }

    juce::Component::SafePointer<LooperTabComponent> safeThis(this);
    juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "Remove lane",
        "Remove lane " + juce::String(trackIndex + 1) + " and its recording?", "Remove", "Cancel", this,
        juce::ModalCallbackFunction::create([safeThis, trackIndex](int result)
        {
            if (result != 0 && safeThis != nullptr)
                safeThis->removeTrack(trackIndex);
        }));
}

// Message thread. The lanes below move up by one.
void LooperTabComponent::removeTrack(int trackIndex)
{
    juce::AudioBuffer<float> removedAudio;  // freed after the locks are released

    {
        const juce::ScopedLock processGuard(processLock);
        const juce::ScopedLock bufferGuard(trackBufferLock);

        if (trackIndex < 0 || trackIndex >= currentTrackCount || currentTrackCount <= 1
            || recordingTrackIndex.load() >= 0)
            return;

        std::swap(removedAudio, tracks[trackIndex].buffer);
        clearTrack(trackIndex);

        for (int i = trackIndex; i + 1 < currentTrackCount; ++i)
        {
            auto& to = tracks[i];
            auto& from = tracks[i + 1];
            std::swap(to.buffer, from.buffer);
            to.recordedSamples.store(from.recordedSamples.load());
            to.trimStartPercent.store(from.trimStartPercent.load());
            to.trimEndPercent.store(from.trimEndPercent.load());
            to.level.store(from.level.load());
            to.ready.store(from.ready.load());
            to.recording.store(from.recording.load());
            to.muted.store(from.muted.load());
            to.latencyOffset.store(from.latencyOffset.load());
            to.recordPosition = from.recordPosition;
            to.playbackPosition = from.playbackPosition;
            pendingLaneClearCommands[i].store(pendingLaneClearCommands[i + 1].load());
        }

        auto& last = tracks[currentTrackCount - 1];
        last.recordedSamples.store(0);
        last.trimStartPercent.store(0.0f);
        last.trimEndPercent.store(0.0f);
        last.level.store(1.0f);
        last.ready.store(false);
        last.recording.store(false);
        last.muted.store(false);
        last.latencyOffset.store(0);
        last.recordPosition = 0;
        last.playbackPosition = 0;
        pendingLaneClearCommands[currentTrackCount - 1].store(0);

        for (auto* index : { &armedTrackIndex, &masterTrackIndex, &lastLayerIndex })
            if (index->load() > trackIndex)
                index->store(index->load() - 1);
        if (getTrackCountReady() == 0)
            armedTrackIndex.store(-1);

        --currentTrackCount;
    }

    audioRevision.fetch_add(1);   // the lanes below moved: their WAV files are renumbered
    setTrackCount(currentTrackCount);
}

void LooperTabComponent::recalculateMasterLoop()
{
    masterTrackIndex.store(-1);
    masterLoopLengthSamples.store(0);
    masterTimelinePosition.store(0);

    for (int laneIndex = 0; laneIndex < currentTrackCount; ++laneIndex)
    {
        if (!tracks[laneIndex].ready.load())
            continue;

        masterTrackIndex.store(laneIndex);
        masterLoopLengthSamples.store(getPlaybackLengthSamples(tracks[laneIndex]));
        break;
    }
}

void LooperTabComponent::autoTrimTrack(int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= currentTrackCount)
        return;

    const juce::ScopedLock lock(trackBufferLock);
    auto& track = tracks[trackIndex];
    const int totalSamples = track.recordedSamples.load();

    if (!track.ready.load() || totalSamples <= 0 || track.buffer.getNumSamples() <= 0)
        return;

    int firstAudioSample = -1;
    int lastAudioSample = -1;
    const int channelCount = track.buffer.getNumChannels();

    for (int sampleIndex = 0; sampleIndex < totalSamples; ++sampleIndex)
    {
        float peak = 0.0f;

        for (int channel = 0; channel < channelCount; ++channel)
            peak = juce::jmax(peak, std::abs(track.buffer.getSample(channel, sampleIndex)));

        if (peak > trimThreshold)
        {
            if (firstAudioSample < 0)
                firstAudioSample = sampleIndex;

            lastAudioSample = sampleIndex;
        }
    }

    if (firstAudioSample < 0 || lastAudioSample < 0)
    {
        track.trimStartPercent.store(0.0f);
        track.trimEndPercent.store(0.0f);
        return;
    }

    const float startPercent = 100.0f * static_cast<float>(firstAudioSample) / static_cast<float>(totalSamples);
    const float endPercent = 100.0f * static_cast<float>(juce::jmax(0, totalSamples - 1 - lastAudioSample)) / static_cast<float>(totalSamples);

    setTrackTrimPercent(trackIndex, true, startPercent);
    setTrackTrimPercent(trackIndex, false, endPercent);
}

void LooperTabComponent::setTrackTrimPercent(int trackIndex, bool startTrim, float percent)
{
    if (trackIndex < 0 || trackIndex >= currentTrackCount)
        return;

    // Trimming would move a loop that lasts whole bars off the tempo.
    if (gridLoop.load() && trackIndex == masterTrackIndex.load())
        return;

    auto& track = tracks[trackIndex];
    auto clampPercent = [](float value)
    {
        return juce::jlimit(0.0f, 100.0f, value);
    };

    percent = clampPercent(percent);

    const float otherPercent = startTrim
        ? track.trimEndPercent.load()
        : track.trimStartPercent.load();

    const float maxAllowed = juce::jmax(0.0f, 99.0f - otherPercent);
    percent = juce::jlimit(0.0f, maxAllowed, percent);

    if (startTrim)
        track.trimStartPercent.store(percent);
    else
        track.trimEndPercent.store(percent);

    if (trackIndex == masterTrackIndex.load() && track.ready.load())
    {
        const int playbackLength = getPlaybackLengthSamples(track);
        masterLoopLengthSamples.store(playbackLength);
        masterTimelinePosition.store(masterTimelinePosition.load() % juce::jmax(1, playbackLength));
    }
}

float LooperTabComponent::getTrackTrimPercent(int trackIndex, bool startTrim) const
{
    if (trackIndex < 0 || trackIndex >= currentTrackCount)
        return 0.0f;

    return startTrim ? tracks[trackIndex].trimStartPercent.load()
                     : tracks[trackIndex].trimEndPercent.load();
}

juce::String LooperTabComponent::getTrackStatusText(int trackIndex) const
{
    if (trackIndex < 0 || trackIndex >= currentTrackCount)
        return {};

    const auto& track = tracks[trackIndex];

    if (track.recording.load())
        return trackIndex == 0 && transportMode.load() == static_cast<int>(TransportMode::FirstRecording)
            ? "Recording first loop"
            : "Recording new lane";

    if (!track.ready.load())
        return "Empty";

    if (track.muted.load())
        return "Ready (muted)";

    const int recordedSamples = juce::jmax(0, track.recordedSamples.load());
    const int playbackLength = getPlaybackLengthSamples(track);
    const double recordedSeconds = recordedSamples / currentSampleRate;
    const double playbackSeconds = playbackLength / currentSampleRate;

    return "Ready - " + juce::String(recordedSeconds, 2) + " s total, " + juce::String(playbackSeconds, 2) + " s playback";
}

juce::String LooperTabComponent::getTransportStatusText() const
{
    const auto mode = static_cast<TransportMode>(transportMode.load());
    const int readyTracks = getTrackCountReady();
    const int loopSamples = masterLoopLengthSamples.load();

    juce::String status = mode == TransportMode::Playing ? "Playing"
                        : mode == TransportMode::FirstRecording ? "Recording the first loop"
                        : mode == TransportMode::CountIn ? "Count-in: play after four clicks"
                        : "Stopped";

    if (mode == TransportMode::FirstRecording && gridLoop.load())
        status << (gridTargetSamples.load() > 0 ? ", stops by itself" : ", press Record again to finish");
    if (readyTracks > 0)
        status << ", " << readyTracks << (readyTracks == 1 ? " lane" : " lanes");
    if (loopSamples > 0)
        status << ", loop " << juce::String(loopSamples / currentSampleRate, 2) << " s";
    if (recordingTrackIndex.load() > 0)
        status << ", recording lane " << (recordingTrackIndex.load() + 1);
    else if (armedTrackIndex.load() >= 0)
        status << ", lane " << (armedTrackIndex.load() + 1) << " records at the loop start";
    if (seamAuditionEnabled.load())
        status << ", playing the loop point";
    if (readyTracks == 0 && mode == TransportMode::Stopped)
        status = "Press Space or Record to start a loop";
    if (currentLoopSet != juce::File())
    {
        const bool justSaved = loopSetSavedAt != 0 && juce::Time::getMillisecondCounter() - loopSetSavedAt < 3000;
        status = (justSaved ? "Saved \"" : "\"") + currentLoopSet.getFileName() + "\": " + status;
    }

    return status;
}

int LooperTabComponent::getTrimStartSamples(const TrackState& track) const
{
    const int recordedSamples = track.recordedSamples.load();
    return juce::jlimit(0, recordedSamples, static_cast<int>(std::round(track.trimStartPercent.load() * recordedSamples / 100.0f)));
}

int LooperTabComponent::getTrimEndSamples(const TrackState& track) const
{
    const int recordedSamples = track.recordedSamples.load();
    return juce::jlimit(0, recordedSamples, static_cast<int>(std::round(track.trimEndPercent.load() * recordedSamples / 100.0f)));
}

int LooperTabComponent::getPlaybackLengthSamples(const TrackState& track) const
{
    const int recordedSamples = track.recordedSamples.load();
    const int playbackLength = recordedSamples - getTrimStartSamples(track) - getTrimEndSamples(track);

    return track.ready.load() ? juce::jmax(1, playbackLength) : 0;
}

bool LooperTabComponent::isTransportPlaying() const
{
    return transportMode.load() == static_cast<int>(TransportMode::Playing);
}

int LooperTabComponent::getNextFreeTrackIndex() const
{
    for (int laneIndex = 0; laneIndex < currentTrackCount; ++laneIndex)
        if (!tracks[laneIndex].ready.load() && !tracks[laneIndex].recording.load())
            return laneIndex;

    return -1;
}

void LooperTabComponent::ensureRecordingCapacity(TrackState& track, int requiredSamples, int channelCount, bool exactSize)
{
    const juce::ScopedLock lock(trackBufferLock);
    const int targetSamples = exactSize ? requiredSamples : juce::jmax(requiredSamples, track.buffer.getNumSamples());
    if (targetSamples <= track.buffer.getNumSamples() && track.buffer.getNumChannels() == channelCount)
        return;

    const int current = track.buffer.getNumSamples();
    const int newSamples = exactSize ? juce::jmax(targetSamples, current)
                                     : juce::jmax(targetSamples, current + current / 2);
    track.buffer.setSize(channelCount, newSamples, true, false, true);
}

void LooperTabComponent::recordChunk(TrackState& track, juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    const juce::ScopedLock lock(trackBufferLock);
    const int channelCount = juce::jmin(buffer.getNumChannels(), track.buffer.getNumChannels());
    const int writableSamples = juce::jmin(numSamples, juce::jmax(0, track.buffer.getNumSamples() - track.recordPosition));

    if (writableSamples <= 0 || channelCount <= 0)
        return;

    for (int channel = 0; channel < channelCount; ++channel)
        juce::FloatVectorOperations::copy(track.buffer.getWritePointer(channel, track.recordPosition),
                                          buffer.getReadPointer(channel, startSample),
                                          writableSamples);

    track.recordPosition += writableSamples;

    if (track.recordPosition > track.recordedSamples.load())
        track.recordedSamples.store(track.recordPosition);
}

void LooperTabComponent::mixTrackPlayback(TrackState& track, juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    const juce::ScopedLock lock(trackBufferLock);
    if (!track.ready.load() || track.muted.load())
        return;

    const int playbackLength = getPlaybackLengthSamples(track);
    if (playbackLength <= 0)
        return;

    const int startOffset = getTrimStartSamples(track);
    const int channelCount = juce::jmin(buffer.getNumChannels(), track.buffer.getNumChannels());
    const int loopLength = juce::jmax(1, masterLoopLengthSamples.load());
    const int transportStart = masterTimelinePosition.load();
    const float trackLevel = track.level.load();
    const int latencyOffset = track.latencyOffset.load();

    for (int sampleIndex = 0; sampleIndex < numSamples; ++sampleIndex)
    {
        const int transportPosition = (transportStart + sampleIndex) % loopLength;
        const int sourceIndex = startOffset + ((transportPosition + latencyOffset) % playbackLength);

        for (int channel = 0; channel < channelCount; ++channel)
        {
            const float inputSample = track.buffer.getSample(channel, sourceIndex) * trackLevel;
            buffer.addSample(channel, startSample + sampleIndex, inputSample);
        }
    }
}

void LooperTabComponent::mixSeamPreview(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    const int masterIndex = masterTrackIndex.load();
    if (masterIndex < 0 || masterIndex >= maxTracks)
        return;

    auto& track = tracks[masterIndex];
    const juce::ScopedLock lock(trackBufferLock);
    if (!track.ready.load() || track.muted.load())
        return;

    const int playbackLength = getPlaybackLengthSamples(track);
    const int previewLength = juce::jmin(
        playbackLength,
        juce::jmax(1, static_cast<int>(std::round(
            currentSampleRate * seamPreviewLengthMs.load() / 1000.0))));
    const int cycleLength = previewLength * 2;
    const int startOffset = getTrimStartSamples(track);
    const int channelCount = juce::jmin(buffer.getNumChannels(), track.buffer.getNumChannels());
    const float trackLevel = track.level.load();
    int previewPosition = seamPreviewPosition.load();

    for (int sampleIndex = 0; sampleIndex < numSamples; ++sampleIndex)
    {
        const int cyclePosition = previewPosition % cycleLength;
        const int playbackPosition = cyclePosition < previewLength
            ? playbackLength - previewLength + cyclePosition
            : cyclePosition - previewLength;
        const int sourceIndex = startOffset + playbackPosition;

        for (int channel = 0; channel < channelCount; ++channel)
            buffer.addSample(channel, startSample + sampleIndex,
                             track.buffer.getSample(channel, sourceIndex) * trackLevel);

        ++previewPosition;
        if (previewPosition >= cycleLength)
            previewPosition = 0;
    }

    seamPreviewPosition.store(previewPosition);
}

void LooperTabComponent::processSegment(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    const int activeRecordTrack = recordingTrackIndex.load();
    const auto mode = static_cast<TransportMode>(transportMode.load());

    if (activeRecordTrack >= 0)
    {
        auto& track = tracks[activeRecordTrack];
        ensureRecordingCapacity(track, track.recordPosition + numSamples, currentChannelCount, false);
        recordChunk(track, buffer, startSample, numSamples);

        if (mode == TransportMode::Playing && masterLoopLengthSamples.load() > 0 && track.recordPosition >= masterLoopLengthSamples.load())
        {
            finalizeRecordingTrack(activeRecordTrack);
        }
        else if (track.recording.load() && activeRecordTrack == 0
                 && mode == TransportMode::FirstRecording)
        {
            bool needsCapacity = false;
            {
                const juce::ScopedLock lock(trackBufferLock);
                needsCapacity = track.recordPosition >= track.buffer.getNumSamples();
            }

            if (needsCapacity)
                ensureRecordingCapacity(track, track.recordPosition + currentBlockSize, currentChannelCount, false);
        }
    }

    if (armedTrackIndex.load() >= 0
        && recordingTrackIndex.load() < 0
        && transportMode.load() == static_cast<int>(TransportMode::Playing)
        && masterLoopLengthSamples.load() > 0
        && masterTimelinePosition.load() == 0)
    {
        beginRecordingTrack(armedTrackIndex.load(), masterLoopLengthSamples.load(), false);
        auto& track = tracks[recordingTrackIndex.load()];
        ensureRecordingCapacity(track, masterLoopLengthSamples.load(), currentChannelCount, true);
        recordChunk(track, buffer, startSample, numSamples);

        if (track.recording.load() && track.recordPosition >= masterLoopLengthSamples.load())
            finalizeRecordingTrack(recordingTrackIndex.load());
    }

    if (mode != TransportMode::Playing)
        return;

    for (int laneIndex = 0; laneIndex < maxTracks; ++laneIndex)
    {
        if (laneIndex == recordingTrackIndex.load())
            continue;

        mixTrackPlayback(tracks[laneIndex], buffer, startSample, numSamples);
    }
}

void LooperTabComponent::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (buffer.getNumChannels() <= 0 || numSamples <= 0)
        return;

    const juce::ScopedLock processGuard(processLock);
    currentChannelCount = buffer.getNumChannels();

    if (seamAuditionEnabled.load()
        && recordingTrackIndex.load() < 0
        && masterLoopLengthSamples.load() > 0)
    {
        mixSeamPreview(buffer, startSample, numSamples);
        return;
    }

    if (transportMode.load() == static_cast<int>(TransportMode::Stopped))
        return;

    int remaining = numSamples;
    int offset = startSample;

    while (remaining > 0)
    {
        int segmentSamples = remaining;

        if (transportMode.load() == static_cast<int>(TransportMode::CountIn))
        {
            const auto& clock = engine->clock;
            const double untilStart = -clock.getPpq() * clock.getSamplesPerBeat() - (offset - startSample);
            if (untilStart > remaining - 0.5)
                return;
            const int skipped = juce::jlimit(0, remaining - 1, juce::roundToInt(untilStart));
            startFirstRecording(true);
            remaining -= skipped;
            offset += skipped;
            continue;
        }

        const bool closingOnGrid = transportMode.load() == static_cast<int>(TransportMode::FirstRecording)
            && gridLoop.load() && gridTargetSamples > 0;
        if (closingOnGrid)
            segmentSamples = juce::jmin(segmentSamples, juce::jmax(1, gridTargetSamples - tracks[0].recordPosition));

        const int loopLength = juce::jmax(1, masterLoopLengthSamples.load());

        if (transportMode.load() == static_cast<int>(TransportMode::Playing)
            && loopLength > 0)
        {
            int samplesUntilWrap = loopLength - masterTimelinePosition.load();

            if (samplesUntilWrap <= 0)
                samplesUntilWrap = loopLength;

            segmentSamples = juce::jmin(segmentSamples, samplesUntilWrap);
        }

        processSegment(buffer, offset, segmentSamples);

        if (transportMode.load() == static_cast<int>(TransportMode::Playing)
            && loopLength > 0)
        {
            const int nextPosition = masterTimelinePosition.load() + segmentSamples;
            masterTimelinePosition.store(nextPosition % loopLength);
            if (nextPosition >= loopLength)
                ++loopsPlayed;
        }

        if (closingOnGrid && tracks[0].recordPosition >= gridTargetSamples)
        {
            completeGridLoop(gridTargetSamples, 0);
            gridClosedByItself = !gridFinishPressed;
        }

        remaining -= segmentSamples;
        offset += segmentSamples;
    }
}

//==============================================================================
// Tempo

bool LooperTabComponent::isDrivableLength(int beats, int lengthSamples) const
{
    if (beats <= 0 || lengthSamples <= 0)
        return false;
    const double bpm = 60.0 * beats * currentSampleRate / lengthSamples;
    return bpm >= TempoClock::minBpm && bpm <= TempoClock::maxBpm;
}

// The power of two that gives the tempo closest to the current one. 0 if there is none.
int LooperTabComponent::guessLoopBeats(int lengthSamples) const
{
    int best = 0;
    double bestDistance = 0.0;
    for (int beats = 1; beats <= 1024; beats *= 2)
    {
        if (!isDrivableLength(beats, lengthSamples))
            continue;
        const double bpm = 60.0 * beats * currentSampleRate / lengthSamples;
        const double distance = std::abs(std::log(bpm / engine->clock.getBpm()));
        if (best == 0 || distance < bestDistance)
        {
            best = beats;
            bestDistance = distance;
        }
    }
    return best;
}

void LooperTabComponent::restartLoopPhase(double ppq)
{
    loopStartPpq = ppq;
    gridClosedByItself = false;
    loopsPlayed = 0;
}

void LooperTabComponent::beginBlock()
{
    const juce::ScopedLock processGuard(processLock);
    handlePendingCommands();
    if (engine != nullptr)
        updateTempo();
}

// While a loop plays it is the master: the clock takes its position from the loop, so
// plugins that follow the tempo cannot drift away from it.
void LooperTabComponent::updateTempo()
{
    auto& clock = engine->clock;
    const int length = masterLoopLengthSamples.load();
    const int requested = requestedBeats.exchange(-1);

    if (transportMode.load() == static_cast<int>(TransportMode::CountIn) && !clock.isRunning())
        stopTransport();

    const auto mode = static_cast<TransportMode>(transportMode.load());
    const bool gridRecording = mode == TransportMode::CountIn
        || (mode == TransportMode::FirstRecording && gridLoop.load());
    if (mode != TransportMode::CountIn)
    {
        clock.endCountIn();
        if (clock.getPpq() < 0.0 && clock.isRunning())      // cancelled: back to how it was
        {
            clock.followPosition(0.0);
            if (!clockRanBeforeCountIn)
                clock.setPlaying(false);
        }
    }

    if (length <= 0)
    {
        loopBeats.store(0);
        loopBeatsChosen = false;
        tempoLoopLength = 0;
        if (!gridRecording)
            gridLoop.store(false);
        tempoLocked.store(gridRecording);
        return;
    }

    if (requested == 0)
    {
        loopBeatsChosen = false;
        tempoLoopLength = 0;
    }
    else if (isDrivableLength(requested, length))
    {
        loopBeats.store(requested);
        loopBeatsChosen = true;
    }

    if (length != tempoLoopLength
        && (!loopBeatsChosen || !isDrivableLength(loopBeats.load(), length)))
    {
        loopBeats.store(guessLoopBeats(length));
        loopBeatsChosen = false;
    }
    tempoLoopLength = length;

    const int beats = loopBeats.load();
    tempoLocked.store(beats > 0);
    if (beats <= 0)
        return;

    clock.followBpm(60.0 * beats * currentSampleRate / length);
    if (mode == TransportMode::Playing && clock.isRunning() && !seamAuditionEnabled.load())
        clock.followPosition(loopStartPpq + beats * ((double) loopsPlayed
                                                     + (double) masterTimelinePosition.load() / length));
}

// One bar of clicks. The recording then starts at beat 0, together with the plugins that
// follow the clock, so that their patterns match again each time the loop is restarted.
void LooperTabComponent::startCountIn()
{
    clockRanBeforeCountIn = engine->clock.isRunning();
    engine->clock.startCountIn();
    transportMode.store(static_cast<int>(TransportMode::CountIn));
}

// The nearest whole number of bars, at least one.
int LooperTabComponent::getGridLength(int recordedSamples) const
{
    return juce::roundToInt(juce::jmax(1.0, std::round(recordedSamples / gridBarSamples)) * gridBarSamples);
}

// Pressed slightly late: the loop starts at once, as if pressed on time.
// Pressed early: the recording goes on until the bar line.
void LooperTabComponent::finishOnGrid()
{
    const int recorded = tracks[0].recordPosition;
    const int length = getGridLength(recorded);
    if (recorded >= length)
        completeGridLoop(length, recorded - length);
    else
    {
        gridTargetSamples = length;
        gridFinishPressed = true;
    }
}

void LooperTabComponent::completeGridLoop(int lengthSamples, int playPosition)
{
    gridClosedByItself = false;
    auto& track = tracks[0];
    track.recordPosition = lengthSamples;
    finalizeRecordingTrack(0);
    // Played along with the clock, so it arrives late, like a layer.
    track.latencyOffset.store(roundTripLatency.load() % juce::jmax(1, lengthSamples));

    const int beats = juce::roundToInt(lengthSamples / gridBarSamples) * TempoClock::beatsPerBar;
    loopBeats.store(beats);
    loopBeatsChosen = true;
    tempoLoopLength = lengthSamples;
    restartLoopPhase(beats);    // the clock goes on without a jump

    transportMode.store(static_cast<int>(TransportMode::Playing));
    masterTimelinePosition.store(playPosition);
}

void LooperTabComponent::refreshTempoControls()
{
    const auto mode = static_cast<TransportMode>(transportMode.load());
    tempoModeBox.setEnabled(masterLoopLengthSamples.load() <= 0 && mode == TransportMode::Stopped);

    const int beats = loopBeats.load();
    const bool hasLoop = masterLoopLengthSamples.load() > 0;
    const bool showBars = gridMode.load() && !(hasLoop && !gridLoop.load());
    gridBarsBox.setVisible(showBars);
    gridBarsBox.setEnabled(tempoModeBox.isEnabled());
    loopBeatsBox.setVisible(!showBars);
    loopBeatsBox.setEnabled(hasLoop && !gridLoop.load());
    if (loopBeatsBox.isPopupActive())
        return;
    if (beats <= 0)
        loopBeatsBox.setSelectedId(0, juce::dontSendNotification);
    else if (loopBeatsBox.indexOfItemId(beats) >= 0)
        loopBeatsBox.setSelectedId(beats, juce::dontSendNotification);
    else
        loopBeatsBox.setText(juce::String(beats) + " beats", juce::dontSendNotification);
}

//==============================================================================

void LooperTabComponent::refreshLaneUi()
{
    for (int laneIndex = 0; laneIndex < currentTrackCount; ++laneIndex)
        laneUi[laneIndex]->refresh();
}

int LooperTabComponent::getTrackCountReady() const
{
    int readyCount = 0;

    for (const auto& track : tracks)
        if (track.ready.load())
            ++readyCount;

    return readyCount;
}