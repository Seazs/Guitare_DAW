#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <cmath>
#include <limits>

// The master tempo. Plugins read it as their host's playhead, the looper either follows
// it or drives it. Positions are in quarter notes ("ppq") and counted in audio samples.
class TempoClock : public juce::AudioPlayHead
{
public:
    static constexpr double minBpm = 20.0, maxBpm = 400.0;
    static constexpr int beatsPerBar = 4;

    // Any thread
    double getBpm() const { return bpm.load(); }
    void setBpm(double value) { if (std::isfinite(value)) bpm.store(juce::jlimit(minBpm, maxBpm, value)); }
    bool isPlaying() const { return playing.load(); }
    void setPlaying(bool shouldPlay) { playing.store(shouldPlay); }     // starting begins at beat 0
    int getDisplayBeat() const { return displayBeat.load(); }           // -1 when stopped

    std::atomic<bool> metronome { false };

    // Audio thread
    void prepare(double newSampleRate) { sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0; }

    void beginBlock(int numSamples)
    {
        blockSize = numSamples;
        blockBpm = bpm.load();
        const bool shouldPlay = playing.load();
        if (shouldPlay && !blockPlaying)
            rewind();
        blockPlaying = shouldPlay;
    }

    void endBlock(int numSamples)
    {
        displayBeat.store(blockPlaying ? (((int) std::floor(ppq + 1.0e-4) % beatsPerBar) + beatsPerBar) % beatsPerBar : -1);
        if (!blockPlaying)
            return;
        const bool countingIn = ppq < 0.0;
        ppq += numSamples / getSamplesPerBeat();
        if (std::abs(ppq) * getSamplesPerBeat() < 0.01)
            ppq = 0.0;
        samples = countingIn ? (juce::int64) juce::jmax(0.0, ppq * getSamplesPerBeat()) : samples + numSamples;
    }

    bool isRunning() const { return blockPlaying; }
    double getPpq() const { return ppq; }               // at the start of the current block
    double getSamplesPerBeat() const { return sampleRate * 60.0 / blockBpm; }

    // Clicks for one bar, then starts at beat 0. Until then plugins see a stopped host.
    // Positions are negative meanwhile. Beat 0 falls on the start of a block, where plugins
    // expect to be started, so the first click can wait for up to one block.
    void startCountIn()
    {
        playing.store(true);
        blockPlaying = true;
        rewind();
        const double blocks = std::ceil(beatsPerBar * getSamplesPerBeat() / blockSize - 1.0e-9);
        ppq = -blocks * blockSize / getSamplesPerBeat();
        clickAlways = true;
    }

    void endCountIn() { clickAlways = false; }

    void followBpm(double value)
    {
        setBpm(value);
        blockBpm = bpm.load();
    }

    void followPosition(double newPpq) { ppq = newPpq; }

    // Adds the clicks of the current block. Call before endBlock().
    void addClicks(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (!blockPlaying)
        {
            clickPosition = -1;
            lastBeat = noBeat;
            expectedPpq = -1.0;
            return;
        }

        if (std::abs(ppq - expectedPpq) > 0.01)
            lastBeat = noBeat;

        const double samplesPerBeat = getSamplesPerBeat();
        expectedPpq = ppq + numSamples / samplesPerBeat;

        // Following a loop moves the position by a fraction of a sample. Look slightly back
        // and remember the last beat, so that no beat is missed or played twice.
        auto beat = (juce::int64) std::ceil(ppq - 2.0 / samplesPerBeat);
        int nextClick = juce::jmax(0, juce::roundToInt((beat - ppq) * samplesPerBeat));

        for (int i = 0; i < numSamples; ++i)
        {
            while (i == nextClick)
            {
                if (beat != lastBeat && (metronome.load() || (clickAlways && beat >= -beatsPerBar && beat < 0)))
                {
                    clickPosition = 0;
                    clickFrequency = beat % beatsPerBar == 0 ? 1600.0 : 1000.0;
                }
                lastBeat = beat;
                ++beat;
                nextClick = juce::jmax(i + 1, juce::roundToInt((beat - ppq) * samplesPerBeat));
            }

            if (clickPosition < 0)
                continue;

            const double time = clickPosition / sampleRate;
            const float click = (float) (0.4 * std::exp(-time * 90.0)
                                         * std::sin(juce::MathConstants<double>::twoPi * clickFrequency * time));
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                buffer.addSample(channel, i, click);
            if (++clickPosition > sampleRate * 0.08)
                clickPosition = -1;
        }
    }

    // Called by plugins from their processBlock.
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        const bool started = blockPlaying && ppq + (blockSize - 0.5) / getSamplesPerBeat() > 0.0;
        const double position = started ? ppq : juce::jmax(0.0, ppq);
        info.setBpm(blockBpm);
        info.setTimeSignature(TimeSignature { beatsPerBar, 4 });
        info.setPpqPosition(position);
        info.setPpqPositionOfLastBarStart(std::floor(position / beatsPerBar) * beatsPerBar);
        info.setTimeInSamples(samples);
        info.setTimeInSeconds((double) samples / sampleRate);
        info.setIsPlaying(started);
        return info;
    }

private:
    static constexpr juce::int64 noBeat = std::numeric_limits<juce::int64>::min();

    void rewind() { ppq = 0.0; samples = 0; }

    std::atomic<double> bpm { 120.0 };
    std::atomic<bool> playing { true };     // running from the start: plugins with patterns are heard at once
    std::atomic<int> displayBeat { -1 };

    double sampleRate = 44100.0;
    double blockBpm = 120.0;
    bool blockPlaying = false;
    double ppq = 0.0;
    juce::int64 samples = 0;

    int blockSize = 512;
    bool clickAlways = false;
    double expectedPpq = -1.0;
    juce::int64 lastBeat = noBeat;
    int clickPosition = -1;
    double clickFrequency = 1000.0;
};
